// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "signalbox/Processor.h"

namespace signalbox {

// A live looper: an audio effect that records what passes through it into a
// loop, plays the loop back and layers more on top. Everything is a
// parameter, so a foot switch (MIDI learn), automation or the API can drive
// it. With sync on and the transport running, a change of mode waits for the
// next bar line of the track's clock, so loops come out a whole number of
// bars long.
//
// The loop itself lives in memory only: it is not saved with the project.
class Looper final : public Processor {
public:
    enum Mode { Stop = 0, Record, Play, Overdub };
    enum Param { kMode = 0, kLength, kSync, kFeedback, kLevel, kInput, kClear, kNumParams };
    static constexpr double kMaxSeconds = 120.0;

    void prepare(double sampleRate, int maxBlockSize) override;
    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                 const TimeInfo& time) override;
    void reset() override;
    const char* name() const override { return "Looper"; }
    std::vector<ParameterInfo> parameters() const override;
    void setParameter(int index, float value) override;
    // "position" (0..1 through the loop) and "length" (seconds).
    std::vector<ReadoutInfo> readouts() const override;
    float readout(int index) const override;

    // What it is doing now, the loop's length and the place in it, in samples.
    // (The mode can trail the parameter while a change waits for a bar line.)
    Mode mode() const { return mode_; }
    int64_t loopLength() const { return length_; }
    int64_t loopPosition() const { return position_; }

    // A copy of the loop, for keeping it as a clip. Message thread. False
    // when there is no loop, or while its first pass is still being recorded.
    bool copyLoop(std::vector<float>& left, std::vector<float>& right) const;

private:
    void enter(Mode next, const TimeInfo& time);
    void run(float* const* audio, int channels, int from, int to);

    double sampleRate_ = 48000.0;
    int64_t capacity_ = 0;
    std::vector<float> loop_[2];
    Mode wanted_ = Stop;
    Mode mode_ = Stop;
    Mode applied_ = Stop;  // the last asked-for mode that took effect
    int bars_ = 0;        // 0: as long as the recording, else this many bars
    bool sync_ = true;
    float feedback_ = 1.0f;
    float level_ = 1.0f;
    bool input_ = true;
    bool clear_ = false;
    bool fixed_ = false;      // the loop in memory has a set length (recording wraps)
    int64_t length_ = 0;      // 0: no loop
    int64_t filled_ = 0;      // samples of the loop that hold a recording
    int64_t position_ = 0;
    int64_t fade_ = 1;        // samples of fade at the loop's ends
};

// "looper" gives a Looper; null for any other name.
std::unique_ptr<Processor> makeBuiltinEffect(const std::string& name);

struct BuiltinEffectInfo {
    const char* name;
    const char* title;
    const char* description;
};
const std::vector<BuiltinEffectInfo>& builtinEffects();

}  // namespace signalbox
