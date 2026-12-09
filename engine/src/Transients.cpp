// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Transients.h"

#include <algorithm>
#include <cmath>

namespace signalbox {

std::vector<int64_t> detectTransients(const AudioData& audio, int64_t from, int64_t to, double sensitivity) {
    std::vector<int64_t> found;
    const auto total = static_cast<int64_t>(audio.numFrames());
    from = std::clamp<int64_t>(from, 0, total);
    to = std::clamp<int64_t>(to, from, total);
    if (audio.channels.empty() || to - from < 2) return found;
    sensitivity = std::clamp(sensitivity, 0.0, 1.0);

    // Energy in 5 ms hops, in dB.
    const auto hop = std::max<int64_t>(16, static_cast<int64_t>(std::lround(audio.sampleRate * 0.005)));
    const auto channels = audio.channels.size();
    auto mono = [&](int64_t i) {
        float v = 0.0f;
        for (const auto& ch : audio.channels) v += ch[static_cast<size_t>(i)];
        return v / static_cast<float>(channels);
    };
    std::vector<double> level;
    for (int64_t a = from; a < to; a += hop) {
        const int64_t b = std::min(a + hop, to);
        double sum = 0.0;
        for (int64_t i = a; i < b; ++i) {
            const double v = mono(i);
            sum += v * v;
        }
        level.push_back(10.0 * std::log10(sum / static_cast<double>(b - a) + 1e-12));
    }

    // A hop is an onset when it rises well above the quiet just before it
    // (the 50 ms history's average) and is loud enough to matter.
    const double rise = 18.0 - 14.0 * sensitivity;   // dB: 18 at 0, 4 at 1
    const double floor = -45.0 - 20.0 * sensitivity;  // dBFS
    const int history = 10;
    const auto minGap = static_cast<int64_t>(audio.sampleRate * 0.05);
    for (size_t k = 0; k < level.size(); ++k) {
        if (level[k] < floor) continue;
        double before = 0.0;
        int count = 0;
        for (size_t j = k >= static_cast<size_t>(history) ? k - history : 0; j < k; ++j, ++count) before += level[j];
        // At the very start there is no history: silence is assumed before it.
        before = count ? before / count : -120.0;
        if (level[k] - before < rise) continue;
        // Place it on the first sample that reaches a quarter of the hop's
        // peak, looking back one hop when the attack began there.
        int64_t a = from + static_cast<int64_t>(k) * hop;
        if (k > 0 && level[k - 1] - before >= rise * 0.3) a -= hop;
        const int64_t b = std::min(from + static_cast<int64_t>(k + 1) * hop, to);
        float peak = 0.0f;
        for (int64_t i = a; i < b; ++i) peak = std::max(peak, std::abs(mono(i)));
        int64_t at = a;
        for (int64_t i = a; i < b; ++i)
            if (std::abs(mono(i)) >= peak * 0.25f) {
                at = i;
                break;
            }
        if (!found.empty() && at - found.back() < minGap) continue;
        found.push_back(at);
    }
    return found;
}

float peakLevel(const AudioData& audio, int64_t from, int64_t to) {
    const auto total = static_cast<int64_t>(audio.numFrames());
    from = std::clamp<int64_t>(from, 0, total);
    to = std::clamp<int64_t>(to, from, total);
    float peak = 0.0f;
    for (const auto& ch : audio.channels)
        for (int64_t i = from; i < to; ++i) peak = std::max(peak, std::abs(ch[static_cast<size_t>(i)]));
    return peak;
}

}  // namespace signalbox
