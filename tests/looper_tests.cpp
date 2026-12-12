// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The looper: record what passes through, play it round, layer more on top,
// with mode changes held to the bar line of the track's clock.

#include <doctest/doctest.h>

#include <cmath>
#include <functional>
#include <optional>
#include <vector>

#include <filesystem>

#include "signalbox/Looper.h"
#include "signalbox/Session.h"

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
        // What it shows: the loop's length in seconds and the place in it.
        const auto shown = rig.looper.readouts();
        REQUIRE(shown.size() == 3);
        CHECK(shown[2].id == "dub");
        CHECK(rig.looper.readout(2) == 0.0f);
        CHECK(shown[0].id == "position");
        CHECK(shown[1].id == "length");
        CHECK(shown[1].unit == "s");
        CHECK(rig.looper.readout(1) == doctest::Approx(0.5f));
        rig.run(24, 0.0f);  // 25 blocks into a 50 block loop
        CHECK(rig.looper.readout(0) == doctest::Approx(0.5f));
        rig.run(26, 0.0f);  // round to where it was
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

    TEST_CASE("going from Rec straight to Dub closes the loop and layers onto it") {
        Rig rig;
        rig.set(Looper::kSync, 0);
        rig.set(Looper::kMode, Looper::Record);
        rig.run(10, 0.25f);
        rig.set(Looper::kMode, Looper::Overdub);
        rig.run(10, 0.5f);
        CHECK(rig.looper.mode() == Looper::Overdub);
        CHECK(rig.looper.loopLength() == 10 * kBlock);
        rig.set(Looper::kMode, Looper::Play);
        rig.out.clear();
        rig.run(10, 0.0f);
        CHECK(rig.out[2400] == doctest::Approx(0.75f));
        rig.set(Looper::kUndo, 1);  // back to the first recording
        rig.out.clear();
        rig.run(10, 0.0f);
        CHECK(rig.out[2400] == doctest::Approx(0.25f));
    }

    TEST_CASE("the last dub can be taken out and put back") {
        Rig rig;
        rig.set(Looper::kSync, 0);
        rig.set(Looper::kMode, Looper::Record);
        rig.run(10, 0.25f);
        rig.set(Looper::kMode, Looper::Play);
        rig.run(10, 0.0f);
        CHECK_FALSE(rig.looper.canUndo());
        const auto level = [&] {
            rig.out.clear();
            rig.run(10, 0.0f);  // one round
            return rig.out[2400];
        };
        // A dub that goes all the way round.
        rig.set(Looper::kMode, Looper::Overdub);
        rig.run(10, 0.5f);
        rig.set(Looper::kMode, Looper::Play);
        CHECK(level() == doctest::Approx(0.75f));
        CHECK(rig.looper.canUndo());
        rig.set(Looper::kUndo, 1);
        CHECK(level() == doctest::Approx(0.25f));
        CHECK(rig.looper.canRedo());
        CHECK(rig.looper.readout(2) == 2.0f);  // "Undone"
        rig.set(Looper::kUndo, 0);  // back to Keep: the dub is in again
        CHECK(level() == doctest::Approx(0.75f));
        // A second dub: undo goes back one dub, not to the first recording.
        rig.set(Looper::kMode, Looper::Overdub);
        rig.run(10, 0.125f);
        rig.set(Looper::kMode, Looper::Play);
        CHECK(level() == doctest::Approx(0.875f));
        rig.set(Looper::kUndo, 1);
        CHECK(level() == doctest::Approx(0.75f));
        // Dubbing after an undo drops what was taken out.
        rig.set(Looper::kMode, Looper::Overdub);
        rig.run(10, 0.0625f);
        rig.set(Looper::kMode, Looper::Play);
        CHECK(level() == doctest::Approx(0.8125f));
        CHECK_FALSE(rig.looper.canRedo());
        rig.set(Looper::kUndo, 0);  // nothing to put back
        CHECK(level() == doctest::Approx(0.8125f));
        // The clip made from the loop is the loop that plays.
        std::vector<float> l, r;
        REQUIRE(rig.looper.copyLoop(l, r));
        CHECK(l[2400] == doctest::Approx(0.8125f));
    }

    TEST_CASE("a dub cut short is undone whole, and a new recording forgets old dubs") {
        Rig rig;
        rig.set(Looper::kSync, 0);
        rig.set(Looper::kMode, Looper::Record);
        rig.run(400, 0.25f);  // four seconds, so the move takes a few blocks
        rig.set(Looper::kMode, Looper::Play);
        rig.run(1, 0.0f);
        rig.set(Looper::kMode, Looper::Overdub);
        rig.run(2, 0.5f);  // blocks 1 and 2 of the loop
        CHECK(rig.looper.canUndo());
        // While the loop is still moving over, a clip gets the dubbed part and the rest.
        std::vector<float> l, r;
        REQUIRE(rig.looper.copyLoop(l, r));
        CHECK(l[kBlock + 100] == doctest::Approx(0.75f));
        CHECK(l[100 * kBlock] == doctest::Approx(0.25f));
        rig.set(Looper::kUndo, 1);  // still dubbing: what follows is a new dub
        rig.run(1, 0.125f);         // block 3
        rig.set(Looper::kMode, Looper::Play);
        rig.out.clear();
        rig.run(400, 0.0f);  // from block 4 round to block 3
        CHECK(rig.out[100] == doctest::Approx(0.25f));                    // block 4, never dubbed
        CHECK(rig.out[397 * kBlock + 100] == doctest::Approx(0.25f));     // block 1: its dub is gone
        CHECK(rig.out[399 * kBlock + 100] == doctest::Approx(0.375f));    // block 3: the new dub
        rig.set(Looper::kUndo, 0);
        rig.set(Looper::kUndo, 1);
        rig.out.clear();
        rig.run(400, 0.0f);
        CHECK(rig.out[399 * kBlock + 100] == doctest::Approx(0.25f));
        // Stopping part way through a dub loses nothing.
        rig.set(Looper::kUndo, 0);
        rig.set(Looper::kMode, Looper::Stop);
        rig.run(1, 0.0f);
        rig.set(Looper::kMode, Looper::Overdub);
        rig.run(1, 0.5f);
        rig.set(Looper::kMode, Looper::Stop);
        rig.run(1, 0.0f);
        rig.set(Looper::kMode, Looper::Play);
        rig.out.clear();
        rig.run(400, 0.0f);
        CHECK(rig.out[300] == doctest::Approx(0.75f));                    // block 0 with the dub
        CHECK(rig.out[200 * kBlock] == doctest::Approx(0.25f));
        // A new recording starts clean.
        rig.set(Looper::kMode, Looper::Record);
        rig.run(10, 0.5f);
        rig.set(Looper::kMode, Looper::Play);
        rig.run(1, 0.0f);
        CHECK_FALSE(rig.looper.canUndo());
        CHECK_FALSE(rig.looper.canRedo());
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
    TEST_CASE("the loop plays backwards and at half speed, and dubs are written the same way") {
        Looper looper;
        looper.prepare(kRate, kBlock);
        const auto ps = looper.parameters();
        for (size_t i = 0; i < ps.size(); ++i) looper.setParameter(static_cast<int>(i), ps[i].defaultValue);
        REQUIRE(ps.size() == Looper::kNumParams);
        CHECK(ps[Looper::kDirection].id == "direction");
        CHECK(ps[Looper::kSpeed].id == "speed");
        looper.setParameter(Looper::kSync, 0);
        // Feeds `in(n)` for n = 0..frames and gives back what came out on the left.
        const auto feed = [&](int frames, const std::function<float(int)>& in) {
            std::vector<float> out;
            std::vector<float> l(kBlock), r(kBlock);
            for (int at = 0; at < frames; at += kBlock) {
                for (int i = 0; i < kBlock; ++i) l[static_cast<size_t>(i)] = r[static_cast<size_t>(i)] = in(at + i);
                float* chans[2] = {l.data(), r.data()};
                TimeInfo t;
                t.sampleRate = kRate;
                looper.process(chans, 2, kBlock, {}, t);
                out.insert(out.end(), l.begin(), l.end());
            }
            return out;
        };
        const int L = 24000;
        const auto ramp = [&](int n) { return static_cast<float>(n) / static_cast<float>(L); };
        const auto silence = [](int) { return 0.0f; };
        looper.setParameter(Looper::kInput, 0);
        looper.setParameter(Looper::kMode, Looper::Record);
        feed(L, ramp);
        looper.setParameter(Looper::kMode, Looper::Play);

        // Backwards: after the first sample it comes from the end.
        looper.setParameter(Looper::kDirection, 1);
        auto out = feed(L, silence);
        CHECK(out[6000] == doctest::Approx(ramp(L - 6000)));
        CHECK(out[18000] == doctest::Approx(ramp(L - 18000)));
        CHECK(looper.loopPosition() == 0);

        // Half speed, forwards: each sample lasts two, the second halfway to the next.
        looper.setParameter(Looper::kDirection, 0);
        looper.setParameter(Looper::kSpeed, 1);
        out = feed(2 * L, silence);
        CHECK(out[12000] == doctest::Approx(ramp(6000)));
        CHECK(out[12001] == doctest::Approx(0.5f * (ramp(6000) + ramp(6001))));
        CHECK(out[36000] == doctest::Approx(ramp(18000)));
        CHECK(looper.loopPosition() == 0);

        // Both at once.
        looper.setParameter(Looper::kDirection, 1);
        out = feed(2 * L, silence);
        CHECK(out[12000] == doctest::Approx(ramp(L - 6000)));
        CHECK(looper.loopPosition() == 0);

        // A dub made backwards lands where the loop was at the time: what was
        // played 1000 samples in sits 1000 samples before the end.
        looper.setParameter(Looper::kSpeed, 0);
        looper.setParameter(Looper::kMode, Looper::Overdub);
        feed(L, [](int n) { return n >= 1000 && n < 1100 ? 0.25f : 0.0f; });
        looper.setParameter(Looper::kMode, Looper::Play);
        looper.setParameter(Looper::kDirection, 0);
        out = feed(L, silence);
        CHECK(out[L - 1050] == doctest::Approx(ramp(L - 1050) + 0.25f));
        CHECK(out[1050] == doctest::Approx(ramp(1050)));
        CHECK(out[L - 1200] == doctest::Approx(ramp(L - 1200)));

        // A dub at half speed is written at half speed: two samples in make one of the loop.
        looper.setParameter(Looper::kSpeed, 1);
        looper.setParameter(Looper::kMode, Looper::Overdub);
        feed(2 * L, [](int n) { return n >= 20000 && n < 20200 ? 0.5f : 0.0f; });
        looper.setParameter(Looper::kMode, Looper::Play);
        looper.setParameter(Looper::kSpeed, 0);
        out = feed(L, silence);
        CHECK(out[10050] == doctest::Approx(ramp(10050) + 0.5f));
        CHECK(out[10150] == doctest::Approx(ramp(10150)));
        CHECK(out[9950] == doctest::Approx(ramp(9950)));

        // The dub made backwards can still be taken out.
        looper.setParameter(Looper::kUndo, 1);
        out = feed(L, silence);
        CHECK(out[10050] == doctest::Approx(ramp(10050)));
        CHECK(out[L - 1050] == doctest::Approx(ramp(L - 1050) + 0.25f));
    }

    TEST_CASE("a set-length loop stopped early plays silence in the rest, backwards too") {
        Rig rig;
        rig.set(Looper::kSync, 0);
        rig.set(Looper::kLength, 1);  // one bar: 2 s at 120
        rig.set(Looper::kInput, 0);
        rig.set(Looper::kMode, Looper::Record);
        rig.run(50, 0.5f);  // half a second of it
        rig.set(Looper::kDirection, 1);
        rig.set(Looper::kMode, Looper::Play);
        rig.run(260, 0.0f);
        // Backwards from where the recording stopped: the recording, then 1.5 s of nothing, then round again.
        CHECK(rig.out[50 * kBlock + 12000] == doctest::Approx(0.5f));
        CHECK(rig.out[50 * kBlock + 48000] == 0.0f);
        CHECK(rig.out[50 * kBlock + 96000 - 1000] == 0.0f);
        CHECK(rig.out[50 * kBlock + 96000 + 12000] == doctest::Approx(0.5f));
        CHECK(rig.looper.loopLength() == 96000);
    }

    TEST_CASE("a readout can be pinned to its strip as a meter") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        std::string error;
        REQUIRE(s.setSlot("t2", 2, {"builtin", "looper", "", "", ""}));
        std::vector<float> l(kBlock), r(kBlock);
        float* out[2] = {l.data(), r.data()};
        for (int i = 0; i < 400 && !dynamic_cast<Looper*>(s.slotProcessor("t2", 2)); ++i) {
            s.process(nullptr, 0, out, 2, kBlock);
            s.idle();
        }
        REQUIRE(dynamic_cast<Looper*>(s.slotProcessor("t2", 2)));
        const auto find = [&](const std::string& id) -> std::optional<ControlInfo> {
            for (const auto& c : s.controls("t2"))
                if (c.spec.id == id) return c;
            return std::nullopt;
        };

        ControlSpec spec;
        spec.target = "readout:2:length";
        REQUIRE_MESSAGE(s.pinControl("t2", spec, error), error);
        auto meter = find("readout:2:length");
        REQUIRE(meter);
        CHECK(meter->spec.kind == "meter");
        CHECK(meter->spec.label == "Length");
        CHECK(meter->spec.unit == "s");
        CHECK(meter->spec.max == doctest::Approx(120.0f));
        CHECK(meter->source == "pinned");
        CHECK(meter->value == 0.0f);

        // It shows what the device reads now.
        REQUIRE(s.setParameter("t2", 2, "sync", 0.0f, error));
        REQUIRE(s.setParameter("t2", 2, "mode", 1.0f, error));
        for (int b = 0; b < 50; ++b) s.process(nullptr, 0, out, 2, kBlock);
        REQUIRE(s.setParameter("t2", 2, "mode", 2.0f, error));
        for (int b = 0; b < 2; ++b) s.process(nullptr, 0, out, 2, kBlock);
        CHECK(find("readout:2:length")->value == doctest::Approx(0.5f).epsilon(0.05));  // a block either way

        // A meter is not moved, learned or pinned to something that is not a readout.
        CHECK_FALSE(s.setControl("t2", "readout:2:length", 1.0f, error));
        CHECK(error.find("meter") != std::string::npos);
        s.learnControl("t2", "readout:2:length");
        CHECK(s.learning().second.empty());
        spec.target = "readout:2:nope";
        CHECK_FALSE(s.pinControl("t2", spec, error));
        spec = {};
        spec.target = "gain";
        spec.id = "again";
        spec.kind = "meter";
        CHECK_FALSE(s.pinControl("t2", spec, error));

        // It is saved with the project, and follows its slot when one before it goes.
        Session s2;
        s2.prepare(kRate, kBlock, 0, 2);
        REQUIRE(s2.loadJson(s.toJson(), "", error));
        bool kept = false;
        for (const auto& c : s2.controls("t2")) kept = kept || (c.spec.id == "readout:2:length" && c.spec.kind == "meter");
        CHECK(kept);
        REQUIRE_MESSAGE(s.removeSlot("t2", 1, error), error);
        bool moved = false;
        for (const auto& c : s.controls("t2")) moved = moved || c.spec.target == "readout:1:length";
        CHECK(moved);
    }

    TEST_CASE("a loop is kept as an audio clip on a new track, one undo step") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        std::string error;
        Session::ClipRef made;
        CHECK_FALSE(s.looperToClip("t2", 1, "", -1, made, error));  // nothing in the slot
        REQUIRE(s.setSlot("t2", 1, {"builtin", "looper", "", "", ""}));
        std::vector<float> l(kBlock), r(kBlock);
        float* out[2] = {l.data(), r.data()};
        auto run = [&](int blocks) {
            for (int b = 0; b < blocks; ++b) {
                s.process(nullptr, 0, out, 2, kBlock);
                s.idle();
            }
        };
        for (int i = 0; i < 400 && !dynamic_cast<Looper*>(s.slotProcessor("t2", 1)); ++i) run(1);
        auto* looper = dynamic_cast<Looper*>(s.slotProcessor("t2", 1));
        REQUIRE(looper);
        CHECK_FALSE(s.looperToClip("t2", 1, "", -1, made, error));
        CHECK(error.find("no loop yet") != std::string::npos);

        // Loop one second of the track's synth, free of the bar lines.
        REQUIRE(s.setParameter("t2", 1, "sync", 0.0f, error));
        REQUIRE(s.playMidi("t2", 0x90, 57, 110));
        run(10);
        REQUIRE(s.setParameter("t2", 1, "mode", static_cast<float>(Looper::Record), error));
        run(4);
        CHECK(looper->mode() == Looper::Record);
        CHECK_FALSE(s.looperToClip("t2", 1, "", -1, made, error));  // still recording
        run(96);
        REQUIRE(s.setParameter("t2", 1, "mode", static_cast<float>(Looper::Play), error));
        run(4);
        REQUIRE(looper->loopLength() > static_cast<int64_t>(0.9 * kRate));
        s.playMidi("t2", 0x80, 57, 0);

        const size_t tracksBefore = s.state().tracks.size();
        CHECK_FALSE(s.looperToClip("t2", 1, "t2", -1, made, error));  // a MIDI track cannot hold it
        REQUIRE_MESSAGE(s.looperToClip("t2", 1, "", 8.0, made, error), error);
        const auto state = s.state();
        REQUIRE(state.tracks.size() == tracksBefore + 1);
        const auto& track = state.tracks.back();
        CHECK(track.id == made.track);
        CHECK(track.kind == "audio");
        REQUIRE(track.clips.size() == 1);
        const auto& clip = track.clips[0];
        CHECK(clip.id == made.clip);
        CHECK(clip.start == doctest::Approx(8.0));
        // As long as the loop: at 120 BPM a second is two quarters.
        CHECK(clip.length == doctest::Approx(static_cast<double>(looper->loopLength()) / kRate * 2.0).epsilon(0.001));
        CHECK(clip.stretch);  // it follows the tempo from here on
        REQUIRE(std::filesystem::exists(clip.file));
        CHECK(std::filesystem::file_size(clip.file) > 40000);
        CHECK(looper->loopLength() > 0);  // the looper keeps its loop

        // On an audio track of its own choosing, at the playhead's bar.
        REQUIRE_MESSAGE(s.looperToClip("t2", 1, "t1", -1, made, error), error);
        CHECK(made.track == "t1");
        // One undo takes the clip away again; a second the new track and its clip.
        s.undo();
        s.undo();
        CHECK(s.state().tracks.size() == tracksBefore);
    }
}
