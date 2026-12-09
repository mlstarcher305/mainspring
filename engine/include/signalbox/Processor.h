// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "signalbox/Clock.h"

namespace signalbox {

// A MIDI message placed at a sample offset inside the current block.
struct MidiEvent {
    int offset = 0;
    uint8_t status = 0;
    uint8_t data1 = 0;
    uint8_t data2 = 0;

    bool isNoteOn() const { return (status & 0xF0) == 0x90 && data2 > 0; }
    bool isNoteOff() const { return (status & 0xF0) == 0x80 || ((status & 0xF0) == 0x90 && data2 == 0); }
};

// What a processor on a track is told about time for one block. It always
// describes the track's own clock, so a tempo-synced plugin on a 90 BPM track
// hears 90 BPM even when the track next to it runs at 120.
// True on a thread that is rendering faster than real time (export, scene
// rendering). Set it with OfflineRenderScope; TimeInfo::fromClock copies it.
inline thread_local bool offlineRenderThread = false;

struct OfflineRenderScope {
    bool previous = offlineRenderThread;
    OfflineRenderScope() { offlineRenderThread = true; }
    ~OfflineRenderScope() { offlineRenderThread = previous; }
    OfflineRenderScope(const OfflineRenderScope&) = delete;
    OfflineRenderScope& operator=(const OfflineRenderScope&) = delete;
};

struct TimeInfo {
    double sampleRate = 48000.0;
    double bpm = 120.0;
    Meter meter{};
    double quarterPosition = 0.0;  // at the first sample of the block
    double barStartQuarter = 0.0;  // last bar line at or before quarterPosition
    int64_t timelineSample = 0;    // engine timeline position of the first sample
    bool playing = false;
    double loopStartQuarter = 0.0;
    double loopEndQuarter = 0.0;  // equal to start when not looping
    // Rendering offline: take as long as needed, there is no deadline.
    bool offline = false;

    static TimeInfo fromClock(const Clock& clock, int64_t sample, bool playing) {
        TimeInfo t;
        t.sampleRate = clock.sampleRate();
        t.bpm = clock.bpmAt(sample);
        t.quarterPosition = clock.quarterAt(sample);
        t.meter = clock.meterAt(t.quarterPosition);
        t.barStartQuarter = clock.barStartAtOrBefore(t.quarterPosition);
        t.timelineSample = sample;
        t.playing = playing;
        t.offline = offlineRenderThread;
        if (clock.loopQuarters() > 0) t.loopEndQuarter = clock.loopQuarters();
        return t;
    }
};

// A parameter a processor exposes for automation and remote control.
struct ParameterInfo {
    std::string id;    // stable between loads of the same module, e.g. "cutoff"
    std::string name;  // shown to people
    float min = 0.0f;
    float max = 1.0f;
    float defaultValue = 0.0f;
};

// Anything that sits on a track and processes a block: built-in instruments,
// hosted plugins, Faust modules, and later extension DSP.
//
// process() runs on the audio thread. It must not allocate, lock or block.
// `audio` holds `numChannels` pointers to `numFrames` samples; instruments
// add into it, effects transform it in place.
class Processor {
public:
    virtual ~Processor() = default;

    virtual void prepare(double sampleRate, int maxBlockSize) = 0;
    virtual void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                         const TimeInfo& time) = 0;
    virtual void reset() {}

    // Instruments make sound from MIDI; effects transform incoming audio.
    // A bypassed instrument goes silent, a bypassed effect passes audio through.
    virtual bool isInstrument() const { return false; }
    virtual const char* name() const { return "processor"; }

    // Parameters, for automation and the API. parameters() is called on the
    // message thread before the processor goes live; setParameter() on the
    // audio thread, with an index into that list and a value in its range.
    virtual std::vector<ParameterInfo> parameters() const { return {}; }
    virtual void setParameter(int index, float value) {
        (void)index;
        (void)value;
    }
    // Samples of delay this processor adds (lookahead, FFT blocks).
    virtual int latencySamples() const { return 0; }

    // Internal state that parameters do not cover (a plugin's preset, its
    // editor settings), as printable text, saved with the project. Both are
    // called on the message thread; loadState() before the processor goes
    // live. Empty means nothing to save.
    virtual std::string saveState() const { return {}; }
    virtual void loadState(const std::string& state) { (void)state; }
};

}  // namespace signalbox
