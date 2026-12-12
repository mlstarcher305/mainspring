// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Audio to MIDI: a played melody becomes its notes, a drum loop becomes
// kick, snare and hat notes, and a clip converts into a MIDI clip in place.
#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <vector>

#include "signalbox/AudioToMidi.h"
#include "signalbox/Session.h"

using namespace signalbox;

namespace {

constexpr double kTwoPi = 6.283185307179586;

double hz(int midi) { return 440.0 * std::pow(2.0, (midi - 69) / 12.0); }

// Adds a plucked tone (a fundamental and two overtones, fading) at `at` seconds.
void tone(AudioData& a, double at, double seconds, int midi, float level = 0.5f) {
    const double f = hz(midi);
    const auto start = static_cast<size_t>(at * a.sampleRate);
    const auto n = static_cast<size_t>(seconds * a.sampleRate);
    for (size_t i = 0; i < n && start + i < a.channels[0].size(); ++i) {
        const double t = static_cast<double>(i) / a.sampleRate;
        const double env = std::min(1.0, t / 0.005) * std::min(1.0, (seconds - t) / 0.02) * std::exp(-t * 1.5);
        const double v = std::sin(kTwoPi * f * t) + 0.5 * std::sin(kTwoPi * 2 * f * t) + 0.25 * std::sin(kTwoPi * 3 * f * t);
        for (auto& ch : a.channels) ch[start + i] += static_cast<float>(level * env * v / 1.75);
    }
}

// The same pseudo-random noise every run.
struct Noise {
    uint32_t s = 12345;
    float next() {
        s = s * 1664525u + 1013904223u;
        return static_cast<float>(static_cast<int32_t>(s)) / 2147483648.0f;
    }
};

void kick(AudioData& a, double at) {
    const auto start = static_cast<size_t>(at * a.sampleRate);
    for (size_t i = 0; i < static_cast<size_t>(0.15 * a.sampleRate); ++i) {
        const double t = static_cast<double>(i) / a.sampleRate;
        const double f = 50.0 + 60.0 * std::exp(-t * 30.0);
        a.channels[0][start + i] += static_cast<float>(0.9 * std::exp(-t * 18.0) * std::sin(kTwoPi * f * t));
    }
}

// Noise through a low-pass (a snare's rattle) with a 190 Hz body.
void snare(AudioData& a, double at) {
    Noise n;
    float lp = 0.0f;
    const auto start = static_cast<size_t>(at * a.sampleRate);
    for (size_t i = 0; i < static_cast<size_t>(0.12 * a.sampleRate); ++i) {
        const double t = static_cast<double>(i) / a.sampleRate;
        lp += 0.25f * (n.next() - lp);
        a.channels[0][start + i] += static_cast<float>(std::exp(-t * 25.0) * (0.6 * lp + 0.35 * std::sin(kTwoPi * 190.0 * t)));
    }
}

// A tom: a tone that rings at its pitch, sagging a little, under a short click of the stick.
void tom(AudioData& a, double at, double f0) {
    Noise n;
    const auto start = static_cast<size_t>(at * a.sampleRate);
    double phase = 0.0;
    for (size_t i = 0; i < static_cast<size_t>(0.22 * a.sampleRate); ++i) {
        const double t = static_cast<double>(i) / a.sampleRate;
        phase += kTwoPi * f0 * (1.0 + 0.08 * std::exp(-t * 25.0)) / a.sampleRate;
        a.channels[0][start + i] += static_cast<float>(0.8 * std::exp(-t * 11.0) * std::sin(phase) + 0.15 * std::exp(-t * 300.0) * n.next());
    }
}

// Noise with its lows taken out.
void hat(AudioData& a, double at) {
    Noise n;
    float lp = 0.0f;
    const auto start = static_cast<size_t>(at * a.sampleRate);
    for (size_t i = 0; i < static_cast<size_t>(0.04 * a.sampleRate); ++i) {
        const double t = static_cast<double>(i) / a.sampleRate;
        const float v = n.next();
        lp += 0.6f * (v - lp);
        a.channels[0][start + i] += static_cast<float>(0.5 * std::exp(-t * 90.0) * (v - lp));
    }
}

// Noise with its lows taken out that rings on: an open hat (about a quarter of a second) or a cymbal.
void ringing(AudioData& a, double at, double seconds, double decay) {
    Noise n;
    float lp = 0.0f;
    const auto start = static_cast<size_t>(at * a.sampleRate);
    for (size_t i = 0; i < static_cast<size_t>(seconds * a.sampleRate) && start + i < a.channels[0].size(); ++i) {
        const double t = static_cast<double>(i) / a.sampleRate;
        const float v = n.next();
        lp += 0.6f * (v - lp);
        a.channels[0][start + i] += static_cast<float>(0.5 * std::exp(-t * decay) * (v - lp));
    }
}

AudioData blank(double seconds, int channels = 1, double rate = 48000.0) {
    AudioData a;
    a.sampleRate = rate;
    a.channels.assign(static_cast<size_t>(channels), std::vector<float>(static_cast<size_t>(seconds * rate), 0.0f));
    return a;
}

}  // namespace

TEST_SUITE("audio to midi") {

TEST_CASE("a melody comes out as its notes, in time") {
    AudioData a = blank(3.2, 2);
    const std::vector<int> pitches = {60, 64, 67, 67, 55, 72};
    for (size_t i = 0; i < pitches.size(); ++i) tone(a, 0.1 + 0.5 * static_cast<double>(i), 0.42, pitches[i]);
    const auto notes = detectMelody(a, 0, static_cast<int64_t>(a.numFrames()));
    REQUIRE(notes.size() == pitches.size());
    for (size_t i = 0; i < notes.size(); ++i) {
        CHECK(notes[i].pitch == pitches[i]);
        const double start = static_cast<double>(notes[i].start) / a.sampleRate;
        CHECK(std::abs(start - (0.1 + 0.5 * static_cast<double>(i))) < 0.03);
        const double length = static_cast<double>(notes[i].end - notes[i].start) / a.sampleRate;
        CHECK(length > 0.2);
        CHECK(length < 0.5);
        CHECK(notes[i].velocity > 0.5f);
    }
    // Notes never overlap.
    for (size_t i = 1; i < notes.size(); ++i) CHECK(notes[i].start >= notes[i - 1].end);
}

TEST_CASE("legato notes split where the pitch changes, a low bass note is heard, silence gives nothing") {
    AudioData a = blank(2.0);
    // Three notes with no gap: one long sound whose pitch steps.
    double phase = 0.0;
    const int steps[3] = {57, 59, 60};
    for (size_t i = 0; i < static_cast<size_t>(1.2 * a.sampleRate); ++i) {
        const int midi = steps[std::min<size_t>(2, i / static_cast<size_t>(0.4 * a.sampleRate))];
        phase += kTwoPi * hz(midi) / a.sampleRate;
        a.channels[0][static_cast<size_t>(0.1 * a.sampleRate) + i] = static_cast<float>(0.4 * std::sin(phase) + 0.15 * std::sin(2 * phase));
    }
    auto notes = detectMelody(a, 0, static_cast<int64_t>(a.numFrames()));
    REQUIRE(notes.size() == 3);
    CHECK(notes[0].pitch == 57);
    CHECK(notes[1].pitch == 59);
    CHECK(notes[2].pitch == 60);
    CHECK(std::abs(static_cast<double>(notes[1].start) / a.sampleRate - 0.5) < 0.04);

    AudioData bass = blank(1.0, 1, 44100.0);
    tone(bass, 0.1, 0.7, 28);  // the low E of a bass, 41 Hz
    notes = detectMelody(bass, 0, static_cast<int64_t>(bass.numFrames()));
    REQUIRE(notes.size() == 1);
    CHECK(notes[0].pitch == 28);

    const AudioData silent = blank(1.0);
    CHECK(detectMelody(silent, 0, static_cast<int64_t>(silent.numFrames())).empty());
    CHECK(detectDrumHits(silent, 0, static_cast<int64_t>(silent.numFrames())).empty());
    // Only part of the audio is looked at when asked.
    AudioData two = blank(2.0);
    tone(two, 0.1, 0.4, 60);
    tone(two, 1.1, 0.4, 72);
    notes = detectMelody(two, static_cast<int64_t>(two.sampleRate), static_cast<int64_t>(two.numFrames()));
    REQUIRE(notes.size() == 1);
    CHECK(notes[0].pitch == 72);
    CHECK(notes[0].start >= static_cast<int64_t>(two.sampleRate));
}

TEST_CASE("a drum loop comes out as kick, snare and hat notes") {
    AudioData a = blank(2.2);
    // kick hat snare hat, twice
    const int expect[8] = {36, 42, 38, 42, 36, 42, 38, 42};
    for (int i = 0; i < 8; ++i) {
        const double at = 0.1 + 0.25 * i;
        if (expect[i] == 36) kick(a, at);
        else if (expect[i] == 38) snare(a, at);
        else hat(a, at);
    }
    const auto hits = detectDrumHits(a, 0, static_cast<int64_t>(a.numFrames()), 0.6);
    REQUIRE(hits.size() == 8);
    for (int i = 0; i < 8; ++i) {
        CHECK(hits[static_cast<size_t>(i)].pitch == expect[i]);
        CHECK(std::abs(static_cast<double>(hits[static_cast<size_t>(i)].start) / a.sampleRate - (0.1 + 0.25 * i)) < 0.01);
    }
}

TEST_CASE("toms are told from kicks and snares by the pitch they ring at") {
    AudioData a = blank(2.6);
    // kick, low tom, mid tom, high tom, snare, hat, kick, snare
    const int expect[8] = {36, 45, 47, 50, 38, 42, 36, 38};
    const double toms[3] = {98.0, 147.0, 220.0};
    for (int i = 0; i < 8; ++i) {
        const double at = 0.1 + 0.3 * i;
        if (expect[i] == 36) kick(a, at);
        else if (expect[i] == 38) snare(a, at);
        else if (expect[i] == 42) hat(a, at);
        else tom(a, at, toms[i - 1]);
    }
    const auto hits = detectDrumHits(a, 0, static_cast<int64_t>(a.numFrames()), 0.6);
    REQUIRE(hits.size() == 8);
    for (int i = 0; i < 8; ++i) CHECK(hits[static_cast<size_t>(i)].pitch == expect[i]);
}

TEST_CASE("a bright hit that rings on is an open hat, and a long one a cymbal") {
    AudioData a = blank(4.2);
    // closed hat, open hat, closed hat, crash, kick, open hat with a kick straight after, snare
    hat(a, 0.1);
    ringing(a, 0.5, 0.3, 9.0);
    hat(a, 1.0);
    ringing(a, 1.4, 1.2, 3.0);
    kick(a, 2.8);
    ringing(a, 3.2, 0.3, 9.0);
    kick(a, 3.35);
    snare(a, 3.7);
    const auto hits = detectDrumHits(a, 0, static_cast<int64_t>(a.numFrames()), 0.6);
    std::vector<int> heard;
    for (const auto& h : hits) heard.push_back(h.pitch);
    // The open hat a kick follows within a fifth of a second can't be told: it stays a hat.
    CHECK(heard == std::vector<int>{42, 46, 42, 49, 36, 42, 36, 38});
    // An open hat's note lasts longer than a closed hat's.
    if (hits.size() == 8) CHECK(hits[1].end - hits[1].start > hits[0].end - hits[0].start);
}

// A sung note: a steady level, and a pitch that wobbles `depth` semitones five times a second.
void sung(AudioData& a, double at, double seconds, int midi, double depth) {
    const auto start = static_cast<size_t>(at * a.sampleRate);
    const auto n = static_cast<size_t>(seconds * a.sampleRate);
    double phase = 0.0;
    for (size_t i = 0; i < n && start + i < a.channels[0].size(); ++i) {
        const double t = static_cast<double>(i) / a.sampleRate;
        const double f = hz(midi) * std::pow(2.0, depth * std::sin(kTwoPi * 5.0 * t) / 12.0);
        phase += kTwoPi * f / a.sampleRate;
        const double env = std::min(1.0, t / 0.01) * std::min(1.0, (seconds - t) / 0.03);
        for (auto& ch : a.channels) ch[start + i] += static_cast<float>(0.4 * env * (std::sin(phase) + 0.4 * std::sin(2 * phase)));
    }
}

TEST_CASE("the pitch that moves inside a note is heard as its bend") {
    AudioData a = blank(3.0);
    sung(a, 0.2, 1.0, 69, 0.5);  // vibrato, half a semitone each way
    sung(a, 1.6, 1.0, 64, 0.0);  // held straight
    const auto notes = detectMelody(a, 0, static_cast<int64_t>(a.numFrames()));
    REQUIRE(notes.size() == 2);
    CHECK(notes[0].pitch == 69);
    CHECK(notes[1].pitch == 64);
    REQUIRE(notes[0].bend.size() > 8);
    float up = 0.0f, down = 0.0f;
    for (size_t i = 0; i < notes[0].bend.size(); ++i) {
        const auto& b = notes[0].bend[i];
        up = std::max(up, b.semitones);
        down = std::min(down, b.semitones);
        CHECK(b.frame >= notes[0].start);
        CHECK(b.frame <= notes[0].end);
        if (i > 0) CHECK(b.frame > notes[0].bend[i - 1].frame);
    }
    CHECK(up > 0.35f);
    CHECK(up < 0.65f);
    CHECK(down < -0.35f);
    CHECK(down > -0.65f);
    CHECK(notes[0].bend.size() <= 256);
    CHECK(notes[1].bend.empty());

    // In a session: "expressive" gives the notes their bends, "melody" leaves them plain.
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "signalbox-audio-to-midi-bends";
    fs::create_directories(dir);
    const std::string file = (dir / "sung.wav").string();
    REQUIRE(writeWav(file, a));
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    std::string error;
    const std::string audio = s.addTrack("audio");
    const std::string clip = s.addAudioClip(audio, file, 0.0, error);
    REQUIRE_MESSAGE(!clip.empty(), error);
    Session::ClipToMidi made;
    REQUIRE_MESSAGE(s.clipToMidi(audio, clip, "expressive", "", 0.5, made, error), error);
    auto madeNotes = [&] {
        for (const auto& t : s.state().tracks)
            if (t.id == made.track) return t.clips.at(0).notes;
        return std::vector<ClipNote>{};
    };
    auto bent = madeNotes();
    REQUIRE(bent.size() == 2);
    REQUIRE(bent[0].expression.size() > 8);
    float widest = 0.0f;
    for (size_t i = 0; i < bent[0].expression.size(); ++i) {
        const auto& e = bent[0].expression[i];
        CHECK(e.kind == NoteExpression::Bend);
        CHECK(e.at >= 0.0);
        CHECK(e.at <= bent[0].length + 1e-9);
        if (i > 0) CHECK(e.at > bent[0].expression[i - 1].at);
        widest = std::max(widest, std::abs(e.value));
    }
    CHECK(widest > 0.35f);
    CHECK(bent[1].expression.empty());
    REQUIRE_MESSAGE(s.clipToMidi(audio, clip, "melody", "", 0.5, made, error), error);
    for (const auto& n : madeNotes()) CHECK(n.expression.empty());
    fs::remove_all(dir);
}

TEST_CASE("a slide between two notes is one bent note when glides are asked for") {
    // 0.4 s on E4, a 0.15 s slide up to F#4, 0.7 s there; then, after a rest, E4 and F#4 played as a step.
    AudioData a = blank(4.0);
    auto line = [&](double at, double slide) {
        const auto start = static_cast<size_t>(at * a.sampleRate);
        const double seconds = 0.4 + slide + 0.7;
        double phase = 0.0;
        for (size_t i = 0; i < static_cast<size_t>(seconds * a.sampleRate); ++i) {
            const double t = static_cast<double>(i) / a.sampleRate;
            const double semis = slide > 0.0 ? 2.0 * std::clamp((t - 0.4) / slide, 0.0, 1.0) : (t < 0.4 ? 0.0 : 2.0);
            phase += kTwoPi * hz(64) * std::pow(2.0, semis / 12.0) / a.sampleRate;
            const double env = std::min(1.0, t / 0.01) * std::min(1.0, (seconds - t) / 0.03);
            a.channels[0][start + i] += static_cast<float>(0.4 * env * (std::sin(phase) + 0.4 * std::sin(2 * phase)));
        }
    };
    line(0.2, 0.15);
    line(2.0, 0.0);
    const auto total = static_cast<int64_t>(a.numFrames());

    // Without glides: the slide is two notes, as before.
    const auto plain = detectMelody(a, 0, total);
    REQUIRE(plain.size() == 4);

    const auto notes = detectMelody(a, 0, total, 0.5, true);
    REQUIRE(notes.size() == 3);
    // The slid pair is one note at the pitch it spends longest on, and its bend starts two semitones below.
    CHECK(notes[0].pitch == 66);
    CHECK(notes[0].start < static_cast<int64_t>(0.3 * 48000));
    CHECK(notes[0].end > static_cast<int64_t>(1.3 * 48000));
    REQUIRE(notes[0].bend.size() >= 3);
    CHECK(notes[0].bend.front().semitones == doctest::Approx(-2.0f).epsilon(0.08));
    CHECK(std::abs(notes[0].bend.back().semitones) < 0.15f);
    for (size_t i = 1; i < notes[0].bend.size(); ++i) CHECK(notes[0].bend[i].semitones >= notes[0].bend[i - 1].semitones - 0.1f);
    // The step stays two notes, each held straight.
    CHECK(notes[1].pitch == 64);
    CHECK(notes[2].pitch == 66);
    CHECK(notes[1].bend.empty());
    CHECK(notes[2].bend.empty());
}

TEST_CASE("an audio clip converts to a MIDI clip in the same place, in one undo step") {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "signalbox-audio-to-midi";
    fs::create_directories(dir);
    AudioData a = blank(2.2);
    // At 120 BPM a quarter is half a second: notes on quarters 1, 2 and 3.
    tone(a, 0.5, 0.4, 62);
    tone(a, 1.0, 0.4, 65);
    tone(a, 1.5, 0.4, 69);
    const std::string melody = (dir / "melody.wav").string();
    REQUIRE(writeWav(melody, a));
    AudioData d = blank(1.2);
    kick(d, 0.0);
    hat(d, 0.25);
    snare(d, 0.5);
    hat(d, 0.75);
    const std::string loop = (dir / "loop.wav").string();
    REQUIRE(writeWav(loop, d));

    Session s;
    s.prepare(48000.0, 256, 0, 2);
    std::string error;
    const std::string audio = s.addTrack("audio");
    const std::string clip = s.addAudioClip(audio, melody, 4.0, error);
    REQUIRE_MESSAGE(!clip.empty(), error);
    const size_t tracksBefore = s.state().tracks.size();

    Session::ClipToMidi made;
    REQUIRE_MESSAGE(s.clipToMidi(audio, clip, "melody", "", 0.5, made, error), error);
    CHECK(made.notes == 3);
    auto st = s.state();
    REQUIRE(st.tracks.size() == tracksBefore + 1);
    const auto* track = &st.tracks.back();
    CHECK(track->id == made.track);
    CHECK(track->kind == "midi");
    REQUIRE(track->clips.size() == 1);
    const auto& mc = track->clips[0];
    CHECK(mc.start == doctest::Approx(4.0));
    CHECK(mc.length == doctest::Approx(4.4).epsilon(0.01));
    REQUIRE(mc.notes.size() == 3);
    const int pitches[3] = {62, 65, 69};
    for (size_t i = 0; i < 3; ++i) {
        CHECK(mc.notes[i].pitch == pitches[i]);
        CHECK(std::abs(mc.notes[i].start - (1.0 + static_cast<double>(i))) < 0.06);
        CHECK(mc.notes[i].length > 0.4);
    }
    // The audio clip stays, and one undo takes the track and the clip away again.
    CHECK(st.tracks[st.tracks.size() - 2].clips.size() == 1);
    REQUIRE(s.undo());
    CHECK(s.state().tracks.size() == tracksBefore);

    // Onto a track of your choice; an audio track is refused.
    const std::string keys = s.addTrack("midi");
    REQUIRE_MESSAGE(s.clipToMidi(audio, clip, "melody", keys, 0.5, made, error), error);
    CHECK(made.track == keys);
    CHECK_FALSE(s.clipToMidi(audio, clip, "melody", audio, 0.5, made, error));
    CHECK_FALSE(s.clipToMidi(audio, clip, "chords", "", 0.5, made, error));
    CHECK_FALSE(s.clipToMidi(audio, "nope", "melody", "", 0.5, made, error));
    CHECK_FALSE(s.clipToMidi(keys, made.clip, "melody", "", 0.5, made, error));  // a MIDI clip has no audio

    // Drums land on a trigger track with the Drum Machine, as kick, hat, snare, hat.
    const std::string drumClip = s.addAudioClip(audio, loop, 16.0, error);
    REQUIRE_MESSAGE(!drumClip.empty(), error);
    REQUIRE_MESSAGE(s.clipToMidi(audio, drumClip, "drums", "", 0.6, made, error), error);
    st = s.state();
    track = &st.tracks.back();
    CHECK(track->kind == "trigger");
    REQUIRE(track->clips.size() == 1);
    REQUIRE(track->clips[0].notes.size() == 4);
    const int hits[4] = {36, 42, 38, 42};
    for (size_t i = 0; i < 4; ++i) {
        CHECK(track->clips[0].notes[i].pitch == hits[i]);
        CHECK(std::abs(track->clips[0].notes[i].start - 0.5 * static_cast<double>(i)) < 0.03);
        CHECK(track->clips[0].notes[i].length <= 0.25);
    }
    fs::remove_all(dir);
}

}
