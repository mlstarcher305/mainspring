// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Modulators: slow signals that move controls by themselves. The same six
// types run inside racks (moving macros, Rack.h) and on mixer strips (moving
// gain, pan, sends and any device parameter, Mixer.h):
//   lfo       a repeating shape, free in Hz or locked to the strip's clock
//   random    a new random value every cycle, smoothable
//   steps     a step sequencer, locked to the clock
//   envelope  attack, decay, sustain and release from the notes played
//   follower  the level of some audio
//   signal    a plain 0..1 input, set by hand, a lane or anything else
// They run at control rate, once per audio block.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "signalbox/TimeMap.h"
#include "signalbox/Processor.h"

namespace signalbox {

enum class ModType : uint8_t { Lfo, Random, Steps, Envelope, Follower, Signal };

constexpr int kMaxModSteps = 32;

// "lfo", "random", "steps", "envelope", "follower", "signal".
const std::vector<std::string>& modTypeNames();
bool modTypeFrom(const std::string& name, ModType& out);
const char* modTypeName(ModType t);
const char* modTypeTitle(ModType t);  // "LFO", "Random", ...
// The settings a modulator of this type has, in order, with ranges and
// defaults: "on", "depth", then the type's own ("s1".. for steps).
std::vector<ParameterInfo> modSettings(ModType t, int steps);
// The length in quarters of tempo division `index` (the "division" setting).
double modDivisionQuarters(int index, const Meter& meter);

// One modulator's settings as plain numbers (see modSettings for ranges).
struct ModValues {
    float shape = 0.0f, sync = 1.0f, rate = 1.0f, division = 4.0f, phase = 0.0f, smooth = 0.0f, glide = 0.0f;
    float attack = 10.0f, decay = 300.0f, sustain = 0.6f, release = 500.0f, gain = 1.0f, value = 0.0f;
    int numSteps = 0;
    float steps[kMaxModSteps] = {};

    // Sets the setting with this id ("rate", "s3", ...); false when there is none.
    bool set(const std::string& id, float v);
};

// What a modulator remembers between blocks. Audio thread only.
struct ModState {
    double freePhase = 0.0;   // cycles, when free-running or stopped
    double lastCycle = -1.0;  // random: which step it was on
    float held = 0.0f, from = 0.0f;  // random: the step's value, and the one before
    float env = 0.0f;         // envelope, follower and signal level
    int stage = 0;            // envelope: 0 idle, 1 attack, 2 decay, 3 sustain, 4 release
    int notes = 0;            // envelope: notes held
    uint32_t seed = 0x9E3779B9u;

    // Envelope: a note started / a note ended.
    void noteOn() {
        ++notes;
        stage = 1;
    }
    void noteOff() {
        notes = notes > 0 ? notes - 1 : 0;
        if (notes == 0 && stage != 0) stage = 4;
    }
};

// The block a modulator runs over.
struct ModTime {
    double seconds = 0.0;   // the block's length
    double quarters = 0.0;  // the same on the clock
    bool playing = false;
    double quarterPosition = 0.0;  // where the clock is at the block's start
    Meter meter;
    float level = 0.0f;  // follower: the peak level of the audio it listens to
};

// Runs one block. Output: lfo and random -1..1, the others 0..1.
float runModulator(ModType type, const ModValues& v, ModState& s, const ModTime& t);

}  // namespace signalbox
