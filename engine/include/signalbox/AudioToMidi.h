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
};

// The notes of a single melodic line (a voice, a bass, a lead) in source
// frames [from, to) of `audio`: one note at a time, from about 40 Hz to
// 1500 Hz. Chords and drums give nonsense; use detectDrumHits for drums.
// `sensitivity` 0 (clear, loud notes only) .. 1 (quiet and breathy ones too).
// A pure function: the same audio always gives the same notes.
std::vector<HeardNote> detectMelody(const AudioData& audio, int64_t from, int64_t to, double sensitivity = 0.5);

// Drum hits in frames [from, to): each transient becomes a short note on the
// General MIDI kick (36), snare (38) or closed hi-hat (42), chosen by where
// the hit's energy sits (low, middle, high).
std::vector<HeardNote> detectDrumHits(const AudioData& audio, int64_t from, int64_t to, double sensitivity = 0.5);

}  // namespace signalbox
