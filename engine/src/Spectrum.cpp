// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Spectrum.h"

#include <algorithm>
#include <cmath>

namespace signalbox {

namespace {
constexpr double kPi = 3.14159265358979323846;
}

void Spectrum::process(const float* left, const float* right, int numFrames) {
    if (!left || numFrames <= 0) return;
    uint32_t head = head_.load(std::memory_order_relaxed);
    const bool mono = !right || right == left;
    for (int i = 0; i < numFrames; ++i) {
        const float v = mono ? left[i] : 0.5f * (left[i] + right[i]);
        ring_[head % kSize].store(v, std::memory_order_relaxed);
        ++head;
    }
    head_.store(head, std::memory_order_release);
}

void fft(std::vector<std::complex<float>>& a) {
    const size_t n = a.size();
    if (n < 2 || (n & (n - 1)) != 0) return;
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double angle = -2.0 * kPi / static_cast<double>(len);
        const std::complex<float> step(static_cast<float>(std::cos(angle)), static_cast<float>(std::sin(angle)));
        for (size_t i = 0; i < n; i += len) {
            std::complex<float> w(1.0f, 0.0f);
            for (size_t k = 0; k < len / 2; ++k) {
                const auto u = a[i + k];
                const auto v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= step;
            }
        }
    }
}

Spectrum::Bands spectrumBands(const std::vector<float>& samples, double sampleRate, int bands, double low, double high) {
    Spectrum::Bands out;
    bands = std::clamp(bands, 1, 512);
    const size_t n = static_cast<size_t>(Spectrum::kSize);
    if (samples.size() != n || !(sampleRate > 0.0)) {
        out.frequencies.assign(static_cast<size_t>(bands), 0.0f);
        out.levels.assign(static_cast<size_t>(bands), Spectrum::kFloor);
        return out;
    }
    high = std::min(high, sampleRate * 0.5);
    low = std::clamp(low, 1.0, high * 0.5);
    std::vector<std::complex<float>> data(n);
    for (size_t i = 0; i < n; ++i) {
        // Hann window; its gain of a half is made up below.
        const float w = static_cast<float>(0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(n)));
        data[i] = {samples[i] * w, 0.0f};
    }
    fft(data);
    const float scale = 4.0f / static_cast<float>(n);  // a full-scale sine comes out as 1
    std::vector<float> mag(n / 2);
    for (size_t i = 0; i < n / 2; ++i) mag[i] = std::abs(data[i]) * scale;
    const double binHz = sampleRate / static_cast<double>(n);
    const double ratio = std::pow(high / low, 1.0 / bands);
    for (int b = 0; b < bands; ++b) {
        const double f0 = low * std::pow(ratio, b), f1 = f0 * ratio;
        const double centre = std::sqrt(f0 * f1);
        const double b0 = f0 / binHz, b1 = f1 / binHz;
        float level = 0.0f;
        const auto first = static_cast<size_t>(std::ceil(b0)), last = static_cast<size_t>(std::floor(b1));
        if (first <= last) {
            for (size_t k = first; k <= last && k < mag.size(); ++k) level = std::max(level, mag[k]);
        } else {
            // Narrower than a bin (the low end): between the two bins around its centre.
            const double pos = centre / binHz;
            const auto k = std::min(static_cast<size_t>(pos), mag.size() - 2);
            const auto frac = static_cast<float>(std::clamp(pos - static_cast<double>(k), 0.0, 1.0));
            level = mag[k] + (mag[k + 1] - mag[k]) * frac;
        }
        out.frequencies.push_back(static_cast<float>(centre));
        out.levels.push_back(level > 1e-6f ? std::max(Spectrum::kFloor, 20.0f * std::log10(level)) : Spectrum::kFloor);
    }
    return out;
}

Spectrum::Bands Spectrum::read(int bands, double low, double high) const {
    std::vector<float> samples(static_cast<size_t>(kSize));
    const uint32_t head = head_.load(std::memory_order_acquire);
    for (uint32_t i = 0; i < static_cast<uint32_t>(kSize); ++i)
        samples[i] = ring_[(head + i) % kSize].load(std::memory_order_relaxed);
    return spectrumBands(samples, sampleRate(), bands, low, high);
}

}  // namespace signalbox
