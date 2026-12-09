// SPDX-License-Identifier: AGPL-3.0-or-later
// Tests for hot-swappable slots: crossfades, safe deletion, the CPU budget,
// and 100 swaps while audio runs in real time.
#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <numbers>
#include <thread>
#include <vector>

#include "mainspring/Slot.h"

using namespace mainspring;

namespace {

std::atomic<int> liveGains{0};

class Gain final : public Processor {
public:
    explicit Gain(float g) : g_(g) { ++liveGains; }
    ~Gain() override { --liveGains; }
    void prepare(double, int) override {}
    void process(float* const* audio, int ch, int n, std::span<const MidiEvent>, const TimeInfo&) override {
        for (int c = 0; c < ch; ++c)
            for (int i = 0; i < n; ++i) audio[c][i] *= g_;
    }

private:
    float g_;
};

// Spends `seconds` of CPU per block, to trip the budget.
class Slow final : public Processor {
public:
    explicit Slow(double seconds) : seconds_(seconds) {}
    void prepare(double, int) override {}
    void process(float* const* audio, int ch, int n, std::span<const MidiEvent>, const TimeInfo&) override {
        const auto until = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds_);
        while (std::chrono::steady_clock::now() < until) {
        }
        for (int c = 0; c < ch; ++c)
            for (int i = 0; i < n; ++i) audio[c][i] = 0.0f;
    }

private:
    double seconds_;
};

struct Block {
    std::vector<float> l, r;
    std::vector<float*> ptrs;
    explicit Block(int n, float value = 1.0f) : l(n, value), r(n, value), ptrs{l.data(), r.data()} {}
    void fill(float v) {
        std::fill(l.begin(), l.end(), v);
        std::fill(r.begin(), r.end(), v);
    }
};

}  // namespace

TEST_SUITE("slot") {
    TEST_CASE("a swap crossfades smoothly from old to new") {
        Slot slot;
        slot.prepare(48000, 64, 2);
        slot.requestSwap(std::make_unique<Gain>(0.5f), 0.0);
        Block b(64);
        slot.process(b.ptrs.data(), 2, 64, {}, {});
        CHECK(b.l[10] == doctest::Approx(0.5f));

        slot.requestSwap(std::make_unique<Gain>(1.0f), 64.0 / 48.0);  // 64-sample fade
        b.fill(1.0f);
        slot.process(b.ptrs.data(), 2, 64, {}, {});
        CHECK(b.l[0] == doctest::Approx(0.5f));
        CHECK(b.l[32] == doctest::Approx(0.75f).epsilon(0.02));
        for (int i = 1; i < 64; ++i) CHECK(std::abs(b.l[i] - b.l[i - 1]) < 0.01f);
        b.fill(1.0f);
        slot.process(b.ptrs.data(), 2, 64, {}, {});
        CHECK(b.l[0] == doctest::Approx(1.0f));
        CHECK(slot.swapsCompleted() == 2);
    }

    TEST_CASE("replaced processors are deleted on the message thread, not the audio thread") {
        liveGains = 0;
        {
            Slot slot;
            slot.prepare(48000, 64, 2);
            slot.requestSwap(std::make_unique<Gain>(0.5f), 0.0);
            Block b(64);
            slot.process(b.ptrs.data(), 2, 64, {}, {});
            slot.requestSwap(std::make_unique<Gain>(0.7f), 0.0);
            slot.process(b.ptrs.data(), 2, 64, {}, {});
            CHECK(liveGains == 2);  // the old one waits in the retire queue
            CHECK(slot.collectGarbage() == 1);
            CHECK(liveGains == 1);
        }
        CHECK(liveGains == 0);
    }

    TEST_CASE("a module that blows its CPU budget is bypassed from the next block") {
        Slot slot;
        slot.prepare(48000, 128, 2);
        slot.setCpuBudget(0.5);
        const double blockSeconds = 128.0 / 48000.0;
        slot.requestSwap(std::make_unique<Slow>(blockSeconds * 2.0), 0.0);
        Block b(128);
        slot.process(b.ptrs.data(), 2, 128, {}, {});
        CHECK(slot.bypassedForCpu());
        CHECK(slot.cpuBypassCount() == 1);
        // Bypassed effect: audio passes through untouched, and it costs nothing.
        b.fill(0.25f);
        const auto t0 = std::chrono::steady_clock::now();
        slot.process(b.ptrs.data(), 2, 128, {}, {});
        const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        CHECK(b.l[5] == doctest::Approx(0.25f));
        CHECK(took < blockSeconds * 0.5);
        // Swapping in a new module clears the bypass.
        slot.requestSwap(std::make_unique<Gain>(1.0f), 0.0);
        slot.process(b.ptrs.data(), 2, 128, {}, {});
        CHECK_FALSE(slot.bypassedForCpu());
    }

    TEST_CASE("100 swaps while audio runs in real time: no late blocks, no clicks") {
        constexpr double sr = 48000.0;
        constexpr int n = 128;
        const double blockSeconds = n / sr;
        Slot slot;
        slot.prepare(sr, n, 2);
        slot.requestSwap(std::make_unique<Gain>(0.5f), 0.0);

        std::atomic<bool> running{true};
        std::atomic<int> lateBlocks{0};
        std::atomic<int> blocks{0};
        float maxStep = 0.0f;

        std::thread audio([&] {
            Block b(n);
            double phase = 0.0;
            float last = 0.0f;
            auto deadline = std::chrono::steady_clock::now();
            while (running.load()) {
                for (int i = 0; i < n; ++i) {
                    b.l[i] = b.r[i] = 0.5f * static_cast<float>(std::sin(phase));
                    phase += 2.0 * std::numbers::pi * 220.0 / sr;
                }
                const auto t0 = std::chrono::steady_clock::now();
                slot.process(b.ptrs.data(), 2, n, {}, {});
                const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
                if (took > blockSeconds) ++lateBlocks;
                for (int i = 0; i < n; ++i) {
                    maxStep = std::max(maxStep, std::abs(b.l[i] - last));
                    last = b.l[i];
                }
                ++blocks;
                deadline += std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                    std::chrono::duration<double>(blockSeconds));
                std::this_thread::sleep_until(deadline);
            }
        });

        int requested = 0;
        while (requested < 100) {
            // Wait for the previous swap to finish, then hand over the next.
            if (slot.swapsCompleted() >= requested + 1 && !slot.isFading()) {
                slot.requestSwap(std::make_unique<Gain>(requested % 2 ? 0.5f : 1.0f), 5.0);
                ++requested;
            }
            slot.collectGarbage();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        while (slot.swapsCompleted() < 101) std::this_thread::sleep_for(std::chrono::milliseconds(2));
        running = false;
        audio.join();
        slot.collectGarbage();

        MESSAGE(blocks.load() << " blocks, " << lateBlocks.load() << " late, largest sample step " << maxStep);
        CHECK(slot.swapsCompleted() == 101);
        CHECK(lateBlocks == 0);
        // A 220 Hz sine at 0.5 moves at most ~0.0144 per sample; an unfaded
        // gain jump would add 0.25.
        CHECK(maxStep < 0.03f);
    }
}
