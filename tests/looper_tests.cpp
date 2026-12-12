// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The looper: record what passes through, play it round, layer more on top,
// with mode changes held to the bar line of the track's clock.

#include <doctest/doctest.h>

#include <cmath>
#include <vector>

#include "signalbox/Looper.h"

using namespace signalbox;

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 480;  // 10 ms

// Runs the looper block by block, feeding a constant `in` and keeping what comes out (left side).
struct Rig {
    Looper looper;
    std::vector<float> out;
    int64_t sample = 0;
    bool playing = false;
    double bpm = 120.0;

    Rig() {
        looper.prepare(kRate, kBlock);
        const auto ps = looper.parameters();
        for (size_t i = 0; i < ps.size(); ++i) looper.setParameter(static_cast<int>(i), ps[i].defaultValue);
    }
    void set(Looper::Param p, float v) { looper.setParameter(p, v); }
    void run(int blocks, float in) {
        std::vector<float> l(kBlock), r(kBlock);
        for (int b = 0; b < blocks; ++b) {
            std::fill(l.begin(), l.end(), in);
            std::fill(r.begin(), r.end(), in);
            float* chans[2] = {l.data(), r.data()};
            TimeInfo t;
            t.sampleRate = kRate;
            t.bpm = bpm;
            t.playing = playing;
            t.quarterPosition = static_cast<double>(sample) / kRate * bpm / 60.0;
            t.barStartQuarter = std::floor(t.quarterPosition / 4.0 + 1e-9) * 4.0;
            looper.process(chans, 2, kBlock, {}, t);
            out.insert(out.end(), l.begin(), l.end());
            if (playing) sample += kBlock;
        }
    }
};

}  // namespace

TEST_SUITE("looper") {
    TEST_CASE("a loop is as long as its recording and plays round after it") {
        Rig rig;
        rig.set(Looper::kSync, 0);
        rig.set(Looper::kMode, Looper::Record);
        rig.run(50, 0.5f);  // half a second
        CHECK(rig.looper.mode() == Looper::Record);
        rig.set(Looper::kMode, Looper::Play);
        rig.run(1, 0.0f);
        CHECK(rig.looper.mode() == Looper::Play);
        CHECK(rig.looper.loopLength() == 50 * kBlock);
        rig.out.clear();
        rig.run(120, 0.0f);  // more than two rounds, with silence coming in
        // The middle of the loop plays at full level; the ends fade for a few milliseconds.
        CHECK(rig.out[12000] == doctest::Approx(0.5f));
        CHECK(rig.out[12000 + 24000] == doctest::Approx(0.5f));
        CHECK(std::fabs(rig.out[24000 - kBlock]) < 0.01f);  // the loop point (one block was already played)
    }

    TEST_CASE("overdub layers onto the loop, and feedback lets the old layer fade") {
        Rig rig;
        rig.set(Looper::kSync, 0);
        rig.set(Looper::kMode, Looper::Overdub);  // onto nothing: this records
        rig.run(10, 0.25f);
        CHECK(rig.looper.mode() == Looper::Record);
        rig.set(Looper::kMode, Looper::Play);
        rig.run(10, 0.0f);  // one round of the 10-block loop
        rig.set(Looper::kFeedback, 0.5f);
        rig.set(Looper::kMode, Looper::Overdub);
        rig.run(10, 0.5f);  // one round: 0.25 x 0.5 + 0.5
        rig.set(Looper::kMode, Looper::Play);
        rig.out.clear();
        rig.run(10, 0.0f);
        CHECK(rig.out[2400] == doctest::Approx(0.625f));
        // Loop level and the dry signal are separate.
        rig.set(Looper::kLevel, -6.0f);
        rig.set(Looper::kInput, 0);
        rig.out.clear();
        rig.run(10, 1.0f);
        CHECK(rig.out[2400] == doctest::Approx(0.625f * std::pow(10.0f, -6.0f / 20.0f)));
    }

    TEST_CASE("with sync, recording starts and ends on bar lines of the track's clock") {
        Rig rig;  // 120 BPM, 4/4: a bar is 2 s = 200 blocks
        rig.playing = true;
        rig.run(30, 0.0f);  // 0.3 s into bar 1
        rig.set(Looper::kMode, Looper::Record);
        rig.run(100, 1.0f);
        CHECK(rig.looper.mode() == Looper::Stop);  // still waiting for bar 2
        rig.run(100, 1.0f);                         // crosses the line at 2 s
        CHECK(rig.looper.mode() == Looper::Record);
        rig.set(Looper::kMode, Looper::Play);
        rig.run(200, 1.0f);  // to 4.3 s: the line at 4 s closed the loop
        CHECK(rig.looper.mode() == Looper::Play);
        CHECK(rig.looper.loopLength() == 96000);  // exactly one bar
        CHECK(rig.looper.loopPosition() == 30 * kBlock);
    }

    TEST_CASE("a set length is that many bars, and recording wraps inside it") {
        Rig rig;
        rig.set(Looper::kSync, 0);
        rig.set(Looper::kLength, 2);  // 2 bars = 4 s at 120
        rig.set(Looper::kMode, Looper::Record);
        rig.run(100, 0.5f);  // one second recorded
        CHECK(rig.looper.loopLength() == 192000);
        rig.set(Looper::kMode, Looper::Play);
        rig.out.clear();
        rig.run(400, 0.0f);  // the rest of the loop is silent, then the second comes round
        CHECK(rig.out[48000] == doctest::Approx(0.0f));
        CHECK(rig.out[144000 + 24000] == doctest::Approx(0.5f));
    }

    TEST_CASE("clear empties the loop, stop keeps it") {
        Rig rig;
        rig.set(Looper::kSync, 0);
        rig.set(Looper::kMode, Looper::Record);
        rig.run(20, 0.5f);
        rig.set(Looper::kMode, Looper::Stop);
        rig.out.clear();
        rig.run(5, 0.0f);
        CHECK(rig.out[1000] == 0.0f);
        CHECK(rig.looper.loopLength() == 20 * kBlock);
        rig.set(Looper::kMode, Looper::Play);
        rig.out.clear();
        rig.run(5, 0.0f);
        CHECK(rig.out[1000] == doctest::Approx(0.5f));
        rig.set(Looper::kClear, 1);
        rig.out.clear();
        rig.run(5, 0.0f);
        CHECK(rig.looper.loopLength() == 0);
        CHECK(rig.out[1000] == 0.0f);
        CHECK(makeBuiltinEffect("looper") != nullptr);
        CHECK(makeBuiltinEffect("nope") == nullptr);
    }
}
