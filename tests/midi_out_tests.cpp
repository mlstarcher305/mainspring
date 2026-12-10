// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// MIDI output: a track's notes go to a named MIDI output (an external synth,
// another program) as well as to its instrument, sample-accurately.

#include <doctest/doctest.h>

#include <filesystem>
#include <random>

#include "signalbox/Session.h"

using namespace signalbox;
namespace fs = std::filesystem;

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

const char* kProject = R"({
  "format": "signalbox-project", "version": 1,
  "clocks": [{"id": "A", "bpm": 120, "meter": [4, 4]}],
  "tracks": [
    {"id": "keys", "name": "Keys", "kind": "midi", "clock": "A",
     "clips": [{"id": "k1", "type": "midi", "start": 0, "length": 4,
                "notes": [{"at": 0.5, "pitch": 60, "length": 1, "velocity": 1.0}]}]}
  ]})";

struct Sent {
    int64_t at;  // sample from the start
    std::string port;
    MidiEvent event;
};

std::vector<Sent> run(Session& s, double seconds) {
    std::vector<Sent> sent;
    std::vector<float> a(kBlock), b(kBlock);
    float* o[2] = {a.data(), b.data()};
    int64_t done = 0;
    for (; done < static_cast<int64_t>(seconds * kRate); done += kBlock) {
        s.process(nullptr, 0, o, 2, kBlock);
        for (const auto& m : s.midiOutput()) sent.push_back({done + m.event.offset, s.midiOutputName(m.port), m.event});
        s.idle();
    }
    return sent;
}

}  // namespace

TEST_SUITE("midiout") {
    TEST_CASE("a track's notes go to its MIDI output on time, on the chosen channel") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        std::string error;
        REQUIRE_MESSAGE(s.loadJson(kProject, {}, error), error);
        s.play();
        CHECK(run(s, 1.0).empty());  // no output chosen: nothing is sent

        s.stop();
        s.stop();
        REQUIRE(s.setMidiOutput("keys", "Synth A", 3));
        CHECK(s.midiOutputsInUse() == std::vector<std::string>{"Synth A"});
        CHECK(s.state().tracks[0].midiOutput == "Synth A");
        CHECK(s.state().tracks[0].midiOutputChannel == 3);
        s.play();
        const auto sent = run(s, 1.5);
        std::vector<Sent> notes;
        for (const auto& m : sent)
            if ((m.event.status & 0xF0) == 0x90 || (m.event.status & 0xF0) == 0x80) notes.push_back(m);
        REQUIRE(notes.size() == 2);
        CHECK(notes[0].port == "Synth A");
        CHECK(notes[0].event.status == 0x92);  // note on, channel 3
        CHECK(notes[0].event.data1 == 60);
        CHECK(notes[0].event.data2 == 127);
        CHECK(notes[0].at == 12000);           // quarter 0.5 at 120 BPM
        CHECK(notes[1].event.status == 0x82);  // note off
        CHECK(notes[1].at == 36000);

        // Undo takes the output away again.
        REQUIRE(s.undo());
        CHECK(s.state().tracks[0].midiOutput.empty());
    }

    TEST_CASE("the MIDI output is saved with the project") {
        const fs::path dir = fs::temp_directory_path() / ("signalbox-midiout-" + std::to_string(std::random_device{}()));
        std::string error;
        {
            Session s;
            s.prepare(kRate, kBlock, 0, 2);
            REQUIRE(s.loadJson(kProject, {}, error));
            REQUIRE(s.setMidiOutput("keys", "IAC Bus 1", 0));
            REQUIRE_MESSAGE(s.save(dir.string(), error), error);
        }
        Session again;
        again.prepare(kRate, kBlock, 0, 2);
        REQUIRE_MESSAGE(again.open(dir.string(), error), error);
        const auto st = again.state();
        CHECK(st.tracks[0].midiOutput == "IAC Bus 1");
        CHECK(st.tracks[0].midiOutputChannel == 0);
        again.play();
        bool heard = false;
        for (const auto& m : run(again, 0.5))
            heard = heard || (m.port == "IAC Bus 1" && m.event.status == 0x90 && m.event.data1 == 60);
        CHECK(heard);  // channel 0 keeps the clip's own channel (1)
        fs::remove_all(dir);
    }

    TEST_CASE("bad channels are refused") {
        Session s;
        std::string error;
        REQUIRE(s.loadJson(kProject, {}, error));
        CHECK_FALSE(s.setMidiOutput("keys", "X", 17));
        CHECK_FALSE(s.setMidiOutput("nope", "X", 1));
    }
}
