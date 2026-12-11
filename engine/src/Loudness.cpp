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

// Mean-square energy at the centre of each histogram bin (no pow() per read).
const std::array<double, 1500>& binEnergies() {
    static const std::array<double, 1500> table = [] {
        std::array<double, 1500> t{};
        for (size_t i = 0; i < t.size(); ++i) t[i] = std::pow(10.0, (-70.0 + (i + 0.5) * 0.05 + 0.691) / 10.0);
        return t;
    }();
    return table;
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
    peakFall_ = static_cast<float>(std::pow(10.0, -2.0 / 20.0));  // 20 dB a second, per 100 ms step

    // True peak: a windowed-sinc interpolator (Kaiser, beta 7), kTaps input
    // samples per phase. Each phase is scaled to a gain of exactly 1.
    os_ = sampleRate < 96000.0 ? 4 : sampleRate < 192000.0 ? 2 : 1;
    const int len = os_ * kTaps;
    const double centre = os_ * kTaps / 2;
    auto bessel0 = [](double x) {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 30; ++k) {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
        }
        return sum;
    };
    const double beta = 7.0;
    std::vector<double> h(static_cast<size_t>(len));
    for (int m = 0; m < len; ++m) {
        const double t = (m - centre) / os_;
        const double sinc = t == 0.0 ? 1.0 : std::sin(kPi * t) / (kPi * t);
        const double r = (m - centre) / (len / 2.0 + 1.0);
        h[static_cast<size_t>(m)] = sinc * bessel0(beta * std::sqrt(std::max(0.0, 1.0 - r * r))) / bessel0(beta);
    }
    coefs_.assign(static_cast<size_t>(len), 0.0f);
    for (int p = 0; p < os_; ++p) {
        double sum = 0.0;
        for (int k = 0; k < kTaps; ++k) sum += h[static_cast<size_t>(p + os_ * k)];
        for (int j = 0; j < kTaps; ++j)
            coefs_[static_cast<size_t>(p * kTaps + j)] =
                static_cast<float>(h[static_cast<size_t>(p + os_ * (kTaps - 1 - j))] / sum);
    }
    doReset();
}

void Loudness::doReset() {
    for (auto& b : shelf_) b.z1 = b.z2 = 0;
    for (auto& b : highpass_) b.z1 = b.z2 = 0;
    inStep_ = 0;
    stepEnergy_ = stepLL_ = stepRR_ = stepLR_ = 0.0;
    steps_.fill(0.0);
    for (auto& s : stereoSteps_) s.fill(0.0);
    for (auto& h : history_) h.fill(0.0f);
    pos_ = 0;
    heldTruePeak_ = stepTruePeak_ = 0.0f;
    head_ = filled_ = 0;
    momentary_.store(kSilence, std::memory_order_relaxed);
    shortTerm_.store(kSilence, std::memory_order_relaxed);
    maxMomentary_.store(kSilence, std::memory_order_relaxed);
    maxShortTerm_.store(kSilence, std::memory_order_relaxed);
    maxPeak_.store(0.0f, std::memory_order_relaxed);
    maxTruePeak_.store(0.0f, std::memory_order_relaxed);
    truePeak_.store(0.0f, std::memory_order_relaxed);
    correlation_.store(0.0f, std::memory_order_relaxed);
    width_.store(0.0f, std::memory_order_relaxed);
    balance_.store(0.0f, std::memory_order_relaxed);
    for (auto& h : histogram_) h.store(0, std::memory_order_relaxed);
    for (auto& h : rangeHistogram_) h.store(0, std::memory_order_relaxed);
}

// Feeds one sample of a channel to its interpolator; returns the largest
// absolute value among the interpolated points (the sample itself included).
float Loudness::truePeakOf(int channel, float x) {
    auto& hist = history_[static_cast<size_t>(channel)];
    hist[static_cast<size_t>(pos_)] = hist[static_cast<size_t>(pos_ + kTaps)] = x;
    float peak = std::abs(x);
    if (os_ == 1) return peak;
    // pos_ moves on once both channels have been fed (see process()); the
    // window is the kTaps samples after pos_, oldest first.
    const float* w = hist.data() + pos_ + 1;
    for (int p = 0; p < os_; ++p) {
        const float* c = coefs_.data() + p * kTaps;
        float y = 0.0f;
        for (int j = 0; j < kTaps; ++j) y += c[j] * w[j];
        peak = std::max(peak, std::abs(y));
    }
    return peak;
}

void Loudness::process(const float* left, const float* right, int numFrames) {
    if (resetRequested_.exchange(false, std::memory_order_acq_rel)) doReset();
    if (coefs_.empty()) return;  // not prepared
    const bool mono = right == left || right == nullptr;
    float peak = maxPeak_.load(std::memory_order_relaxed);
    float truePeakMax = maxTruePeak_.load(std::memory_order_relaxed);
    float stepPeak = stepTruePeak_;
    for (int i = 0; i < numFrames; ++i) {
        const float xl = left[i];
        const float xr = mono ? xl : right[i];
        const double l = highpass_[0].run(shelf_[0].run(xl));
        double e = l * l;
        peak = std::max(peak, std::abs(xl));
        float tp = truePeakOf(0, xl);
        if (!mono) {
            const double r = highpass_[1].run(shelf_[1].run(xr));
            e += r * r;
            peak = std::max(peak, std::abs(xr));
            tp = std::max(tp, truePeakOf(1, xr));
        }
        pos_ = pos_ + 1 == kTaps ? 0 : pos_ + 1;
        stepPeak = std::max(stepPeak, tp);
        truePeakMax = std::max(truePeakMax, tp);
        stepEnergy_ += e;
        stepLL_ += static_cast<double>(xl) * xl;
        stepRR_ += static_cast<double>(xr) * xr;
        stepLR_ += static_cast<double>(xl) * xr;
        if (++inStep_ < stepFrames_) continue;

        // A 100 ms step is done: update the 400 ms and 3 s windows.
        head_ = (head_ + 1) % kHistory;
        steps_[static_cast<size_t>(head_)] = stepEnergy_ / static_cast<double>(stepFrames_);
        stereoSteps_[static_cast<size_t>(head_ % 4)] = {stepLL_, stepRR_, stepLR_};
        filled_ = std::min(filled_ + 1, kHistory);
        stepEnergy_ = stepLL_ = stepRR_ = stepLR_ = 0.0;
        inStep_ = 0;
        heldTruePeak_ = std::max(heldTruePeak_ * peakFall_, stepPeak);
        stepPeak = 0.0f;
        auto meanOf = [&](int n) {
            double sum = 0.0;
            for (int k = 0; k < n; ++k) sum += steps_[static_cast<size_t>((head_ - k + kHistory) % kHistory)];
            return sum / static_cast<double>(n);
        };
        auto binOf = [](float v) { return std::clamp(static_cast<int>((v - kBinLow) / kBinStep), 0, kBins - 1); };
        if (filled_ >= 4) {
            const float m = lufs(meanOf(4));
            momentary_.store(m, std::memory_order_relaxed);
            if (m > maxMomentary_.load(std::memory_order_relaxed)) maxMomentary_.store(m, std::memory_order_relaxed);
            // Gating blocks (400 ms, 75 % overlap): one per step. Absolute gate -70 LUFS.
            if (m > kBinLow) histogram_[static_cast<size_t>(binOf(m))].fetch_add(1, std::memory_order_relaxed);
        }
        if (filled_ >= kHistory) {
            const float st = lufs(meanOf(kHistory));
            shortTerm_.store(st, std::memory_order_relaxed);
            if (st > maxShortTerm_.load(std::memory_order_relaxed)) maxShortTerm_.store(st, std::memory_order_relaxed);
            // Loudness range uses short-term values 10 a second, above -70 LUFS.
            if (st > kBinLow) rangeHistogram_[static_cast<size_t>(binOf(st))].fetch_add(1, std::memory_order_relaxed);
        }
        double ll = 0.0, rr = 0.0, lr = 0.0;
        for (const auto& s : stereoSteps_) {
            ll += s[0];
            rr += s[1];
            lr += s[2];
        }
        const double total = ll + rr;
        if (total > 1e-10 * stepFrames_) {
            correlation_.store(static_cast<float>(std::clamp(lr / std::sqrt(std::max(ll * rr, 1e-30)), -1.0, 1.0)),
                               std::memory_order_relaxed);
            width_.store(static_cast<float>(std::clamp(0.5 - lr / total, 0.0, 1.0)), std::memory_order_relaxed);
            const double bal = 10.0 * std::log10(std::max(ll, 1e-20) / std::max(rr, 1e-20));
            balance_.store(static_cast<float>(std::clamp(bal, -60.0, 60.0)), std::memory_order_relaxed);
        } else {
            correlation_.store(0.0f, std::memory_order_relaxed);
            width_.store(0.0f, std::memory_order_relaxed);
            balance_.store(0.0f, std::memory_order_relaxed);
        }
    }
    maxPeak_.store(peak, std::memory_order_relaxed);
    maxTruePeak_.store(truePeakMax, std::memory_order_relaxed);
    stepTruePeak_ = stepPeak;
    truePeak_.store(std::max(heldTruePeak_, stepPeak), std::memory_order_relaxed);
}

float Loudness::integrated() const {
    // Mean energy of the blocks above the absolute gate, then of those
    // above the relative gate 10 LU under that.
    std::array<uint32_t, kBins> counts{};
    for (int i = 0; i < kBins; ++i) counts[static_cast<size_t>(i)] = histogram_[static_cast<size_t>(i)].load(std::memory_order_relaxed);
    static_assert(kBins == 1500 && kBinLow == -70.0f && kBinStep == 0.05f, "binEnergies() matches the bins");
    const auto& energies = binEnergies();
    auto energyOf = [&](int bin) { return energies[static_cast<size_t>(bin)]; };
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

float Loudness::range() const {
    // EBU Tech 3342: short-term values above the absolute gate, then those
    // within 20 LU of their mean energy; the spread between the 10th and the
    // 95th percentile.
    std::array<uint32_t, kBins> counts{};
    for (int i = 0; i < kBins; ++i)
        counts[static_cast<size_t>(i)] = rangeHistogram_[static_cast<size_t>(i)].load(std::memory_order_relaxed);
    double sum = 0.0, n = 0.0;
    for (int i = 0; i < kBins; ++i)
        if (counts[static_cast<size_t>(i)]) {
            sum += counts[static_cast<size_t>(i)] * binEnergies()[static_cast<size_t>(i)];
            n += counts[static_cast<size_t>(i)];
        }
    if (n < 2.0) return 0.0f;
    const double gate = lufs(sum / n) - 20.0;
    const int first = std::clamp(static_cast<int>(std::ceil((gate - kBinLow) / kBinStep - 0.5)), 0, kBins);
    double kept = 0.0;
    for (int i = first; i < kBins; ++i) kept += counts[static_cast<size_t>(i)];
    if (kept < 2.0) return 0.0f;
    auto percentile = [&](double fraction) {
        const double want = fraction * (kept - 1.0);
        double seen = 0.0;
        for (int i = first; i < kBins; ++i) {
            seen += counts[static_cast<size_t>(i)];
            if (seen > want) return kBinLow + (i + 0.5) * kBinStep;
        }
        return kBinLow + (kBins - 0.5) * kBinStep;
    };
    return static_cast<float>(percentile(0.95) - percentile(0.10));
}

namespace {
float dbOf(float linear) { return linear <= 0.0f ? Loudness::kSilence : 20.0f * std::log10(linear); }
}  // namespace

float Loudness::maxPeakDb() const { return dbOf(maxPeak_.load(std::memory_order_relaxed)); }
float Loudness::maxTruePeakDb() const { return dbOf(maxTruePeak_.load(std::memory_order_relaxed)); }
float Loudness::truePeakDb() const { return dbOf(truePeak_.load(std::memory_order_relaxed)); }

}  // namespace signalbox
