// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Loudness.h"

#include <algorithm>
#include <cmath>

namespace signalbox {

namespace {

constexpr double kPi = 3.14159265358979323846;

// Loudness of a mean square (sum over channels, weights 1).
float lufs(double meanSquare) {
    if (meanSquare <= 1e-15) return Loudness::kSilence;
    return static_cast<float>(-0.691 + 10.0 * std::log10(meanSquare));
}

}  // namespace

void Loudness::prepare(double sampleRate) {
    // The two K-weighting stages, designed for any sample rate from their
    // analogue prototypes (the BS.1770 coefficients at 48 kHz come out exactly).
    const double fs = sampleRate;
    {
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        const double K = std::tan(kPi * f0 / fs);
        const double Vh = std::pow(10.0, G / 20.0);
        const double Vb = std::pow(Vh, 0.4996667741545416);
        const double a0 = 1.0 + K / Q + K * K;
        Biquad b;
        b.b0 = (Vh + Vb * K / Q + K * K) / a0;
        b.b1 = 2.0 * (K * K - Vh) / a0;
        b.b2 = (Vh - Vb * K / Q + K * K) / a0;
        b.a1 = 2.0 * (K * K - 1.0) / a0;
        b.a2 = (1.0 - K / Q + K * K) / a0;
        shelf_ = {b, b};
    }
    {
        const double f0 = 38.13547087602444, Q = 0.5003270373238773;
        const double K = std::tan(kPi * f0 / fs);
        const double a0 = 1.0 + K / Q + K * K;
        Biquad b;
        b.b0 = 1.0;
        b.b1 = -2.0;
        b.b2 = 1.0;
        b.a1 = 2.0 * (K * K - 1.0) / a0;
        b.a2 = (1.0 - K / Q + K * K) / a0;
        highpass_ = {b, b};
    }
    stepFrames_ = std::max(1, static_cast<int>(std::lround(sampleRate * 0.1)));
    doReset();
}

void Loudness::doReset() {
    for (auto& b : shelf_) b.z1 = b.z2 = 0;
    for (auto& b : highpass_) b.z1 = b.z2 = 0;
    inStep_ = 0;
    stepEnergy_ = 0.0;
    steps_.fill(0.0);
    head_ = filled_ = 0;
    momentary_.store(kSilence, std::memory_order_relaxed);
    shortTerm_.store(kSilence, std::memory_order_relaxed);
    maxMomentary_.store(kSilence, std::memory_order_relaxed);
    maxPeak_.store(0.0f, std::memory_order_relaxed);
    for (auto& h : histogram_) h.store(0, std::memory_order_relaxed);
}

void Loudness::process(const float* left, const float* right, int numFrames) {
    if (resetRequested_.exchange(false, std::memory_order_acq_rel)) doReset();
    const bool mono = right == left || right == nullptr;
    float peak = maxPeak_.load(std::memory_order_relaxed);
    for (int i = 0; i < numFrames; ++i) {
        const double l = highpass_[0].run(shelf_[0].run(left[i]));
        double e = l * l;
        peak = std::max(peak, std::abs(left[i]));
        if (!mono) {
            const double r = highpass_[1].run(shelf_[1].run(right[i]));
            e += r * r;
            peak = std::max(peak, std::abs(right[i]));
        }
        stepEnergy_ += e;
        if (++inStep_ < stepFrames_) continue;

        // A 100 ms step is done: update the 400 ms and 3 s windows.
        head_ = (head_ + 1) % kHistory;
        steps_[static_cast<size_t>(head_)] = stepEnergy_ / static_cast<double>(stepFrames_);
        filled_ = std::min(filled_ + 1, kHistory);
        stepEnergy_ = 0.0;
        inStep_ = 0;
        auto meanOf = [&](int n) {
            double sum = 0.0;
            for (int k = 0; k < n; ++k) sum += steps_[static_cast<size_t>((head_ - k + kHistory) % kHistory)];
            return sum / static_cast<double>(n);
        };
        if (filled_ >= 4) {
            const float m = lufs(meanOf(4));
            momentary_.store(m, std::memory_order_relaxed);
            if (m > maxMomentary_.load(std::memory_order_relaxed)) maxMomentary_.store(m, std::memory_order_relaxed);
            // Gating blocks (400 ms, 75 % overlap): one per step. Absolute gate -70 LUFS.
            if (m > kBinLow) {
                const int bin = std::clamp(static_cast<int>((m - kBinLow) / kBinStep), 0, kBins - 1);
                histogram_[static_cast<size_t>(bin)].fetch_add(1, std::memory_order_relaxed);
            }
        }
        if (filled_ >= kHistory) shortTerm_.store(lufs(meanOf(kHistory)), std::memory_order_relaxed);
    }
    maxPeak_.store(peak, std::memory_order_relaxed);
}

float Loudness::integrated() const {
    // Mean energy of the blocks above the absolute gate, then of those
    // above the relative gate 10 LU under that.
    std::array<uint32_t, kBins> counts{};
    for (int i = 0; i < kBins; ++i) counts[static_cast<size_t>(i)] = histogram_[static_cast<size_t>(i)].load(std::memory_order_relaxed);
    auto energyOf = [](int bin) {
        const double l = kBinLow + (static_cast<double>(bin) + 0.5) * kBinStep;
        return std::pow(10.0, (l + 0.691) / 10.0);
    };
    double sum = 0.0, n = 0.0;
    for (int i = 0; i < kBins; ++i)
        if (counts[static_cast<size_t>(i)]) {
            sum += counts[static_cast<size_t>(i)] * energyOf(i);
            n += counts[static_cast<size_t>(i)];
        }
    if (n == 0.0) return kSilence;
    const double gate = lufs(sum / n) - 10.0;
    sum = n = 0.0;
    for (int i = 0; i < kBins; ++i) {
        const double l = kBinLow + (static_cast<double>(i) + 0.5) * kBinStep;
        if (counts[static_cast<size_t>(i)] && l > gate) {
            sum += counts[static_cast<size_t>(i)] * energyOf(i);
            n += counts[static_cast<size_t>(i)];
        }
    }
    return n == 0.0 ? kSilence : lufs(sum / n);
}

float Loudness::maxPeakDb() const {
    const float p = maxPeak_.load(std::memory_order_relaxed);
    return p <= 0.0f ? kSilence : 20.0f * std::log10(p);
}

}  // namespace signalbox
