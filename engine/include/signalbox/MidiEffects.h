// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "signalbox/Processor.h"
#include "signalbox/Retire.h"
#include "signalbox/SpscQueue.h"

namespace signalbox {

// A track's MIDI-effect chain: processors that change notes on their way to
// the instrument (an arpeggiator, a chord maker, a scale lock, a plugin's
// MIDI effect). It sees everything the instrument would have seen: clip
// notes, the pattern and live input. What comes out of the last effect is
// what the instrument, the inserts and the track's MIDI output get.
// Recording keeps what was played in, before the effects.
//
// The chain has no fixed length. The message thread edits it; each edit
// publishes a new immutable view the audio thread picks up at its next
// block, and the old view (and any effect taken out) is freed later on the
// message thread. An edit, or turning an effect's bypass on or off, sends
// note-offs for every note downstream so nothing hangs.
class MidiChain {
public:
    MidiChain();
    ~MidiChain();
    MidiChain(const MidiChain&) = delete;
    MidiChain& operator=(const MidiChain&) = delete;

    // ---- message thread
    // Prepares every effect (and those added later) for this rate and size.
    void prepare(double sampleRate, int maxBlockSize);
    int size() const { return static_cast<int>(entries_.size()); }
    // Adds an effect at `index` (clamped to 0..size()). A null processor
    // holds the place while something loads: it passes MIDI through.
    void insert(int index, std::unique_ptr<Processor> p);
    // Puts a new processor (or null) at `index`, keeping its bypass.
    void replace(int index, std::unique_ptr<Processor> p);
    void remove(int index);
    void move(int from, int to);
    void clear();
    void setBypass(int index, bool bypass);
    bool bypassed(int index) const;
    // Sets a parameter of the effect at `index`; it reaches the effect on
    // the audio thread at the start of the next block. False if the queue
    // is full.
    bool setParameter(int index, int param, float value);
    // The processor at `index` (null while loading). Valid until it changes.
    Processor* processor(int index) const;
    // Frees views and effects the audio thread no longer uses.
    int collectGarbage();

    // ---- audio thread
    // Runs `midi` (sorted by offset) through each effect in turn, in place.
    // `stopNotes` is the track's all-notes-off (transport stop, locate):
    // the burst goes through the effects, and is sent again after them so
    // notes an effect made up stop too. Uses no locks and no allocation.
    void process(std::vector<MidiEvent>& midi, int numFrames, const TimeInfo& time, bool stopNotes);

private:
    struct Entry {
        std::unique_ptr<Processor> processor;
        std::atomic<bool> bypass{false};
        bool heardBypass = false;  // audio thread
    };
    struct View {
        std::vector<Entry*> entries;
        uint64_t version = 0;
    };

    void publish();

    struct ParamChange {
        Processor* processor = nullptr;
        int index = 0;
        float value = 0.0f;
    };
    SpscQueue<ParamChange> params_{512};

    double sampleRate_ = 48000.0;
    int maxBlock_ = 512;
    std::vector<Entry*> entries_;  // message thread; owned
    uint64_t version_ = 0;
    std::atomic<View*> live_{nullptr};
    uint64_t heardVersion_ = 0;       // audio thread
    std::vector<MidiEvent> scratch_;  // audio thread, reserved
    AudioEpoch epoch_;
    RetireList retired_{epoch_};
};

// Built-in MIDI effects, by name: "arpeggiator", "chord", "scale",
// "note-length". Null for any other name.
std::unique_ptr<Processor> makeBuiltinMidiEffect(const std::string& name);
// Their names and one-line descriptions, for menus and the API.
struct BuiltinMidiEffectInfo {
    const char* name;
    const char* title;
    const char* description;
};
const std::vector<BuiltinMidiEffectInfo>& builtinMidiEffects();

// ---- the built-in effects (exposed for tests)

// Keeps a position in quarters on the track's own clock: the clock's own
// position while it plays, and a free-running count at the clock's tempo
// while it is stopped, so live playing still grooves with the transport off.
struct EffectBeat {
    double freeQuarter = 0.0;
    // Quarter at the first sample of the block and quarters per sample.
    void begin(const TimeInfo& t, double& q0, double& perSample) const;
    void end(double q0, double perSample, int numFrames) { freeQuarter = q0 + perSample * numFrames; }
};

// Plays the held notes one at a time in a pattern, on a grid synced to the
// track's clock. While the transport plays, steps land on the grid; while
// it is stopped, the first key starts the pattern at once.
class Arpeggiator final : public Processor {
public:
    // Converge goes from the outside in (lowest, highest, next lowest...), Diverge from the middle out, and
    // Thumb comes back to the lowest note between each of the others. Chord plays every held note together
    // on each step, an octave higher each time when there are octaves. New patterns go at the end.
    enum Pattern { Up = 0, Down, UpDown, Random, AsPlayed, Converge, Diverge, Thumb, Chord, kNumPatterns };
    void prepare(double, int) override {}
    void process(float* const*, int, int, std::span<const MidiEvent>, const TimeInfo&) override {}
    void processMidi(std::span<const MidiEvent> in, MidiSink& out, int numFrames, const TimeInfo& time) override;
    void reset() override;
    bool isMidiEffect() const override { return true; }
    const char* name() const override { return "Arpeggiator"; }
    // pattern, rate, octaves, gate, latch, swing (how late every second step comes, 0 to 0.75 of the way to the next)
    std::vector<ParameterInfo> parameters() const override;
    void setParameter(int index, float value) override;

    static constexpr int kNumRates = 10;
    static double rateQuarters(int rateIndex);

private:
    struct Held {
        uint8_t pitch, velocity, channel;
    };
    static constexpr int kMaxHeld = 32;
    using HeldList = std::array<Held, kMaxHeld>;

    void noteOn(const MidiEvent& e);
    void noteOff(const MidiEvent& e);
    void fireStep(MidiSink& out, int offset, double quarter, double stepQ);
    void endSounding(MidiSink& out, int offset);
    // When the step whose place on the grid is `q` plays: every second one is late by the swing.
    double due(double q, double stepQ, bool playing) const;
    static void add(HeldList& list, int& count, const Held& h);
    static void erase(HeldList& list, int& count, uint8_t pitch, uint8_t channel);

    int pattern_ = Up;
    int rate_ = 3;  // 1/16
    int octaves_ = 1;
    float gate_ = 0.5f;
    bool latch_ = false;
    float swing_ = 0.0f;

    HeldList down_{};  // keys held now, in the order pressed
    int downCount_ = 0;
    HeldList play_{};  // what the pattern plays (the held keys, or the latched set)
    int playCount_ = 0;
    int sounding_ = -1;  // pitch now sounding, -1 for none
    uint8_t soundingChannel_ = 0;
    HeldList also_{};    // the rest of a chord sounding with it (the Chord pattern)
    int alsoCount_ = 0;
    double soundingOffQ_ = 0.0;
    double nextStepQ_ = -1.0;
    bool gridValid_ = false;
    bool freshPress_ = false;
    int step_ = 0;
    int lastIndex_ = -1;
    uint32_t random_ = 0x9E3779B9u;
    EffectBeat beat_;
};

// Turns each note into a chord of a chosen shape.
class ChordEffect final : public Processor {
public:
    void prepare(double, int) override {}
    void process(float* const*, int, int, std::span<const MidiEvent>, const TimeInfo&) override {}
    void processMidi(std::span<const MidiEvent> in, MidiSink& out, int numFrames, const TimeInfo& time) override;
    void reset() override;
    bool isMidiEffect() const override { return true; }
    const char* name() const override { return "Chord"; }
    // shape (the last two build the chord from the clock's key, so one finger plays the key's own chords),
    // inversion (how many of the chord's lowest notes go up an octave)
    std::vector<ParameterInfo> parameters() const override;
    void setParameter(int index, float value) override;

private:
    // What a held key became, so its note-off ends the same notes whatever has changed since.
    struct Sent {
        uint8_t count = 0;  // 0: not one of ours
        std::array<int8_t, 5> offsets{};  // from the played pitch
    };
    int shape_ = 2;                       // major
    int inversion_ = 0;
    std::array<Sent, 2048> sent_{};         // per channel+pitch played
    std::array<uint8_t, 2048> sounding_{};  // per channel+pitch sent: how many held notes made it
};

// Moves every note to the nearest note of a scale.
class ScaleEffect final : public Processor {
public:
    void prepare(double, int) override {}
    void process(float* const*, int, int, std::span<const MidiEvent>, const TimeInfo&) override {}
    void processMidi(std::span<const MidiEvent> in, MidiSink& out, int numFrames, const TimeInfo& time) override;
    void reset() override;
    bool isMidiEffect() const override { return true; }
    const char* name() const override { return "Scale"; }
    std::vector<ParameterInfo> parameters() const override;  // root, scale, key (own, the clock's key, the clock's chords), outside (move or leave out)
    void setParameter(int index, float value) override;
    // The note `pitch` moves to (ties go down).
    int quantize(int pitch) const;

private:
    int root_ = 0;
    int scale_ = 0;  // major
    int follow_ = 0;  // 0 own, 1 the clock's key, 2 the clock's chords
    bool leaveOut_ = false;  // notes outside the scale are dropped instead of moved
    static constexpr uint8_t kLeftOut = 255;
    std::array<uint8_t, 2048> mapped_{};    // per channel+pitch played: sent pitch + 1, or kLeftOut
    std::array<uint8_t, 2048> sounding_{};  // per channel+pitch sent
};

// Gives every note the same length, synced to the track's clock, whatever
// its own length was.
class NoteLengthEffect final : public Processor {
public:
    void prepare(double, int) override {}
    void process(float* const*, int, int, std::span<const MidiEvent>, const TimeInfo&) override {}
    void processMidi(std::span<const MidiEvent> in, MidiSink& out, int numFrames, const TimeInfo& time) override;
    void reset() override { count_ = 0; }
    bool isMidiEffect() const override { return true; }
    const char* name() const override { return "Note length"; }
    std::vector<ParameterInfo> parameters() const override;  // length
    void setParameter(int index, float value) override;

private:
    struct Pending {
        uint8_t pitch, channel;
        double offQ;
    };
    static constexpr int kMaxPending = 256;
    void flush(MidiSink& out, int upTo, double q0, double perSample, int numFrames);
    int length_ = 2;  // 1/8
    std::array<Pending, kMaxPending> pending_{};
    int count_ = 0;
    EffectBeat beat_;
};

}  // namespace signalbox
