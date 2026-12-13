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
#include "signalbox/Wav.h"

namespace signalbox {

// The built-in sampler ("builtin" slot named "sampler", with a path).
//
// Given a WAV file, it plays that file at the pitch of each note: the root
// note plays it at its own speed. The root comes from the file name when it
// ends in a note ("bell-c4.wav" is 60) and can be changed as a parameter.
//
// Given a folder, it is a kit: each WAV file in it gets one note, played at
// its own pitch. A file whose name starts with a note number or name
// ("36 kick.wav", "D2-snare.wav", with C4 = 60) gets that note; the rest take free notes
// from 36 (the General MIDI kick) up, in name order. Kits play one-shot.
//
// Without a path it loads but stays silent until it is given one.
class Sampler final : public Processor {
public:
    struct Zone {
        std::shared_ptr<const AudioData> audio;
        std::string name;  // the file name without its extension
        int note = 60;     // the root note; a kit zone answers only this note
    };

    // Reads `path` (a WAV file or a folder of them). Returns nullptr and sets
    // `error` when nothing could be read.
    static std::unique_ptr<Sampler> load(const std::string& path, std::string& error);

    Sampler(std::vector<Zone> zones, bool kit);

    void prepare(double sampleRate, int maxBlockSize) override;
    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                 const TimeInfo& time) override;
    void reset() override;
    bool isInstrument() const override { return true; }
    const char* name() const override { return "Sampler"; }
    // root, tune (cents), attack (s), release (s), one shot (0/1), start
    // (fraction of the file), volume (dB), velocity (how much it counts, 0..1),
    // pressure (how many dB a full press adds), timbre (how far a note's
    // timbre, controller 74, closes a low-pass filter below its middle, 0..1),
    // loop (0/1: a held note goes round between loop start and loop end, both
    // fractions of the file, with a short crossfade at the seam), reverse
    // (0/1: the file plays backwards; start and the loop count from its end).
    std::vector<ParameterInfo> parameters() const override;
    void setParameter(int index, float value) override;

    const std::vector<Zone>& zones() const { return zones_; }
    bool isKit() const { return kit_; }

    // The note a file name names: a leading number ("36 kick") or note name
    // ("C#2 rim"), or a trailing note name ("bell-c4"). C4 is 60. -1 if none.
    static int noteFromName(const std::string& stem);

private:
    struct Voice {
        int zone = -1;
        int note = -1;
        double position = 0.0;
        double increment = 1.0;
        double baseIncrement = 1.0;  // before any bend
        int channel = 0;
        float press = 0.0f;        // the note's own pressure (polyphonic aftertouch), 0..1
        float swell = 1.0f;        // what pressure multiplies the level by, smoothed
        float swellTarget = 1.0f;
        float open = 1.0f;         // the low-pass filter's coefficient (1 = open), smoothed
        float openTarget = 1.0f;
        float low[2] = {0.0f, 0.0f};
        float gain = 0.0f;
        float env = 0.0f;
        int stage = 0;  // 0 idle, 1 attack, 2 held, 3 release
        uint32_t age = 0;
    };

    void noteOn(int note, float velocity, int channel);
    void bendVoices(int channel);
    // Sets where pressure and timbre put a voice's level and filter; `now` skips the smoothing (a new note).
    void express(Voice& v, bool now);
    void noteOff(int note);
    void render(float* const* audio, int numChannels, int start, int end);
    int zoneFor(int note) const;

    ChannelBends bends_;

    SustainPedal pedal_;
    std::array<float, 16> pressure_{};  // per channel, 0..1
    std::array<float, 16> timbre_ = centred();  // per channel, 0..1, 0.5 at rest
    static std::array<float, 16> centred() {
        std::array<float, 16> a;
        a.fill(0.5f);
        return a;
    }
    std::vector<Zone> zones_;
    bool kit_ = false;
    std::array<int, 128> zoneByNote_{};
    double sampleRate_ = 48000.0;
    std::array<Voice, 32> voices_{};
    uint32_t ageCounter_ = 0;

    float root_ = 60.0f;
    float tune_ = 0.0f;
    float attack_ = 0.002f;
    float release_ = 0.3f;
    bool oneShot_ = false;
    float start_ = 0.0f;
    float volume_ = 1.0f;
    float velocityAmount_ = 1.0f;
    bool reverse_ = false;
    bool loop_ = false;
    float loopStart_ = 0.0f, loopEnd_ = 1.0f;
    float pressureDb_ = 6.0f;
    float timbreAmount_ = 1.0f;
};

}  // namespace signalbox
