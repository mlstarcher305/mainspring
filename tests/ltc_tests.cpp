// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Timecode as audio (LTC): the effect writes it for the timeline, and a
// decoder reads back the same times on the samples the frames start.

#include <doctest/doctest.h>

#include <cmath>
#include <numeric>
#include <vector>

#include "signalbox/Looper.h"
#include "signalbox/Ltc.h"

using namespace signalbox;

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

struct Rig {
    LtcOut ltc;
    std::vector<float> out;
    int64_t sample = 0;
    bool playing = true;

    Rig() {
        ltc.prepare(kRate, kBlock);
        const auto ps = ltc.parameters();
        for (size_t i = 0; i < ps.size(); ++i) ltc.setParameter(static_cast<int>(i), ps[i].defaultValue);
    }
    void run(double seconds) {
        std::vector<float> l(kBlock), r(kBlock);
        for (int b = 0; b < static_cast<int>(seconds * kRate / kBlock); ++b) {
            std::fill(l.begin(), l.end(), 0.0f);
            std::fill(r.begin(), r.end(), 0.0f);
            float* chans[2] = {l.data(), r.data()};
            TimeInfo t;
            t.sampleRate = kRate;
            t.playing = playing;
            t.timelineSample = sample;
            ltc.process(chans, 2, kBlock, {}, t);
            out.insert(out.end(), l.begin(), l.end());
            if (playing) sample += kBlock;
        }
    }
    std::vector<LtcFrame> read() const { return ltcDecode(out.data(), static_cast<int64_t>(out.size()), kRate); }
};

}  // namespace

TEST_SUITE("ltc") {
    TEST_CASE("every frame has an even number of ones and ends in the sync word") {
        for (int fps : {24, 25, 30})
            for (const Timecode tc : {Timecode{0, 0, 0, 0}, Timecode{1, 2, 3, 4}, Timecode{23, 59, 59, 23}, Timecode{10, 0, 7, 11}}) {
                const auto bits = ltcFrameBits(tc, fps);
                CHECK(std::accumulate(bits.begin(), bits.end(), 0) % 2 == 0);
                CHECK(bits[64] == 0);
                CHECK(bits[66] == 1);
                CHECK(bits[78] == 0);
                CHECK(bits[79] == 1);
            }
        // 01:02:03:04: units and tens, lowest bit first.
        const auto b = ltcFrameBits({1, 2, 3, 4}, 30);
        CHECK(b[2] == 1);   // frames 4
        CHECK(b[16] == 1);  // seconds 3 = 1 + 2
        CHECK(b[17] == 1);
        CHECK(b[33] == 1);  // minutes 2
        CHECK(b[48] == 1);  // hours 1
    }

    TEST_CASE("the effect writes the timeline's time, each frame on its sample") {
        Rig rig;  // 25 frames a second, starting at 00:00:00:00, -12 dB
        rig.sample = static_cast<int64_t>(59.0 * kRate);
        rig.run(2.0);
        const auto frames = rig.read();
        REQUIRE(frames.size() >= 45);
        const double perFrame = kRate / 25.0;
        for (size_t i = 0; i < frames.size(); ++i) {
            const int64_t n = 59 * 25 + static_cast<int64_t>(i) + (frames[0].time.frames);  // counted from the first one read
            CHECK(frames[i].time == timecodeOfFrame(n, 25));
            // The frame's first bit starts where the timeline reaches that frame, within the edge's slope.
            const double expected = static_cast<double>(n) * perFrame - 59.0 * kRate;
            CHECK(std::abs(static_cast<double>(frames[i].sample) - expected) <= 3.0);
        }
        CHECK(frames.back().time.minutes == 1);  // it ran past the minute
        // The level is the one asked for, and both channels carry it.
        float peak = 0;
        for (float v : rig.out) peak = std::max(peak, std::abs(v));
        CHECK(peak == doctest::Approx(std::pow(10.0, -12.0 / 20.0)).epsilon(0.01));
    }

    TEST_CASE("rate and start time are parameters; a jump is followed; stopped is silent") {
        Rig rig;
        rig.ltc.setParameter(LtcOut::kRate, 2);   // 30
        rig.ltc.setParameter(LtcOut::kStart, 1);  // 01:00:00:00
        rig.run(1.0);
        auto frames = rig.read();
        REQUIRE(frames.size() >= 25);
        CHECK(frames[0].time.hours == 1);
        CHECK(frames[10].time == timecodeOfFrame(30 * 3600 + frames[0].time.frames + 10, 30));

        rig.out.clear();
        rig.sample = static_cast<int64_t>(125.0 * kRate);  // locate to 2:05
        rig.run(1.0);
        frames = rig.read();
        REQUIRE(frames.size() >= 25);
        CHECK(frames[5].time.hours == 1);
        CHECK(frames[5].time.minutes == 2);
        CHECK(frames[5].time.seconds == 5);

        rig.ltc.setParameter(LtcOut::kRate, 0);  // 24
        rig.out.clear();
        rig.run(1.0);
        frames = rig.read();
        REQUIRE(frames.size() >= 20);
        for (const auto& f : frames) CHECK(f.time.frames < 24);

        rig.playing = false;
        rig.run(0.2);  // the last level dies away
        rig.out.clear();
        rig.run(0.5);
        for (float v : rig.out) REQUIRE(v == 0.0f);
        CHECK(rig.read().empty());
    }

    TEST_CASE("it loads into a slot by name") {
        auto p = makeBuiltinEffect("ltc");
        REQUIRE(p);
        CHECK(std::string(p->name()) == "Timecode (LTC)");
        bool listed = false;
        for (const auto& e : builtinEffects()) listed = listed || std::string(e.name) == "ltc";
        CHECK(listed);
    }
}
