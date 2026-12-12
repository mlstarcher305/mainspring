// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <complex>
#include <cstdint>
#include <vector>

namespace signalbox {

// A spectrum analyzer's tap. The audio thread only copies the newest samples
// into a ring (mono: the mean of left and right); whoever wants to look does
// the Fourier transform on their own thread, so a meter nobody watches costs
// a copy and nothing more.
class Spectrum {
public:
    static constexpr int kSize = 4096;     // samples in one picture (85 ms at 48 kHz)
    static constexpr float kFloor = -120.0f;  // dB shown for nothing at all

    void prepare(double sampleRate) { sampleRate_.store(sampleRate, std::memory_order_relaxed); }
    // Audio thread. Mono when right is null or the same as left.
    void process(const float* left, const float* right, int numFrames);

    double sampleRate() const { return sampleRate_.load(std::memory_order_relaxed); }

    // Any other thread. `bands` levels in dBFS (a full-scale sine reads 0),
    // spaced evenly in pitch from `low` to `high` Hz; each is the strongest
    // frequency inside it. Returns the centre frequency of each band too.
    struct Bands {
        std::vector<float> frequencies;
        std::vector<float> levels;
    };
    Bands read(int bands, double low = 20.0, double high = 20000.0) const;

private:
    std::array<std::atomic<float>, kSize> ring_{};
    std::atomic<uint32_t> head_{0};  // samples written so far
    std::atomic<double> sampleRate_{48000.0};
};

// In-place radix-2 Fourier transform; the size must be a power of two.
void fft(std::vector<std::complex<float>>& data);

// The band levels of `samples` (kSize of them, oldest first), as Spectrum::read gives them.
Spectrum::Bands spectrumBands(const std::vector<float>& samples, double sampleRate, int bands, double low, double high);

}  // namespace signalbox
