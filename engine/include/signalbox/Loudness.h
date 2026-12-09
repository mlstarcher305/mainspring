// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>

namespace signalbox {

// Loudness in LUFS as ITU-R BS.1770-4 / EBU R128 measure it: K-weighted,
// momentary (400 ms), short-term (3 s) and integrated (gated, since the
// last reset), plus the highest sample peak.
//
// process() runs on the audio thread and never allocates. The readers can
// be called from any thread. Integrated loudness is kept as a histogram of
// 400 ms block loudness in 0.05 LU steps, so it needs no growing storage
// and is exact to about 0.03 LU.
class Loudness {
public:
    static constexpr float kSilence = -144.0f;  // what the readers return before there is a measurement

    void prepare(double sampleRate);
    // Stereo (or mono when right == left).
    void process(const float* left, const float* right, int numFrames);
    // Starts integrated loudness and the max peak again (from any thread; takes effect on the next block).
    void reset() { resetRequested_.store(true, std::memory_order_release); }

    float momentary() const { return momentary_.load(std::memory_order_relaxed); }
    float shortTerm() const { return shortTerm_.load(std::memory_order_relaxed); }
    float integrated() const;
    float maxMomentary() const { return maxMomentary_.load(std::memory_order_relaxed); }
    float maxPeakDb() const;  // highest sample peak since the reset, dBFS

private:
    struct Biquad {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        double z1 = 0, z2 = 0;
        double run(double x) {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };
    static constexpr int kBins = 1500;  // -70 .. +5 LUFS in 0.05 LU
    static constexpr float kBinLow = -70.0f, kBinStep = 0.05f;
    static constexpr int kHistory = 30;  // 100 ms steps kept: 3 s

    void doReset();

    std::array<Biquad, 2> shelf_{}, highpass_{};
    int stepFrames_ = 4800;  // 100 ms
    int inStep_ = 0;
    double stepEnergy_ = 0.0;  // sum of weighted squares in the current step
    std::array<double, kHistory> steps_{};  // mean square of each 100 ms step, newest at head_
    int head_ = 0, filled_ = 0;
    std::atomic<float> momentary_{kSilence}, shortTerm_{kSilence}, maxMomentary_{kSilence};
    std::atomic<float> maxPeak_{0.0f};
    std::array<std::atomic<uint32_t>, kBins> histogram_{};
    std::atomic<bool> resetRequested_{false};
};

}  // namespace signalbox
