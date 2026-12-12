// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "signalbox/Tuner.h"

#include "signalbox/AudioToMidi.h"

#include <algorithm>
#include <cmath>

namespace signalbox {

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kLowestHz = 30.0;
constexpr double kHighestHz = 1500.0;
}  // namespace

void Tuner::prepare(double sampleRate, int) {
    sampleRate_ = sampleRate > 0 ? sampleRate : 48000.0;
    factor_ = std::max(1, static_cast<int>(std::lround(sampleRate_ / 11025.0)));
    rate_ = sampleRate_ / factor_;
    tauMax_ = static_cast<int>(rate_ / kLowestHz);
    tauMin_ = std::max(2, static_cast<int>(rate_ / kHighestHz));
    window_ = tauMax_;
    hop_ = std::max(1, static_cast<int>(rate_ / 20.0));  // 20 readings a second
    span_ = window_ + tauMax_;
    // Twice the span, each sample written in both halves, so the newest span is always in one piece.
    ring_.assign(static_cast<size_t>(span_) * 2, 0.0f);
    scratch_.assign(static_cast<size_t>(tauMax_) + 1, 0.0f);
    // Two one-pole low-passes at a third of the new rate keep what is above it out of the estimate.
    lpA_ = factor_ > 1 ? static_cast<float>(1.0 - std::exp(-2.0 * kPi * (rate_ / 3.0) / sampleRate_)) : 1.0f;
    reset();
}

void Tuner::reset() {
    std::fill(ring_.begin(), ring_.end(), 0.0f);
    sinceHop_ = phase_ = write_ = 0;
    sum_ = lp1_ = lp2_ = 0.0f;
    recent_ = {};
    quiet_ = 0;
    note_ = -1.0f;
    cents_ = 0.0f;
    hz_ = 0.0f;
}

std::vector<ParameterInfo> Tuner::parameters() const {
    std::vector<ParameterInfo> ps;
    ps.push_back(inUnit({"reference", "A4", 415.0f, 466.0f, 440.0f, {}}, "Hz"));
    ParameterInfo mute;
    mute.id = "mute";
    mute.name = "Mute";
    mute.min = 0.0f;
    mute.max = 1.0f;
    mute.defaultValue = 0.0f;
    mute.choices = {"Off", "On"};
    ps.push_back(mute);
    return ps;
}

void Tuner::setParameter(int index, float value) {
    if (index == kReference) reference_ = std::clamp(value, 415.0f, 466.0f);
    if (index == kMute) mute_ = value >= 0.5f;
}

std::vector<ReadoutInfo> Tuner::readouts() const {
    static const char* const kNames[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    ReadoutInfo note{"note", "Note", -1.0f, 127.0f, "", {}};
    note.names.push_back("-");
    for (int n = 0; n < 128; ++n) note.names.push_back(std::string(kNames[n % 12]) + std::to_string(n / 12 - 1));
    return {note, {"cents", "Cents", -50.0f, 50.0f, "", {}}, {"frequency", "Frequency", 0.0f, 2000.0f, "Hz", {}}};
}

float Tuner::readout(int index) const {
    if (index == kNote) return note_.load(std::memory_order_relaxed);
    if (index == kCents) return cents_.load(std::memory_order_relaxed);
    if (index == kFrequency) return hz_.load(std::memory_order_relaxed);
    return 0.0f;
}

void Tuner::analyse() {
    const float* x = ring_.data() + write_;  // the oldest of the newest span_ samples
    double energy = 0.0;
    for (int j = 0; j < window_; ++j) energy += static_cast<double>(x[j]) * x[j];
    float midi = 0.0f;
    if (std::sqrt(energy / window_) > 1e-4) {  // above -80 dBFS
        float unsure = 1.0f;
        const float period = pitchPeriod(x, window_, tauMin_, tauMax_, scratch_, unsure);
        if (unsure < 0.2f && period > 0.0f) midi = static_cast<float>(69.0 + 12.0 * std::log2(rate_ / period / a4_));
    }
    recent_[0] = recent_[1];
    recent_[1] = recent_[2];
    recent_[2] = midi;
    // The middle of the last three steadies the needle and drops a stray octave jump.
    std::array<float, 3> sorted = recent_;
    std::sort(sorted.begin(), sorted.end());
    const float steady = midi > 0.0f ? (sorted[0] > 0.0f ? sorted[1] : midi) : 0.0f;
    if (steady > 0.0f && steady < 127.5f) {
        const float nearest = std::round(steady);
        note_.store(nearest, std::memory_order_relaxed);
        cents_.store((steady - nearest) * 100.0f, std::memory_order_relaxed);
        hz_.store(static_cast<float>(a4_ * std::pow(2.0, (static_cast<double>(steady) - 69.0) / 12.0)), std::memory_order_relaxed);
        quiet_ = 0;
    } else if (++quiet_ >= 8) {
        // Nothing for 0.4 s: the reading goes away (until then the last one stays, through a note's tail).
        note_.store(-1.0f, std::memory_order_relaxed);
        cents_.store(0.0f, std::memory_order_relaxed);
        hz_.store(0.0f, std::memory_order_relaxed);
    }
}

void Tuner::process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent>, const TimeInfo& time) {
    // A clock tuned away from 440 sets the reference; otherwise the tuner's own setting does.
    a4_ = time.a4 != 440.0f && time.a4 >= 380.0f && time.a4 <= 480.0f ? time.a4 : reference_;
    if (numChannels <= 0 || numFrames <= 0 || ring_.empty()) return;
    const float scale = 1.0f / static_cast<float>(numChannels);
    for (int i = 0; i < numFrames; ++i) {
        float v = 0.0f;
        for (int c = 0; c < numChannels; ++c) v += audio[c][i];
        v *= scale;
        if (factor_ > 1) {
            lp1_ += lpA_ * (v - lp1_);
            lp2_ += lpA_ * (lp1_ - lp2_);
            v = lp2_;
        }
        sum_ += v;
        if (++phase_ < factor_) continue;
        // One decimated sample.
        const float sample = sum_ / static_cast<float>(factor_);
        ring_[static_cast<size_t>(write_)] = ring_[static_cast<size_t>(write_ + span_)] = sample;
        if (++write_ >= span_) write_ = 0;
        sum_ = 0.0f;
        phase_ = 0;
        if (++sinceHop_ >= hop_) {
            sinceHop_ = 0;
            analyse();
        }
    }
    if (mute_)
        for (int c = 0; c < numChannels; ++c) std::fill(audio[c], audio[c] + numFrames, 0.0f);
}

}  // namespace signalbox
