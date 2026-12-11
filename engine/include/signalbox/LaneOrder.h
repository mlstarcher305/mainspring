// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

// The order of a trigger track's lanes (one row per MIDI note). By default
// the lanes run from the lowest note at the top to the highest. A track can
// keep its own order (project ui JSON "laneOrder": {track: [note, ...]}):
// its notes come in that order, and a lane the saved order doesn't list
// (a pad or trigger added later) goes in by note, before the first listed
// lane with a higher note.

#include <algorithm>
#include <vector>

namespace signalbox {

// The lanes in display order, top to bottom. `lanes` holds each note once;
// notes in `custom` that are not lanes are ignored.
inline std::vector<int> orderLanes(std::vector<int> lanes, const std::vector<int>& custom) {
    std::sort(lanes.begin(), lanes.end());
    lanes.erase(std::unique(lanes.begin(), lanes.end()), lanes.end());
    if (custom.empty()) return lanes;
    std::vector<int> out;
    for (int note : custom)
        if (std::binary_search(lanes.begin(), lanes.end(), note) && std::find(out.begin(), out.end(), note) == out.end())
            out.push_back(note);
    for (int note : lanes) {
        if (std::find(out.begin(), out.end(), note) != out.end()) continue;
        const auto at = std::find_if(out.begin(), out.end(), [note](int n) { return n > note; });
        out.insert(at, note);
    }
    return out;
}

// Moves the lane at row `from` so that it lands at row `to` (both counted in
// the order before the move); returns the new order.
inline std::vector<int> moveLane(std::vector<int> order, int from, int to) {
    const int n = static_cast<int>(order.size());
    if (from < 0 || from >= n) return order;
    to = std::clamp(to, 0, n - 1);
    if (from == to) return order;
    const int note = order[static_cast<size_t>(from)];
    order.erase(order.begin() + from);
    order.insert(order.begin() + to, note);
    return order;
}

// True when `order` is just the notes from low to high (nothing to save).
inline bool isNoteOrder(const std::vector<int>& order) { return std::is_sorted(order.begin(), order.end()); }

}  // namespace signalbox
