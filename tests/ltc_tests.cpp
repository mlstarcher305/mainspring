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

#include "signalbox/Engine.h"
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
    TEST_CASE("the reader finds each frame as the audio arrives, at any level, rate and polarity") {
        struct Case {
            int rateParam, rateCode, fps;
            float gain;
        };
        for (const Case c : {Case{1, 1, 25, 1.0f}, Case{0, 0, 24, 0.02f}, Case{2, 3, 30, -1.0f}}) {
            Rig rig;
            rig.ltc.setParameter(LtcOut::kRate, static_cast<float>(c.rateParam));
            rig.sample = static_cast<int64_t>(3600.0 * kRate);  // 01:00:00:00
            rig.run(1.0);
            for (float& v : rig.out) v *= c.gain;
            LtcReader reader;
            std::array<LtcReader::Frame, 8> found;
            std::vector<std::pair<int64_t, LtcReader::Frame>> frames;  // with the sample each ended on
            for (size_t at = 0; at + kBlock <= rig.out.size(); at += kBlock) {
                const int n = reader.feed(rig.out.data() + at, kBlock, kRate, found);
                for (int k = 0; k < n; ++k) frames.push_back({static_cast<int64_t>(at) + found[static_cast<size_t>(k)].offset, found[static_cast<size_t>(k)]});
            }
            REQUIRE(frames.size() >= static_cast<size_t>(c.fps - 3));
            CHECK(frames[0].second.rate == -1);  // one frame alone does not tell the speed
            const double perFrame = kRate / c.fps;
            for (size_t k = 1; k < frames.size(); ++k) {
                const auto& [end, f] = frames[k];
                CHECK(f.rate == c.rateCode);
                CHECK(f.time.hours == 1);
                CHECK(f.time.frames == (frames[0].second.time.frames + static_cast<int>(k)) % c.fps);
                // It ends where the next frame starts on the sender's timeline.
                const double expected = (f.time.seconds * c.fps + f.time.frames + 1) * perFrame;
                CHECK(std::abs(static_cast<double>(end) - expected) <= 3.0);
            }
        }
        // Sound that is not timecode gives nothing.
        LtcReader reader;
        std::array<LtcReader::Frame, 8> found;
        std::vector<float> tone(static_cast<size_t>(kRate));
        for (size_t k = 0; k < tone.size(); ++k) tone[k] = 0.5f * static_cast<float>(std::sin(6.283185307 * 2000.0 * static_cast<double>(k) / kRate));
        CHECK(reader.feed(tone.data(), static_cast<int>(tone.size()), kRate, found) == 0);
        uint32_t seed = 7;
        for (float& v : tone) v = static_cast<float>((seed = seed * 1664525u + 1013904223u) >> 8) / 8388608.0f - 1.0f;
        CHECK(reader.feed(tone.data(), static_cast<int>(tone.size()), kRate, found) == 0);
    }

    TEST_CASE("LTC in: the transport plays, jumps and pauses with timecode on an audio input") {
        Engine e;
        e.addClock("A", Clock(kRate, 120.0, Meter{4, 4}));
        e.prepare(kRate, kBlock, 2);
        e.setTimecodeOut(0, 3600.0);  // the timeline starts at 01:00:00:00; nothing is sent
        e.setLtcIn(2);                // the second input
        Rig sender;                   // 25 frames a second
        sender.ltc.setParameter(LtcOut::kStart, 1);  // its timeline starts at one hour too
        std::vector<float> silence(kBlock, 0.0f), l(kBlock), r(kBlock);
        auto step = [&](int blocks) {
            for (int b = 0; b < blocks; ++b) {
                sender.out.clear();
                sender.run(static_cast<double>(kBlock) / kRate);
                const float* in[2] = {silence.data(), sender.out.data()};
                float* out[2] = {l.data(), r.data()};
                e.process(in, 2, out, 2, kBlock, {});
            }
        };
        const auto apart = [&] { return std::abs(static_cast<double>(e.position() - sender.sample)) / kRate; };
        const int second = static_cast<int>(kRate / kBlock);

        sender.playing = false;
        step(second / 4);
        CHECK_FALSE(e.isPlaying());
        CHECK(e.timecodeInHeard() == -1);

        // The sender plays from 12 s: the engine starts within a few frames and lands on the same sample, give or take the edge.
        sender.sample = static_cast<int64_t>(12.0 * kRate);
        sender.playing = true;
        step(second / 2);
        CHECK(e.isPlaying());
        CHECK(apart() < 0.0002);
        CHECK(((e.timecodeInHeard() >> 24) & 0x03) == 1);   // 25 frames a second
        CHECK(((e.timecodeInHeard() >> 18) & 0x1F) == 1);   // 01:xx
        CHECK(((e.timecodeInHeard() >> 6) & 0x3F) == 12);   // xx:xx:12
        // And stays there without being moved again.
        const int64_t gap = e.position() - sender.sample;
        step(2 * second);
        CHECK(e.position() - sender.sample == gap);

        // The sender jumps: the engine follows.
        sender.sample = static_cast<int64_t>(90.0 * kRate);
        step(second / 2);
        CHECK(e.isPlaying());
        CHECK(apart() < 0.0002);

        // The timecode stops: the engine pauses within a quarter of a second.
        sender.playing = false;
        step(second / 4);
        CHECK_FALSE(e.isPlaying());

        // Timecode on another input is not heard; MIDI clock would not run the transport either.
        CHECK(e.followsTimecode());
        e.setLtcIn(1);
        sender.playing = true;
        step(second / 2);
        CHECK_FALSE(e.isPlaying());
        e.setLtcIn(0);
        step(4);
        CHECK_FALSE(e.followsTimecode());
        CHECK(e.timecodeInHeard() == -1);
    }
}
