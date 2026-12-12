// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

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

std::array<float, 128> tableOf(const Tuning& t) {
    std::array<float, 128> table{};
    for (int k = 0; k < 128; ++k) table[static_cast<size_t>(k)] = static_cast<float>(t.pitch(k));
    return table;
}

// What a clip's events become on their way to the instrument: in a tuning, through the Retuner.
std::vector<MidiEvent> stream(const Clip& c, const Tuning* tuning) {
    std::vector<ClipSet::Event> ev;
    ClipSet::midiEvents(c, ev, ClipSet::kMaxEvents, 48.0f);
    std::stable_sort(ev.begin(), ev.end(), [](const ClipSet::Event& a, const ClipSet::Event& b) { return a.quarter < b.quarter; });
    std::vector<MidiEvent> in, out;
    for (const auto& e : ev) in.push_back({static_cast<int>(std::lround(e.quarter * 1000.0)), e.status, e.pitch, e.velocity});
    if (!tuning || !tuning->active()) return in;
    out.reserve(4096);
    Retuner r;
    r.process(in, out, tableOf(*tuning), 48.0f);
    return out;
}

// The notes that start, with the bend each starts at.
std::vector<Played> played(const std::vector<MidiEvent>& midi) {
    std::vector<Played> out;
    std::array<double, 16> bend{};
    for (const auto& e : midi) {
        const int ch = e.status & 0x0F;
        if ((e.status & 0xF0) == 0xE0) bend[static_cast<size_t>(ch)] = ((e.data1 | (e.data2 << 7)) - 8192) / 8191.0 * 48.0;
        if (e.isNoteOn()) out.push_back({e.data1, bend[static_cast<size_t>(ch)], ch});
    }
    return out;
}
std::vector<Played> played(const Clip& c, const Tuning* tuning) { return played(stream(c, tuning)); }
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

        // Concert pitch moves every key alike, with a scale or without one.
        Tuning low;
        low.a4 = 220.0;
        CHECK(low.active());
        CHECK(low.pitch(69) == doctest::Approx(57.0));
        low.a4 = 432.0;
        CHECK(low.pitch(60) == doctest::Approx(60.0 - 0.317667));
        just.a4 = 432.0;
        CHECK(just.pitch(64) == doctest::Approx(57.0 + 7.01955 - 0.317667));
        CHECK(just.scalePitch(64) == doctest::Approx(57.0 + 7.01955));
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

    TEST_CASE("Scala keyboard mappings set the root and the concert pitch") {
        Tuning t;
        std::string error;
        t.cents = findTuning("just")->cents;
        // The usual header, linear: the scale starts on D (62), and A (69) is 432 Hz.
        REQUIRE_MESSAGE(applyKeyboardMapping("! d-432.kbm\n0\n0\n127\n62\n69\n432.0\n12\n", t, error), error);
        CHECK(t.root == 62);
        CHECK(440.0 * std::pow(2.0, (t.pitch(69) - 69.0) / 12.0) == doctest::Approx(432.0));
        // A full map that counts straight through the scale is the same thing; middle C at 261.63 is A 440.
        std::string map = "12\n0\n127\n60\n60\n261.6255653\n12\n";
        for (int i = 0; i < 12; ++i) map += std::to_string(i) + "\n";
        REQUIRE_MESSAGE(applyKeyboardMapping(map, t, error), error);
        CHECK(t.root == 60);
        CHECK(t.a4 == 440.0);
        // Without a scale it tunes twelve equal steps.
        Tuning plain;
        REQUIRE(applyKeyboardMapping("0\n0\n127\n60\n69\n415\n12\n", plain, error));
        CHECK(plain.a4 == doctest::Approx(415.0));
        // Refused: a reference far from concert pitch, a map shorter than it says, and not a mapping at all.
        const Tuning before = t;
        CHECK_FALSE(applyKeyboardMapping("0\n0\n127\n60\n69\n220\n12\n", t, error));
        CHECK_FALSE(applyKeyboardMapping("12\n0\n127\n60\n60\n261.63\n12\n0\n1\n2\n", t, error));
        CHECK_FALSE(applyKeyboardMapping("hello\n", t, error));
        CHECK(t == before);
    }

    TEST_CASE("A keyboard map picks which keys play which notes of the scale") {
        // Seven notes of just intonation on the white keys; the black keys play nothing.
        Tuning t;
        std::string error;
        t.cents = {203.910, 386.314, 498.045, 701.955, 884.359, 1088.269, 1200.0};
        REQUIRE_MESSAGE(applyKeyboardMapping("12\n0\n127\n60\n60\n261.6255653\n7\n0\nx\n1\nx\n2\n3\nx\n4\nx\n5\nx\n6\n", t, error), error);
        CHECK(t.keys == std::vector<int>{0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6});
        CHECK(t.keysOctave == 7);
        CHECK(t.active());
        CHECK(t.sounds(60));
        CHECK_FALSE(t.sounds(61));
        CHECK_FALSE(t.sounds(49));
        CHECK(t.pitch(60) == doctest::Approx(60.0));
        CHECK(t.pitch(64) == doctest::Approx(60.0 + 3.86314));
        CHECK(t.pitch(67) == doctest::Approx(60.0 + 7.01955));
        CHECK(t.pitch(72) == doctest::Approx(72.0));
        CHECK(t.pitch(55) == doctest::Approx(48.0 + 7.01955));
        // A silent key reads as the sounding key below it.
        CHECK(t.scalePitch(61) == doctest::Approx(60.0));

        // Without a scale the map spreads twelve equal steps: here every key plays a whole tone above the last.
        Tuning whole;
        whole.keys = {0, 2, 4, 6, 8, 10};
        whole.keysOctave = 12;
        CHECK(whole.pitch(61) == doctest::Approx(62.0));
        CHECK(whole.pitch(66) == doctest::Approx(72.0));
        CHECK(whole.pitch(59) == doctest::Approx(58.0));

        // A mapping's first and last key: the keys outside them stay silent.
        Tuning ranged;
        REQUIRE_MESSAGE(applyKeyboardMapping("0\n36\n84\n60\n69\n440\n12\n", ranged, error), error);
        CHECK(ranged.firstKey == 36);
        CHECK(ranged.lastKey == 84);
        CHECK(ranged.active());
        CHECK_FALSE(ranged.sounds(35));
        CHECK(ranged.sounds(36));
        CHECK(ranged.sounds(84));
        CHECK_FALSE(ranged.sounds(85));
        CHECK(ranged.pitch(60) == doctest::Approx(60.0));

        CHECK_FALSE(Tuning::keysProblem({-1, -1}, 0).empty());
        CHECK_FALSE(Tuning::keysProblem({0, 600}, 0).empty());
        CHECK_FALSE(Tuning::keysProblem({0, 1}, -3).empty());
        CHECK(Tuning::keysProblem({0, -1, 1}, 2).empty());

        // The retuner drops a silent key's notes and plays the rest where the map puts them.
        std::array<float, 128> pitch{};
        for (int key = 0; key < 128; ++key) pitch[static_cast<size_t>(key)] = t.sounds(key) ? static_cast<float>(t.pitch(key)) : -1.0f;
        Retuner r;
        r.reset();
        std::vector<MidiEvent> out;
        out.reserve(64);
        r.process({{0, 0x90, 61, 100}, {0, 0x90, 64, 100}, {10, 0x80, 61, 0}, {10, 0x80, 64, 0}}, out, pitch, 48.0f);
        int ons = 0, offs = 0;
        for (const auto& e : out) {
            if (e.isNoteOn()) {
                ++ons;
                CHECK(e.data1 == 64);
            } else if (e.isNoteOff()) {
                ++offs;
                CHECK(e.data1 == 64);
            }
        }
        CHECK(ons == 1);
        CHECK(offs == 1);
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

    TEST_CASE("the retuner: every note that starts also ends, on the same channel and key") {
        Tuning t;
        t.cents = equalSteps(19);
        const auto table = tableOf(t);
        Retuner r;
        std::vector<MidiEvent> out;
        out.reserve(4096);
        // Twenty notes held at once (more than there are channels), a key struck twice, then all released.
        std::vector<MidiEvent> in;
        for (int k = 0; k < 20; ++k) in.push_back({k, 0x90, static_cast<uint8_t>(50 + k), 100});
        in.push_back({30, 0x90, 55, 90});
        for (int k = 0; k < 20; ++k) in.push_back({40 + k, 0x80, static_cast<uint8_t>(50 + k), 0});
        r.process(in, out, table, 48.0f);
        std::map<std::pair<int, int>, int> sounding;
        std::set<int> channels;
        for (const auto& e : out) {
            const std::pair<int, int> at{e.status & 0x0F, e.data1};
            if (e.isNoteOn()) {
                CHECK((e.status & 0x0F) >= 1);
                channels.insert(e.status & 0x0F);
                ++sounding[at];
            } else if (e.isNoteOff()) {
                CHECK(sounding[at] > 0);
                --sounding[at];
            }
        }
        for (const auto& [at, n] : sounding) CHECK(n == 0);
        CHECK(channels.size() == 15);  // all fifteen were used before any was shared

        // Played one at a time, each note gets a channel with nothing on it.
        r.reset();
        out.clear();
        r.process({{0, 0x90, 60, 100}, {1, 0x80, 60, 0}, {2, 0x90, 61, 100}, {3, 0x90, 62, 100}}, out, table, 48.0f);
        const auto notes = played(out);
        REQUIRE(notes.size() == 3);
        CHECK(notes[1].channel != notes[2].channel);

        // Notes on channels of their own stay there and keep their bends, moved by the tuning; the rest passes.
        r.reset();
        out.clear();
        const int up2 = 8192 + static_cast<int>(std::lround(2.0 / 48.0 * 8191.0));
        r.process({{0, 0xE3, static_cast<uint8_t>(up2 & 0x7F), static_cast<uint8_t>(up2 >> 7)}, {0, 0x93, 61, 100}, {5, 0xB0, 7, 99}, {6, 0xD3, 40, 0}},
                  out, table, 48.0f);
        const auto own = played(out);
        REQUIRE(own.size() == 1);
        CHECK(own[0].channel == 3);
        CHECK(own[0].key == 61);
        CHECK(own[0].bend == doctest::Approx(2.0 + 12.0 / 19.0 - 1.0).epsilon(0.01));
        CHECK(std::count_if(out.begin(), out.end(), [](const MidiEvent& e) { return e.status == 0xB0 && e.data1 == 7 && e.data2 == 99; }) == 1);
        CHECK(std::count_if(out.begin(), out.end(), [](const MidiEvent& e) { return e.status == 0xD3; }) == 1);

        // Never past the room there is.
        std::vector<MidiEvent> small;
        small.reserve(3);
        r.reset();
        r.process(in, small, table, 48.0f);
        CHECK(small.size() <= 3);
    }

    TEST_CASE("a track in a tuning retunes what it plays after its MIDI effects") {
        // Rendered through a whole session: A (key 69) with a 24-step tuning from 69 stays 440 Hz, and
        // key 71 is 100 cents up (a semitone), not a whole tone.
        Session s;
        s.prepare(48000.0, 256, 0, 2);
        const auto st = s.state();
        const std::string clock = st.clocks.at(0).id;
        std::string track;
        for (const auto& t : st.tracks)
            if (t.kind == "midi") track = t.id;
        REQUIRE(!track.empty());
        REQUIRE(!s.addMidiClip(track, 0.0, 8.0, {{0.0, 8.0, 71, 1.0f}}).empty());
        auto hz = [&] {
            s.locateSeconds(0.0);
            s.play();
            std::vector<float> l(256), r(256), all;
            float* out[2] = {l.data(), r.data()};
            for (int block = 0; block < 300; ++block) {
                std::fill(l.begin(), l.end(), 0.0f);
                std::fill(r.begin(), r.end(), 0.0f);
                s.process(nullptr, 0, out, 2, 256);
                if (block >= 80) all.insert(all.end(), l.begin(), l.end());
            }
            s.stop();
            s.process(nullptr, 0, out, 2, 256);
            int crossings = 0;
            for (size_t i = 1; i < all.size(); ++i)
                if (all[i - 1] < 0.0f && all[i] >= 0.0f) ++crossings;
            return crossings * 48000.0 / static_cast<double>(all.size());
        };
        const double plain = hz();
        CHECK(plain == doctest::Approx(493.88).epsilon(0.01));  // B
        Tuning quarter;
        quarter.cents = equalSteps(24);
        quarter.root = 69;
        std::string error;
        REQUIRE(s.setClockTuning(clock, quarter, error));
        CHECK(hz() == doctest::Approx(466.16).epsilon(0.01));  // two quarter tones up: B flat
        REQUIRE(s.setClockTuning(clock, {}, error));
        CHECK(hz() == doctest::Approx(plain).epsilon(0.005));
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

        // Concert pitch alone is a tuning too: checked, saved and opened again.
        Tuning concert;
        concert.a4 = 500.0;
        CHECK_FALSE(s.setClockTuning(clock, concert, error));
        concert.a4 = 432.0;
        REQUIRE_MESSAGE(s.setClockTuning(clock, concert, error), error);
        Session third;
        third.prepare(48000.0, 256, 0, 2);
        REQUIRE(third.loadJson(s.toJson(), "", error));
        CHECK(third.state().clocks.at(0).tuning.a4 == 432.0);
        CHECK(third.state().clocks.at(0).tuning.cents.empty());

        // The engine's clock carries it, for the tuner: after a change, after opening, and back at 440.
        std::vector<float> l(256), r(256);
        float* out[2] = {l.data(), r.data()};
        s.process(nullptr, 0, out, 2, 256);
        CHECK(s.engine().clock(0).a4() == doctest::Approx(432.0));
        third.process(nullptr, 0, out, 2, 256);
        CHECK(third.engine().clock(0).a4() == doctest::Approx(432.0));
        REQUIRE(s.setClockTuning(clock, {}, error));
        s.process(nullptr, 0, out, 2, 256);
        CHECK(s.engine().clock(0).a4() == 440.0);
    }

    TEST_CASE("the built-in synth sounds the tuned pitch") {
        // Key 70 in quarter tones from A 440 (key 69) is 50 cents up: 452.9 Hz.
        Clip c;
        c.length = 4.0;
        c.notes = {{0.0, 4.0, 70, 1.0f}};
        Tuning t;
        t.cents = equalSteps(24);
        t.root = 69;
        std::vector<MidiEvent> midi;
        for (const auto& e : stream(c, &t))
            if (e.offset == 0 && !e.isNoteOff()) midi.push_back({0, e.status, e.data1, e.data2});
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
