// SPDX-License-Identifier: AGPL-3.0-or-later
// M3 done tests: Faust code compiled at runtime and hot-swapped while audio
// runs, plus the CPU budget catching a module that is too slow.
#include <doctest/doctest.h>

#include <atomic>
#include <fstream>
#include <sstream>
#include <chrono>
#include <cmath>
#include <numbers>
#include <thread>
#include <vector>

#include "mainspring/FaustModule.h"
#include "mainspring/Slot.h"

using namespace mainspring;

namespace {

struct Stereo {
    std::vector<float> l, r;
    std::vector<float*> ptrs;
    explicit Stereo(int n) : l(n), r(n), ptrs{l.data(), r.data()} {}
};

std::string lowpass(int cutoff) {
    return "import(\"stdfaust.lib\");\nprocess = par(i, 2, fi.lowpass(2, " + std::to_string(cutoff) + "));\n";
}

}  // namespace

TEST_SUITE("faust") {
    TEST_CASE("a simple Faust program compiles and processes audio") {
        auto r = compileFaust("process = *(0.5), *(0.25);", "gain", 48000);
        REQUIRE_MESSAGE(r.processor, r.error);
        r.processor->prepare(48000, 64);
        Stereo s(64);
        std::fill(s.l.begin(), s.l.end(), 1.0f);
        std::fill(s.r.begin(), s.r.end(), 1.0f);
        r.processor->process(s.ptrs.data(), 2, 64, {}, {});
        CHECK(s.l[10] == doctest::Approx(0.5f));
        CHECK(s.r[10] == doctest::Approx(0.25f));
    }

    TEST_CASE("a module's sliders are parameters that change its sound") {
        auto r = compileFaust("level = hslider(\"level\", 0.5, 0, 1, 0.01);\n"
                              "beat = hslider(\"beat[mainspring:beat]\", 0, 0, 1000, 1);\n"
                              "process = *(level), *(level + beat * 0);",
                              "level", 48000);
        REQUIRE_MESSAGE(r.processor, r.error);
        const auto params = r.processor->parameters();
        REQUIRE(params.size() == 1);  // the clock-fed control is not a parameter
        CHECK(params[0].id == "level");
        CHECK(params[0].defaultValue == doctest::Approx(0.5f));
        CHECK(params[0].max == doctest::Approx(1.0f));
        r.processor->prepare(48000, 64);
        r.processor->setParameter(0, 0.25f);
        Stereo s(64);
        std::fill(s.l.begin(), s.l.end(), 1.0f);
        std::fill(s.r.begin(), s.r.end(), 1.0f);
        r.processor->process(s.ptrs.data(), 2, 64, {}, {});
        CHECK(s.l[10] == doctest::Approx(0.25f));
        CHECK(s.r[10] == doctest::Approx(0.25f));
    }

    TEST_CASE("the Faust standard libraries are available") {
        auto r = compileFaust(lowpass(800), "lowpass", 48000);
        CHECK_MESSAGE(r.processor, r.error);
        MESSAGE("compiled a stereo low-pass in " << r.compileSeconds * 1000.0 << " ms");
    }

    TEST_CASE("a compile error comes back as a message, not a crash") {
        auto r = compileFaust("process = this is not faust;", "broken", 48000);
        CHECK_FALSE(r.processor);
        CHECK_FALSE(r.error.empty());
        MESSAGE("error text: " << r.error);
    }

    TEST_CASE("100 Faust hot swaps during real-time playback: no late blocks, no clicks") {
        constexpr double sr = 48000.0;
        constexpr int n = 128;
        const double blockSeconds = n / sr;
        Slot slot;
        slot.prepare(sr, n, 2);
        slot.setCpuBudget(0.9);
        {
            auto first = compileFaust(lowpass(600), "lp", sr);
            REQUIRE(first.processor);
            slot.requestSwap(std::move(first.processor), 0.0);
        }

        std::atomic<bool> running{true};
        std::atomic<int> lateBlocks{0}, blocks{0};
        float maxStep = 0.0f;
        std::thread audio([&] {
            Stereo s(n);
            double phase = 0.0;
            float last = 0.0f;
            auto deadline = std::chrono::steady_clock::now();
            while (running.load()) {
                for (int i = 0; i < n; ++i) {
                    s.l[i] = s.r[i] = 0.5f * static_cast<float>(std::sin(phase));
                    phase += 2.0 * std::numbers::pi * 110.0 / sr;
                }
                const auto t0 = std::chrono::steady_clock::now();
                slot.process(s.ptrs.data(), 2, n, {}, {});
                if (std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() > blockSeconds)
                    ++lateBlocks;
                for (int i = 0; i < n; ++i) {
                    maxStep = std::max(maxStep, std::abs(s.l[i] - last));
                    last = s.l[i];
                }
                ++blocks;
                deadline += std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                    std::chrono::duration<double>(blockSeconds));
                std::this_thread::sleep_until(deadline);
            }
        });

        double slowestCompile = 0.0;
        for (int k = 0; k < 100; ++k) {
            // Compile a new version while audio plays, as an editor save would.
            auto r = compileFaust(lowpass(k % 2 ? 600 : 2400), "lp", sr);
            REQUIRE_MESSAGE(r.processor, r.error);
            slowestCompile = std::max(slowestCompile, r.compileSeconds);
            while (slot.swapsCompleted() < k + 1 || slot.isFading()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
            slot.requestSwap(std::move(r.processor), 10.0);
            slot.collectGarbage();
        }
        while (slot.swapsCompleted() < 101) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        running = false;
        audio.join();
        slot.collectGarbage();

        MESSAGE(blocks.load() << " blocks, " << lateBlocks.load() << " late, slowest compile "
                              << slowestCompile * 1000.0 << " ms, largest sample step " << maxStep);
        CHECK(slot.swapsCompleted() == 101);
        CHECK(lateBlocks == 0);
        CHECK_FALSE(slot.bypassedForCpu());
        // A 110 Hz sine at 0.5 moves at most ~0.0072 per sample.
        CHECK(maxStep < 0.02f);
    }

    TEST_CASE("a Faust module too slow for real time is bypassed after one block") {
        constexpr double sr = 48000.0;
        constexpr int n = 128;
        // Hundreds of high-order filters: far too slow for the interpreter.
        auto r = compileFaust("import(\"stdfaust.lib\");\nprocess = _ <: par(i, 600, fi.lowpass(8, 100 + i * 10)) :> _;",
                              "too-slow", sr);
        REQUIRE_MESSAGE(r.processor, r.error);
        Slot slot;
        slot.prepare(sr, n, 2);
        slot.setCpuBudget(0.5);
        slot.requestSwap(std::move(r.processor), 0.0);
        Stereo s(n);
        slot.process(s.ptrs.data(), 2, n, {}, {});
        MESSAGE("one block took " << slot.lastBlockSeconds() * 1000.0 << " ms; the budget is "
                                  << 0.5 * n / sr * 1000.0 << " ms");
        CHECK(slot.bypassedForCpu());
        const auto t0 = std::chrono::steady_clock::now();
        slot.process(s.ptrs.data(), 2, n, {}, {});
        CHECK(std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < 0.5 * n / sr);
    }

    TEST_CASE("one slow block from a system pause does not bypass a module; three in a row do") {
        // A processor that stalls when told to, standing in for the OS
        // pausing the audio thread for a moment.
        struct Staller : Processor {
            std::atomic<double> stall{0.0};
            void prepare(double, int) override {}
            void process(float* const*, int, int, std::span<const MidiEvent>, const TimeInfo&) override {
                if (const double s = stall.load(); s > 0)
                    std::this_thread::sleep_for(std::chrono::duration<double>(s));
            }
        };
        constexpr double sr = 48000.0;
        constexpr int n = 2048;  // 42.7 ms blocks, so sleep overshoot stays small
        const double limit = 0.5 * n / sr;
        Slot slot;
        slot.prepare(sr, n, 2);
        slot.setCpuBudget(0.5);
        auto owned = std::make_unique<Staller>();
        Staller* p = owned.get();
        slot.requestSwap(std::move(owned), 0.0);
        Stereo s(n);
        slot.process(s.ptrs.data(), 2, n, {}, {});
        CHECK_FALSE(slot.bypassedForCpu());

        p->stall = 1.5 * limit;  // over budget, but well under 4x
        slot.process(s.ptrs.data(), 2, n, {}, {});
        p->stall = 0.0;
        slot.process(s.ptrs.data(), 2, n, {}, {});
        CHECK_FALSE(slot.bypassedForCpu());

        p->stall = 1.5 * limit;
        for (int i = 0; i < 3; ++i) slot.process(s.ptrs.data(), 2, n, {}, {});
        CHECK(slot.bypassedForCpu());
    }
}

TEST_SUITE("faust") {
    TEST_CASE("the example Faust files compile, and the broken one explains its error") {
        const char* names[] = {"lowpass", "wobble", "drone", "too-slow", "broken"};
        for (const char* name : names) {
            std::ifstream f(std::string(MAINSPRING_EXAMPLES_DIR) + "/faust/" + name + ".dsp");
            REQUIRE(f);
            std::stringstream ss;
            ss << f.rdbuf();
            auto r = compileFaust(ss.str(), name, 48000);
            INFO(name << ": " << r.error);
            if (std::string(name) == "broken") {
                CHECK_FALSE(r.processor);
                CHECK(r.error.find("process") != std::string::npos);
            } else {
                CHECK(r.processor);
            }
        }
    }
}
