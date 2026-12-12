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

    TEST_CASE("the pluck plays in tune, follows its channel's bend and rings several strings at once") {
        // What comes out after the events, skipping the first tenth of a second.
        auto render = [](std::vector<MidiEvent> first, std::vector<MidiEvent> later = {}) {
            auto r = loadWasmFile(modulePath("modules/wasm/pluck.wasm"), kRate, kBlock);
            REQUIRE_MESSAGE(r.processor, r.error);
            std::vector<float> all;
            Block b;
            TimeInfo t;
            const int blocks = static_cast<int>(0.5 * kRate / kBlock);
            for (int i = 0; i < blocks; ++i) {
                b.fill(0.0f);
                const auto& events = i == 0 ? first : i == 2 ? later : std::vector<MidiEvent>{};
                r.processor->process(b.ch, 2, kBlock, events, t);
                if (i * kBlock >= 0.1 * kRate) all.insert(all.end(), b.l.begin(), b.l.end());
            }
            return all;
        };
        // How alike the sound is to itself `periods` periods of `hz` later (1 = a steady tone at that pitch).
        // Over many periods a small error in pitch shows.
        auto alike = [](const std::vector<float>& x, double hz, int periods = 1) {
            const double lag = periods * kRate / hz;
            const int whole = static_cast<int>(lag);
            const double f = lag - whole;
            double same = 0.0, energy = 0.0;
            for (size_t i = 0; i + static_cast<size_t>(whole) + 1 < x.size(); ++i) {
                const double later = x[i + static_cast<size_t>(whole)] * (1.0 - f) + x[i + static_cast<size_t>(whole) + 1] * f;
                same += x[i] * later;
                energy += x[i] * static_cast<double>(x[i]);
            }
            return energy > 0.0 ? same / energy : 0.0;
        };
        const double semitone = std::pow(2.0, 1.0 / 12.0);
        const auto a4 = render({{0, 0x90, 69, 100}});
        CHECK(alike(a4, 440.0) > 0.9);
        CHECK(alike(a4, 440.0, 10) > alike(a4, 440.0 * std::pow(semitone, 0.1), 10) + 0.02);  // nearer than a tenth of a semitone
        CHECK(alike(a4, 440.0, 10) > alike(a4, 440.0 / std::pow(semitone, 0.1), 10) + 0.02);
        // A high note keeps its pitch too: a whole number of samples would be well out here.
        const auto high = render({{0, 0x90, 96, 100}});
        const double c7 = 440.0 * std::pow(semitone, 27.0);
        CHECK(alike(high, c7, 20) > alike(high, c7 * std::pow(semitone, 0.1), 20) + 0.02);
        CHECK(alike(high, c7, 20) > alike(high, c7 / std::pow(semitone, 0.1), 20) + 0.02);
        // A note on channel 2 under a bend of a quarter of the way up (12 of 48 semitones) sounds an octave higher.
        const int quarterUp = 8192 + 8192 / 4;
        const MidiEvent bend{0, 0xE1, static_cast<uint8_t>(quarterUp & 0x7F), static_cast<uint8_t>(quarterUp >> 7)};
        const auto bent = render({bend, {0, 0x91, 57, 100}});
        CHECK(alike(bent, 440.0) > 0.9);
        CHECK(alike(bent, 440.0) > alike(bent, 466.16) + 0.05);
        // The same bend arriving while the string rings moves it; a bend on another channel does not.
        CHECK(alike(render({{0, 0x91, 57, 100}}, {bend}), 440.0) > 0.9);
        const auto left = render({{0, 0x92, 57, 100}}, {bend});
        CHECK(alike(left, 220.0) > 0.9);
        CHECK(alike(left, 220.0) > alike(left, 233.08) + 0.05);
        // Two notes ring together: both pitches are in the sound.
        const auto two = render({{0, 0x90, 57, 100}, {0, 0x90, 64, 100}});
        CHECK(alike(two, 220.0 / 2.0) > 0.0);
        CHECK(alike(two, 440.0 * std::pow(semitone, -5.0) / 1.0) > alike(render({{0, 0x90, 57, 100}}), 440.0 * std::pow(semitone, -5.0)) + 0.1);
    }

    TEST_CASE("a module's parameters carry the unit and the middle it states") {
        auto r = loadWasmFile(modulePath("tests/wasm/units.wasm"), kRate, kBlock);
        REQUIRE_MESSAGE(r.processor, r.error);
        const auto params = r.processor->parameters();
        REQUIRE(params.size() == 3);
        CHECK(params[0].unit == "Hz");
        CHECK(params[0].skewed());
        CHECK(params[0].mid == doctest::Approx(632.0f));
        CHECK(params[1].unit == "ms");
        CHECK_FALSE(params[1].skewed());
        // No unit, and a range across -1 without a stated middle turns evenly.
        CHECK(params[2].unit.empty());
        CHECK_FALSE(params[2].skewed());
        // The bundled MIDI effects say theirs.
        auto strum = loadWasmFile(modulePath("extensions/midi-effects-pack/modules/strum.wasm"), kRate, kBlock);
        REQUIRE_MESSAGE(strum.processor, strum.error);
        CHECK(strum.processor->parameters()[0].unit == "ms");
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

    TEST_CASE("a MIDI effect module changes notes in a track's MIDI-effect chain") {
        auto r = loadWasmFile(modulePath("extensions/midi-effects-pack/modules/transpose.wasm"), kRate, kBlock);
        REQUIRE_MESSAGE(r.processor, r.error);
        auto& p = *r.processor;
        CHECK(p.isMidiEffect());
        CHECK_FALSE(p.isInstrument());
        p.setParameter(0, 7);
        std::vector<MidiEvent> in = {{5, 0x90, 60, 100}, {9, 0xB0, 1, 64}}, out;
        out.reserve(1024);
        MidiSink sink(out);
        TimeInfo t;
        t.sampleRate = kRate;
        p.processMidi(in, sink, kBlock, t);
        REQUIRE(out.size() == 2);
        CHECK(out[0].data1 == 67);
        CHECK(out[0].offset == 5);
        CHECK(out[1].status == 0xB0);  // controllers pass
        // The note-off follows the note it ended, even after the setting changes.
        p.setParameter(0, 0);
        out.clear();
        std::vector<MidiEvent> off = {{0, 0x80, 60, 0}};
        p.processMidi(off, sink, kBlock, t);
        REQUIRE(out.size() == 1);
        CHECK(out[0].data1 == 67);
    }

    TEST_CASE("a module that exports sb_harmony hears the key and the chord") {
        auto r = loadWasmFile(modulePath("extensions/midi-effects-pack/modules/chord-tones.wasm"), kRate, kBlock);
        REQUIRE_MESSAGE(r.processor, r.error);
        auto& p = *r.processor;
        CHECK(p.isMidiEffect());
        std::vector<MidiEvent> out;
        out.reserve(1024);
        MidiSink sink(out);
        auto played = [&](int pitch, const TimeInfo& t) {
            out.clear();
            std::vector<MidiEvent> in = {{0, 0x90, static_cast<uint8_t>(pitch), 100}, {1, 0x80, static_cast<uint8_t>(pitch), 0}};
            p.processMidi(in, sink, kBlock, t);
            REQUIRE(out.size() == 2);
            CHECK(out[1].data1 == out[0].data1);  // the note-off follows
            return static_cast<int>(out[0].data1);
        };
        TimeInfo t;
        t.sampleRate = kRate;
        CHECK(played(61, t) == 61);  // no key and no chord: left alone
        t.keyRoot = 0;
        t.keyMask = 0x0AB5;  // C major
        CHECK(played(61, t) == 60);
        t.chordRoot = 7;
        t.chordMask = 0x91;  // G major: G B D
        CHECK(played(60, t) == 59);
        CHECK(played(64, t) == 62);
        p.setParameter(0, 1);  // Key only
        CHECK(played(64, t) == 64);
    }

    TEST_CASE("the note echo repeats notes on the track's clock") {
        auto r = loadWasmFile(modulePath("extensions/midi-effects-pack/modules/echo.wasm"), kRate, kBlock);
        REQUIRE_MESSAGE(r.processor, r.error);
        auto& p = *r.processor;
        REQUIRE(p.parameters().size() == 4);
        CHECK(p.parameters()[0].choices.size() == 5);
        TimeInfo t;
        t.sampleRate = kRate;
        t.bpm = 120.0;  // eighths are 12000 samples
        std::vector<MidiEvent> out;
        out.reserve(1024);
        std::vector<int64_t> onsAt;
        for (int b = 0; b < 200; ++b) {
            std::vector<MidiEvent> in;
            if (b == 0) in.push_back({0, 0x90, 60, 100});
            out.clear();
            MidiSink sink(out);
            p.processMidi(in, sink, kBlock, t);
            for (const auto& e : out)
                if (e.isNoteOn()) onsAt.push_back(static_cast<int64_t>(b) * kBlock + e.offset);
        }
        REQUIRE(onsAt.size() == 4);  // the note and three echoes
        CHECK(onsAt[1] == 12000);
        CHECK(onsAt[3] == 36000);
    }

    TEST_CASE("a module that says it is a MIDI effect must export the MIDI functions") {
        auto r = loadWasmFile(modulePath("modules/wasm/gain.wasm"), kRate, kBlock);
        REQUIRE(r.processor);
        CHECK_FALSE(r.processor->isMidiEffect());
    }
}
