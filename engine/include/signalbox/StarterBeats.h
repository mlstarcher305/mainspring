// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Stock one-bar drum beats, written as pattern text (PatternText.h,
// docs/PATTERNS.md) on the General MIDI drum notes, so they play on any kit
// and can be changed in the piano roll's pattern row. Content, not code: add
// a line to add a beat.
#pragma once

namespace signalbox {

struct StarterBeat {
    const char* name;
    const char* pattern;  // one cycle is one bar
    bool fill = false;    // a bar that leads into the next section, not one to loop
};

inline constexpr StarterBeat kStarterBeats[] = {
    {"Four on the floor", "bd*4, [~ hh]*4, ~ cp ~ cp"},
    {"Backbeat", "bd ~ [bd bd] ~, ~ sn ~ sn, hh*8"},
    {"Half-time", "bd ~ ~ ~ ~ ~ bd ~, ~ ~ sn ~, hh*8"},
    {"Boom bap", "bd ~ ~ bd ~ ~ bd ~, ~ sn ~ sn, hh*8"},
    {"Shuffle", "bd ~ bd ~, ~ sn ~ sn, [hh ~ hh]*4"},
    {"Breakbeat", "bd ~ ~ bd ~ ~ ~ ~ ~ ~ bd ~ ~ ~ ~ ~, ~ ~ ~ ~ sn ~ ~ ~ ~ ~ ~ ~ sn ~ ~ ~, hh*8"},
    {"Trap", "bd ~ ~ ~ ~ ~ ~ bd ~ ~ bd ~ ~ ~ ~ ~, ~ ~ cp ~, hh*16"},
    {"Bossa nova", "bd ~ ~ bd bd ~ ~ bd, rim ~ ~ rim ~ ~ rim ~ ~ ~ rim ~ ~ rim ~ ~, hh*8"},
    {"One drop", "~ ~ [bd,rim] ~, [~ hh]*4"},
    {"Disco", "bd*4, ~ sn ~ sn, [hh oh]*4"},
    {"Dembow", "bd*4, ~ ~ ~ sn ~ ~ sn ~ ~ ~ ~ sn ~ ~ sn ~"},
    {"Motown", "bd ~ [~ bd] ~, sn*4, tamb*8"},
    {"Two-step", "bd ~ ~ ~ ~ ~ ~ ~ ~ ~ bd ~ ~ ~ ~ ~, ~ sn ~ sn, [hh hh oh hh]*2"},
    {"Twelve-eight", "bd ~ ~ sn ~ ~ bd ~ ~ sn ~ ~, hh*12"},
    {"Ride swing", "bd ~ ~ ~, ~ ph ~ ph, rd [rd ~ rd] rd [rd ~ rd]"},
    {"Fill: snare roll", "bd ~ ~ ~, hh*4 ~ ~, ~ ~ sn*4 sn*8", true},
    {"Fill: tom run", "bd ~ ~ ~, hh*4 ~ ~, ~ ~ [ht ht mt mt] [lt lt lt lt]", true},
    {"Fill: build-up", "bd*4, sn*2 sn*4 sn*8 sn*8", true},
    {"Fill: last beat", "bd ~ [bd bd] ~, ~ sn ~ [sn sn sn sn], hh*6 ~ ~", true},
};

}  // namespace signalbox
