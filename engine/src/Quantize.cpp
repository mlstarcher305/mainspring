// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Quantize.h"

#include <algorithm>
#include <cmath>

namespace signalbox {

double quantizeTarget(double q, const QuantizeOptions& o) {
    if (!(o.grid > 0.0)) return q;
    const double x = (q - o.origin) / o.grid;
    const double swing = std::clamp(o.swing, 0.0, Groove::kMaxSwing);
    if (swing <= 0.0) return std::round(x) * o.grid + o.origin;
    // With swing the odd lines sit late, so the nearest line is found among
    // the neighbours and not by rounding.
    const double base = std::floor(x);
    double best = 0.0, bestDistance = 1e300;
    for (double k = base - 1.0; k <= base + 2.0; k += 1.0) {
        const bool odd = std::fmod(std::fabs(k), 2.0) > 0.5;
        const double line = k + (odd ? swing : 0.0);
        const double d = std::fabs(line - x);
        if (d < bestDistance) {
            bestDistance = d;
            best = line;
        }
    }
    return best * o.grid + o.origin;
}

int quantizeNotes(std::vector<ClipNote>& notes, const QuantizeOptions& o, const std::vector<int>& which) {
    if (!(o.grid > 0.0)) return 0;
    const double strength = std::clamp(o.strength, 0.0, 1.0);
    int changed = 0;
    auto one = [&](ClipNote& n) {
        const double start0 = n.start, length0 = n.length;
        const double end = n.start + n.length;
        n.start = std::max(0.0, n.start + (quantizeTarget(n.start, o) - n.start) * strength);
        if (o.ends) {
            const double newEnd = end + (quantizeTarget(end, o) - end) * strength;
            n.length = std::max(strength >= 1.0 ? o.grid : std::min(length0, o.grid), newEnd - n.start);
        }
        if (std::fabs(n.start - start0) > 1e-9 || std::fabs(n.length - length0) > 1e-9) ++changed;
    };
    if (which.empty()) {
        for (auto& n : notes) one(n);
    } else {
        std::vector<int> unique = which;
        std::sort(unique.begin(), unique.end());
        unique.erase(std::unique(unique.begin(), unique.end()), unique.end());
        for (int i : unique)
            if (i >= 0 && i < static_cast<int>(notes.size())) one(notes[static_cast<size_t>(i)]);
    }
    return changed;
}

}  // namespace signalbox
