// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstdint>
#include <vector>

#include "signalbox/Wav.h"

namespace signalbox {

// A note heard in audio: source frames [start, end), a MIDI pitch and how
// loud it was next to the loudest note found (0..1).
struct HeardNote {
    int64_t start = 0;
    int64_t end = 0;
    int pitch = 60;
    float velocity = 0.8f;
    // How the pitch moved inside the note (vibrato, a scoop, drift): source frames and semitones away from
    // `pitch`, thinned to the points that matter. Empty when it stayed within a tenth of a semitone.
    // Filled by detectMelody only.
    struct Bend {
        int64_t frame = 0;
        float semitones = 0.0f;
    };
    std::vector<Bend> bend;
};

// The notes of a single melodic line (a voice, a bass, a lead) in source
// frames [from, to) of `audio`: one note at a time, from about 40 Hz to
// 1500 Hz. Chords and drums give nonsense; use detectDrumHits for drums.
// `sensitivity` 0 (clear, loud notes only) .. 1 (quiet and breathy ones too).
// A pure function: the same audio always gives the same notes.
// With `glides`, two notes joined by a slide (the pitch travels between them for a twentieth of a second or
// more, with no silence and up to an octave) come out as one note, at the pitch it spends longest on, whose
// bend makes the journey: a bent string, a scoop, portamento.
std::vector<HeardNote> detectMelody(const AudioData& audio, int64_t from, int64_t to, double sensitivity = 0.5, bool glides = false);

// One pitch estimate (the YIN method) from mono samples x[0 .. window + tauMax):
// the period in samples, searched between tauMin and tauMax, and how unsure it
// is (0 a clean tone .. 1 noise). `scratch` is working room; give it tauMax + 1
// of capacity beforehand and nothing is allocated here.
float pitchPeriod(const float* x, int window, int tauMin, int tauMax, std::vector<float>& scratch, float& unsure);

// Drum hits in frames [from, to): each transient becomes a short note on the
// General MIDI kick (36), snare (38) or closed hi-hat (42), chosen by where
// the hit's energy sits (low, middle, high).
// A hit that rings at a clear pitch with no rattle above it is a tom: low (45),
// mid (47) or high (50) by that pitch.
std::vector<HeardNote> detectDrumHits(const AudioData& audio, int64_t from, int64_t to, double sensitivity = 0.5);

}  // namespace signalbox
