// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include <doctest/doctest.h>

#include <cmath>

#include "signalbox/Clip.h"
#include "signalbox/Instruments.h"
#include "signalbox/Session.h"
#include "signalbox/Tuning.h"

using namespace signalbox;

namespace {
struct Played {
    int key = -1;
    double bend = 0.0;  // semitones, at a bend range of 48
    int channel = 0;
};

// The notes a clip plays, with the bend each starts at.
std::vector<Played> played(const Clip& c, const Tuning* tuning) {
    std::vector<ClipSet::Event> ev;
    ClipSet::midiEvents(c, ev, ClipSet::kMaxEvents, 48.0f, tuning);
    std::vector<Played> out;
    std::array<double, 16> bend{};
    for (const auto& e : ev) {
        const int ch = e.status & 0x0F;
        if ((e.status & 0xF0) == 0xE0) bend[static_cast<size_t>(ch)] = ((e.pitch | (e.velocity << 7)) - 8192) / 8191.0 * 48.0;
        if ((e.status & 0xF0) == 0x90) out.push_back({e.pitch, bend[static_cast<size_t>(ch)], ch});
    }
    return out;
}
}  // namespace

TEST_SUITE("tuning") {
    TEST_CASE("where the keys sound") {
        Tuning off;
        CHECK_FALSE(off.active());
        CHECK(off.pitch(61) == 61.0);

        Tuning twelve;
        twelve.cents = equalSteps(12);
        for (int k : {0, 47, 60, 61, 127}) CHECK(twelve.pitch(k) == doctest::Approx(k));

        // 19 equal steps: an octave is 19 keys, in both directions from the root.
        Tuning t;
        t.cents = equalSteps(19);
        t.root = 60;
        CHECK(t.pitch(60) == 60.0);
        CHECK(t.pitch(79) == doctest::Approx(72.0));
        CHECK(t.pitch(41) == doctest::Approx(48.0));
        CHECK(t.pitch(61) == doctest::Approx(60.0 + 12.0 / 19.0));
        CHECK(t.pitch(59) == doctest::Approx(60.0 - 12.0 / 19.0));

        // Just intonation from A: the fifth is pure (701.955 cents), the major third 386.314.
        Tuning just;
        just.cents = findTuning("just")->cents;
        just.root = 57;
        CHECK(just.pitch(57) == 57.0);
        CHECK(just.pitch(64) == doctest::Approx(57.0 + 7.01955));
        CHECK(just.pitch(61) == doctest::Approx(57.0 + 3.86314));
        CHECK(just.pitch(45) == doctest::Approx(45.0));
        CHECK(just.pitch(52) == doctest::Approx(45.0 + 7.01955));
    }

    TEST_CASE("every preset is a tuning, and the names are unique") {
        std::vector<std::string> seen;
        for (const auto& p : tuningPresets()) {
            CHECK_MESSAGE(Tuning::problem(p.cents).empty(), p.id);
            CHECK_FALSE(p.cents.empty());
            CHECK(std::find(seen.begin(), seen.end(), p.id) == seen.end());
            seen.push_back(p.id);
            CHECK(findTuning(p.id) == &p);
        }
        CHECK(findTuning("nope") == nullptr);
        CHECK(findTuning("bohlen-pierce")->cents.back() == doctest::Approx(1901.955));
        CHECK_FALSE(Tuning::problem({100.0, 90.0}).empty());
        CHECK_FALSE(Tuning::problem({0.0, 100.0}).empty());
        CHECK_FALSE(Tuning::problem({100.0, 20000.0}).empty());
    }

    TEST_CASE("Scala files") {
        Tuning t;
        std::string error;
        REQUIRE_MESSAGE(parseScala("! pent.scl\n!\nA pentatonic scale\n 5\n!\n 9/8\n 5/4   ! the third\n 3/2\n 906.0 cents\n 2\n", t, error), error);
        CHECK(t.name == "A pentatonic scale");
        REQUIRE(t.cents.size() == 5);
        CHECK(t.cents[0] == doctest::Approx(203.910));
        CHECK(t.cents[1] == doctest::Approx(386.314));
        CHECK(t.cents[3] == doctest::Approx(906.0));
        CHECK(t.cents[4] == doctest::Approx(1200.0));
        // Windows line ends, and an empty description.
        REQUIRE_MESSAGE(parseScala("\r\n2\r\n600.0\r\n2/1\r\n", t, error), error);
        CHECK(t.name.empty());
        CHECK(t.cents.size() == 2);

        CHECK_FALSE(parseScala("", t, error));
        CHECK_FALSE(parseScala("name\nseven\n", t, error));
        CHECK_FALSE(parseScala("name\n3\n100.0\n200.0\n", t, error));
        CHECK(error.find("3 notes but has 2") != std::string::npos);
        CHECK_FALSE(parseScala("name\n2\n700.0\n3/x\n", t, error));
        CHECK_FALSE(parseScala("name\n2\n700.0\n650.0\n", t, error));  // falls
        CHECK(t.cents.size() == 2);  // a file that fails leaves the tuning as it was
    }

    TEST_CASE("a clip in a tuning plays the nearest key, bent the rest of the way") {
        Clip c;
        c.length = 8.0;
        c.notes = {{0.0, 1.0, 60, 1.0f}, {1.0, 1.0, 61, 1.0f}, {2.0, 1.0, 79, 1.0f}, {3.0, 1.0, 70, 1.0f}};

        // No tuning: channel 1, no bends, as before.
        auto plain = played(c, nullptr);
        REQUIRE(plain.size() == 4);
        for (const auto& p : plain) CHECK(p.channel == 0);
        CHECK(plain[1].key == 61);
        Tuning off;
        CHECK(played(c, &off)[1].channel == 0);

        Tuning t;
        t.cents = equalSteps(19);
        auto notes = played(c, &t);
        REQUIRE(notes.size() == 4);
        for (const auto& p : notes) {
            CHECK(p.channel >= 1);  // a member channel each
            CHECK(std::fabs(p.bend) <= 0.5 + 1e-3);  // never more than half a step from a key
        }
        CHECK(notes[0].key == 60);
        CHECK(notes[0].bend == doctest::Approx(0.0).epsilon(0.01));
        // Key 61 is 63.16 cents up: key 61, 36.84 cents down.
        CHECK(notes[1].key == 61);
        CHECK(notes[1].bend == doctest::Approx(12.0 / 19.0 - 1.0).epsilon(0.01));
        // 19 keys up is the octave.
        CHECK(notes[2].key == 72);
        CHECK(notes[2].bend == doctest::Approx(0.0).epsilon(0.01));
        // 10 keys up is 631.6 cents: key 66, 31.6 cents up.
        CHECK(notes[3].key == 66);
        CHECK(notes[3].bend == doctest::Approx(0.31579).epsilon(0.01));
        CHECK(notes[0].channel != notes[1].channel);

        // A note's own bend rides on top of the tuning.
        c.notes[1].expression = {{0.0, NoteExpression::Bend, 2.0f}};
        CHECK(played(c, &t)[1].bend == doctest::Approx(2.0 + 12.0 / 19.0 - 1.0).epsilon(0.01));
    }

    TEST_CASE("a clock's tuning retunes its tracks, undoes, and is saved") {
        Session s;
        s.prepare(48000.0, 256, 0, 2);
        const auto st = s.state();
        const std::string clock = st.clocks.at(0).id;
        std::string midiTrack;
        for (const auto& t : st.tracks)
            if (t.kind == "midi") midiTrack = t.id;
        REQUIRE(!midiTrack.empty());
        REQUIRE(!s.addMidiClip(midiTrack, 0.0, 4.0, {{0.0, 3.5, 69, 1.0f}}).empty());

        std::string error;
        Tuning bad;
        bad.cents = {100.0, 50.0};
        CHECK_FALSE(s.setClockTuning(clock, bad, error));
        CHECK_FALSE(s.setClockTuning("nope", {}, error));
        Tuning quarter;
        quarter.name = "24equal";
        quarter.cents = equalSteps(24);
        quarter.root = 69;
        REQUIRE_MESSAGE(s.setClockTuning(clock, quarter, error), error);
        CHECK(s.state().clocks.at(0).tuning == quarter);

        // Saved and opened again.
        Session again;
        again.prepare(48000.0, 256, 0, 2);
        REQUIRE(again.loadJson(s.toJson(), "", error));
        CHECK(again.state().clocks.at(0).tuning == quarter);

        REQUIRE(s.undo());
        CHECK_FALSE(s.state().clocks.at(0).tuning.active());
        REQUIRE(s.redo());
        CHECK(s.state().clocks.at(0).tuning.name == "24equal");
        REQUIRE(s.setClockTuning(clock, {}, error));
        CHECK_FALSE(s.state().clocks.at(0).tuning.active());
        CHECK(s.toJson().find("\"tuning\"") == std::string::npos);
    }

    TEST_CASE("the built-in synth sounds the tuned pitch") {
        // Key 70 in quarter tones from A 440 (key 69) is 50 cents up: 452.9 Hz.
        Clip c;
        c.length = 4.0;
        c.notes = {{0.0, 4.0, 70, 1.0f}};
        Tuning t;
        t.cents = equalSteps(24);
        t.root = 69;
        std::vector<ClipSet::Event> ev;
        ClipSet::midiEvents(c, ev, ClipSet::kMaxEvents, 48.0f, &t);
        std::vector<MidiEvent> midi;
        for (const auto& e : ev)
            if (e.quarter < 1e-9 && (e.status & 0xF0) != 0x80) midi.push_back({0, e.status, e.pitch, e.velocity});
        SimpleSynth synth;
        synth.prepare(48000.0, 256);
        std::vector<float> l(256), r(256), all;
        float* out[2] = {l.data(), r.data()};
        TimeInfo time;
        for (int block = 0; block < 200; ++block) {
            std::fill(l.begin(), l.end(), 0.0f);
            std::fill(r.begin(), r.end(), 0.0f);
            synth.process(out, 2, 256, block == 0 ? std::span<const MidiEvent>(midi) : std::span<const MidiEvent>(), time);
            if (block >= 40) all.insert(all.end(), l.begin(), l.end());
        }
        int crossings = 0;
        for (size_t i = 1; i < all.size(); ++i)
            if (all[i - 1] < 0.0f && all[i] >= 0.0f) ++crossings;
        const double hz = crossings * 48000.0 / static_cast<double>(all.size());
        CHECK(hz == doctest::Approx(440.0 * std::pow(2.0, 0.5 / 12.0)).epsilon(0.004));
    }
}
