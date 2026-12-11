// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace signalbox {

// A full loudness meter for one stereo signal (the mix, or a group):
//
//   - loudness in LUFS as ITU-R BS.1770-4 / EBU R128 measure it: K-weighted,
//     momentary (400 ms), short-term (3 s) and integrated (gated, since the
//     last reset), and the loudness range (LRA, EBU Tech 3342);
//   - true peak (dBTP): 4x oversampled below 96 kHz, 2x below 192 kHz, as
//     BS.1770-4 Annex 2 describes, and the highest sample peak;
//   - phase correlation (-1..1), stereo width and left/right balance over
//     the last 400 ms.
//
// process() runs on the audio thread and never allocates. The readers can
// be called from any thread. Integrated loudness and loudness range are kept
// as histograms of 400 ms and 3 s loudness in 0.05 LU steps, so they need no
// growing storage and are exact to about 0.03 LU.
class Loudness {
public:
    static constexpr float kSilence = -144.0f;  // what the readers return before there is a measurement

    void prepare(double sampleRate);
    // Stereo (or mono when right == left or null).
    void process(const float* left, const float* right, int numFrames);
    // Starts integrated loudness, loudness range and the maxima again (from
    // any thread; takes effect on the next block).
    void reset() { resetRequested_.store(true, std::memory_order_release); }

    float momentary() const { return momentary_.load(std::memory_order_relaxed); }
    float shortTerm() const { return shortTerm_.load(std::memory_order_relaxed); }
    float integrated() const;
    float range() const;  // loudness range, LU (0 until there are enough short-term values)
    float maxMomentary() const { return maxMomentary_.load(std::memory_order_relaxed); }
    float maxShortTerm() const { return maxShortTerm_.load(std::memory_order_relaxed); }
    float maxPeakDb() const;      // highest sample peak since the reset, dBFS
    float maxTruePeakDb() const;  // highest true peak since the reset, dBTP
    float truePeakDb() const;     // true peak now (held, falling about 20 dB a second), dBTP
    // Over the last 400 ms: +1 the same on both sides, 0 unrelated, -1 opposite.
    // 0 when silent.
    float correlation() const { return correlation_.load(std::memory_order_relaxed); }
    // Share of the energy that is side (L-R) rather than mid (L+R): 0 mono,
    // 0.5 fully unrelated sides, 1 opposite phase.
    float width() const { return width_.load(std::memory_order_relaxed); }
    // Left minus right level, dB (positive: louder on the left).
    float balance() const { return balance_.load(std::memory_order_relaxed); }
    // How many times the input was oversampled for true peak (1, 2 or 4).
    int oversampling() const { return os_; }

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
    static constexpr int kTaps = 12;     // true-peak interpolator taps per phase

    void doReset();
    float truePeakOf(int channel, float x);

    std::array<Biquad, 2> shelf_{}, highpass_{};
    int stepFrames_ = 4800;  // 100 ms
    int inStep_ = 0;
    double stepEnergy_ = 0.0;  // sum of weighted squares in the current step
    double stepLL_ = 0.0, stepRR_ = 0.0, stepLR_ = 0.0;  // unweighted, for correlation
    std::array<double, kHistory> steps_{};  // mean square of each 100 ms step, newest at head_
    std::array<std::array<double, 3>, 4> stereoSteps_{};  // LL, RR, LR of the last 4 steps
    int head_ = 0, filled_ = 0;

    // True peak: a polyphase interpolator; coefs_[p * kTaps + j] is phase p's
    // tap for history_[c][pos_ + j] (oldest first).
    int os_ = 4;
    std::vector<float> coefs_;
    std::array<std::array<float, 2 * kTaps>, 2> history_{};
    int pos_ = 0;
    float peakFall_ = 0.9f;  // per 100 ms step
    float heldTruePeak_ = 0.0f, stepTruePeak_ = 0.0f;  // the falling true peak, and this step's

    std::atomic<float> momentary_{kSilence}, shortTerm_{kSilence}, maxMomentary_{kSilence}, maxShortTerm_{kSilence};
    std::atomic<float> maxPeak_{0.0f}, maxTruePeak_{0.0f}, truePeak_{0.0f};
    std::atomic<float> correlation_{0.0f}, width_{0.0f}, balance_{0.0f};
    std::array<std::atomic<uint32_t>, kBins> histogram_{};       // momentary blocks (integrated)
    std::array<std::atomic<uint32_t>, kBins> rangeHistogram_{};  // short-term values (range)
    std::atomic<bool> resetRequested_{false};
};

}  // namespace signalbox
