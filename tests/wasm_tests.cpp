// WebAssembly audio modules (M11).
// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include <doctest/doctest.h>

#include <chrono>
#include <cmath>
#include <thread>
#include <vector>

#include "signalbox/WasmModule.h"

using namespace signalbox;

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

std::string modulePath(const std::string& rel) { return std::string(SIGNALBOX_SOURCE_DIR) + "/" + rel; }

struct Block {
    std::vector<float> l = std::vector<float>(kBlock, 0.0f), r = std::vector<float>(kBlock, 0.0f);
    float* ch[2] = {l.data(), r.data()};
    void fill(float v) {
        std::fill(l.begin(), l.end(), v);
        std::fill(r.begin(), r.end(), v);
    }
};

}  // namespace

TEST_SUITE("wasm") {
    TEST_CASE("an effect module reports its parameters and processes audio") {
        auto r = loadWasmFile(modulePath("modules/wasm/gain.wasm"), kRate, kBlock);
        REQUIRE_MESSAGE(r.processor, r.error);
        auto& p = *r.processor;
        CHECK(std::string(p.name()) == "Wasm gain");
        CHECK_FALSE(p.isInstrument());
        const auto params = p.parameters();
        REQUIRE(params.size() == 2);
        CHECK(params[0].id == "gain");
        CHECK(params[1].min == doctest::Approx(-1.0f));
        p.setParameter(0, 0.5f);
        Block b;
        TimeInfo t;
        for (int i = 0; i < 400; ++i) {  // let the smoothing settle
            b.fill(1.0f);
            p.process(b.ch, 2, kBlock, {}, t);
        }
        CHECK(b.l[kBlock - 1] == doctest::Approx(0.5f).epsilon(0.01));
        CHECK(b.r[kBlock - 1] == doctest::Approx(0.5f).epsilon(0.01));
    }

    TEST_CASE("an instrument module plays MIDI notes, on a thread other than the one that loaded it") {
        auto r = loadWasmFile(modulePath("modules/wasm/pluck.wasm"), kRate, kBlock);
        REQUIRE_MESSAGE(r.processor, r.error);
        CHECK(r.processor->isInstrument());
        double energy = 0;
        bool finite = true;
        std::thread audio([&] {
            Block b;
            TimeInfo t;
            const MidiEvent on{10, 0x90, 60, 100};
            for (int i = 0; i < 100; ++i) {
                b.fill(0.0f);
                r.processor->process(b.ch, 2, kBlock, i == 0 ? std::span<const MidiEvent>(&on, 1) : std::span<const MidiEvent>(), t);
                for (float x : b.l) {
                    energy += x * x;
                    finite = finite && std::isfinite(x);
                }
            }
        });
        audio.join();
        CHECK(finite);
        CHECK(energy > 1.0);
    }

    TEST_CASE("a module that traps stops cleanly and passes audio through") {
        auto r = loadWasmFile(modulePath("tests/wasm/trap.wasm"), kRate, kBlock);
        REQUIRE_MESSAGE(r.processor, r.error);
        Block b;
        TimeInfo t;
        for (int i = 0; i < 5; ++i) {
            b.fill(1.0f);
            r.processor->process(b.ch, 2, kBlock, {}, t);
            if (i < 2) CHECK(b.l[0] == doctest::Approx(0.5f));
        }
        CHECK(b.l[0] == doctest::Approx(1.0f));  // stopped: effect passes through
    }

    TEST_CASE("modules may not import host functions, and garbage is refused") {
        auto r = loadWasmFile(modulePath("tests/wasm/imports.wasm"), kRate, kBlock);
        CHECK_FALSE(r.processor);
        CHECK(r.error.find("imports env.printf") != std::string::npos);
        const std::vector<uint8_t> junk = {1, 2, 3, 4, 5};
        auto j = loadWasm(junk, "junk", kRate, kBlock);
        CHECK_FALSE(j.processor);
        CHECK(loadWasmFile(modulePath("tests/wasm/missing.wasm"), kRate, kBlock).error.find("cannot read") == 0);
    }

    TEST_CASE("eight plucked voices run far faster than real time") {
        auto r = loadWasmFile(modulePath("modules/wasm/pluck.wasm"), kRate, kBlock);
        REQUIRE(r.processor);
        std::vector<MidiEvent> notes;
        for (int n = 0; n < 8; ++n) notes.push_back({n, 0x90, static_cast<uint8_t>(48 + n * 3), 100});
        Block b;
        TimeInfo t;
        const int blocks = static_cast<int>(10 * kRate / kBlock);  // ten seconds of audio
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < blocks; ++i)
            r.processor->process(b.ch, 2, kBlock, i == 0 ? std::span<const MidiEvent>(notes) : std::span<const MidiEvent>(), t);
        const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        MESSAGE("10 s of 8-voice pluck took " << secs * 1000 << " ms");
        CHECK(secs < 2.0);
    }
}
