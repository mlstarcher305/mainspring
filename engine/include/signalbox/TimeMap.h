// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace signalbox {

// A meter such as 4/4 or 7/8. Positions inside Signalbox are measured in
// quarter notes ("quarters"), so a bar of 7/8 is 3.5 quarters long and a
// meter beat of 7/8 is half a quarter.
struct Meter {
    int numerator = 4;
    int denominator = 4;

    double quartersPerBar() const { return numerator * 4.0 / denominator; }
    double quartersPerMeterBeat() const { return 4.0 / denominator; }
    bool operator==(const Meter&) const = default;
};

// A tempo from a quarter on. With `ramp`, the tempo moves in a straight line
// (per quarter) to the next point's tempo; otherwise it holds until then.
struct TempoPoint {
    double quarter = 0.0;
    double bpm = 120.0;
    bool ramp = false;
    bool operator==(const TempoPoint&) const = default;
};

// A meter from the start of a bar on (bars counted from 0).
struct MeterPoint {
    int bar = 0;
    Meter meter;
    bool operator==(const MeterPoint&) const = default;
};

// How one clock's quarters relate to seconds, and where its bars fall: a
// list of tempo points and a list of meter points. The first of each starts
// at quarter 0 / bar 0 and is the clock's base tempo and meter.
//
// Immutable once built, so the audio thread can read it without locks; a
// change builds a new map. Every method is const and never allocates.
// A chord in force from a quarter on: its root and its tones as bits above
// the root (0 = no chord).
struct ChordSpan {
    double quarter = 0.0;
    int root = 0;
    uint16_t mask = 0;
};

// A key in force from a quarter on: its root and its scale as bits above the
// root (0 = no key over this stretch).
struct KeySpan {
    double quarter = 0.0;
    int root = 0;
    uint16_t mask = 0;
};

class TimeMap {
public:
    TimeMap() : TimeMap(120.0, Meter{}) {}
    TimeMap(double bpm, Meter meter) : TimeMap(std::vector<TempoPoint>{{0.0, bpm, false}}, {{0, meter}}) {}

    TimeMap(std::vector<TempoPoint> tempos, std::vector<MeterPoint> meters, std::vector<ChordSpan> chords = {},
            std::vector<KeySpan> keys = {})
        : tempos_(std::move(tempos)), meters_(std::move(meters)), chords_(std::move(chords)), keys_(std::move(keys)) {
        std::stable_sort(keys_.begin(), keys_.end(), [](const KeySpan& a, const KeySpan& b) { return a.quarter < b.quarter; });
        std::stable_sort(chords_.begin(), chords_.end(),
                         [](const ChordSpan& a, const ChordSpan& b) { return a.quarter < b.quarter; });
        // Tempo: sorted, the first at 0, sane values, no two at one quarter.
        if (tempos_.empty()) tempos_.push_back({});
        for (auto& t : tempos_) t.bpm = std::clamp(t.bpm, kMinBpm, kMaxBpm);
        std::stable_sort(tempos_.begin(), tempos_.end(),
                         [](const TempoPoint& a, const TempoPoint& b) { return a.quarter < b.quarter; });
        tempos_.front().quarter = 0.0;
        std::vector<TempoPoint> t;
        for (const auto& p : tempos_) {
            if (p.quarter < 0.0) continue;
            if (!t.empty() && p.quarter - t.back().quarter < 1e-9) t.back() = p;
            else t.push_back(p);
        }
        t.front().quarter = 0.0;
        tempos_ = std::move(t);
        seconds_.resize(tempos_.size());
        seconds_[0] = 0.0;
        for (size_t i = 1; i < tempos_.size(); ++i)
            seconds_[i] = seconds_[i - 1] + segmentSeconds(i - 1, tempos_[i].quarter - tempos_[i - 1].quarter);

        // Meter: sorted by bar, the first at bar 0.
        if (meters_.empty()) meters_.push_back({});
        for (auto& m : meters_) {
            m.meter.numerator = std::clamp(m.meter.numerator, 1, 64);
            m.meter.denominator = std::clamp(m.meter.denominator, 1, 64);
            m.bar = std::max(0, m.bar);
        }
        std::stable_sort(meters_.begin(), meters_.end(),
                         [](const MeterPoint& a, const MeterPoint& b) { return a.bar < b.bar; });
        meters_.front().bar = 0;
        std::vector<MeterPoint> m;
        for (const auto& p : meters_) {
            if (!m.empty() && p.bar == m.back().bar) m.back() = p;
            else if (m.empty() || !(p.meter == m.back().meter)) m.push_back(p);
        }
        meters_ = std::move(m);
        meterQuarters_.resize(meters_.size());
        meterQuarters_[0] = 0.0;
        for (size_t i = 1; i < meters_.size(); ++i)
            meterQuarters_[i] = meterQuarters_[i - 1] +
                                (meters_[i].bar - meters_[i - 1].bar) * meters_[i - 1].meter.quartersPerBar();
    }

    static constexpr double kMinBpm = 1.0, kMaxBpm = 2000.0;

    const std::vector<TempoPoint>& tempos() const { return tempos_; }
    const std::vector<MeterPoint>& meters() const { return meters_; }
    double baseBpm() const { return tempos_.front().bpm; }
    Meter baseMeter() const { return meters_.front().meter; }
    bool constantTempo() const { return tempos_.size() == 1; }

    // ---- chords

    // The chord in force at a quarter; nullptr before the first one.
    const ChordSpan* chordAt(double quarter) const {
        const auto it = std::upper_bound(chords_.begin(), chords_.end(), quarter + 1e-9,
                                         [](double q, const ChordSpan& c) { return q < c.quarter; });
        return it == chords_.begin() ? nullptr : &*(it - 1);
    }
    const std::vector<ChordSpan>& chords() const { return chords_; }

    // ---- keys

    // The key in force at a quarter. A clock whose key never changes has no
    // spans here (its one key is on the Clock), so this is nullptr.
    const KeySpan* keyAt(double quarter) const {
        const auto it = std::upper_bound(keys_.begin(), keys_.end(), quarter + 1e-9,
                                         [](double q, const KeySpan& k) { return q < k.quarter; });
        return it == keys_.begin() ? nullptr : &*(it - 1);
    }
    const std::vector<KeySpan>& keys() const { return keys_; }

    // ---- tempo

    double secondsAt(double quarter) const {
        const size_t i = tempoIndex(quarter);
        return seconds_[i] + segmentSeconds(i, quarter - tempos_[i].quarter);
    }

    double quarterAt(double seconds) const {
        size_t i = 0;
        if (seconds > 0.0) {
            const auto it = std::upper_bound(seconds_.begin(), seconds_.end(), seconds);
            i = static_cast<size_t>(it - seconds_.begin()) - 1;
        }
        const double dt = seconds - seconds_[i];
        const double b = tempos_[i].bpm;
        const double k = slope(i);
        if (!(std::abs(k) > 0.0) || dt < 0.0) return tempos_[i].quarter + dt * b / 60.0;
        return tempos_[i].quarter + b * (std::exp(k * dt / 60.0) - 1.0) / k;
    }

    double bpmAt(double quarter) const {
        const size_t i = tempoIndex(quarter);
        const double dq = std::max(0.0, quarter - tempos_[i].quarter);
        return tempos_[i].bpm + slope(i) * dq;
    }

    // ---- meter and bars

    Meter meterAt(double quarter) const { return meters_[meterIndex(quarter)].meter; }

    // The bar holding a quarter (bars counted from 0; negative before 0).
    int barAt(double quarter) const {
        const size_t i = meterIndex(quarter);
        const double qpb = meters_[i].meter.quartersPerBar();
        return meters_[i].bar + static_cast<int>(std::floor((quarter - meterQuarters_[i]) / qpb + 1e-9));
    }

    // Where a bar starts, in quarters.
    double barQuarter(int bar) const {
        size_t i = 0;
        while (i + 1 < meters_.size() && meters_[i + 1].bar <= bar) ++i;
        return meterQuarters_[i] + (bar - meters_[i].bar) * meters_[i].meter.quartersPerBar();
    }

    double barStartAtOrBefore(double quarter) const { return barQuarter(barAt(quarter)); }

    double nextBarAtOrAfter(double quarter) const {
        const int b = barAt(quarter);
        const double start = barQuarter(b);
        return quarter - start < 1e-9 ? start : barQuarter(b + 1);
    }

    // The first meter beat at or after a quarter; `barLine` says whether it
    // starts a bar.
    double nextBeat(double quarter, bool& barLine) const {
        const int b = barAt(quarter);
        const double start = barQuarter(b);
        const Meter m = meterAt(start);
        const double step = m.quartersPerMeterBeat();
        const auto k = std::ceil((quarter - start) / step - 1e-9);
        const double beat = start + k * step;
        const double next = barQuarter(b + 1);
        if (k <= 0.0) {
            barLine = true;
            return start;
        }
        if (beat >= next - 1e-9) {
            barLine = true;
            return next;
        }
        barLine = false;
        return beat;
    }

private:
    double slope(size_t i) const {
        if (!tempos_[i].ramp || i + 1 >= tempos_.size()) return 0.0;
        return (tempos_[i + 1].bpm - tempos_[i].bpm) / (tempos_[i + 1].quarter - tempos_[i].quarter);
    }

    // Seconds for `dq` quarters from the start of tempo segment i.
    double segmentSeconds(size_t i, double dq) const {
        const double b = tempos_[i].bpm;
        const double k = slope(i);
        if (!(std::abs(k) > 0.0) || dq < 0.0) return dq * 60.0 / b;
        return 60.0 / k * std::log((b + k * dq) / b);
    }

    size_t tempoIndex(double quarter) const {
        if (quarter <= 0.0) return 0;
        const auto it = std::upper_bound(tempos_.begin(), tempos_.end(), quarter,
                                         [](double q, const TempoPoint& t) { return q < t.quarter; });
        return static_cast<size_t>(it - tempos_.begin()) - 1;
    }

    size_t meterIndex(double quarter) const {
        if (quarter <= 0.0) return 0;
        const auto it = std::upper_bound(meterQuarters_.begin(), meterQuarters_.end(), quarter + 1e-9);
        return static_cast<size_t>(it - meterQuarters_.begin()) - 1;
    }

    std::vector<TempoPoint> tempos_;
    std::vector<double> seconds_;  // at each tempo point
    std::vector<MeterPoint> meters_;
    std::vector<ChordSpan> chords_;
    std::vector<KeySpan> keys_;
    std::vector<double> meterQuarters_;  // where each meter point's bar starts
};

}  // namespace signalbox
