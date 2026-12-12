// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "signalbox/Processor.h"
#include "signalbox/Sync.h"

namespace signalbox {

// Linear timecode (LTC): timecode as an audio signal, for the timecode input
// of a lighting desk, a video player or a recorder. One frame is 80 bits in
// biphase mark code: the level flips at the start of every bit and once more
// in the middle of a one.

// The 80 bits of the LTC frame for a timecode at 24, 25 or 30 frames a
// second. The polarity bit is set so every frame has an even number of ones;
// then every frame starts at the same level and the signal at any sample
// follows from the timecode alone.
std::array<uint8_t, 80> ltcFrameBits(const Timecode& tc, int fps);

// Reads LTC from audio: every whole frame found, with the sample its first
// bit starts on. For tests and tools; allocates, so not for the audio thread.
struct LtcFrame {
    int64_t sample = 0;
    Timecode time;
};
std::vector<LtcFrame> ltcDecode(const float* audio, int64_t numSamples, double sampleRate);

// Reads LTC from audio as it arrives, a block at a time. No allocation, so
// it runs on the audio thread. It copes with any level from a few millivolts
// up and with tape speed about a fifth off; LTC played backwards is ignored.
class LtcReader {
public:
    struct Frame {
        int offset = 0;  // the sample in the block where this frame ended and the next began
        Timecode time;
        int rate = -1;   // MIDI timecode's codes: 0 = 24, 1 = 25, 2 = 29.97 drop, 3 = 30; -1 until two frames told the speed
    };
    void reset() { *this = LtcReader{}; }
    // Returns how many frames ended in this block (at most out.size()).
    int feed(const float* audio, int numFrames, double sampleRate, std::array<Frame, 8>& out);

private:
    void bit(uint8_t b);
    float peak_ = 0.0f;
    bool high_ = false, known_ = false;
    int64_t now_ = 0;        // samples fed so far
    int64_t lastEdge_ = -1;
    bool half_ = false;      // one short gap seen: the first half of a one
    std::array<uint8_t, 80> bits_{};  // a ring of the last 80 bits
    int at_ = 0;             // where the next bit goes
    int count_ = 0;          // bits in a row without a break
    int64_t lastFrameEnd_ = -1;
};

// Turns the frames an LtcReader finds into what the transport should do, the
// same way MidiTimecodeFollower does for MIDI timecode: play from where the
// sender is once two frames in a row agree, jump when more than two frames
// away, pause when the timecode stops.
class LtcFollower {
public:
    using Action = MidiTimecodeFollower::Action;
    void reset() { *this = LtcFollower{}; }
    // A frame that ended at `deviceSample`; `positionSeconds` is where the timeline is then.
    Action frame(const Timecode& time, int rate, int64_t deviceSample, double offsetSeconds, double positionSeconds, bool playing);
    Action idle(int64_t deviceSample, double sampleRate, bool playing);
    bool receiving() const { return heard_; }
    Timecode heard() const { return last_; }
    int rateCode() const { return rate_; }

private:
    bool heard_ = false, running_ = false;
    double lastSeconds_ = -1.0;
    int64_t lastFrame_ = -1;
    Timecode last_;
    int rate_ = 1;
};

// An audio effect that puts LTC for the timeline on its track while the
// transport plays (and silence when it stands still, as timecode readers
// expect). Route the track to the output the timecode cable is on.
class LtcOut final : public Processor {
public:
    enum Param { kRate = 0, kStart, kLevel, kNumParams };

    void prepare(double sampleRate, int maxBlockSize) override;
    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                 const TimeInfo& time) override;
    void reset() override {}
    const char* name() const override { return "Timecode (LTC)"; }
    std::vector<ParameterInfo> parameters() const override;
    void setParameter(int index, float value) override;

private:
    double sampleRate_ = 48000.0;
    int fps_ = 25;
    double startSeconds_ = 0.0;
    float level_ = 0.25f;
    float smooth_ = 0.0f;       // the last output sample, for the edge slope
    float slope_ = 1.0f;
    int64_t frame_ = -1;        // the frame whose bits are in bits_
    std::array<uint8_t, 80> bits_{};
    std::array<uint8_t, 81> flipsBefore_{};  // level flips before each bit, modulo 2
};

}  // namespace signalbox
