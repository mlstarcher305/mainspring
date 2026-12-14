// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <vector>

namespace signalbox::app {

// The rows a mixer strip needs above and below its meter. Strips standing
// side by side all take the largest count of each, and a strip with fewer
// leaves the extra rows empty, so the pan, meter, volume, mute/solo and
// output sit at the same height on every strip and the meter never changes
// size because a neighbour grew. Plain data, so it can be tested without a window.
struct StripRows {
    int input = 0;       // 1 when the strip shows an input picker (tracks); a sum group's loudness badge shares this row
    int instrument = 0;  // 1 when the strip shows an instrument slot (MIDI tracks)
    int effects = 0;     // loaded insert slots, one row each ("+ effect" adds one more)
    int pan = 0;         // 1 when the strip has a pan slider (a full-width row of its own)
    int knobRows = 0;    // pinned knobs, two to a row
    int toggleRows = 0;  // mute, solo and pinned switches, three to a row
    int volume = 0;      // 1 when the strip has a main volume number
    int loudness = 0;    // 1 for a sum group's loudness badge (in the input row)
    int latency = 0;     // 1 when the strip shows its latency
    bool operator==(const StripRows&) const = default;
};

// One row at the top of every strip: a track's input, or a sum group's loudness.
inline bool hasTopRow(const StripRows& shared) { return shared.input > 0 || shared.loudness > 0; }

// The shared layout for a set of strips: the most any strip needs of each.
inline StripRows alignRows(const std::vector<StripRows>& strips) {
    StripRows out;
    for (const auto& s : strips) {
        out.input = std::max(out.input, s.input);
        out.instrument = std::max(out.instrument, s.instrument);
        out.effects = std::max(out.effects, s.effects);
        out.pan = std::max(out.pan, s.pan);
        out.knobRows = std::max(out.knobRows, s.knobRows);
        out.toggleRows = std::max(out.toggleRows, s.toggleRows);
        out.volume = std::max(out.volume, s.volume);
        out.loudness = std::max(out.loudness, s.loudness);
        out.latency = std::max(out.latency, s.latency);
    }
    return out;
}

// Effect rows every strip shows: the longest chain, but no more than `room`
// (a strip with a longer chain than fits shows "N more..." instead).
inline int sharedEffectRows(const StripRows& shared, int room) {
    return std::clamp(shared.effects, 0, std::max(0, room));
}

}  // namespace signalbox::app
