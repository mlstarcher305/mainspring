// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <span>
#include <vector>

#include "signalbox/Clock.h"
#include "signalbox/Processor.h"

namespace signalbox {

// MIDI clock (24 ticks per quarter note) and transport messages.
namespace midisync {
constexpr uint8_t kTick = 0xF8;
constexpr uint8_t kStart = 0xFA;
constexpr uint8_t kContinue = 0xFB;
constexpr uint8_t kStop = 0xFC;
constexpr uint8_t kSongPosition = 0xF2;
constexpr int kTicksPerQuarter = 24;
inline bool isRealtime(uint8_t status) { return status == kTick || status == kStart || status == kContinue || status == kStop; }
}  // namespace midisync

// Sends MIDI clock for one clock: Start or Continue (after a Song Position
// Pointer) when playback starts, a tick every 1/24 quarter note on the exact
// sample the clock puts it, Stop, and Stop + position + Continue when the
// playhead jumps (locate, loop). Audio thread only; messages carry their
// sample offset in the current block.
class MidiClockOut {
public:
    MidiClockOut() { out_.reserve(1024); }
    void beginBlock() { out_.clear(); }
    // One span of the block: `blockOffset` is where it starts in the block.
    void span(const Clock& clock, int64_t start, int numFrames, bool playing, int blockOffset);
    // Forget the transport (next span that plays sends a fresh start).
    void reset();
    std::span<const MidiEvent> messages() const { return out_; }
    // Where the block's messages collect; MIDI timecode goes in here too.
    std::vector<MidiEvent>& buffer() { return out_; }

private:
    void emit(int offset, uint8_t status, uint8_t d1 = 0, uint8_t d2 = 0);
    void sendPosition(int offset, double quarter);

    std::vector<MidiEvent> out_;
    bool wasPlaying_ = false;
    double expect_ = 0.0;  // where the previous span ended, in quarters
    int64_t nextTick_ = 0;
};

// A time of day as timecode counts it.
struct Timecode {
    int hours = 0, minutes = 0, seconds = 0, frames = 0;
    bool operator==(const Timecode&) const = default;
};

// The timecode of a frame count at 24, 25 or 30 frames a second (hours wrap at 24).
Timecode timecodeOfFrame(int64_t frame, int fps);

// Sends MIDI timecode (MTC) for the timeline, so lighting desks, video
// players and other DAWs can chase it. The timeline's seconds plus an offset
// are the time of day; frame rates are 24, 25 and 30 (no drop frame).
//  - While playing: a quarter-frame message (0xF1) four times a frame, on the
//    sample it falls on. Eight of them spell one timecode, the frame that
//    began when the first was sent.
//  - When playback starts, the playhead jumps, or it moves while stopped: a
//    full-frame message, so a receiver goes there at once. A full frame is
//    system exclusive, which a MidiEvent cannot hold, so it is written as a
//    pair: {0xF0, rate and hours, minutes} then {0xF7, seconds, frames}, at
//    the same offset. Whoever sends the bytes turns the pair into
//    F0 7F 7F 01 01 hh mm ss ff F7 (see fullFrameBytes).
// Audio thread only.
class MidiTimecodeOut {
public:
    void span(std::vector<MidiEvent>& out, int64_t start, int numFrames, bool playing, double sampleRate, int fps,
              double offsetSeconds, int blockOffset);
    void reset() { expect_ = -1; wasPlaying_ = false; lastFull_ = -1; }
    // The ten bytes of a full-frame message from its pair of events.
    static void fullFrameBytes(const MidiEvent& first, const MidiEvent& second, uint8_t bytes[10]);
    // 0 for 24, 1 for 25, 3 for 30 frames a second.
    static int rateCode(int fps) { return fps == 24 ? 0 : fps == 25 ? 1 : 3; }

private:
    void fullFrame(std::vector<MidiEvent>& out, int offset, int64_t frame, int fps);
    int64_t expect_ = -1;  // where the previous playing span ended
    bool wasPlaying_ = false;
    int64_t lastFull_ = -1;  // the frame last sent whole while stopped
};

// Seconds since midnight of a timecode. rateCode as MIDI timecode carries it:
// 0 = 24, 1 = 25, 2 = 29.97 drop frame, 3 = 30 frames a second.
double timecodeSeconds(const Timecode& tc, int rateCode);
// How long one frame lasts at that rate.
double timecodeFrameSeconds(int rateCode);

// Follows incoming MIDI timecode with the transport: plays from where the
// sender is when quarter frames arrive, jumps when it is more than two frames
// away, pauses when they stop, and goes where a full-frame message says.
// Timecode is a time of day; `offsetSeconds` is the time of day at the start
// of the timeline, and times before it are ignored. Plain state machine, fed
// one message at a time with its absolute device sample time. A full frame
// arrives as the pair of events MidiTimecodeOut describes.
class MidiTimecodeFollower {
public:
    struct Action {
        // Locate: go there, transport unchanged. PlayFrom: go there and play.
        // PauseAt: pause and go there. Pause: pause in place.
        enum class Kind { None, Locate, PlayFrom, PauseAt, Pause } kind = Kind::None;
        double seconds = 0.0;  // on the timeline
    };

    void reset();
    // `positionSeconds` is where the timeline is at `deviceSample`.
    Action feed(uint8_t status, uint8_t d1, uint8_t d2, int64_t deviceSample, double sampleRate, double offsetSeconds,
                double positionSeconds, bool playing);
    // Once a block, after its messages: notices that the sender stopped.
    Action idle(int64_t deviceSample, double sampleRate, bool playing);
    bool receiving() const { return heard_; }
    // The last whole timecode heard and its rate code.
    Timecode heard() const { return last_; }
    int rateCode() const { return rate_; }

private:
    std::array<uint8_t, 8> nibbles_{};
    int expected_ = 0;       // the next quarter-frame piece, when in step
    bool inStep_ = false;    // pieces 0..expected_-1 of this timecode are in
    bool running_ = false;   // the sender is playing
    bool heard_ = false;
    int64_t lastPiece_ = -1; // device sample of the last quarter frame
    bool fullPending_ = false;
    uint8_t fullHours_ = 0, fullMinutes_ = 0;
    Timecode last_;
    int rate_ = 0;
};

// Follows incoming MIDI clock on one clock: tempo from the tick spacing,
// phase locked to the tick count, and transport from Start, Continue, Stop
// and Song Position Pointer. Plain state machine, fed one message at a time
// with its absolute device sample time, so it can be tested offline.
class MidiClockFollower {
public:
    struct Action {
        enum class Kind { None, SetTempo, Locate, Play, Pause } kind = Kind::None;
        double value = 0.0;  // bpm for SetTempo, quarter for Locate
    };

    void reset();
    // `clockQuarter` is where the followed clock is at `deviceSample` (only
    // meaningful while playing). Returns what the engine should do.
    Action feed(uint8_t status, uint8_t d1, uint8_t d2, int64_t deviceSample, double sampleRate, double clockQuarter,
                bool playing);
    double estimatedBpm() const { return bpm_; }
    bool receiving() const { return count_ > 1; }

private:
    static constexpr int kWindow = 24;
    std::array<int64_t, kWindow> intervals_{};
    int count_ = 0;     // intervals seen (capped at kWindow for the average)
    int head_ = 0;
    int64_t lastTick_ = -1;
    double bpm_ = 0.0;
    bool armed_ = false;    // Start or Continue seen; play on the next tick
    bool running_ = false;  // following the tick count
    double startQuarter_ = 0.0;
    int64_t ticks_ = 0;  // ticks since running started
    double lastSent_ = 0.0;
};

// A tempo and phase source outside the app, such as Ableton Link. Read on the
// audio thread at the start of each block.
struct ExternalTime {
    bool valid = false;
    double bpm = 120.0;
    double beat = 0.0;     // the source's beat (quarter) at the block's first sample, as heard
    double quantum = 4.0;  // phase is matched modulo this many quarters
    bool playing = false;  // the source's transport, when it shares one
    bool sharesTransport = false;
};

class ExternalClock {
public:
    virtual ~ExternalClock() = default;
    // Audio thread. `numFrames` and `sampleRate` describe the coming block.
    virtual ExternalTime read(int numFrames, double sampleRate) = 0;
    // Audio thread: the app's transport changed (so the source can follow).
    virtual void transportChanged(bool playing, double quarter) {
        (void)playing;
        (void)quarter;
    }
    // Message thread: start or stop taking part (joining the network for
    // Link). `bpm` is the followed clock's tempo, offered to the source.
    virtual void setActive(bool on, double bpm) {
        (void)on;
        (void)bpm;
    }
    // Message thread: someone changed the followed clock's tempo here.
    virtual void tempoRequested(double bpm) { (void)bpm; }
    // Message thread: phase is matched modulo this many quarters (a bar).
    virtual void setQuantum(double quarters) { (void)quarters; }
    virtual int peers() const { return 0; }
    virtual const char* name() const { return "external clock"; }
};

// How far to bend tempo to close a phase error, in quarters (positive:
// ahead). Shared by MIDI clock and external clock following.
inline double phaseCorrectedBpm(double bpm, double errorQuarters, double gain, double maxBend) {
    double bend = -errorQuarters * gain;
    if (bend > maxBend) bend = maxBend;
    if (bend < -maxBend) bend = -maxBend;
    return bpm * (1.0 + bend);
}

}  // namespace signalbox
