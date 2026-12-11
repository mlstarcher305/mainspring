// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The drum synth voices, drum kits and the drum rack instrument.

#include <doctest/doctest.h>

#include <cmath>
#include <filesystem>
#include <random>

#include "signalbox/DrumRack.h"
#include "signalbox/LaneOrder.h"
#include "signalbox/Session.h"

using namespace signalbox;
namespace fs = std::filesystem;

namespace {

constexpr double kRate = 48000.0;

struct Rendered {
    float peak = 0.0f;
    int lastLoud = -1;  // last sample above -60 dB
    bool finite = true;
};

Rendered renderVoice(const DrumSound& s, float velocity = 1.0f, int frames = 48000 * 4) {
    DrumSynthVoice v;
    v.start(s, velocity, kRate, 77);
    Rendered r;
    for (int i = 0; i < frames && v.active(); ++i) {
        const float x = v.next();
        if (!std::isfinite(x)) r.finite = false;
        r.peak = std::max(r.peak, std::fabs(x));
        if (std::fabs(x) > 0.001f) r.lastLoud = i;
    }
    return r;
}

// Plays rack `r` for `frames` with `midi` at the start; returns the left channel.
std::vector<float> play(DrumRack& r, std::vector<MidiEvent> midi, int frames = 4800) {
    std::vector<float> l(static_cast<size_t>(frames)), rr(static_cast<size_t>(frames));
    float* out[2] = {l.data(), rr.data()};
    r.process(out, 2, frames, midi, TimeInfo{});
    return l;
}

float peakOf(const std::vector<float>& x, size_t from = 0, size_t to = SIZE_MAX) {
    float p = 0.0f;
    for (size_t i = from; i < std::min(to, x.size()); ++i) p = std::max(p, std::fabs(x[i]));
    return p;
}

fs::path tempDir() {
    const fs::path dir = fs::temp_directory_path() / ("signalbox-drums-" + std::to_string(std::random_device{}()));
    fs::create_directories(dir);
    return dir;
}

void writeFlat(const fs::path& p, int frames, float level) {
    AudioData a;
    a.sampleRate = kRate;
    a.channels = {std::vector<float>(static_cast<size_t>(frames), level)};
    REQUIRE(writeWav(p.string(), a));
}

}  // namespace

TEST_SUITE("drums") {

TEST_CASE("every voice in every character sounds, stays finite and dies away") {
    for (const auto& m : drumModels())
        for (int c = 0; c < static_cast<int>(drumCharacters().size()); ++c) {
            const std::string id = m.id;
            CAPTURE(id);
            CAPTURE(drumCharacters()[static_cast<size_t>(c)]);
            DrumSound s;
            s.model = m.model;
            s.character = c;
            const Rendered r = renderVoice(s);
            CHECK(r.finite);
            CHECK(r.peak > 0.05f);
            CHECK(r.peak < 4.0f);
            CHECK(r.lastLoud < static_cast<int>(kRate * 3.5));
        }
}

TEST_CASE("the controls change the sound the way they say") {
    DrumSound kick;
    kick.decay = 0.1f;
    const int shortTail = renderVoice(kick).lastLoud;
    kick.decay = 0.9f;
    const int longTail = renderVoice(kick).lastLoud;
    CHECK(longTail > shortTail * 2);

    DrumSound hat;
    hat.model = DrumModel::OpenHat;
    hat.drive = 0.0f;
    const float clean = renderVoice(hat).peak;
    hat.drive = 1.0f;
    CHECK(renderVoice(hat).peak > clean);  // drive pushes it up
}

TEST_CASE("kits round-trip through JSON and every built-in kit loads") {
    for (const auto& p : DrumKit::presets()) {
        CAPTURE(p.id);
        DrumKit k;
        REQUIRE(DrumKit::preset(p.id, k));
        CHECK(k.pads.size() == 16);
        DrumKit back;
        std::string error;
        REQUIRE_MESSAGE(DrumKit::parse(k.toJson(), back, error), error);
        CHECK(back.toJson() == k.toJson());
    }
    DrumKit boom;
    REQUIRE(DrumKit::preset("boom", boom));
    CHECK(boom.pads[0].model == "kick");
    CHECK(boom.pads[0].note == 36);
    CHECK(boom.pads[2].note == 38);  // snare on the General MIDI snare
    CHECK(boom.padForNote(42) == 4);

    DrumKit two;
    std::string error;
    REQUIRE(DrumKit::parse(R"({"banks": 2, "pads": [{"note": 40, "source": "synth", "model": "clap", "choke": 3}]})", two, error));
    CHECK(two.pads.size() == 32);
    CHECK(two.pads[0].choke == 3);
    CHECK(two.pads[1].note == 36);  // fill-ins take free notes
    CHECK_FALSE(DrumKit::parse(R"({"pads": [{"source": "synth", "model": "theremin"}]})", two, error));
    CHECK(error.find("theremin") != std::string::npos);
    CHECK_FALSE(DrumKit::parse(R"({"format": "something-else"})", two, error));
}

TEST_CASE("notes play their pads; choke groups cut each other off") {
    DrumRack r;
    r.prepare(kRate, 48000);
    DrumKit k;
    REQUIRE(DrumKit::preset("boom", k));
    r.apply(k);
    auto kick = play(r, {{0, 0x90, 36, 127}});
    CHECK(peakOf(kick) > 0.2f);
    r.reset();
    CHECK(peakOf(play(r, {{0, 0x90, 99, 127}})) == 0.0f);  // no pad on 99

    // Open hat, then the closed hat (same choke group) 100 ms later: the open
    // hat is gone soon after, so the end is quieter than with it alone.
    r.reset();
    auto alone = play(r, {{0, 0x90, 46, 127}}, 24000);
    r.reset();
    auto choked = play(r, {{0, 0x90, 46, 127}, {4800, 0x90, 42, 127}}, 24000);
    CHECK(peakOf(choked, 12000) < peakOf(alone, 12000) * 0.1f);
    CHECK(r.activity(6).hits == 2);
}

TEST_CASE("velocity response follows the pad's velocity amount") {
    DrumRack r;
    r.prepare(kRate, 48000);
    DrumKit k;
    REQUIRE(DrumKit::preset("tiny", k));
    k.pads[0].velocity = 1.0f;
    r.apply(k);
    const float loud = peakOf(play(r, {{0, 0x90, 36, 127}}));
    r.reset();
    const float soft = peakOf(play(r, {{0, 0x90, 36, 40}}));
    CHECK(soft < loud * 0.5f);
    k.pads[0].velocity = 0.0f;
    r.apply(k);
    r.reset();
    CHECK(peakOf(play(r, {{0, 0x90, 36, 40}})) == doctest::Approx(loud).epsilon(0.05));
}

TEST_CASE("sample pads play their file; gate pads stop at note off; folders are kits") {
    const fs::path dir = tempDir();
    writeFlat(dir / "38 snare.wav", 2000, 0.5f);
    writeFlat(dir / "kick.wav", 1000, 0.25f);
    writeFlat(dir / "long.wav", 48000, 0.5f);
    DrumKit k;
    std::string error;
    REQUIRE_MESSAGE(DrumKit::fromFolder(dir.string(), k, error), error);
    REQUIRE(k.pads.size() == 16);
    CHECK(k.pads[0].note == 36);
    CHECK(k.pads[0].source == "sample");
    const int snare = k.padForNote(38);
    REQUIRE(snare >= 0);
    CHECK(k.pads[static_cast<size_t>(snare)].displayName() == "38 snare");
    const int lng = k.padForNote(37);
    REQUIRE(lng >= 0);
    k.pads[static_cast<size_t>(lng)].mode = "gate";

    DrumRack r;
    r.prepare(kRate, 48000);
    r.apply(k);
    CHECK(r.padErrors().empty());
    auto s = play(r, {{0, 0x90, 38, 127}});
    CHECK(peakOf(s) == doctest::Approx(0.5f).epsilon(0.02));
    CHECK(peakOf(s, 2100) == 0.0f);  // the file is 2000 frames long
    r.reset();
    auto g = play(r, {{0, 0x90, 37, 127}, {1000, 0x80, 37, 0}}, 6000);
    CHECK(peakOf(g, 0, 900) > 0.4f);
    CHECK(peakOf(g, 3000) == 0.0f);  // 30 ms fade after the note off

    k.pads[0].path = (dir / "gone.wav").string();
    r.apply(k);
    CHECK(r.padErrors().count(0) == 1);
    fs::remove_all(dir);
}

TEST_CASE("a drum rack in a track: kits change in place, pad sounds are parameters") {
    Session s;
    s.prepare(kRate, 256, 0, 2);
    const std::string t = s.addTrack(TrackKind::Midi, "Drums");
    SlotSpec spec;
    spec.kind = "drums";
    spec.code = "boom";
    REQUIRE(s.setSlot(t, 0, spec));
    CHECK(s.drumSlot(t) == 0);
    DrumKit k;
    REQUIRE(s.drumKit(t, 0, k));
    CHECK(k.name == "Boom");

    // Hit a pad and hear it.
    REQUIRE(s.hitPad(t, 0, 2, 1.0f));
    std::vector<float> l(256), r(256);
    float* out[2] = {l.data(), r.data()};
    float peak = 0.0f;
    for (int b = 0; b < 20; ++b) {
        std::fill(l.begin(), l.end(), 0.0f);
        std::fill(r.begin(), r.end(), 0.0f);
        s.process(nullptr, 0, out, 2, 256);
        peak = std::max(peak, peakOf(l));
    }
    CHECK(peak > 0.05f);
    CHECK(s.pads(t, 0)[2].hits == 1);

    // A pad's sound is a parameter: set it, and the kit reports it.
    std::string error;
    REQUIRE_MESSAGE(s.setParameter(t, 0, "p1.tune", 5.0f, error), error);
    REQUIRE(s.drumKit(t, 0, k));
    CHECK(k.pads[0].tune == doctest::Approx(5.0f));

    // A new kit keeps the rack loaded (the hit count goes on) and keeps
    // hand-set values unless asked to drop them.
    k.pads[3].name = "Big clap";
    REQUIRE_MESSAGE(s.setDrumKit(t, 0, k, false, error), error);
    CHECK(s.pads(t, 0)[2].hits == 1);
    REQUIRE(s.drumKit(t, 0, k));
    CHECK(k.pads[3].displayName() == "Big clap");
    CHECK(k.pads[0].tune == doctest::Approx(5.0f));
    DrumKit punch;
    REQUIRE(DrumKit::preset("punch", punch));
    REQUIRE(s.setDrumKit(t, 0, punch, true, error));
    REQUIRE(s.drumKit(t, 0, k));
    CHECK(k.pads[0].tune == doctest::Approx(0.0f));
    CHECK(k.name == "Punch");

    // Undo goes back to the earlier kit.
    REQUIRE(s.undo());
    REQUIRE(s.drumKit(t, 0, k));
    CHECK(k.pads[3].displayName() == "Big clap");
}

}  // TEST_SUITE

TEST_SUITE("drums") {

TEST_CASE("notes with a chance play some of the time, and their note offs go with them") {
    Clip c;
    c.length = 64.0;
    for (int i = 0; i < 64; ++i) c.notes.push_back({static_cast<double>(i), 0.25, 36, 0.8f, 0.5f});
    c.notes.push_back({0.5, 0.25, 38, 0.8f, 1.0f});
    auto set = ClipSet::build({c}, Groove{});
    int chanced = 0;
    for (const auto& e : set->events)
        if (e.status == 0x90 && e.chance < 255) ++chanced;
    CHECK(chanced == 64);
    CHECK(set->events.size() == 130);
}

}  // TEST_SUITE

TEST_SUITE("drums") {

TEST_CASE("a clip on a drum rack plays its pads; chance 0 never plays") {
    Session s;
    s.prepare(kRate, 512, 0, 2);
    const std::string t = s.addTrack(TrackKind::Midi, "Beat");
    SlotSpec spec;
    spec.kind = "drums";
    spec.code = "tiny";
    REQUIRE(s.setSlot(t, 0, spec));
    std::vector<ClipNote> notes;
    for (int i = 0; i < 4; ++i) notes.push_back({static_cast<double>(i), 0.25, 36, 0.9f, 1.0f});
    for (int i = 0; i < 4; ++i) notes.push_back({i + 0.5, 0.25, 38, 0.9f, 0.0f});
    REQUIRE_FALSE(s.addMidiClip(t, 0.0, 4.0, notes).empty());
    std::vector<float> l(512), r(512);
    float* out[2] = {l.data(), r.data()};
    for (int b = 0; b < 10; ++b) {  // the synth the track started with fades out
        s.process(nullptr, 0, out, 2, 512);
        s.idle();
    }
    s.play();
    for (int b = 0; b < 300; ++b) {  // over 3 seconds: four beats at any starting tempo
        s.process(nullptr, 0, out, 2, 512);
        s.idle();
    }
    const auto pads = s.pads(t, 0);
    CHECK(pads[0].hits == 4);
    CHECK(pads[2].hits == 0);
}

}  // TEST_SUITE

TEST_SUITE("drums") {
TEST_CASE("saved drum tracks open as trigger tracks with the Drum Machine") {
    Session s;
    std::string error;
    const std::string project = R"({
      "format": "signalbox-project", "version": 1,
      "clocks": [{"id": "A", "bpm": 120, "meter": [4, 4]}],
      "tracks": [
        {"id": "d1", "name": "Old drums", "kind": "midi", "clock": "A",
         "slots": [{"slot": 0, "kind": "faust", "name": "Drums", "path": "/Applications/Signalbox.app/modules/instruments/drums.dsp"}]},
        {"id": "d2", "name": "Rack drums", "kind": "drums", "clock": "A",
         "slots": [{"slot": 0, "kind": "drums", "name": "Drum Machine", "code": "punch"}]},
        {"id": "m1", "name": "Lead", "kind": "midi", "clock": "A",
         "slots": [{"slot": 0, "kind": "faust", "name": "Pluck", "path": "/x/modules/instruments/pluck.dsp"}]}
      ]})";
    REQUIRE_MESSAGE(s.loadJson(project, {}, error), error);
    const auto& tracks = s.state().tracks;
    REQUIRE(tracks.size() == 3);
    CHECK(tracks[0].kind == "trigger");
    CHECK(tracks[0].slots[0].spec.kind == "drums");
    CHECK(tracks[0].slots[0].spec.code == "boom");
    CHECK(tracks[0].editor == "triggers");
    CHECK(tracks[1].kind == "trigger");
    CHECK(tracks[1].slots[0].spec.code == "punch");  // its kit stays
    CHECK(tracks[2].kind == "midi");  // other instruments are left alone
    CHECK(tracks[2].slots[0].spec.kind == "faust");
}
}  // TEST_SUITE

TEST_SUITE("drums") {
TEST_CASE("trigger lanes run low to high unless the track keeps its own order") {
    using signalbox::orderLanes;
    // The screenshot's case: pads in pad order put Cowbell (G#3) before Low tom (A2).
    const std::vector<int> pads = {36, 37, 38, 39, 42, 46, 49, 56, 45, 47, 50};
    CHECK(orderLanes(pads, {}) == std::vector<int>{36, 37, 38, 39, 42, 45, 46, 47, 49, 50, 56});
    CHECK(orderLanes({40, 36, 40, 38}, {}) == std::vector<int>{36, 38, 40});  // each note once

    // A saved order wins; notes it lists that are not lanes are dropped.
    CHECK(orderLanes({36, 38, 42}, {42, 36, 99, 38}) == std::vector<int>{42, 36, 38});
    // A lane the saved order doesn't know goes in by note.
    CHECK(orderLanes({36, 38, 42, 40}, {36, 42, 38}) == std::vector<int>{36, 40, 42, 38});
    CHECK(orderLanes({36, 38, 50}, {38, 36}) == std::vector<int>{38, 36, 50});
    CHECK(orderLanes({30, 36, 38}, {38, 36}) == std::vector<int>{30, 38, 36});
}

TEST_CASE("moving a lane") {
    using signalbox::moveLane;
    const std::vector<int> order = {36, 38, 42, 46};
    CHECK(moveLane(order, 3, 0) == std::vector<int>{46, 36, 38, 42});
    CHECK(moveLane(order, 0, 2) == std::vector<int>{38, 42, 36, 46});
    CHECK(moveLane(order, 1, 9) == std::vector<int>{36, 42, 46, 38});  // past the end: last
    CHECK(moveLane(order, 5, 0) == order);
    CHECK(signalbox::isNoteOrder(order));
    CHECK_FALSE(signalbox::isNoteOrder(moveLane(order, 3, 0)));
}
}  // TEST_SUITE
