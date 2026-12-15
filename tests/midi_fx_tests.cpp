// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// MIDI effects: the chain in front of a track's instrument, and the built-in
// arpeggiator, chord, scale and note length effects.

#include <optional>
#include <doctest/doctest.h>

#include <filesystem>
#include <random>

#include "signalbox/MidiEffects.h"
#include "signalbox/Session.h"

using namespace signalbox;
namespace fs = std::filesystem;

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

TimeInfo timeAt(double quarter, bool playing, double bpm = 120.0) {
    TimeInfo t;
    t.sampleRate = kRate;
    t.bpm = bpm;
    t.quarterPosition = quarter;
    t.playing = playing;
    return t;
}

struct Note {
    int64_t at;
    bool on;
    int pitch;
};

// Runs a MIDI effect over `blocks` blocks of a playing clock from quarter 0,
// feeding `in` (offsets from the start) and collecting what it plays.
std::vector<Note> runEffect(Processor& fx, const std::vector<std::pair<int64_t, MidiEvent>>& in, int blocks,
                            bool playing = true) {
    std::vector<Note> notes;
    std::vector<MidiEvent> out;
    out.reserve(1024);
    std::vector<MidiEvent> blockIn;
    for (int b = 0; b < blocks; ++b) {
        const int64_t start = static_cast<int64_t>(b) * kBlock;
        blockIn.clear();
        for (const auto& [at, e] : in)
            if (at >= start && at < start + kBlock) {
                MidiEvent ev = e;
                ev.offset = static_cast<int>(at - start);
                blockIn.push_back(ev);
            }
        out.clear();
        MidiSink sink(out);
        const double q = static_cast<double>(start) / kRate * 2.0;  // 120 BPM: 2 quarters a second
        fx.processMidi(blockIn, sink, kBlock, timeAt(q, playing));
        for (const auto& e : out)
            if (e.isNoteOn() || e.isNoteOff()) notes.push_back({start + e.offset, e.isNoteOn(), e.data1});
    }
    return notes;
}

std::vector<Note> ons(const std::vector<Note>& all) {
    std::vector<Note> v;
    for (const auto& n : all)
        if (n.on) v.push_back(n);
    return v;
}

MidiEvent on(int pitch, int vel = 100) { return {0, 0x90, static_cast<uint8_t>(pitch), static_cast<uint8_t>(vel)}; }
MidiEvent off(int pitch) { return {0, 0x80, static_cast<uint8_t>(pitch), 0}; }

const char* kProject = R"({
  "format": "signalbox-project", "version": 1,
  "clocks": [{"id": "A", "bpm": 120, "meter": [4, 4]}],
  "tracks": [
    {"id": "keys", "name": "Keys", "kind": "midi", "clock": "A",
     "clips": [{"id": "k1", "type": "midi", "start": 0, "length": 4,
                "notes": [{"at": 0, "pitch": 60, "length": 2, "velocity": 0.8},
                          {"at": 0, "pitch": 64, "length": 2, "velocity": 0.8},
                          {"at": 0, "pitch": 67, "length": 2, "velocity": 0.8}]}]}
  ]})";

// Plays a session and returns the notes its "keys" track sends to MIDI out
// (which is what comes out of the MIDI effects).
std::vector<Note> runSession(Session& s, double seconds, std::span<const MidiEvent> liveAtStart = {}) {
    std::vector<Note> notes;
    std::vector<float> a(kBlock), b(kBlock);
    float* o[2] = {a.data(), b.data()};
    for (int64_t done = 0; done < static_cast<int64_t>(seconds * kRate); done += kBlock) {
        s.process(nullptr, 0, o, 2, kBlock, done == 0 ? liveAtStart : std::span<const MidiEvent>{});
        for (const auto& m : s.midiOutput())
            if (m.event.isNoteOn() || m.event.isNoteOff())
                notes.push_back({done + m.event.offset, m.event.isNoteOn(), m.event.data1});
        s.idle();
    }
    return notes;
}

SlotSpec builtin(const char* name) {
    SlotSpec spec;
    spec.kind = "builtin";
    spec.name = name;
    return spec;
}

}  // namespace

TEST_SUITE("midifx") {
    TEST_CASE("the arpeggiator plays held notes up on a sixteenth grid of the track's clock") {
        Arpeggiator arp;
        // C E G held from the start for one bar at 120 BPM: sixteenths are 6000 samples.
        const auto notes = runEffect(arp, {{0, on(64)}, {0, on(60)}, {0, on(67)}, {96000, off(60)}, {96000, off(64)}, {96000, off(67)}},
                                     400);
        const auto o = ons(notes);
        REQUIRE(o.size() >= 6);
        CHECK(o[0].at == 0);
        CHECK(o[0].pitch == 60);
        CHECK(o[1].at == 6000);
        CHECK(o[1].pitch == 64);
        CHECK(o[2].at == 12000);
        CHECK(o[2].pitch == 67);
        CHECK(o[3].pitch == 60);
        CHECK(o[5].at == 30000);
        // Gate 0.5: each note ends half a step later.
        CHECK_FALSE(notes[1].on);
        CHECK(notes[1].at == 3000);
        CHECK(notes[1].pitch == 60);
        // Keys up at 96000: nothing starts after that.
        CHECK(o.back().at < 96000);
        CHECK_FALSE(notes.back().on);
    }

    TEST_CASE("arpeggiator patterns, octaves and rate") {
        auto pitches = [](Arpeggiator& arp, int n) {
            const auto o = ons(runEffect(arp, {{0, on(60)}, {0, on(64)}, {0, on(67)}}, 200));
            std::vector<int> p;
            for (int i = 0; i < n && i < static_cast<int>(o.size()); ++i) p.push_back(o[static_cast<size_t>(i)].pitch);
            return p;
        };
        {
            Arpeggiator arp;
            arp.setParameter(0, Arpeggiator::Down);
            CHECK(pitches(arp, 4) == std::vector<int>{67, 64, 60, 67});
        }
        {
            Arpeggiator arp;
            arp.setParameter(0, Arpeggiator::UpDown);
            CHECK(pitches(arp, 6) == std::vector<int>{60, 64, 67, 64, 60, 64});
        }
        {
            Arpeggiator arp;
            arp.setParameter(2, 2);  // two octaves
            CHECK(pitches(arp, 7) == std::vector<int>{60, 64, 67, 72, 76, 79, 60});
        }
        {
            Arpeggiator arp;
            arp.setParameter(0, Arpeggiator::AsPlayed);
            const auto o = ons(runEffect(arp, {{0, on(67)}, {0, on(60)}, {0, on(64)}}, 100));
            REQUIRE(o.size() >= 3);
            CHECK(o[0].pitch == 67);
            CHECK(o[1].pitch == 60);
            CHECK(o[2].pitch == 64);
        }
        {
            Arpeggiator arp;
            arp.setParameter(1, 0);  // quarters: 24000 samples
            const auto o = ons(runEffect(arp, {{0, on(60)}, {0, on(64)}}, 200));
            REQUIRE(o.size() >= 2);
            CHECK(o[1].at == 24000);
        }
        {
            Arpeggiator arp;
            arp.setParameter(0, Arpeggiator::Random);
            const auto o = ons(runEffect(arp, {{0, on(60)}, {0, on(64)}, {0, on(67)}}, 200));
            REQUIRE(o.size() >= 8);
            for (size_t i = 1; i < o.size(); ++i) CHECK(o[i].pitch != o[i - 1].pitch);  // never the same twice in a row
        }
    }

    TEST_CASE("arpeggiator: converge, diverge and thumb patterns, and swing") {
        auto pitches = [](int pattern, int n) {
            Arpeggiator arp;
            arp.setParameter(0, static_cast<float>(pattern));
            const auto o = ons(runEffect(arp, {{0, on(60)}, {0, on(64)}, {0, on(67)}, {0, on(72)}}, 200));
            std::vector<int> p;
            for (int i = 0; i < n && i < static_cast<int>(o.size()); ++i) p.push_back(o[static_cast<size_t>(i)].pitch);
            return p;
        };
        CHECK(pitches(Arpeggiator::Converge, 5) == std::vector<int>{60, 72, 64, 67, 60});
        CHECK(pitches(Arpeggiator::Diverge, 5) == std::vector<int>{67, 64, 72, 60, 67});
        CHECK(pitches(Arpeggiator::Thumb, 7) == std::vector<int>{60, 64, 60, 67, 60, 72, 60});
        CHECK(Arpeggiator().parameters()[0].choices.size() == Arpeggiator::kNumPatterns);
        {
            // Chord: every held note on each step, up an octave on the next when there are two, and every
            // note that starts also ends.
            Arpeggiator arp;
            arp.setParameter(0, Arpeggiator::Chord);
            arp.setParameter(2, 2);
            const auto all = runEffect(arp, {{0, on(60)}, {0, on(64)}, {0, on(67)}, {20000, off(60)}, {20000, off(64)}, {20000, off(67)}}, 200);
            const auto o = ons(all);
            REQUIRE(o.size() >= 9);
            CHECK(o[0].at == 0);
            CHECK(o[2].at == 0);
            CHECK(std::vector<int>{o[0].pitch, o[1].pitch, o[2].pitch} == std::vector<int>{60, 64, 67});
            CHECK(o[3].at == 6000);
            CHECK(std::vector<int>{o[3].pitch, o[4].pitch, o[5].pitch} == std::vector<int>{72, 76, 79});
            CHECK(o[6].pitch == 60);
            CHECK(all.size() == 2 * o.size());
        }
        // The rates added later: a half note, dotted eighths and sixteenths, thirty-second triplets.
        CHECK(Arpeggiator().parameters()[1].choices.size() == Arpeggiator::kNumRates);
        for (const auto& [rate, samples] : std::vector<std::pair<int, int>>{{6, 48000}, {7, 18000}, {8, 9000}, {9, 2000}}) {
            Arpeggiator arp;
            arp.setParameter(1, static_cast<float>(rate));
            const auto o = ons(runEffect(arp, {{0, on(60)}, {0, on(64)}}, 400));
            REQUIRE(o.size() >= 2);
            CHECK(o[1].at == samples);
        }
        {
            // One held key in every pattern still plays.
            for (int p = 0; p < Arpeggiator::kNumPatterns; ++p) {
                Arpeggiator arp;
                arp.setParameter(0, static_cast<float>(p));
                const auto o = ons(runEffect(arp, {{0, on(60)}}, 60));
                REQUIRE(o.size() >= 2);
                CHECK(o[1].pitch == 60);
            }
        }
        // Sixteenths are 6000 samples apart; with swing 0.5 every second one is a quarter of a step late,
        // playing or stopped, and the ones on the beat stay put.
        for (const bool playing : {true, false}) {
            Arpeggiator arp;
            arp.setParameter(5, 0.5f);
            const auto o = ons(runEffect(arp, {{0, on(60)}, {0, on(64)}}, 200, playing));
            REQUIRE(o.size() >= 5);
            CHECK(o[0].at == 0);
            CHECK(std::abs(o[1].at - 7500) <= 1);
            CHECK(std::abs(o[2].at - 12000) <= 1);
            CHECK(std::abs(o[3].at - 19500) <= 1);
            CHECK(std::abs(o[4].at - 24000) <= 1);
        }
    }

    TEST_CASE("while the transport plays, a late key waits for the grid; while stopped, it starts at once") {
        {
            Arpeggiator arp;
            const auto o = ons(runEffect(arp, {{1000, on(60)}}, 40, true));
            REQUIRE_FALSE(o.empty());
            CHECK(o[0].at == 6000);
        }
        {
            Arpeggiator arp;
            const auto o = ons(runEffect(arp, {{1000, on(60)}}, 40, false));
            REQUIRE(o.size() >= 2);
            CHECK(o[0].at == 1000);
            CHECK(o[1].at == 7000);
        }
    }

    TEST_CASE("latch keeps playing after the keys are up, until a new chord") {
        Arpeggiator arp;
        arp.setParameter(4, 1);
        const auto o = ons(runEffect(arp, {{0, on(60)}, {0, on(64)}, {100, off(60)}, {100, off(64)}, {48000, on(72)}}, 300));
        int before = 0, after72 = 0, after60 = 0;
        for (const auto& n : o) {
            if (n.at < 48000) ++before;
            else if (n.pitch == 72) ++after72;
            else ++after60;
        }
        CHECK(before == 8);   // still going for half a second after the keys came up
        CHECK(after72 > 4);   // the new key replaced the latched chord
        CHECK(after60 == 0);
    }

    TEST_CASE("chord: chords of the clock's key from one finger, and inversions") {
        auto play = [](ChordEffect& chord, std::vector<MidiEvent> in, const TimeInfo& time) {
            std::vector<MidiEvent> out;
            out.reserve(64);
            MidiSink sink(out);
            chord.processMidi(in, sink, kBlock, time);
            std::vector<int> ons;
            for (const auto& e : out)
                if (e.isNoteOn()) ons.push_back(e.data1);
            return std::pair{ons, out};
        };
        TimeInfo cMajor;
        cMajor.keyRoot = 0;
        cMajor.keyMask = 0b101010110101;
        const int triad = static_cast<int>(ChordEffect().parameters()[0].choices.size()) - 2;
        {
            ChordEffect chord;
            chord.setParameter(0, static_cast<float>(triad));
            CHECK(play(chord, {on(60)}, cMajor).first == std::vector<int>{60, 64, 67});  // C major
            CHECK(play(chord, {on(62)}, cMajor).first == std::vector<int>{62, 65, 69});  // D minor
            CHECK(play(chord, {on(71)}, cMajor).first == std::vector<int>{71, 74, 77});  // B diminished
            chord.reset();
            chord.setParameter(0, static_cast<float>(triad + 1));
            CHECK(play(chord, {on(67)}, cMajor).first == std::vector<int>{67, 71, 74, 77});  // G7
            // A held key ends the notes it started, even after the key has changed under it.
            TimeInfo dMinor;
            dMinor.keyRoot = 2;
            dMinor.keyMask = 0b010110101101;
            const auto ended = play(chord, {off(67)}, dMinor).second;
            std::vector<int> offs;
            for (const auto& e : ended)
                if (e.isNoteOff()) offs.push_back(e.data1);
            CHECK(offs == std::vector<int>{67, 71, 74, 77});
            // With no key on the clock it reads C major.
            chord.reset();
            CHECK(play(chord, {on(60)}, TimeInfo{}).first == std::vector<int>{60, 64, 67, 71});
        }
        {
            ChordEffect chord;  // major
            chord.setParameter(1, 1);
            CHECK(play(chord, {on(60)}, TimeInfo{}).first == std::vector<int>{72, 64, 67});  // first inversion: E G C
            chord.reset();
            chord.setParameter(1, 2);
            CHECK(play(chord, {on(48)}, TimeInfo{}).first == std::vector<int>{60, 64, 55});  // second: G C E
            // More steps than the chord has notes to lift stops at the last but one.
            chord.setParameter(0, 1);  // fifth: two notes
            chord.setParameter(1, 3);
            CHECK(play(chord, {on(36)}, TimeInfo{}).first == std::vector<int>{48, 43});
        }
        {
            // The same key twice without letting go does not leave a note sounding.
            ChordEffect chord;
            std::vector<MidiEvent> out;
            out.reserve(64);
            MidiSink sink(out);
            chord.processMidi(std::vector<MidiEvent>{on(60), on(60), off(60)}, sink, kBlock, TimeInfo{});
            int balance = 0;
            for (const auto& e : out) balance += e.isNoteOn() ? 1 : e.isNoteOff() ? -1 : 0;
            CHECK(balance == 0);
        }
    }

    TEST_CASE("chord, scale and note length") {
        {
            ChordEffect chord;  // major
            const auto n = runEffect(chord, {{0, on(60)}, {500, off(60)}}, 4);
            REQUIRE(n.size() == 6);
            CHECK(n[0].pitch == 60);
            CHECK(n[1].pitch == 64);
            CHECK(n[2].pitch == 67);
            CHECK_FALSE(n[3].on);
            CHECK(n[5].at == 500);
        }
        {
            ChordEffect chord;
            chord.setParameter(0, 1);  // fifth
            // Two notes a fifth apart share G: it ends only when both are up.
            const auto n = runEffect(chord, {{0, on(60)}, {0, on(67)}, {100, off(60)}, {200, off(67)}}, 2);
            int gOffs = 0;
            for (const auto& x : n)
                if (!x.on && x.pitch == 67) {
                    ++gOffs;
                    CHECK(x.at == 200);
                }
            CHECK(gOffs == 1);
        }
        {
            ScaleEffect scale;
            scale.setParameter(0, 2);  // D
            scale.setParameter(1, 1);  // minor: D E F G A Bb C
            CHECK(scale.quantize(62) == 62);
            CHECK(scale.quantize(66) == 65);  // F# -> F
            CHECK(scale.quantize(71) == 70);  // B -> Bb
            const auto n = runEffect(scale, {{0, on(66)}, {100, off(66)}}, 1);
            REQUIRE(n.size() == 2);
            CHECK(n[0].pitch == 65);
            CHECK(n[1].pitch == 65);
            // Leaving notes outside the scale out: F# does not play and its note-off goes too; D plays as it is.
            scale.setParameter(3, 1);
            const auto kept = runEffect(scale, {{0, on(66)}, {0, on(62)}, {100, off(66)}, {100, off(62)}}, 1);
            REQUIRE(kept.size() == 2);
            CHECK(kept[0].on);
            CHECK(kept[0].pitch == 62);
            CHECK_FALSE(kept[1].on);
            CHECK(kept[1].pitch == 62);
        }
        {
            NoteLengthEffect len;
            len.setParameter(0, 1);  // sixteenth: 6000 samples
            const auto n = runEffect(len, {{100, on(60)}, {50000, off(60)}}, 220);
            REQUIRE(n.size() >= 2);  // (the late note-off passes on: harmless)
            CHECK(n[1].at == 6100);
            CHECK_FALSE(n[1].on);
        }
        // The lengths added later: triplets, dotted notes and two bars.
        CHECK(NoteLengthEffect().parameters()[0].choices.size() == 11);
        for (const auto& [choice, samples] : std::vector<std::pair<int, int>>{{6, 4000}, {7, 8000}, {8, 18000}, {9, 36000}}) {
            NoteLengthEffect len;
            len.setParameter(0, static_cast<float>(choice));
            const auto n = runEffect(len, {{100, on(60)}, {300, off(60)}}, 220);
            REQUIRE(n.size() >= 2);
            CHECK_FALSE(n[1].on);
            CHECK(n[1].at == 100 + samples);
        }
    }

    TEST_CASE("an arpeggiator in a track's chain changes what the instrument and MIDI out get") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        std::string error;
        REQUIRE_MESSAGE(s.loadJson(kProject, {}, error), error);
        REQUIRE(s.setMidiOutput("keys", "Synth", 0));
        CHECK(s.state().tracks[0].midiEffectChain);
        REQUIRE_MESSAGE(s.addMidiEffect("keys", -1, builtin("arpeggiator"), error), error);
        auto fx = s.midiEffects("keys");
        REQUIRE(fx.size() == 1);
        CHECK(fx[0].loadedName == "Arpeggiator");
        REQUIRE(fx[0].params.size() == 6);
        CHECK(fx[0].params[0].info.choices.size() == 9);
        REQUIRE_MESSAGE(s.setMidiEffectParameter("keys", 0, "rate", 1, error), error);  // eighths: 12000 samples

        s.play();
        const auto o = ons(runSession(s, 1.0));
        REQUIRE(o.size() >= 4);
        CHECK(o[0].at == 0);
        CHECK(o[0].pitch == 60);
        CHECK(o[1].at == 12000);
        CHECK(o[1].pitch == 64);
        CHECK(o[2].pitch == 67);

        // Bypassed: the chord plays as written.
        s.stop();
        s.stop();
        REQUIRE(s.setMidiEffectBypass("keys", 0, true, error));
        s.play();
        const auto raw = ons(runSession(s, 0.5));
        int at0 = 0;
        for (const auto& n : raw) at0 += n.at == 0;
        CHECK(at0 == 3);

        // Undo brings the arpeggiator back on; undo again takes the rate back.
        REQUIRE(s.undo());
        CHECK_FALSE(s.midiEffects("keys")[0].bypass);
        REQUIRE(s.undo());
        CHECK(s.midiEffects("keys")[0].params[1].value == doctest::Approx(3.0));
        REQUIRE(s.undo());
        CHECK(s.midiEffects("keys").empty());
        REQUIRE(s.redo());
        CHECK(s.midiEffects("keys").size() == 1);
    }

    TEST_CASE("several parameters of a MIDI effect set together are one undo step") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        std::string error;
        REQUIRE_MESSAGE(s.loadJson(kProject, {}, error), error);
        REQUIRE_MESSAGE(s.addMidiEffect("keys", -1, builtin("arpeggiator"), error), error);
        REQUIRE(s.setMidiEffectParameter("keys", 0, "gate", 0.9f, error));
        auto value = [&](const std::string& id) {
            const auto effects = s.midiEffects("keys");
            for (const auto& p : effects[0].params)
                if (p.info.id == id) return p.value;
            return -1.0f;
        };
        // What is named is set (inside its range), what the effect does not have is skipped, and the
        // rest goes back to how it starts.
        CHECK(s.setMidiEffectParameters("keys", 0, {{"pattern", 2.f}, {"octaves", 9.f}, {"no such knob", 1.f}}, true, error) == 2);
        CHECK(value("pattern") == doctest::Approx(2.0));
        CHECK(value("octaves") == doctest::Approx(4.0));
        CHECK(value("gate") == doctest::Approx(0.5));
        // Without that, the rest stays.
        REQUIRE(s.setMidiEffectParameter("keys", 0, "gate", 0.3f, error));
        CHECK(s.setMidiEffectParameters("keys", 0, {{"rate", 1.f}}, false, error) == 1);
        CHECK(value("gate") == doctest::Approx(0.3));
        CHECK(value("pattern") == doctest::Approx(2.0));
        // One undo each.
        REQUIRE(s.undo());
        CHECK(value("rate") == doctest::Approx(3.0));
        REQUIRE(s.undo());
        CHECK(value("gate") == doctest::Approx(0.5));
        REQUIRE(s.undo());
        CHECK(value("pattern") == doctest::Approx(0.0));
        CHECK(value("octaves") == doctest::Approx(1.0));
        CHECK(value("gate") == doctest::Approx(0.9));
        // Nothing to set is no edit, and a place with no effect is an error.
        CHECK(s.setMidiEffectParameters("keys", 0, {}, false, error) == 0);
        CHECK(s.setMidiEffectParameters("keys", 3, {{"rate", 1.f}}, true, error) == -1);
        CHECK(s.setMidiEffectParameters("nobody", 0, {{"rate", 1.f}}, true, error) == -1);
    }

    TEST_CASE("live keys go through the arpeggiator with the transport stopped") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        std::string error;
        REQUIRE_MESSAGE(s.loadJson(kProject, {}, error), error);
        REQUIRE(s.setMidiOutput("keys", "Synth", 0));
        REQUIRE(s.setMonitor("keys", MonitorMode::On));
        REQUIRE(s.addMidiEffect("keys", 0, builtin("arpeggiator"), error));
        const MidiEvent keys[] = {{10, 0x90, 60, 100}, {10, 0x90, 63, 100}};
        const auto o = ons(runSession(s, 0.5, keys));
        REQUIRE(o.size() >= 3);
        CHECK(o[0].at == 10);
        CHECK(o[0].pitch == 60);
        CHECK(o[1].at == 6010);
        CHECK(o[1].pitch == 63);
    }

    TEST_CASE("effects stack, move and are saved with the project") {
        const fs::path dir = fs::temp_directory_path() / ("signalbox-midifx-" + std::to_string(std::random_device{}()));
        std::string error;
        {
            Session s;
            s.prepare(kRate, kBlock, 0, 2);
            REQUIRE(s.loadJson(kProject, {}, error));
            REQUIRE(s.addMidiEffect("keys", -1, builtin("scale"), error));
            REQUIRE(s.addMidiEffect("keys", -1, builtin("chord"), error));
            REQUIRE(s.moveMidiEffect("keys", 1, 0, error));
            REQUIRE(s.setMidiEffectParameter("keys", 0, "shape", 0, error));  // octave
            REQUIRE(s.setMidiEffectBypass("keys", 1, true, error));
            CHECK_FALSE(s.addMidiEffect("keys", -1, SlotSpec{}, error));
            CHECK_FALSE(s.setMidiEffectParameter("keys", 0, "nope", 1, error));
            REQUIRE(s.save(dir.string(), error));
        }
        {
            Session s;
            s.prepare(kRate, kBlock, 0, 2);
            REQUIRE_MESSAGE(s.open(dir.string(), error), error);
            const auto fx = s.midiEffects("keys");
            REQUIRE(fx.size() == 2);
            CHECK(fx[0].spec.name == "chord");
            CHECK(fx[0].params[0].value == 0.0f);
            CHECK(fx[1].spec.name == "scale");
            CHECK(fx[1].bypass);
            REQUIRE(s.setMidiOutput("keys", "Synth", 0));
            s.play();
            const auto o = ons(runSession(s, 0.2));
            CHECK(o.size() == 6);  // C E G, each with its octave
            REQUIRE(s.removeMidiEffect("keys", 0, error));
            CHECK(s.midiEffects("keys").size() == 1);
            // Copy and paste keeps the values and on/off.
            DeviceCopy copy;
            REQUIRE(s.copyMidiEffect("keys", 0, copy));
            REQUIRE(s.pasteMidiEffect("keys", 0, copy, error));
            const auto again = s.midiEffects("keys");
            REQUIRE(again.size() == 2);
            CHECK(again[0].spec.name == "scale");
            CHECK(again[0].bypass);
            CHECK_FALSE(s.copyMidiEffect("keys", 5, copy));
        }
        fs::remove_all(dir);
    }

    TEST_CASE("a MIDI effect's parameter is a control: pinned, learned, and it follows the chain") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        std::string error;
        REQUIRE(s.loadJson(kProject, {}, error));
        REQUIRE(s.addMidiEffect("keys", -1, builtin("arpeggiator"), error));
        const auto find = [&](const std::string& id) -> std::optional<ControlInfo> {
            for (const auto& c : s.controls("keys"))
                if (c.spec.id == id) return c;
            return std::nullopt;
        };
        ControlSpec spec;
        spec.target = "midifx:0:gate";
        REQUIRE_MESSAGE(s.pinControl("keys", spec, error), error);
        auto gate = find("midifx:0:gate");
        REQUIRE(gate);
        CHECK(gate->spec.label == "Gate");
        const float low = gate->spec.min, high = gate->spec.max;
        CHECK(high > low);

        // Moving the control moves the effect's parameter.
        REQUIRE_MESSAGE(s.setControl("keys", "midifx:0:gate", high, error), error);
        float now = -1.0f;
        const auto arp = s.midiEffects("keys");
        for (const auto& p : arp[0].params)
            if (p.info.id == "gate") now = p.value;
        CHECK(now == doctest::Approx(high));
        CHECK(find("midifx:0:gate")->value == doctest::Approx(high));

        // A controller learns it.
        s.learnControl("keys", "midifx:0:gate");
        CHECK(s.handleMidiControl(1, 21, 0));
        CHECK(s.handleMidiControl(1, 21, 0));
        CHECK(find("midifx:0:gate")->value == doctest::Approx(low));
        CHECK(find("midifx:0:gate")->learned == "ch1 cc21");

        // An effect put in front moves it along, and the knob and the controller follow.
        REQUIRE(s.addMidiEffect("keys", 0, builtin("scale"), error));
        CHECK_FALSE(find("midifx:0:gate"));
        REQUIRE(find("midifx:1:gate"));
        CHECK(s.handleMidiControl(1, 21, 127));
        CHECK(find("midifx:1:gate")->value == doctest::Approx(high));
        REQUIRE(s.moveMidiEffect("keys", 1, 0, error));
        REQUIRE(find("midifx:0:gate"));
        CHECK(find("midifx:0:gate")->learned == "ch1 cc21");

        // Saved with the project; gone with its effect.
        Session s2;
        s2.prepare(kRate, kBlock, 0, 2);
        REQUIRE(s2.loadJson(s.toJson(), "", error));
        bool kept = false;
        for (const auto& c : s2.controls("keys")) kept = kept || c.spec.id == "midifx:0:gate";
        CHECK(kept);
        REQUIRE(s.removeMidiEffect("keys", 0, error));
        CHECK_FALSE(find("midifx:0:gate"));
        CHECK_FALSE(s.handleMidiControl(1, 21, 64));

        spec.target = "midifx:0:nope";
        CHECK_FALSE(s.pinControl("keys", spec, error));
        spec.target = "midifx:7:gate";
        CHECK_FALSE(s.pinControl("keys", spec, error));
    }

    TEST_CASE("a MIDI effect chosen for an audio slot joins the MIDI effect chain") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        std::string error;
        REQUIRE(s.loadJson(kProject, {}, error));
        REQUIRE(s.setSlot("keys", 1, builtin("arpeggiator")));
        const auto st = s.state();
        CHECK(st.tracks[0].slots[1].spec.empty());
        REQUIRE(st.tracks[0].midiEffects.size() == 1);
        CHECK(st.tracks[0].midiEffects[0].loadedName == "Arpeggiator");
        // And an audio effect is refused in the MIDI chain, with a reason.
        REQUIRE(s.addMidiEffect("keys", -1, builtin("synth"), error));
        CHECK(s.midiEffects("keys")[1].error.find("not a MIDI effect") != std::string::npos);
    }

    TEST_CASE("the chain sends note-offs for everything when it changes, so nothing hangs") {
        MidiChain chain;
        chain.prepare(kRate, kBlock);
        std::vector<MidiEvent> midi;
        midi.reserve(1024);
        chain.insert(0, std::make_unique<ChordEffect>());
        midi.push_back(on(60));
        chain.process(midi, kBlock, timeAt(0, true), false);
        // First block after the change: 128 note-offs, then the chord.
        REQUIRE(midi.size() == 131);
        CHECK(midi[0].isNoteOff());
        CHECK(midi[128].isNoteOn());
        midi.clear();
        chain.process(midi, kBlock, timeAt(0.01, true), false);
        CHECK(midi.empty());
        chain.remove(0);
        chain.process(midi, kBlock, timeAt(0.02, true), false);
        CHECK(midi.size() == 128);
        midi.clear();
        CHECK(chain.collectGarbage() >= 1);
    }

    TEST_CASE("a clock has a key: saved, undone, and followed by Scale effects set to Clock") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        std::string error;
        REQUIRE_MESSAGE(s.loadJson(kProject, {}, error), error);
        REQUIRE(s.setMidiOutput("keys", "Synth", 0));
        REQUIRE_MESSAGE(s.addMidiEffect("keys", -1, builtin("scale"), error), error);
        REQUIRE(s.midiEffects("keys")[0].params.size() == 4);
        REQUIRE_MESSAGE(s.setMidiEffectParameter("keys", 0, "key", 1, error), error);  // Clock

        auto pitches = [&] {
            s.play();
            std::vector<int> p;
            for (const auto& n : ons(runSession(s, 0.25))) p.push_back(n.pitch);
            std::sort(p.begin(), p.end());
            s.stop();
            s.stop();
            return p;
        };
        // No key on the clock yet: the effect's own scale (C major) leaves C E G alone.
        CHECK(s.state().clocks[0].keyScale.empty());
        CHECK(pitches() == std::vector<int>{60, 64, 67});

        // What is not a key is refused and changes nothing.
        CHECK_FALSE(s.setClockKey("A", 0, "wobbly", error));
        CHECK_FALSE(s.setClockKey("A", 12, "minor", error));
        CHECK_FALSE(s.setClockKey("Z", 0, "minor", error));
        CHECK(s.state().clocks[0].keyScale.empty());

        // C minor: E moves down to E flat.
        REQUIRE_MESSAGE(s.setClockKey("A", 0, "minor", error), error);
        CHECK(s.state().clocks[0].keyScale == "minor");
        CHECK(pitches() == std::vector<int>{60, 63, 67});
        // A major: C moves to B (ties go down), G to F sharp.
        REQUIRE(s.setClockKey("A", 9, "major", error));
        CHECK(s.state().clocks[0].keyRoot == 9);
        CHECK(pitches() == std::vector<int>{59, 64, 66});

        // Saved with the project and there again in a fresh session.
        const std::string saved = s.toJson();
        CHECK(nlohmann::json::parse(saved)["clocks"][0]["key"] == nlohmann::json{{"root", 9}, {"scale", "major"}});
        {
            Session again;
            again.prepare(kRate, kBlock, 0, 2);
            REQUIRE_MESSAGE(again.loadJson(saved, {}, error), error);
            CHECK(again.state().clocks[0].keyRoot == 9);
            CHECK(again.state().clocks[0].keyScale == "major");
            CHECK(again.toJson() == saved);
        }

        // Undo steps back through the keys; the engine follows.
        REQUIRE(s.undo());
        CHECK(s.state().clocks[0].keyScale == "minor");
        CHECK(s.state().clocks[0].keyRoot == 0);
        CHECK(pitches() == std::vector<int>{60, 63, 67});
        REQUIRE(s.undo());
        CHECK(s.state().clocks[0].keyScale.empty());
        CHECK(nlohmann::json::parse(s.toJson())["clocks"][0].contains("key") == false);
        CHECK(pitches() == std::vector<int>{60, 64, 67});

        // Clearing the key is a step too.
        REQUIRE(s.redo());
        REQUIRE(s.setClockKey("A", 5, "", error));
        CHECK(s.state().clocks[0].keyScale.empty());
        CHECK(s.state().clocks[0].keyRoot == 0);
    }


    TEST_CASE("the key changes along a clock: followed note by note, saved and undone") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        std::string error;
        // E just before quarter 4 and C E G on it.
        REQUIRE_MESSAGE(s.loadJson(R"({
          "format": "signalbox-project", "version": 1,
          "clocks": [{"id": "A", "bpm": 120, "meter": [4, 4]}],
          "tracks": [
            {"id": "keys", "name": "Keys", "kind": "midi", "clock": "A",
             "clips": [{"id": "k1", "type": "midi", "start": 0, "length": 8,
                        "notes": [{"at": 3.9, "pitch": 64, "length": 0.05, "velocity": 0.8},
                                  {"at": 4, "pitch": 60, "length": 1, "velocity": 0.8},
                                  {"at": 4, "pitch": 64, "length": 1, "velocity": 0.8},
                                  {"at": 4, "pitch": 67, "length": 1, "velocity": 0.8}]}]}
          ]})", {}, error), error);
        REQUIRE(s.setMidiOutput("keys", "Synth", 0));
        REQUIRE_MESSAGE(s.addMidiEffect("keys", -1, builtin("scale"), error), error);
        REQUIRE_MESSAGE(s.setMidiEffectParameter("keys", 0, "key", 1, error), error);  // Clock
        auto pitches = [&] {
            s.play();
            std::vector<int> p;
            for (const auto& n : ons(runSession(s, 2.25))) p.push_back(n.pitch);
            s.stop();
            s.stop();
            runSession(s, 0.02);
            std::sort(p.begin() + 1, p.end());
            return p;
        };
        CHECK(pitches() == std::vector<int>{64, 60, 64, 67});

        // What is not a key change is refused.
        CHECK_FALSE(s.setKeyChanges("A", {{0.0, 0, "minor"}}, error));  // the start is the clock's own key
        CHECK_FALSE(s.setKeyChanges("A", {{4.0, 0, "wobbly"}}, error));
        CHECK_FALSE(s.setKeyChanges("A", {{4.0, 12, "minor"}}, error));
        CHECK_FALSE(s.setKeyChanges("Z", {{4.0, 0, "minor"}}, error));
        CHECK(s.state().clocks[0].keyChanges.empty());

        // C minor from quarter 4: the E before it stays, the E on it moves to E flat.
        REQUIRE_MESSAGE(s.setKeyChanges("A", {{4.0, 0, "minor"}}, error), error);
        CHECK(pitches() == std::vector<int>{64, 60, 63, 67});
        CHECK(s.state().clocks[0].keyAt(3.9).second.empty());
        CHECK(s.state().clocks[0].keyAt(4.0) == std::pair<int, std::string>{0, "minor"});

        // With a key at the start, both stretches are kept in their own key.
        REQUIRE(s.setClockKey("A", 9, "major", error));  // A major: E stays
        CHECK(pitches() == std::vector<int>{64, 60, 63, 67});
        REQUIRE(s.setClockKey("A", 0, "minor", error));  // the change repeats it now, and still reads the same
        CHECK(pitches() == std::vector<int>{63, 60, 63, 67});
        REQUIRE(s.undo());

        // Tidied: sorted, the later of two at one place, repeats dropped; "" is a stretch with no key.
        REQUIRE(s.setKeyChanges("A", {{8.0, 0, ""}, {4.0, 2, "minor"}, {4.0, 0, "minor"}, {6.0, 0, "minor"}}, error));
        const auto changes = s.state().clocks[0].keyChanges;
        REQUIRE(changes.size() == 2);
        CHECK(changes[0] == KeyChange{4.0, 0, "minor"});
        CHECK(changes[1] == KeyChange{8.0, 0, ""});

        // Saved with the project and there again in a fresh session.
        const std::string saved = s.toJson();
        CHECK(nlohmann::json::parse(saved)["clocks"][0]["keyChanges"] ==
              nlohmann::json::array({{{"at", 4.0}, {"root", 0}, {"scale", "minor"}}, {{"at", 8.0}}}));
        {
            Session again;
            again.prepare(kRate, kBlock, 0, 2);
            REQUIRE_MESSAGE(again.loadJson(saved, {}, error), error);
            CHECK(again.state().clocks[0].keyChanges == changes);
            CHECK(again.toJson() == saved);
        }

        // Undo and clearing.
        REQUIRE(s.undo());
        CHECK(s.state().clocks[0].keyChanges.size() == 1);
        REQUIRE(s.setKeyChanges("A", {}, error));
        CHECK(s.state().clocks[0].keyChanges.empty());
        CHECK(pitches() == std::vector<int>{64, 59, 64, 66});  // A major throughout: C to B, G to F sharp
    }

    TEST_CASE("chords are read by name, one at a time and as a line of bars") {
        int root = -1;
        std::string type;
        const auto is = [&](const char* text, int r, const char* t) {
            return parseChordName(text, root, type) && root == r && type == t;
        };
        CHECK(is("C", 0, "maj"));
        CHECK(is("F#m7", 6, "m7"));
        CHECK(is("Bb", 10, "maj"));
        CHECK(is("bbmaj7", 10, "maj7"));
        CHECK(is("Cb", 11, "maj"));
        CHECK(is("Asus", 9, "sus4"));
        CHECK(is("E-7", 4, "m7"));
        CHECK(is("G+", 7, "aug"));
        CHECK(is(" Dm ", 2, "min"));
        CHECK(is("N.C.", 0, "none"));
        // Every chord's own name reads back as itself.
        for (int r = 0; r < 12; ++r)
            for (const auto& def : kChords) {
                const std::string name = chordName(r, def.id);
                CHECK_MESSAGE(is(name.c_str(), def.mask ? r : 0, def.id), name);
            }
        CHECK_FALSE(parseChordName("H", root, type));
        CHECK_FALSE(parseChordName("C/E", root, type));
        CHECK_FALSE(parseChordName("Cmaj13", root, type));
        CHECK_FALSE(parseChordName("", root, type));

        std::vector<ChordPoint> chords;
        double end = 0.0;
        std::string error;
        // Without bar lines every chord is a bar.
        REQUIRE(parseChordText("C Am F G7", 8.0, 4.0, chords, end, error));
        REQUIRE(chords.size() == 4);
        CHECK(chords[1] == ChordPoint{12.0, 9, "min"});
        CHECK(chords[3] == ChordPoint{20.0, 7, "7"});
        CHECK(end == 24.0);
        // With them, the chords in a bar share it, and % holds the one before.
        REQUIRE(parseChordText("| C Am | F | % G |", 0.0, 3.0, chords, end, error));
        REQUIRE(chords.size() == 4);
        CHECK(chords[1] == ChordPoint{1.5, 9, "min"});
        CHECK(chords[2] == ChordPoint{3.0, 5, "maj"});
        CHECK(chords[3] == ChordPoint{7.5, 7, "maj"});
        CHECK(end == 9.0);
        CHECK_FALSE(parseChordText("C Xm", 0.0, 4.0, chords, end, error));
        CHECK(error.find("'Xm'") != std::string::npos);
        CHECK_FALSE(parseChordText(" | ", 0.0, 4.0, chords, end, error));

        // A chord's place in a key: Roman numerals and numbers, read in the key given.
        const uint16_t major = findScale("major")->mask, minor = findScale("minor")->mask;
        REQUIRE(parseChordNumeral("V7", 0, major, root, type));
        CHECK(root == 7);
        CHECK(type == "7");
        REQUIRE(parseChordNumeral("vi", 0, major, root, type));
        CHECK(root == 9);
        CHECK(type == "min");
        REQUIRE(parseChordNumeral("IV", 7, major, root, type));  // in G
        CHECK(root == 0);
        CHECK(type == "maj");
        REQUIRE(parseChordNumeral("bVII", 0, major, root, type));
        CHECK(root == 10);
        REQUIRE(parseChordNumeral("III", 9, minor, root, type));  // in A minor the third step is C
        CHECK(root == 0);
        REQUIRE(parseChordNumeral("ii\xc3\xb8" "7", 9, minor, root, type));
        CHECK(root == 11);
        CHECK(type == "m7b5");
        REQUIRE(parseChordNumeral("vii\xc2\xb0", 0, major, root, type));
        CHECK(root == 11);
        CHECK(type == "dim");
        REQUIRE(parseChordNumeral("iim7", 0, major, root, type) == false);  // small letters already say minor
        REQUIRE(parseChordNumeral("ii7", 0, major, root, type));
        CHECK(type == "m7");
        REQUIRE(parseChordNumeral("Imaj7", 5, major, root, type));
        CHECK(root == 5);
        CHECK(type == "maj7");
        REQUIRE(parseChordNumeral("6m", 0, major, root, type));
        CHECK(root == 9);
        CHECK(type == "min");
        REQUIRE(parseChordNumeral("5sus4", 0, major, root, type));
        CHECK(root == 7);
        CHECK(type == "sus4");
        CHECK_FALSE(parseChordNumeral("VIII", 0, major, root, type));
        CHECK_FALSE(parseChordNumeral("8", 0, major, root, type));
        CHECK_FALSE(parseChordNumeral("V/vii", 0, major, root, type));
        CHECK_FALSE(parseChordNumeral("V7", -1, major, root, type));
        // What chordNumeral writes is read back as the same chord.
        for (const char* name : {"C", "Dm7", "E7", "Fmaj7", "G13", "Am", "Bm7b5", "Bb", "F#dim", "Ab7", "Csus4", "Caug"}) {
            ChordPoint p;
            REQUIRE(parseChordName(name, p.root, p.type));
            int back = -1;
            std::string backType;
            const std::string numeral = chordNumeral(p, 0, major);
            REQUIRE_MESSAGE(parseChordNumeral(numeral, 0, major, back, backType), numeral);
            CHECK_MESSAGE(back == p.root, numeral);
            CHECK_MESSAGE(backType == p.type, numeral);
        }
        // In a line of chords, names and numerals mix; without a key a numeral is refused with a reason.
        REQUIRE(parseChordText("I vi | IV V7 | C | 1 4", 0.0, 4.0, chords, end, error, 2, major));  // D major
        REQUIRE(chords.size() == 7);
        CHECK(chords[0] == ChordPoint{0.0, 2, "maj"});
        CHECK(chords[1] == ChordPoint{2.0, 11, "min"});
        CHECK(chords[2] == ChordPoint{4.0, 7, "maj"});
        CHECK(chords[3] == ChordPoint{6.0, 9, "7"});
        CHECK(chords[4] == ChordPoint{8.0, 0, "maj"});
        CHECK(chords[6] == ChordPoint{14.0, 7, "maj"});
        CHECK_FALSE(parseChordText("I IV", 0.0, 4.0, chords, end, error));
        CHECK(error.find("no key") != std::string::npos);
    }

    TEST_CASE("typed chords replace the stretch they cover and leave the rest") {
        Session s;
        s.prepare(48000.0, 256, 0, 2);
        std::string error;
        const std::string clock = s.state().clocks.front().id;
        REQUIRE(s.setChords(clock, {{0.0, 0, "maj"}, {6.0, 2, "min"}, {16.0, 7, "maj"}}, error));
        double end = 0.0;
        REQUIRE_MESSAGE(s.writeChords(clock, "Am F", 4.0, end, error), error);
        CHECK(end == 12.0);
        const auto now = s.state().clocks.front().chords;
        REQUIRE(now.size() == 5);
        CHECK(now[0] == ChordPoint{0.0, 0, "maj"});
        CHECK(now[1] == ChordPoint{4.0, 9, "min"});
        CHECK(now[2] == ChordPoint{8.0, 5, "maj"});
        CHECK(now[3] == ChordPoint{12.0, 2, "min"});  // the chord the text cut into picks up again
        CHECK(now[4] == ChordPoint{16.0, 7, "maj"});
        // One undo step, and a wrong word changes nothing.
        CHECK_FALSE(s.writeChords(clock, "C Q", 0.0, end, error));
        CHECK(s.state().clocks.front().chords.size() == 5);
        REQUIRE(s.undo());
        CHECK(s.state().clocks.front().chords.size() == 3);
        // The bars follow the clock's meter.
        s.setMeter(clock, 3, 4);
        REQUIRE(s.writeChords(clock, "C | G", 0.0, end, error));
        CHECK(end == 6.0);
        CHECK(s.state().clocks.front().chords[1] == ChordPoint{3.0, 7, "maj"});
    }

    TEST_CASE("chords along a clock: saved, undone, and followed by Scale effects set to Chord") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        std::string error;
        REQUIRE_MESSAGE(s.loadJson(kProject, {}, error), error);
        REQUIRE(s.setMidiOutput("keys", "Synth", 0));
        // The clip plays C E G at quarter 0; a second chord of the same notes at quarter 2.
        REQUIRE(s.setClipNotes("keys", "k1", {{0.0, 1.0, 60, 0.8f}, {0.0, 1.0, 64, 0.8f}, {0.0, 1.0, 67, 0.8f},
                                              {2.0, 1.0, 60, 0.8f}, {2.0, 1.0, 64, 0.8f}, {2.0, 1.0, 67, 0.8f}}));
        REQUIRE_MESSAGE(s.addMidiEffect("keys", -1, builtin("scale"), error), error);
        REQUIRE_MESSAGE(s.setMidiEffectParameter("keys", 0, "key", 2, error), error);  // Chord

        // Notes started in [from, to) seconds, sorted.
        auto played = [&](double seconds) {
            s.play();
            std::vector<std::pair<int64_t, int>> p;
            for (const auto& n : ons(runSession(s, seconds))) p.push_back({n.at, n.pitch});
            std::sort(p.begin(), p.end());
            s.stop();
            s.stop();
            return p;
        };
        using P = std::vector<std::pair<int64_t, int>>;
        const int64_t two = 48000;  // quarter 2 at 120 BPM
        CHECK(played(1.5) == P{{0, 60}, {0, 64}, {0, 67}, {two, 60}, {two, 64}, {two, 67}});

        // What is not a chord is refused.
        CHECK_FALSE(s.setChords("A", {{0.0, 0, "wobbly"}}, error));
        CHECK_FALSE(s.setChords("A", {{-1.0, 0, "maj"}}, error));
        CHECK_FALSE(s.setChords("A", {{0.0, 12, "maj"}}, error));
        CHECK_FALSE(s.setChords("Z", {{0.0, 0, "maj"}}, error));
        CHECK(s.state().clocks[0].chords.empty());

        // C minor for two quarters, then D major: E goes to E flat, then C E G go to D, D, F sharp.
        REQUIRE_MESSAGE(s.setChords("A", {{2.0, 2, "maj"}, {0.0, 0, "min"}, {2.0, 2, "maj"}, {3.0, 2, "maj"}}, error), error);
        auto chords = s.state().clocks[0].chords;
        REQUIRE(chords.size() == 2);  // sorted; the double and the repeat are gone
        CHECK(chords[0] == ChordPoint{0.0, 0, "min"});
        CHECK(chords[1] == ChordPoint{2.0, 2, "maj"});
        CHECK(played(1.5) == P{{0, 60}, {0, 63}, {0, 67}, {two, 62}, {two, 62}, {two, 66}});

        // With no chord at the moment the clock's key applies, then the effect's own scale.
        REQUIRE(s.setChords("A", {{0.0, 0, "min"}, {2.0, 0, "none"}}, error));
        CHECK(played(1.5) == P{{0, 60}, {0, 63}, {0, 67}, {two, 60}, {two, 64}, {two, 67}});
        REQUIRE(s.setClockKey("A", 0, "minor", error));
        CHECK(played(1.5) == P{{0, 60}, {0, 63}, {0, 67}, {two, 60}, {two, 63}, {two, 67}});
        REQUIRE(s.undo());

        // Saved with the project.
        const std::string saved = s.toJson();
        CHECK(nlohmann::json::parse(saved)["clocks"][0]["chords"].size() == 2);
        {
            Session again;
            again.prepare(kRate, kBlock, 0, 2);
            REQUIRE_MESSAGE(again.loadJson(saved, {}, error), error);
            CHECK(again.state().clocks[0].chords == s.state().clocks[0].chords);
            CHECK(again.toJson() == saved);
        }

        // Undo steps back through the progressions; a tempo change keeps the chords.
        REQUIRE(s.undo());
        CHECK(s.state().clocks[0].chords.size() == 2);
        CHECK(s.state().clocks[0].chords[1].type == "maj");
        REQUIRE(s.setTempo("A", 60.0));
        CHECK(played(3.0) == P{{0, 60}, {0, 63}, {0, 67}, {2 * two, 62}, {2 * two, 62}, {2 * two, 66}});
        REQUIRE(s.undo());
        REQUIRE(s.undo());
        CHECK(s.state().clocks[0].chords.empty());
        // An empty list clears them.
        REQUIRE(s.redo());
        REQUIRE(s.setChords("A", {}, error));
        CHECK(s.state().clocks[0].chords.empty());
    }

    TEST_CASE("chords: slash chords name the note underneath, and bigger chords have names") {
        int root = -1, bass = -1;
        std::string type;
        REQUIRE(parseChordName("C/E", root, type, bass));
        CHECK(root == 0);
        CHECK(type == "maj");
        CHECK(bass == 4);
        REQUIRE(parseChordName("Dm7/G", root, type, bass));
        CHECK(root == 2);
        CHECK(type == "m7");
        CHECK(bass == 7);
        REQUIRE(parseChordName("F#m/C#", root, type, bass));
        CHECK(bass == 1);
        REQUIRE(parseChordName("Abmaj9/Bb", root, type, bass));
        CHECK(root == 8);
        CHECK(type == "maj9");
        CHECK(bass == 10);
        REQUIRE(parseChordName("C/C", root, type, bass));  // the root underneath is no slash chord
        CHECK(bass == -1);
        CHECK_FALSE(parseChordName("C/", root, type, bass));
        CHECK_FALSE(parseChordName("C/H", root, type, bass));
        CHECK_FALSE(parseChordName("C/Em", root, type, bass));
        CHECK_FALSE(parseChordName("C/E", root, type));  // the form with no bass refuses it
        for (const char* name : {"Cmaj9", "Cm9", "Cadd9", "C7sus4", "C11", "Cm11", "C13", "C-9", "CM9", "C7sus"})
            CHECK_MESSAGE(parseChordName(name, root, type, bass), name);
        // Altered chords, and 6/9, whose slash is part of the type.
        for (const char* name : {"C7b9", "C7#9", "C7#11", "C7b13", "C7b5", "C7#5", "Caug7", "C7-9", "C6/9", "C69"})
            CHECK_MESSAGE(parseChordName(name, root, type, bass), name);
        REQUIRE(parseChordName("Bb6/9", root, type, bass));
        CHECK(root == 10);
        CHECK(type == "69");
        CHECK(bass == -1);
        REQUIRE(parseChordName("C6/9/E", root, type, bass));
        CHECK(type == "69");
        CHECK(bass == 4);
        REQUIRE(parseChordName("F#7b9/A#", root, type, bass));
        CHECK(root == 6);
        CHECK(type == "7b9");
        CHECK(bass == 10);
        CHECK(chordName(0, "69") == "C6/9");
        CHECK(chordName(0, "69", 4) == "C6/9/E");
        CHECK(parseChordName("C6/9", root, type));  // no bass, so the short form takes it
        CHECK(findChord("7#9")->mask == ((1u << 0) | (1u << 3) | (1u << 4) | (1u << 7) | (1u << 10)));
        CHECK(chordName(0, "maj", 4) == "C/E");
        CHECK(chordName(2, "m7", 7) == "Dm7/G");
        CHECK(chordName(0, "maj", 0) == "C");
        CHECK(chordName(0, "none", 4) == "N.C.");
        // E is a chord tone of C already; under D minor, G is added.
        CHECK(chordTones({0.0, 0, "maj", 4}) == findChord("maj")->mask);
        CHECK(chordTones({0.0, 2, "min", 7}) == (findChord("min")->mask | (1u << 5)));
        CHECK(chordTones({0.0, 0, "none", 4}) == 0);

        Session s;
        s.prepare(48000.0, 256, 0, 2);
        std::string error;
        double end = 0.0;
        REQUIRE_MESSAGE(s.writeChords("A", "C/E | Dm7/G | Fmaj9 | G13", 0.0, end, error), error);
        auto chords = s.state().clocks[0].chords;
        REQUIRE(chords.size() == 4);
        CHECK(chords[0] == ChordPoint{0.0, 0, "maj", 4});
        CHECK(chords[1] == ChordPoint{4.0, 2, "m7", 7});
        CHECK(chords[2] == ChordPoint{8.0, 5, "maj9"});
        CHECK(chords[3] == ChordPoint{12.0, 7, "13"});
        // The same chord over another bass note is a new chord; over the same one it says nothing new.
        REQUIRE(s.setChords("A", {{0.0, 0, "maj"}, {4.0, 0, "maj", 4}, {8.0, 0, "maj", 4}, {12.0, 0, "maj", 0}}, error));
        chords = s.state().clocks[0].chords;
        REQUIRE(chords.size() == 3);
        CHECK(chords[1].bass == 4);
        CHECK(chords[2] == ChordPoint{12.0, 0, "maj"});
        CHECK_FALSE(s.setChords("A", {{0.0, 0, "maj", 12}}, error));

        // Saved and loaded.
        const std::string saved = s.toJson();
        Session again;
        again.prepare(48000.0, 256, 0, 2);
        REQUIRE_MESSAGE(again.loadJson(saved, "", error), error);
        CHECK(again.state().clocks[0].chords == chords);
    }

    TEST_CASE("a MIDI effect's parameter has an automation lane that follows the chain") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        std::string error;
        REQUIRE(s.loadJson(R"({
          "format": "signalbox-project", "version": 1,
          "clocks": [{"id": "A", "bpm": 120, "meter": [4, 4]}],
          "tracks": [
            {"id": "keys", "name": "Keys", "kind": "midi", "clock": "A",
             "clips": [{"id": "k1", "type": "midi", "start": 0, "length": 4,
                        "notes": [{"at": 0, "pitch": 64, "length": 1, "velocity": 0.8},
                                  {"at": 2, "pitch": 64, "length": 1, "velocity": 0.8}]}]}
          ]})", {}, error));
        REQUIRE(s.setMidiOutput("keys", "Synth", 0));
        REQUIRE(s.addMidiEffect("keys", -1, builtin("scale"), error));  // C major: E stays E

        auto pitches = [&] {
            s.play();
            std::vector<int> p;
            for (const auto& n : ons(runSession(s, 1.5))) p.push_back(n.pitch);
            s.stop();
            s.stop();
            runSession(s, 0.02);  // back at the start, the lanes are read there
            return p;
        };
        auto root = [&](int index = 0) {
            const auto fx = s.midiEffects("keys");
            for (const auto& p : fx[static_cast<size_t>(index)].params)
                if (p.info.id == "root") return p.value;
            return -1.0f;
        };
        CHECK(pitches() == std::vector<int>{64, 64});

        // The root steps from C to C sharp after the first note: the second E has to move.
        REQUIRE_MESSAGE(s.setAutomation("keys", "midifx:0:root", {{0.0, 0.0f, true, 0.0f}, {1.0, 1.0f, true, 0.0f}}, error), error);
        auto got = pitches();
        REQUIRE(got.size() == 2);
        CHECK(got[0] == 64);
        CHECK(got[1] != 64);
        // Back at the start the lane says C again, and the card shows what the lane plays.
        got = pitches();
        REQUIRE(got.size() == 2);
        CHECK(got[0] == 64);
        s.play();
        runSession(s, 1.0);
        CHECK(root() == doctest::Approx(1.0f));
        s.stop();
        s.stop();

        // What is not a parameter of an effect on the track is refused.
        CHECK_FALSE(s.setAutomation("keys", "midifx:0:wobble", {{0.0, 0.0f, false, 0.0f}}, error));
        CHECK_FALSE(s.setAutomation("keys", "midifx:3:root", {{0.0, 0.0f, false, 0.0f}}, error));
        CHECK_FALSE(s.setAutomation("keys", "midifx:0:root", {{0.0, 99.0f, false, 0.0f}}, error));

        // An effect put in front: the lane moves along with its effect.
        REQUIRE(s.addMidiEffect("keys", 0, builtin("note-length"), error));
        StripInfo info;
        REQUIRE(s.stripInfo("keys", info));
        REQUIRE(info.automation.size() == 1);
        CHECK(info.automation[0].target == "midifx:1:root");
        got = pitches();
        REQUIRE(got.size() == 2);
        CHECK(got[1] != 64);

        // Moving the knob by hand takes over from the lane until automation is switched back on.
        REQUIRE(s.setMidiEffectParameter("keys", 1, "root", 0.0f, error));
        CHECK(pitches() == std::vector<int>{64, 64});
        REQUIRE(s.stripInfo("keys", info));
        CHECK(info.overridden == std::vector<std::string>{"midifx:1:root"});

        // Saved with the project.
        Session again;
        again.prepare(kRate, kBlock, 0, 2);
        REQUIRE_MESSAGE(again.loadJson(s.toJson(), "", error), error);
        REQUIRE(again.stripInfo("keys", info));
        REQUIRE(info.automation.size() == 1);
        CHECK(info.automation[0].target == "midifx:1:root");

        // The lane goes with its effect.
        REQUIRE(s.removeMidiEffect("keys", 1, error));
        REQUIRE(s.stripInfo("keys", info));
        CHECK(info.automation.empty());
        CHECK(pitches() == std::vector<int>{64, 64});
    }

}
