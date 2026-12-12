// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cmath>
#include <cstdint>

#include "signalbox/TimeMap.h"

namespace signalbox {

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
//
// A clock can also follow a TimeMap (tempo and meter changes along it). The
// map is owned elsewhere (the Engine) and must outlive its use here. A
// linked clock takes its tempo from its parent and only its meters from its
// map.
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
        anchorSeconds_ = 0.0;
        linkOffset_ = 0.0;
    }
    // The base meter (the first one, when there is a map).
    const Meter& meter() const { return meter_; }
    void setMeter(Meter m) { meter_ = m; }
    // The meter in force at a quarter.
    Meter meterAt(double quarter) const { return map_ ? map_->meterAt(quarter) : meter_; }
    const TimeMap* map() const { return map_; }

    // The key content on this clock is in: root 0-11 and the scale's notes as
    // bits above the root. A mask of 0 means no key.
    int keyRoot() const { return keyRoot_; }
    uint16_t keyMask() const { return keyMask_; }
    void setKey(int root, uint16_t mask) {
        keyRoot_ = ((root % 12) + 12) % 12;
        keyMask_ = static_cast<uint16_t>(mask & 0x0FFF);
    }

    // Concert pitch: what the A above middle C sounds at on this clock, in Hz
    // (440 unless the clock's tuning says otherwise).
    double a4() const { return a4_; }
    void setA4(double hz) { a4_ = hz >= 380.0 && hz <= 480.0 ? hz : 440.0; }

    // Loop length in quarters for content that follows this clock; 0 means
    // "use the content's own length".
    double loopQuarters() const { return loopQuarters_; }
    void setLoopQuarters(double q) { loopQuarters_ = q; }

    bool isLinked() const { return parent_ != nullptr; }
    const Clock* parent() const { return parent_; }
    double linkRatio() const { return ratio_; }

    // Base tempo (the first one, when there is a map), following links.
    double bpm() const { return parent_ ? parent_->bpm() * ratio_ : bpm_; }

    // Tempo in effect at a sample, following links and tempo changes.
    double bpmAt(int64_t sample) const {
        if (parent_) return parent_->bpmAt(sample) * ratio_;
        return mapped() ? map_->bpmAt(quarterAt(sample)) : bpm_;
    }

    // Position in quarters at a sample on the engine timeline.
    double quarterAt(int64_t sample) const {
        if (parent_) return parent_->quarterAt(sample) * ratio_ + linkOffset_;
        if (mapped())
            return map_->quarterAt(anchorSeconds_ + static_cast<double>(sample - anchorSample_) / sampleRate_);
        return anchorQuarter_ + static_cast<double>(sample - anchorSample_) * bpm_ / (60.0 * sampleRate_);
    }

    // Exact (fractional) sample where a quarter position falls.
    double exactSampleAt(double quarter) const {
        if (parent_) return parent_->exactSampleAt((quarter - linkOffset_) / ratio_);
        if (mapped())
            return static_cast<double>(anchorSample_) + (map_->secondsAt(quarter) - anchorSeconds_) * sampleRate_;
        return static_cast<double>(anchorSample_) + (quarter - anchorQuarter_) * 60.0 * sampleRate_ / bpm_;
    }

    // Where this clock is at a timeline sample if it ran from quarter 0 at
    // sample 0 along its own tempo (how a free clock is placed on locate).
    double timelineQuarter(int64_t sample) const {
        const double seconds = static_cast<double>(sample) / sampleRate_;
        return mapped() ? map_->quarterAt(seconds) : seconds * bpm_ / 60.0;
    }

    // Bars and beats, following meter changes.
    double barStartAtOrBefore(double quarter) const {
        if (map_) return map_->barStartAtOrBefore(quarter);
        const double qpb = meter_.quartersPerBar();
        return std::floor(quarter / qpb + 1e-9) * qpb;
    }
    double nextBarAtOrAfter(double quarter) const {
        if (map_) return map_->nextBarAtOrAfter(quarter);
        const double qpb = meter_.quartersPerBar();
        return std::ceil(quarter / qpb - 1e-9) * qpb;
    }
    double nextBeat(double quarter, bool& barLine) const {
        if (map_) return map_->nextBeat(quarter, barLine);
        const double step = meter_.quartersPerMeterBeat();
        const double qpb = meter_.quartersPerBar();
        const double beat = std::ceil(quarter / step - 1e-9) * step;
        const double inBar = std::fmod(beat, qpb);
        barLine = std::abs(inBar) < 1e-6 || qpb - std::abs(inBar) < 1e-6;
        return beat;
    }

    // Follow a new map from `atSample` on, keeping the position there. A
    // null map goes back to the plain tempo and meter. Links are kept.
    void setMap(const TimeMap* map, int64_t atSample) {
        const double q = quarterAt(atSample);
        map_ = map;
        if (map_) {
            bpm_ = map_->baseBpm();
            meter_ = map_->baseMeter();
        }
        if (!parent_) {
            anchorSample_ = atSample;
            anchorQuarter_ = q;
            anchorSeconds_ = mapped() ? map_->secondsAt(q) : 0.0;
        }
    }

    // The sample a musical position lands on: the first sample at or after it.
    int64_t sampleAt(double quarter) const {
        return static_cast<int64_t>(std::ceil(exactSampleAt(quarter) - kSampleEpsilon));
    }

    // Change tempo from a given sample on, keeping the position continuous.
    // A linked clock is unlinked first.
    // A clock following a map leaves it (keeping the map's meters is the
    // owner's job: give it a new map).
    void setTempo(double bpm, int64_t atSample) {
        const double q = quarterAt(atSample);
        parent_ = nullptr;
        if (map_) meter_ = map_->meterAt(q);
        map_ = nullptr;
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
        anchorSeconds_ = mapped() ? map_->secondsAt(quarter) : 0.0;
    }

    // Link this clock to another so that its tempo is parent tempo * ratio.
    //
    // The link takes effect at `atSample`, which callers normally choose as
    // the parent's next bar line. At that sample this clock jumps forward to
    // its own next bar line, so both clocks start a bar together and stay in
    // a fixed phase relation from then on.
    void linkTo(const Clock& parent, double ratio, int64_t atSample) {
        const double here = quarterAt(atSample);
        const double nextBar = nextBarAtOrAfter(here);
        parent_ = &parent;
        ratio_ = ratio;
        linkOffset_ = nextBar - parent.quarterAt(atSample) * ratio;
    }

    // Stop following the parent; keep the current tempo and position.
    void unlink(int64_t atSample) {
        if (!parent_) return;
        const double q = quarterAt(atSample);
        const double b = bpmAt(atSample);
        parent_ = nullptr;
        if (map_) meter_ = map_->meterAt(q);
        map_ = nullptr;  // the owner sends a new map with this tempo
        bpm_ = b;
        anchorSample_ = atSample;
        anchorQuarter_ = q;
    }

    // First bar line at or after a sample, as a sample.
    int64_t nextBarSample(int64_t fromSample) const {
        return sampleAt(nextBarAtOrAfter(quarterAt(fromSample)));
    }

    static constexpr double kSampleEpsilon = 1e-6;

private:
    double sampleRate_ = 48000.0;
    double bpm_ = 120.0;
    Meter meter_{};
    double loopQuarters_ = 0.0;
    int keyRoot_ = 0;
    double a4_ = 440.0;
    uint16_t keyMask_ = 0;

    // A map with one tempo runs through the plain formulas, so results stay
    // bit-identical to a clock without one.
    bool mapped() const { return map_ && !map_->constantTempo(); }

    int64_t anchorSample_ = 0;
    double anchorQuarter_ = 0.0;
    double anchorSeconds_ = 0.0;  // the map's seconds at anchorQuarter_
    const TimeMap* map_ = nullptr;

    const Clock* parent_ = nullptr;
    double ratio_ = 1.0;
    double linkOffset_ = 0.0;
};

}  // namespace signalbox
