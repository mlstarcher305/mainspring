// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Stock one-bar drum beats, written as pattern text (PatternText.h,
// docs/PATTERNS.md) on the General MIDI drum notes, so they play on any kit
// and can be changed in the piano roll's pattern row. Content, not code: add
// a line to add a beat.
#pragma once

#include <string>

namespace signalbox {

struct StarterBeat {
    const char* name;
    const char* pattern;  // one cycle is one bar
    bool fill = false;    // a bar that leads into the next section, not one to loop
    int beats = 4;        // what the bar is counted in: 4, 3 (a bar of 3/4), 5 (5/4), 6 (6/8), 7 (7/8) or 12 (12/8)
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
    {"Twelve-eight", "bd ~ ~ sn ~ ~ bd ~ ~ sn ~ ~, hh*12", false, 12},
    {"Ride swing", "bd ~ ~ ~, ~ ph ~ ph, rd [rd ~ rd] rd [rd ~ rd]"},
    {"Funk", "bd ~ ~ bd ~ ~ bd ~ ~ ~ bd ~ ~ bd ~ ~, ~ sn ~ sn, hh*16"},
    {"Waltz", "bd ~ ~, ~ rim rim, hh*3", false, 3},  // three beats to the bar: for a clock in 3/4
    {"Six eight", "bd ~ ~ sd ~ ~, hh*6", false, 6},  // six eighths to the bar: for a clock in 6/8
    {"Slow blues", "bd ~ ~ sd ~ ~ bd ~ bd sd ~ ~, hh*12", false, 12},  // twelve eighths to the bar: for a clock in 12/8
    {"Five four", "bd ~ sn ~ sn ~ bd ~ sn ~, hh*10", false, 5},  // three beats and two: for a clock in 5/4
    {"Seven eight", "bd ~ sn ~ bd ~ sn, hh*7", false, 7},  // two, two and three eighths: for a clock in 7/8
    {"Fill: snare roll", "bd ~ ~ ~, hh*4 ~ ~, ~ ~ sn*4 sn*8", true},
    {"Fill: tom run", "bd ~ ~ ~, hh*4 ~ ~, ~ ~ [ht ht mt mt] [lt lt lt lt]", true},
    {"Fill: build-up", "bd*4, sn*2 sn*4 sn*8 sn*8", true},
    {"Fill: last beat", "bd ~ [bd bd] ~, ~ sn ~ [sn sn sn sn], hh*6 ~ ~", true},
};

// Whether a stock beat is counted the way a bar in this meter is: the beat in
// three for 3/4, the one in five for 5/4, the ones in six, seven and twelve
// eighths for 6/8, 7/8 and 12/8, and the beats in four for every other bar. A fill fits any bar (see fillForMeter).
inline bool beatFitsMeter(const StarterBeat& beat, int numerator, int denominator) {
    if (beat.fill) return true;
    const bool three = numerator * 4 == denominator * 3;  // a bar three quarters long
    const bool twelve = numerator == 12 && denominator == 8;
    const bool five = numerator == 5 && denominator == 4;
    if (beat.beats == 3) return numerator == 3 && denominator == 4;
    if (beat.beats == 5) return five;
    const bool seven = numerator == 7 && denominator == 8;
    if (beat.beats == 7) return seven;
    if (beat.beats == 6) return numerator == 6 && denominator == 8;
    if (beat.beats == 12) return twelve;
    return !three && !twelve && !five && !seven;
}

// The fills again for the bars that are not in four, in the order of the
// fills above: a four-beat fill squeezed into a bar of three or stretched
// over one of twelve eighths lands off the beat.
struct MeterFills {
    int numerator, denominator;
    const char* patterns[4];
};

inline constexpr MeterFills kMeterFills[] = {
    {3, 4,
     {"bd ~ ~, hh*2 ~ ~, ~ sn*2 sn*4", "bd ~ ~, hh*2 ~ ~, ~ [ht mt] [lt lt]", "bd*3, sn*2 sn*4 sn*8",
      "bd ~ ~, ~ rim [sn sn sn sn], hh*2 hh*2 ~"}},
    {5, 4,
     {"bd ~ ~ ~ ~, hh*2 hh*2 hh*2 ~ ~, ~ ~ ~ sn*4 sn*8", "bd ~ ~ ~ ~, hh*2 hh*2 hh*2 ~ ~, ~ ~ ~ [ht ht mt mt] [lt lt lt lt]",
      "bd*5, sn*2 sn*2 sn*4 sn*8 sn*8", "bd ~ sn ~ sn ~ bd ~ ~ ~, hh hh hh hh ~, ~ ~ ~ ~ [sn sn sn sn]"}},
    {6, 8,
     {"bd ~ ~ ~ ~ ~, hh hh hh ~ ~ ~, ~ ~ ~ sn sn sn*2", "bd ~ ~ ~ ~ ~, hh hh hh ~ ~ ~, ~ ~ ~ ht mt lt", "bd ~ ~ bd ~ ~, sn ~ sn sn sn sn*2",
      "bd ~ ~ sd ~ ~, hh hh hh hh ~ ~, ~ ~ ~ ~ sn sn*2"}},
    {7, 8,
     {"bd ~ ~ ~ ~ ~ ~, hh hh hh hh ~ ~ ~, ~ ~ ~ ~ sn sn*2 sn*2", "bd ~ ~ ~ ~ ~ ~, hh hh hh hh ~ ~ ~, ~ ~ ~ ~ ht mt lt",
      "bd ~ bd ~ bd ~ ~, sn ~ sn ~ sn sn*2 sn*2", "bd ~ sn ~ bd ~ ~, hh hh hh hh ~ ~ ~, ~ ~ ~ ~ ~ sn sn*2"}},
    {12, 8,
     {"bd ~ ~ sd ~ ~ ~ ~ ~ ~ ~ ~, hh*6 ~, ~ ~ ~ ~ ~ ~ sn sn sn sn*2 sn*2 sn*2", "bd ~ ~ sd ~ ~ ~ ~ ~ ~ ~ ~, hh*6 ~, ~ ~ ~ ~ ~ ~ ht ht mt mt lt lt",
      "bd ~ ~ bd ~ ~ bd ~ ~ bd ~ ~, sn ~ ~ sn ~ sn sn sn sn sn*2 sn*2 sn*2",
      "bd ~ ~ sd ~ ~ bd ~ bd ~ ~ ~, hh hh hh hh hh hh hh hh hh ~ ~ ~, ~ ~ ~ ~ ~ ~ ~ ~ ~ sn sn sn"}},
};

// The pattern of stock fill number `fill` (counted among the fills above)
// for a bar in this meter: the one written for the meter when there is
// one, else the stock fill. Empty for a number past the last fill.
inline std::string fillForMeter(int fill, int numerator, int denominator) {
    if (fill < 0) return {};
    if (fill < 4)
        for (const auto& m : kMeterFills)
            if (m.numerator == numerator && m.denominator == denominator) return m.patterns[fill];
    int n = 0;
    for (const auto& beat : kStarterBeats)
        if (beat.fill && n++ == fill) return beat.pattern;
    return {};
}

// A beat that plays `fill` in place of itself every `every`th bar (2 to 16):
// "<[beat] [beat] [beat] [fill]>", one of the turns each cycle. Both are
// pattern text of one bar.
inline std::string beatWithFill(const std::string& beat, const std::string& fill, int every) {
    if (every < 2) every = 2;
    if (every > 16) every = 16;
    std::string text = "<";
    for (int i = 1; i < every; ++i) text += "[" + beat + "] ";
    return text + "[" + fill + "]>";
}

// Text that beatWithFill made, taken apart: the beat, the fill and how often.
// `every` is 0, and `beat` the text as it is, for text of any other shape.
struct BeatAndFill {
    std::string beat, fill;
    int every = 0;
};

inline BeatAndFill beatAndFill(const std::string& text) {
    BeatAndFill plain{text, {}, 0};
    if (text.size() < 6 || text.compare(0, 2, "<[") != 0 || text.compare(text.size() - 2, 2, "]>") != 0) return plain;
    int depth = 0;
    std::string beat;
    for (size_t i = 1; i < text.size() && beat.empty(); ++i) {
        if (text[i] == '[') ++depth;
        if (text[i] == ']' && --depth == 0) beat = text.substr(2, i - 2);
    }
    // Only the shape beatWithFill writes: the same beat one or more times, then one more group.
    std::string lead = "<";
    for (int every = 2; every <= 16 && !beat.empty(); ++every) {
        lead += "[" + beat + "] ";
        if (text.compare(0, lead.size() + 1, lead + "[") != 0) break;
        depth = 0;
        for (size_t i = lead.size(); i < text.size(); ++i) {
            if (text[i] == '[') ++depth;
            if (text[i] == ']' && --depth == 0) {
                if (i + 2 == text.size()) return {beat, text.substr(lead.size() + 1, i - lead.size() - 1), every};
                break;
            }
        }
    }
    return plain;
}

// The beat inside text that beatWithFill made; any other text comes back as it is.
inline std::string beatWithoutFill(const std::string& text) { return beatAndFill(text).beat; }

}  // namespace signalbox
