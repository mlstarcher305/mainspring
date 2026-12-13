// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <array>
#include <memory>
#include <string>
#include <vector>

#include "signalbox/ChannelBends.h"
#include "signalbox/SustainPedal.h"
#include "signalbox/Processor.h"

namespace signalbox {

// A metronome click. Notes at or above 72 play the accented (higher) click.
// Each click starts at full level on exactly the sample of its note-on, which
// makes onsets easy to find in tests.
class ClickInstrument final : public Processor {
public:
    void prepare(double sampleRate, int maxBlockSize) override;
    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                 const TimeInfo& time) override;
    void reset() override { remaining_ = 0; }
    bool isInstrument() const override { return true; }
    const char* name() const override { return "Click"; }

private:
    double sampleRate_ = 48000.0;
    int lengthSamples_ = 0;
    int remaining_ = 0;
    int position_ = 0;
    double frequency_ = 1000.0;
    float level_ = 1.0f;
};

// A small polyphonic synth: a band-limited-enough saw/triangle blend with a
// one-pole low-pass and an ADSR envelope. Enough to hear parts against each
// other in the spikes; not meant to be a real instrument. It follows note
// expression: each MIDI channel's pitch bend moves the notes on it (channel
// 1 bends every note, by two semitones), pressure (a channel's, or one
// note's own from polyphonic aftertouch) swells them and timbre (CC 74)
// opens the filter.
class SimpleSynth final : public Processor {
public:
    void prepare(double sampleRate, int maxBlockSize) override;
    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                 const TimeInfo& time) override;
    void reset() override;
    bool isInstrument() const override { return true; }
    const char* name() const override { return "Basic synth"; }
    // "tone" (0 dark .. 1 bright) and "release" (seconds).
    std::vector<ParameterInfo> parameters() const override;
    void setParameter(int index, float value) override;

private:
    struct Voice {
        int note = -1;
        double phase = 0.0;
        double increment = 0.0;
        float velocity = 0.0f;
        float env = 0.0f;
        int stage = 0;  // 0 idle, 1 attack, 2 decay, 3 sustain, 4 release
        float lp = 0.0f;
        uint32_t age = 0;
        int channel = 0;
        double baseIncrement = 0.0;  // without any bend
        float press = 0.0f;          // the note's own pressure (polyphonic aftertouch)
    };

    void noteOn(int note, float velocity, int channel);
    void noteOff(int note, int channel);
    void bendChanged(int channel);
    // Per MIDI channel, for notes with their own expression (MPE): the bend
    // (channel 1 bends two semitones, the others 48 unless RPN 0 on one of
    // them says otherwise), pressure and timbre.
    ChannelBends bends_;
    SustainPedal pedal_;
    std::array<float, 16> pressure_{};
    std::array<float, 16> timbre_{};
    void renderVoices(float* const* audio, int numChannels, int start, int end);

    double sampleRate_ = 48000.0;
    std::array<Voice, 16> voices_{};
    uint32_t ageCounter_ = 0;
    float attackStep_ = 0, decayStep_ = 0, releaseStep_ = 0, sustain_ = 0.6f;
    float tone_ = 0.25f;           // one-pole low-pass coefficient
    float releaseSeconds_ = 0.12f;
};

// A steady sine tone for checking that audio reaches the speakers.
class TestTone final : public Processor {
public:
    explicit TestTone(double frequency = 440.0, float level = 0.2f) : frequency_(frequency), level_(level) {}
    void prepare(double sampleRate, int) override { sampleRate_ = sampleRate; }
    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent>,
                 const TimeInfo&) override;
    bool isInstrument() const override { return true; }
    const char* name() const override { return "test-tone"; }

private:
    double sampleRate_ = 48000.0;
    double frequency_;
    float level_;
    double phase_ = 0.0;
};

// Built-in instruments by name: "click", "synth", "tone". Returns nullptr for
// an unknown name.
std::unique_ptr<Processor> makeBuiltinInstrument(const std::string& name);

}  // namespace signalbox
