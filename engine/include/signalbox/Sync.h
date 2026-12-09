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

private:
    void emit(int offset, uint8_t status, uint8_t d1 = 0, uint8_t d2 = 0);
    void sendPosition(int offset, double quarter);

    std::vector<MidiEvent> out_;
    bool wasPlaying_ = false;
    double expect_ = 0.0;  // where the previous span ended, in quarters
    int64_t nextTick_ = 0;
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
