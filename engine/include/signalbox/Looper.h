// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstdint>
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
// Each time Dub is switched on, the loop as it was is kept aside, so the last
// dub can be taken out again (the "undo" parameter) and put back. Keeping it
// aside costs nothing audible: the loop is moved over to a second buffer a
// little at a time while it plays.
//
// Direction and Speed change how the loop is read while it plays and while it
// is dubbed: backwards, at half speed (an octave down), or both. A dub made
// that way is written the same way, so it comes out reversed or an octave up
// once the loop runs normally again. Recording the first pass is always
// forwards at normal speed.
//
// The loop itself lives in memory only: it is not saved with the project.
class Looper final : public Processor {
public:
    enum Mode { Stop = 0, Record, Play, Overdub };
    enum Param { kMode = 0, kLength, kSync, kFeedback, kLevel, kInput, kClear, kUndo, kDirection, kSpeed, kNumParams };
    static constexpr double kMaxSeconds = 120.0;

    void prepare(double sampleRate, int maxBlockSize) override;
    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                 const TimeInfo& time) override;
    void reset() override;
    const char* name() const override { return "Looper"; }
    std::vector<ParameterInfo> parameters() const override;
    void setParameter(int index, float value) override;
    // "position" (0..1 through the loop), "length" (seconds) and "dub"
    // (whether there is a last dub to take out, or one taken out).
    std::vector<ReadoutInfo> readouts() const override;
    float readout(int index) const override;

    // What it is doing now, the loop's length and the place in it, in samples.
    // (The mode can trail the parameter while a change waits for a bar line.)
    Mode mode() const { return mode_; }
    // Whether there is a last dub to take out, or one taken out to put back.
    bool canUndo() const { return moving_ || (undoable_ && !undone_); }
    bool canRedo() const { return !moving_ && undoable_ && undone_; }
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
    void beginTake();
    void moveChunk(int64_t chunk);
    void applyUndo(int ask);
    void forgetTakes();

    // Two copies of the loop, [which][channel]: the one playing (cur_) and
    // the one from before the last dub. While a dub's first round is under
    // way (moving_), chunks already moved live in the other copy.
    static constexpr int64_t kChunk = 64;
    std::vector<float> loop_[2][2];
    int cur_ = 0;
    std::vector<uint8_t> moved_;    // per chunk of the loop, during a move
    bool moving_ = false;
    int64_t movedCount_ = 0;
    int64_t moveCursor_ = 0;
    int64_t moveTotal_ = 0;
    int64_t filledOther_ = 0;       // filled_ of the copy that is not playing
    bool undoable_ = false;         // the other copy holds the loop before the last dub
    bool undone_ = false;           // ...and it is the one playing now
    int undoParam_ = 0;
    int undoAsk_ = 0;               // 1: undo, -1: redo, at the next block
    Mode wanted_ = Stop;
    Mode mode_ = Stop;
    Mode applied_ = Stop;  // the last asked-for mode that took effect
    int bars_ = 0;        // 0: as long as the recording, else this many bars
    bool sync_ = true;
    float feedback_ = 1.0f;
    float level_ = 1.0f;
    bool input_ = true;
    bool reverse_ = false;
    bool half_ = false;
    int phase_ = 0;           // at half speed: 0 on a sample of the loop, 1 between two
    float held_[2] = {0, 0};  // the input of the sample before, for a dub at half speed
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
