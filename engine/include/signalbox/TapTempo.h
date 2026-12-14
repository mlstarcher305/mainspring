// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Tap tempo: a tempo from the times of taps.
#pragma once

#include <algorithm>
#include <cmath>
#include <deque>

namespace signalbox {

// Give it the time of each tap, in seconds from any fixed moment. From the
// second tap on it returns the tempo the taps make, in beats a minute, from
// the last eight taps; a pause of more than two seconds starts over. Returns
// 0 while there is no tempo yet.
class TapTempo {
public:
    double tap(double seconds) {
        if (!taps_.empty() && (seconds - taps_.back() > kPause || seconds <= taps_.back())) taps_.clear();
        taps_.push_back(seconds);
        while (taps_.size() > kKept) taps_.pop_front();
        if (taps_.size() < 2) return 0.0;
        const double beat = (taps_.back() - taps_.front()) / static_cast<double>(taps_.size() - 1);
        // To a tenth of a beat a minute: hands are not steadier than that.
        const double bpm = std::round(600.0 / beat) / 10.0;
        return std::clamp(bpm, 20.0, 400.0);
    }
    void reset() { taps_.clear(); }
    int taps() const { return static_cast<int>(taps_.size()); }

private:
    static constexpr double kPause = 2.0;
    static constexpr size_t kKept = 8;
    std::deque<double> taps_;
};

}  // namespace signalbox
