// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The built-in sampler: one file played at the pitch of each note, or a
// folder of files played as a kit.

#include <doctest/doctest.h>

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <random>
#include <thread>

#include "signalbox/Sampler.h"
#include "signalbox/Session.h"

using namespace signalbox;
namespace fs = std::filesystem;

namespace {

constexpr double kRate = 48000.0;

// A file of `frames` frames, all at `level`.
void writeFlat(const fs::path& p, int frames, float level, double rate = kRate) {
    AudioData a;
    a.sampleRate = rate;
    a.channels = {std::vector<float>(static_cast<size_t>(frames), level)};
    REQUIRE(writeWav(p.string(), a));
}

fs::path tempDir() {
    const fs::path dir = fs::temp_directory_path() / ("signalbox-sampler-" + std::to_string(std::random_device{}()));
    fs::create_directories(dir);
    return dir;
}

// Plays `note` at the start and counts the samples that sound, and their peak.
std::pair<int, float> play(Sampler& s, int note, int frames = 8192) {
    s.prepare(kRate, frames);
    std::vector<float> l(static_cast<size_t>(frames)), r(static_cast<size_t>(frames));
    float* out[2] = {l.data(), r.data()};
    const MidiEvent on{0, 0x90, static_cast<uint8_t>(note), 127};
    s.process(out, 2, frames, std::span<const MidiEvent>(&on, 1), TimeInfo{});
    int count = 0;
    float peak = 0;
    for (float v : l) {
        if (std::abs(v) > 1e-6f) ++count;
        peak = std::max(peak, std::abs(v));
    }
    return {count, peak};
}

}  // namespace

TEST_SUITE("sampler") {

TEST_CASE("file names name notes") {
    CHECK(Sampler::noteFromName("36 kick") == 36);
    CHECK(Sampler::noteFromName("36") == 36);
    CHECK(Sampler::noteFromName("01 kick") == -1);  // an order, not a note
    CHECK(Sampler::noteFromName("808 kick") == -1);
    CHECK(Sampler::noteFromName("D2-snare") == 38);
    CHECK(Sampler::noteFromName("C#2 rim") == 37);
    CHECK(Sampler::noteFromName("bell-c4") == 60);
    CHECK(Sampler::noteFromName("pad_Eb3") == 51);
    CHECK(Sampler::noteFromName("C-1") == 0);
    CHECK(Sampler::noteFromName("bass") == -1);
    CHECK(Sampler::noteFromName("bd") == -1);
    CHECK(Sampler::noteFromName("kick") == -1);
    CHECK(Sampler::noteFromName("snare-tight") == -1);
}

TEST_CASE("one file plays at the pitch of each note, allowing for its sample rate") {
    const fs::path dir = tempDir();
    writeFlat(dir / "tone-c4.wav", 1000, 0.5f);
    writeFlat(dir / "slow.wav", 1000, 0.5f, kRate / 2);
    std::string error;
    auto s = Sampler::load((dir / "tone-c4.wav").string(), error);
    REQUIRE_MESSAGE(s, error);
    CHECK_FALSE(s->isKit());
    CHECK(s->zones()[0].note == 60);
    CHECK(std::abs(play(*s, 60).first - 1000) <= 3);
    CHECK(std::abs(play(*s, 72).first - 500) <= 3);  // an octave up, twice as fast
    CHECK(std::abs(play(*s, 48).first - 2000) <= 3);
    CHECK(play(*s, 60).second == doctest::Approx(0.5f).epsilon(0.01));

    s->setParameter(0, 72.0f);  // root
    CHECK(std::abs(play(*s, 72).first - 1000) <= 3);

    auto slow = Sampler::load((dir / "slow.wav").string(), error);
    REQUIRE(slow);
    CHECK(slow->zones()[0].note == 60);  // no note in the name
    CHECK(std::abs(play(*slow, 60).first - 2000) <= 3);

    CHECK_FALSE(Sampler::load((dir / "missing.wav").string(), error));
    CHECK(error.find("missing.wav") != std::string::npos);
    fs::remove_all(dir);
}

TEST_CASE("a folder is a kit, one file to a note") {
    const fs::path dir = tempDir();
    writeFlat(dir / "kick.wav", 100, 0.5f);
    writeFlat(dir / "Snare.wav", 200, 0.5f);
    writeFlat(dir / "37 clap.wav", 300, 0.5f);
    writeFlat(dir / ".hidden.wav", 50, 0.5f);
    std::ofstream(dir / "notes.txt") << "not audio";
    std::string error;
    auto s = Sampler::load(dir.string(), error);
    REQUIRE_MESSAGE(s, error);
    CHECK(s->isKit());
    REQUIRE(s->zones().size() == 3);
    CHECK(s->zones()[0].name == "kick");
    CHECK(s->zones()[0].note == 36);
    CHECK(s->zones()[1].name == "37 clap");
    CHECK(s->zones()[2].name == "Snare");
    CHECK(s->zones()[2].note == 38);  // 37 was taken by name
    CHECK(std::abs(play(*s, 36).first - 100) <= 3);
    CHECK(std::abs(play(*s, 38).first - 200) <= 3);  // kits don't repitch
    CHECK(play(*s, 50).first == 0);

    const fs::path empty = dir / "empty";
    fs::create_directories(empty);
    CHECK_FALSE(Sampler::load(empty.string(), error));
    fs::remove_all(dir);
}

TEST_CASE("held notes fade on release unless one-shot") {
    const fs::path dir = tempDir();
    writeFlat(dir / "long.wav", 48000, 0.5f);
    std::string error;
    auto s = Sampler::load((dir / "long.wav").string(), error);
    REQUIRE(s);
    s->prepare(kRate, 4096);
    s->setParameter(3, 0.01f);  // release 10 ms
    std::vector<float> l(4096), r(4096);
    float* out[2] = {l.data(), r.data()};
    const MidiEvent ev[2] = {{0, 0x90, 60, 127}, {1000, 0x80, 60, 0}};
    s->process(out, 2, 4096, std::span<const MidiEvent>(ev, 2), TimeInfo{});
    CHECK(std::abs(l[900]) > 0.4f);
    CHECK(l[2000] == 0.0f);  // 480 samples of release, then silence

    s->setParameter(4, 1.0f);  // one shot
    s->reset();
    std::fill(l.begin(), l.end(), 0.0f);
    s->process(out, 2, 4096, std::span<const MidiEvent>(ev, 2), TimeInfo{});
    CHECK(std::abs(l[4000]) > 0.4f);
    fs::remove_all(dir);
}

TEST_CASE("the sustain pedal holds the sampler's notes until it comes up") {
    const fs::path dir = tempDir();
    writeFlat(dir / "long.wav", 48000, 0.5f);
    std::string error;
    auto s = Sampler::load((dir / "long.wav").string(), error);
    REQUIRE(s);
    s->prepare(kRate, 4096);
    s->setParameter(3, 0.01f);  // release 10 ms
    std::vector<float> l(4096), r(4096);
    float* out[2] = {l.data(), r.data()};
    // Pedal down, a key struck and let go, and later the pedal up.
    const MidiEvent ev[4] = {{0, 0xB0, 64, 127}, {0, 0x90, 60, 127}, {1000, 0x80, 60, 0}, {3000, 0xB0, 64, 0}};
    s->process(out, 2, 4096, std::span<const MidiEvent>(ev, 4), TimeInfo{});
    CHECK(std::abs(l[900]) > 0.4f);
    CHECK(std::abs(l[2900]) > 0.4f);  // still ringing: the pedal has it
    CHECK(l[4000] == 0.0f);           // 480 samples after the pedal came up
    fs::remove_all(dir);
}

TEST_CASE("a track loads the sampler from a path, and says when it can't") {
    const fs::path dir = tempDir();
    writeFlat(dir / "hit.wav", 2000, 0.5f);
    Session s;
    s.prepare(kRate, 256, 0, 2);
    const std::string t = s.addTrack(TrackKind::Midi, "Kit");
    std::vector<std::string> errors;
    s.addListener([&](const SessionEvent& e) {
        if (e.kind == SessionEvent::Kind::Error) errors.push_back(e.message);
    });
    SlotSpec spec;
    spec.kind = "builtin";
    spec.name = "sampler";
    spec.path = (dir / "hit.wav").string();
    REQUIRE(s.setSlot(t, 0, spec));
    auto loaded = [&] {
        for (const auto& tr : s.state().tracks)
            if (tr.id == t) return tr.slots[0].loadedName;
        return std::string();
    };
    for (int i = 0; i < 200 && loaded() != "Sampler"; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        s.idle();
    }
    CHECK(loaded() == "Sampler");

    spec.path = (dir / "nope.wav").string();
    s.setSlot(t, 0, spec);
    for (int i = 0; i < 200 && errors.empty(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        s.idle();
    }
    REQUIRE(errors.size() == 1);
    CHECK(errors[0].find("nope.wav") != std::string::npos);
    fs::remove_all(dir);
}

TEST_CASE("a pitch bend on a note's channel changes the pitch it plays at, as a tuning needs") {
    const fs::path dir = tempDir();
    writeFlat(dir / "tone-c4.wav", 4000, 0.5f);
    std::string error;
    auto s = Sampler::load((dir / "tone-c4.wav").string(), error);
    REQUIRE_MESSAGE(s, error);
    const int frames = 8192;
    s->prepare(kRate, frames);
    auto count = [&](std::vector<MidiEvent> events) {
        std::vector<float> l(static_cast<size_t>(frames)), r(static_cast<size_t>(frames));
        float* out[2] = {l.data(), r.data()};
        s->process(out, 2, frames, events, TimeInfo{});
        int n = 0;
        for (float v : l)
            if (std::abs(v) > 1e-6f) ++n;
        return n;
    };
    // Channel 2, bend range 48 until told otherwise: a quarter of the way up is an octave.
    const MidiEvent up{0, 0xE1, 0, 64 + 16}, on{0, 0x91, 60, 127};
    CHECK(std::abs(count({up, on}) - 2000) <= 3);
    // The range comes from RPN 0; with 24, the same bend is a fifth plus a tone less: half an octave.
    const MidiEvent rpnM{0, 0xB1, 101, 0}, rpnL{0, 0xB1, 100, 0}, range{0, 0xB1, 6, 24};
    CHECK(std::abs(count({rpnM, rpnL, range, on}) - static_cast<int>(4000 / std::sqrt(2.0))) <= 3);
    // A note on another channel is left alone, and a bend while a note sounds moves it.
    const MidiEvent other{0, 0x92, 60, 127};
    CHECK(std::abs(count({other}) - 4000) <= 3);
    const MidiEvent late{1000, 0xE2, 0, 64 + 32};  // an octave at range 24, after 1000 samples
    CHECK(std::abs(count({other, late}) - 2500) <= 3);
    fs::remove_all(dir);
}

TEST_CASE("pressure swells a note and timbre below its middle darkens it") {
    const fs::path dir = tempDir();
    // A steady level tells of loudness; a second file that flips sign every sample is all brightness.
    writeFlat(dir / "tone-c4.wav", 40000, 0.25f);
    {
        AudioData a;
        a.sampleRate = kRate;
        a.channels = {std::vector<float>(40000)};
        for (size_t i = 0; i < a.channels[0].size(); ++i) a.channels[0][i] = i % 2 ? -0.25f : 0.25f;
        REQUIRE(writeWav((dir / "bright-c4.wav").string(), a));
    }
    std::string error;
    const int frames = 4096;
    auto level = [&](Sampler& s, std::vector<MidiEvent> events) {
        std::vector<float> l(static_cast<size_t>(frames)), r(static_cast<size_t>(frames));
        float* out[2] = {l.data(), r.data()};
        s.process(out, 2, frames, events, TimeInfo{});
        float peak = 0.0f;
        for (int i = frames - 256; i < frames; ++i) peak = std::max(peak, std::abs(l[static_cast<size_t>(i)]));
        return peak;
    };
    auto tone = Sampler::load((dir / "tone-c4.wav").string(), error);
    REQUIRE_MESSAGE(tone, error);
    tone->prepare(kRate, frames);
    const MidiEvent on{0, 0x91, 60, 127}, other{0, 0x92, 62, 127};
    CHECK(level(*tone, {on}) == doctest::Approx(0.25f).epsilon(0.01));
    // Full pressure on the note's channel adds 6 dB; the amount is a parameter.
    CHECK(level(*tone, {{0, 0xD1, 127, 0}}) == doctest::Approx(0.25f * 1.9953f).epsilon(0.01));
    CHECK(level(*tone, {{0, 0xD1, 0, 0}}) == doctest::Approx(0.25f).epsilon(0.01));
    // One note's own pressure (polyphonic aftertouch) reaches that note only.
    tone->reset();
    CHECK(level(*tone, {other, {0, 0xA2, 62, 127}}) == doctest::Approx(0.25f * 1.9953f).epsilon(0.01));
    tone->reset();
    CHECK(level(*tone, {other, {0, 0xA1, 62, 127}, {0, 0xD3, 127, 0}}) == doctest::Approx(0.25f).epsilon(0.01));
    // Channel 1 speaks for every note.
    CHECK(level(*tone, {{0, 0xD0, 127, 0}}) == doctest::Approx(0.25f * 1.9953f).epsilon(0.01));
    tone->reset();
    int pressureParam = -1, timbreParam = -1;
    const auto params = tone->parameters();
    for (size_t i = 0; i < params.size(); ++i) {
        if (params[i].id == "pressure") pressureParam = static_cast<int>(i);
        if (params[i].id == "timbre") timbreParam = static_cast<int>(i);
    }
    REQUIRE(pressureParam >= 0);
    REQUIRE(timbreParam >= 0);
    tone->setParameter(pressureParam, 0.0f);
    CHECK(level(*tone, {on, {0, 0xD1, 127, 0}}) == doctest::Approx(0.25f).epsilon(0.01));

    auto bright = Sampler::load((dir / "bright-c4.wav").string(), error);
    REQUIRE_MESSAGE(bright, error);
    bright->prepare(kRate, frames);
    const float open = level(*bright, {on});
    CHECK(open > 0.05f);
    // Timbre above the middle leaves the sound as it is; at the bottom the top is gone.
    CHECK(level(*bright, {{0, 0xB1, 74, 127}}) == doctest::Approx(open).epsilon(0.02));
    CHECK(level(*bright, {{0, 0xB1, 74, 0}}) < open * 0.05f);
    CHECK(level(*bright, {{0, 0xB1, 74, 64}}) == doctest::Approx(open).epsilon(0.02));
    bright->setParameter(timbreParam, 0.0f);
    CHECK(level(*bright, {{0, 0xB1, 74, 0}}) == doctest::Approx(open).epsilon(0.02));
    fs::remove_all(dir);
}

TEST_CASE("a loop keeps a held note going between two points of the file, without a click at the seam") {
    const fs::path dir = tempDir();
    {
        // A ramp, so the place in the file can be read off the level.
        AudioData a;
        a.sampleRate = kRate;
        a.channels = {std::vector<float>(1000)};
        for (size_t i = 0; i < 1000; ++i) a.channels[0][i] = static_cast<float>(i) / 1000.0f;
        REQUIRE(writeWav((dir / "ramp-c4.wav").string(), a));
    }
    std::string error;
    auto s = Sampler::load((dir / "ramp-c4.wav").string(), error);
    REQUIRE_MESSAGE(s, error);
    const int frames = 4096;
    s->prepare(kRate, frames);
    int loop = -1, from = -1, to = -1, oneShot = -1;
    const auto params = s->parameters();
    for (size_t i = 0; i < params.size(); ++i) {
        if (params[i].id == "loop") loop = static_cast<int>(i);
        if (params[i].id == "loopStart") from = static_cast<int>(i);
        if (params[i].id == "loopEnd") to = static_cast<int>(i);
        if (params[i].id == "oneShot") oneShot = static_cast<int>(i);
    }
    REQUIRE(loop >= 0);
    REQUIRE(from >= 0);
    REQUIRE(to >= 0);
    std::vector<float> l(static_cast<size_t>(frames)), r(static_cast<size_t>(frames));
    float* out[2] = {l.data(), r.data()};
    auto play = [&](std::vector<MidiEvent> events) {
        std::fill(l.begin(), l.end(), 0.0f);
        std::fill(r.begin(), r.end(), 0.0f);
        s->reset();
        s->process(out, 2, frames, events, TimeInfo{});
    };
    const MidiEvent on{0, 0x90, 60, 127};
    // Without a loop the note ends with the file.
    play({on});
    CHECK(l[900] > 0.8f);
    CHECK(l[1500] == 0.0f);
    // Looping from half way to three quarters: the note stays between those levels for as long as it is held.
    s->setParameter(loop, 1.0f);
    s->setParameter(from, 0.5f);
    s->setParameter(to, 0.75f);
    play({on});
    float low = 1.0f, high = 0.0f, jump = 0.0f;
    for (int i = 1000; i < frames; ++i) {
        low = std::min(low, l[static_cast<size_t>(i)]);
        high = std::max(high, l[static_cast<size_t>(i)]);
        jump = std::max(jump, std::abs(l[static_cast<size_t>(i)] - l[static_cast<size_t>(i - 1)]));
    }
    CHECK(low > 0.45f);
    CHECK(high < 0.76f);
    CHECK(high > 0.65f);
    // The seam is faded: no step anywhere near the quarter of the file that a plain jump would make.
    CHECK(jump < 0.02f);
    // Let go, it fades out as any note does.
    s->setParameter(3, 0.01f);
    play({on, {2000, 0x80, 60, 0}});
    CHECK(l[1900] > 0.4f);
    CHECK(l[3000] == 0.0f);
    // Backwards the ramp falls, and the loop counts from the end: it goes round between a half and a quarter.
    {
        int reverse = -1;
        for (size_t i = 0; i < params.size(); ++i)
            if (params[i].id == "reverse") reverse = static_cast<int>(i);
        REQUIRE(reverse >= 0);
        s->setParameter(reverse, 1.0f);
        s->setParameter(loop, 0.0f);
        play({on});
        CHECK(l[100] > 0.85f);
        CHECK(l[900] < 0.15f);
        CHECK(l[100] > l[200]);
        CHECK(l[1500] == 0.0f);
        s->setParameter(loop, 1.0f);
        play({on});
        float lo = 1.0f, hi = 0.0f;
        for (int i = 1000; i < frames; ++i) {
            lo = std::min(lo, l[static_cast<size_t>(i)]);
            hi = std::max(hi, l[static_cast<size_t>(i)]);
        }
        CHECK(lo > 0.24f);
        CHECK(hi < 0.55f);
        s->setParameter(reverse, 0.0f);
    }
    // A one-shot plays the file through once, loop or no loop.
    s->setParameter(oneShot, 1.0f);
    play({on});
    CHECK(l[900] > 0.8f);
    CHECK(l[1500] == 0.0f);
    fs::remove_all(dir);
}

}  // TEST_SUITE
