// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <string>
#include <vector>

#include "signalbox/Processor.h"

namespace signalbox {

// A tuner: an audio effect that listens to what passes through and shows the
// note it hears and how far off it is, as readouts on its device card. The
// audio goes through untouched, or is silenced with Mute for tuning on stage.
// One note at a time, from about 30 Hz (a five-string bass's low B) to 1500 Hz.
// On a clock whose concert pitch is not 440 Hz it measures against that; its
// own A4 setting counts on a clock at 440.
class Tuner final : public Processor {
public:
    enum Param { kReference = 0, kMute, kNumParams };
    enum Readout { kNote = 0, kCents, kFrequency, kNumReadouts };

    void prepare(double sampleRate, int maxBlockSize) override;
    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                 const TimeInfo& time) override;
    void reset() override;
    const char* name() const override { return "Tuner"; }
    std::vector<ParameterInfo> parameters() const override;
    void setParameter(int index, float value) override;
    // "note" (-1 for none, else the MIDI note, with names), "cents" (-50..50
    // from that note) and "frequency" (Hz, 0 for none).
    std::vector<ReadoutInfo> readouts() const override;
    float readout(int index) const override;

private:
    void analyse();

    double sampleRate_ = 48000.0;
    double rate_ = 11025.0;       // after decimation
    int factor_ = 4;
    int window_ = 0, tauMin_ = 2, tauMax_ = 0, hop_ = 0;
    int span_ = 0;                // window_ + tauMax_: what one estimate reads
    int write_ = 0;
    std::vector<float> ring_;     // decimated mono, 2 x span_ (see prepare)
    std::vector<float> scratch_;
    int sinceHop_ = 0;
    int phase_ = 0;               // samples into the current decimation group
    float sum_ = 0.0f, lp1_ = 0.0f, lp2_ = 0.0f, lpA_ = 1.0f;
    std::array<float, 3> recent_{};  // the last estimates as MIDI pitch (0: none), for a median
    int quiet_ = 0;               // analyses in a row with no pitch
    float reference_ = 440.0f;
    float a4_ = 440.0f;           // the reference in use: the clock's concert pitch, or reference_
    bool mute_ = false;
    std::atomic<float> note_{-1.0f}, cents_{0.0f}, hz_{0.0f};
};

}  // namespace signalbox
