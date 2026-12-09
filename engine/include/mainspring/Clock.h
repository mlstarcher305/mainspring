// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cmath>
#include <cstdint>

namespace mainspring {

// A meter such as 4/4 or 7/8. Positions inside Mainspring are measured in
// quarter notes ("quarters"), so a bar of 7/8 is 3.5 quarters long and a
// meter beat of 7/8 is half a quarter.
struct Meter {
    int numerator = 4;
    int denominator = 4;

    double quartersPerBar() const { return numerator * 4.0 / denominator; }
    double quartersPerMeterBeat() const { return 4.0 / denominator; }
};

// A clock maps the engine's sample timeline onto musical time.
//
// Every track follows exactly one clock, and any number of clocks can run at
// once with their own tempo, meter and loop length. A clock is either free
// (it owns its tempo) or linked (its position is a fixed ratio of another
// clock's position, so it follows that clock's tempo changes exactly).
//
// Tempo is in quarter notes per minute. All conversions go through
// quarterAt() and sampleAt(); a musical position belongs to the first sample
// whose quarter position is at or past it.
class Clock {
public:
    Clock() = default;
    Clock(double sampleRate, double bpm, Meter meter) : sampleRate_(sampleRate), bpm_(bpm), meter_(meter) {}

    double sampleRate() const { return sampleRate_; }

    // Change the sample rate while stopped. The clock restarts at quarter 0
    // on sample 0; links are kept.
    void resetForSampleRate(double sampleRate) {
        sampleRate_ = sampleRate;
        anchorSample_ = 0;
        anchorQuarter_ = 0.0;
        linkOffset_ = 0.0;
    }
    const Meter& meter() const { return meter_; }
    void setMeter(Meter m) { meter_ = m; }

    // Loop length in quarters for content that follows this clock; 0 means
    // "use the content's own length".
    double loopQuarters() const { return loopQuarters_; }
    void setLoopQuarters(double q) { loopQuarters_ = q; }

    bool isLinked() const { return parent_ != nullptr; }
    const Clock* parent() const { return parent_; }
    double linkRatio() const { return ratio_; }

    // Tempo actually in effect, following links.
    double bpm() const { return parent_ ? parent_->bpm() * ratio_ : bpm_; }

    // Position in quarters at a sample on the engine timeline.
    double quarterAt(int64_t sample) const {
        if (parent_) return parent_->quarterAt(sample) * ratio_ + linkOffset_;
        return anchorQuarter_ + static_cast<double>(sample - anchorSample_) * bpm_ / (60.0 * sampleRate_);
    }

    // Exact (fractional) sample where a quarter position falls.
    double exactSampleAt(double quarter) const {
        if (parent_) return parent_->exactSampleAt((quarter - linkOffset_) / ratio_);
        return static_cast<double>(anchorSample_) + (quarter - anchorQuarter_) * 60.0 * sampleRate_ / bpm_;
    }

    // The sample a musical position lands on: the first sample at or after it.
    int64_t sampleAt(double quarter) const {
        return static_cast<int64_t>(std::ceil(exactSampleAt(quarter) - kSampleEpsilon));
    }

    // Change tempo from a given sample on, keeping the position continuous.
    // A linked clock is unlinked first.
    void setTempo(double bpm, int64_t atSample) {
        const double q = quarterAt(atSample);
        parent_ = nullptr;
        bpm_ = bpm;
        anchorSample_ = atSample;
        anchorQuarter_ = q;
    }

    // Jump to a position at a sample (used when the transport relocates).
    void locate(double quarter, int64_t atSample) {
        if (parent_) {
            linkOffset_ = quarter - parent_->quarterAt(atSample) * ratio_;
            return;
        }
        anchorSample_ = atSample;
        anchorQuarter_ = quarter;
    }

    // Link this clock to another so that its tempo is parent tempo * ratio.
    //
    // The link takes effect at `atSample`, which callers normally choose as
    // the parent's next bar line. At that sample this clock jumps forward to
    // its own next bar line, so both clocks start a bar together and stay in
    // a fixed phase relation from then on.
    void linkTo(const Clock& parent, double ratio, int64_t atSample) {
        const double here = quarterAt(atSample);
        const double qpb = meter_.quartersPerBar();
        double bars = here / qpb;
        double nextBar = std::ceil(bars - 1e-9) * qpb;
        parent_ = &parent;
        ratio_ = ratio;
        linkOffset_ = nextBar - parent.quarterAt(atSample) * ratio;
    }

    // Stop following the parent; keep the current tempo and position.
    void unlink(int64_t atSample) {
        if (!parent_) return;
        const double q = quarterAt(atSample);
        const double b = bpm();
        parent_ = nullptr;
        bpm_ = b;
        anchorSample_ = atSample;
        anchorQuarter_ = q;
    }

    // First bar line at or after a sample, as a sample.
    int64_t nextBarSample(int64_t fromSample) const {
        const double qpb = meter_.quartersPerBar();
        const double q = quarterAt(fromSample);
        const double bar = std::ceil(q / qpb - 1e-9) * qpb;
        return sampleAt(bar);
    }

    static constexpr double kSampleEpsilon = 1e-6;

private:
    double sampleRate_ = 48000.0;
    double bpm_ = 120.0;
    Meter meter_{};
    double loopQuarters_ = 0.0;

    int64_t anchorSample_ = 0;
    double anchorQuarter_ = 0.0;

    const Clock* parent_ = nullptr;
    double ratio_ = 1.0;
    double linkOffset_ = 0.0;
};

}  // namespace mainspring
