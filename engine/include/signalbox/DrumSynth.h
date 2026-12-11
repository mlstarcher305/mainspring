// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace signalbox {

// Synthesized drums: the sounds of the drum machine track and of any pad
// in a drum rack set to a synth voice. No samples: every drum is a few
// oscillators, noise and filters, so each one can be reshaped with the same
// handful of controls.
//
// The controls every voice understands (DrumSound), all 0..1 unless said:
//   tune    semitones up or down (-24..24); for noisy drums it moves the filters
//   decay   how long it rings: 0.5 is the voice's own length, 0 very short,
//           1 about four times longer
//   tone    dark (0) to bright (1): pitch sweep for kicks and toms, filter
//           cutoff for snares, hats and cymbals
//   snap    the attack: a click on kicks, the crack of a snare, the stick on
//           toms
//   noise   how much noise is mixed into the body (snares: noise vs. drum)
//   drive   saturation, from clean to crunchy
// Pan, level, velocity response and choke groups are the pad's, not the
// voice's (see DrumRack.h).
//
// A model's "character" picks a flavour of the same drum (the voice of a
// different classic machine): see drumCharacters().
enum class DrumModel : uint8_t {
    Kick,
    Snare,
    Rim,
    Clap,
    ClosedHat,
    PedalHat,
    OpenHat,
    LowTom,
    MidTom,
    HighTom,
    Cowbell,
    Shaker,
    Crash,
    Ride,
    Clave,
    Conga,
    Tambourine,
    Zap,
};

struct DrumModelInfo {
    DrumModel model;
    const char* id;    // "kick", "closed-hat", ...
    const char* name;  // "Kick", "Closed hat", ...
    int note;          // its General MIDI drum note
    const char* colour;  // a pad colour that suits it, "#rrggbb"
};
const std::vector<DrumModelInfo>& drumModels();
const DrumModelInfo* drumModel(const std::string& id);

// The flavours a voice can take, modeled on the sound of classic machines
// (described by era and character, not by name): "analog" a deep, boomy
// analog machine (the default), "punch" a harder, brighter analog one,
// "tight" a small, snappy analog one, "digital" an early digital machine's
// short, clean drums, "vintage" a 1970s preset rhythm box.
const std::vector<std::string>& drumCharacters();

struct DrumSound {
    DrumModel model = DrumModel::Kick;
    int character = 0;  // index into drumCharacters()
    float tune = 0.0f;
    float decay = 0.5f;
    float tone = 0.5f;
    float snap = 0.5f;
    float noise = 0.3f;
    float drive = 0.0f;
};

// One synthesized drum hit, rendered sample by sample. Plain state, no
// allocation: safe on the audio thread.
class DrumSynthVoice {
public:
    void start(const DrumSound& sound, float velocity, double sampleRate, uint32_t seed);
    // Adds the next sample (mono) and returns it; false once silent.
    bool active() const { return active_; }
    float next();
    // Gets quieter fast (5 ms) and stops: for chokes and retriggers.
    void release() { releasing_ = true; }

private:
    struct Env {
        float value = 0.0f, mul = 0.0f;
        void set(float v, float seconds, double sr);
        float tick() {
            const float v = value;
            value *= mul;
            return v;
        }
    };
    struct Svf {  // a state-variable filter (TPT)
        float g = 0, k = 1, ic1 = 0, ic2 = 0;
        void set(float hz, float q, double sr);
        // low, band, high from one input
        void run(float x, float& lp, float& bp, float& hp);
    };
    float noise();
    float metal(const float* ratios, int n, float base);

    DrumSound s_{};
    double sr_ = 48000.0;
    bool active_ = false;
    bool releasing_ = false;
    float fade_ = 1.0f, fadeStep_ = 0.0f;
    float vel_ = 1.0f;
    uint32_t rng_ = 1;
    uint32_t age_ = 0;   // samples since start
    double ph_[6] = {};  // oscillator phases
    Env amp_, body_, pitch_, click_, noiseEnv_, aux_;
    Svf f1_, f2_;
    float base_ = 100.0f;    // base pitch, Hz
    float sweep_ = 0.0f;     // pitch sweep amount
    float tail_ = 0.0f;      // gain of a second, longer tail (cymbals, cowbell)
    float shape_ = 0.0f;     // per-model extra
    int clapBursts_ = 0;
    float held_ = 0.0f;      // the digital character's held sample
};

}  // namespace signalbox
