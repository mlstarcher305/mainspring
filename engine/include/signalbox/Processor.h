// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <limits>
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
    // The clock's key: root 0-11 (C = 0) and the scale's notes as bits above
    // the root. A mask of 0 means the clock has no key.
    int keyRoot = 0;
    uint16_t keyMask = 0;
    // The clock's concert pitch: what the A above middle C sounds at, in Hz.
    float a4 = 440.0f;
    // The chord at the start of the block, from the chords along the clock:
    // root and chord tones as bits above it. A mask of 0 means no chord.
    int chordRoot = 0;
    uint16_t chordMask = 0;
    // The clock's map for this block (tempo, meter and chord changes), for a
    // processor that needs the chord at an event inside the block: see
    // chordAtOffset(). May be null.
    const TimeMap* map = nullptr;

    // The key at a sample offset into the block (the key can change along
    // the clock); false when there is none there.
    bool keyAtOffset(int offset, int& root, uint16_t& mask) const {
        if (map && !map->keys().empty()) {
            const KeySpan* k = map->keyAt(quarterPosition + offset * bpm / (60.0 * sampleRate));
            if (!k || k->mask == 0) return false;
            root = k->root;
            mask = k->mask;
            return true;
        }
        if (keyMask == 0) return false;
        root = keyRoot;
        mask = keyMask;
        return true;
    }
    // The chord at a sample offset into the block; false when there is none.
    bool chordAtOffset(int offset, int& root, uint16_t& mask) const {
        if (map) {
            const ChordSpan* c = map->chordAt(quarterPosition + offset * bpm / (60.0 * sampleRate));
            if (!c || c->mask == 0) return false;
            root = c->root;
            mask = c->mask;
            return true;
        }
        if (chordMask == 0) return false;
        root = chordRoot;
        mask = chordMask;
        return true;
    }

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
        t.keyRoot = clock.keyRoot();
        t.keyMask = clock.keyMask();
        t.a4 = static_cast<float>(clock.a4());
        t.map = clock.map();
        if (t.map)
            if (const KeySpan* key = t.map->keyAt(t.quarterPosition)) {
                t.keyRoot = key->root;
                t.keyMask = key->mask;
            }
        if (t.map)
            if (const ChordSpan* chord = t.map->chordAt(t.quarterPosition)) {
                t.chordRoot = chord->root;
                t.chordMask = chord->mask;
            }
        if (clock.loopQuarters() > 0) t.loopEndQuarter = clock.loopQuarters();
        return t;
    }
};

// "No middle given" for a range: lower than any real value, so a range that
// spans -1 (a threshold from -60 to 0 dB) is never taken for a skewed one.
inline constexpr float kNoMid = std::numeric_limits<float>::lowest();

// A parameter a processor exposes for automation and remote control.
struct ParameterInfo {
    std::string id;    // stable between loads of the same module, e.g. "cutoff"
    std::string name;  // shown to people
    float min = 0.0f;
    float max = 1.0f;
    float defaultValue = 0.0f;
    // For a parameter that picks one of a few things (an arpeggiator's
    // pattern, say): their names, for values 0, 1, 2... (min 0, max size-1).
    std::vector<std::string> choices;
    // What the number is in ("Hz", "dB", "ms"...), or empty. The value is
    // already in this unit: a threshold of -18 with unit "dB" is -18 dB.
    std::string unit;
    // The value at the middle of a knob's travel, for a range the ear hears
    // as ratios (20 Hz to 20 kHz has its middle at 632 Hz). kNoMid: even steps.
    float mid = kNoMid;
    bool skewed() const { return mid > min && mid < max; }
};

// A parameter with its unit, and for a range heard as ratios its middle.
inline ParameterInfo inUnit(ParameterInfo p, std::string unit, float mid = kNoMid) {
    p.unit = std::move(unit);
    p.mid = mid;
    return p;
}

// Something a processor shows but nobody sets: a compressor's gain reduction,
// a looper's place in its loop. Front ends draw these as small meters.
struct ReadoutInfo {
    std::string id;    // stable between loads, e.g. "gain reduction"
    std::string name;  // shown to people
    float min = 0.0f;
    float max = 1.0f;
    std::string unit;  // "dB", "s", or empty
    // For a readout that says one of a list of things (a tuner's note): the
    // texts for min, min + 1, min + 2... A front end then shows the text.
    std::vector<std::string> names;
};

// The audio another strip offers as a sidechain key: a track's signal after
// its effects and before its fader (so a muted or silent-in-the-mix track can
// still key something). Filled by the owner; valid while the owner lives.
struct KeyTap {
    const float* const* audio = nullptr;
    int channels = 0;
};

// Where a MIDI effect writes what it plays. Room is reserved before audio
// starts; push() refuses (returns false) once it is full, never allocates.
class MidiSink {
public:
    explicit MidiSink(std::vector<MidiEvent>& out) : out_(out) {}
    bool push(const MidiEvent& e) {
        if (out_.size() >= out_.capacity()) return false;
        out_.push_back(e);
        return true;
    }
    bool push(int offset, uint8_t status, uint8_t data1, uint8_t data2) { return push({offset, status, data1, data2}); }

private:
    std::vector<MidiEvent>& out_;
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

    // MIDI effects sit in a track's MIDI-effect chain, in front of the
    // instrument, and change notes as they pass (an arpeggiator, a chord
    // maker). processMidi() replaces process() for them: it gets the block's
    // MIDI in offset order and writes what should play instead, at offsets
    // inside [0, numFrames). Anything it does not write is gone, so pass on
    // what you leave alone. Audio thread; same rules as process().
    virtual bool isMidiEffect() const { return false; }
    virtual void processMidi(std::span<const MidiEvent> in, MidiSink& out, int numFrames, const TimeInfo& time) {
        (void)numFrames;
        (void)time;
        for (const auto& e : in) out.push(e);
    }
    virtual const char* name() const { return "processor"; }

    // Parameters, for automation and the API. parameters() is called on the
    // message thread before the processor goes live; setParameter() on the
    // audio thread, with an index into that list and a value in its range.
    virtual std::vector<ParameterInfo> parameters() const { return {}; }
    virtual void setParameter(int index, float value) {
        (void)index;
        (void)value;
    }
    // How the device itself would write a value of one of its parameters
    // ("-6.0 dB", "1/8 dotted", "Hall 2"), or empty when it has nothing to
    // say and the number with its unit will do. Hosted plugins answer in the
    // plugin's own words. Called on the message thread.
    virtual std::string parameterText(int index, float value) const {
        (void)index;
        (void)value;
        return {};
    }
    // Readouts: values to look at (see ReadoutInfo). readouts() is called on
    // the message thread before the processor goes live; readout() on any
    // thread while audio runs, so it must only read a number the audio thread
    // keeps up to date.
    virtual std::vector<ReadoutInfo> readouts() const { return {}; }
    virtual float readout(int index) const {
        (void)index;
        return 0.0f;
    }
    // Sidechain: an effect that listens to a second signal (the "key"), such
    // as a compressor that ducks a bass whenever the kick plays, returns true
    // from takesSidechain(). Before each process() the slot then calls
    // setSidechain() on the audio thread with the key for exactly that block
    // (same frames as `audio`), or with nullptr when no key is connected; a
    // processor with no key should listen to its own input instead. The
    // pointers are only good for that one process() call.
    virtual bool takesSidechain() const { return false; }
    virtual void setSidechain(const float* const* key, int channels) {
        (void)key;
        (void)channels;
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
