// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Pattern text: a MIDI clip written as a line of text in the mini-notation
// live coders use (TidalCycles, Strudel). The text describes one cycle;
// steps share it equally:
//
//   bd*2 [~ sn] hh*4        two kicks, a rest then a snare, four hats
//   c4 e4 <g4 b4>           g4 on one pass, b4 on the next
//   [c4,e4,g4] ~ c4'min7    a stacked chord, a rest, a named chord
//   bd(3,8) hh?             a Euclidean rhythm; a hat that plays half the time
//   bd^ hh^0.4 hh           an accented kick, a soft hat, a hat at the usual velocity
//   hh [bd|sn]              a hat, then a kick or a snare, by chance
//   s1 s3 s5 s8             steps of the key: its first, third and fifth note, and the first an octave up
//   s1' s4' s5'7            the key's own chords on those steps (a triad, a triad, a seventh)
//
// The text is turned into notes when it is set (an edit, like drawing
// them), never while audio runs. See docs/PATTERNS.md for the whole notation.
#pragma once

#include <string>
#include <vector>

#include "signalbox/Clip.h"

namespace signalbox {

struct PatternNotes {
    bool ok = false;
    std::string error;       // what is wrong, in words, when !ok
    int errorAt = 0;         // character of the text it is wrong at
    std::vector<ClipNote> notes;  // over `cycles` cycles, sorted by start
    int cycles = 1;          // cycles until the pattern comes round again (at most kMaxPatternCycles)
};

constexpr int kMaxPatternCycles = 64;
constexpr size_t kMaxPatternText = 2000;
constexpr size_t kMaxPatternNotes = 8192;

// The key that scale steps (s1, s3, s5') are read in: its root (0-11, C = 0)
// and the scale's notes as bits above the root. C major unless told.
struct PatternKey {
    int root = 0;
    uint16_t mask = 0x0AB5;
};

// The notes of `text`, one cycle lasting `cycleQuarters`. `velocity` is given to every note
// that has no ^ mark of its own (bd^ is an accent, bd^0.4 a soft hit).
PatternNotes patternNotes(const std::string& text, double cycleQuarters, float velocity = 0.8f, PatternKey key = {});

}  // namespace signalbox
