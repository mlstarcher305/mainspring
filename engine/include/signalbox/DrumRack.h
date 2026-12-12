// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "signalbox/DrumSynth.h"
#include "signalbox/Processor.h"
#include "signalbox/SpscQueue.h"
#include "signalbox/Wav.h"

namespace signalbox {

// One pad of a drum rack. Pads come in banks of 16, laid out 4 by 4 like the
// pads of a hardware drum machine: pad 0 is the bottom-left of bank A, pad 3
// the bottom-right, pad 12 the top-left, pad 16 the bottom-left of bank B.
//
// A pad plays a synthesized drum voice (source "synth", see DrumSynth.h), a
// sample (source "sample", a WAV file) or nothing ("empty"), when its MIDI
// note arrives or when it is hit from a panel, the API or a pad controller.
// An audio effect on one pad: what a slot would load (a Faust or WebAssembly
// module by path or code, a plugin, a built-in effect), the same fields as a
// SlotSpec.
struct PadEffect {
    std::string kind;
    std::string name;
    std::string path;
    std::string code;
    std::string pluginId;
    bool sandbox = false;
    bool operator==(const PadEffect&) const = default;
};

struct DrumPad {
    static constexpr int kMaxEffects = 8;
    int note = 36;            // the MIDI note that plays it
    std::string name;         // "" shows the voice's or file's name
    std::string colour;       // "#rrggbb"; "" picks one from the voice
    std::string source = "empty";  // "empty", "synth" or "sample"
    std::string model = "kick";    // synth: a DrumModelInfo id
    std::string character = "analog";  // synth: one of drumCharacters()
    std::string path;              // sample: a WAV file
    int choke = 0;                 // 0 none; pads in the same group (1..16) cut each other off
    std::string mode = "oneshot";  // "oneshot" rings out; "gate" stops at note off (samples)
    bool mute = false;

    // The sound. These are the pad's parameters (automatable, MIDI-learnable,
    // ids "p<N>.<name>" with N from 1): the values here are where they start.
    float tune = 0.0f;      // semitones, -24..24
    float decay = 0.5f;     // 0..1 (synth: 0.5 is the voice's own; sample: 1 plays to the end)
    float tone = 0.5f;      // 0..1 (synth: dark to bright; sample: low-pass below 0.5, high-pass above)
    float snap = 0.5f;      // 0..1 (attack: click, crack, transient boost)
    float noise = 0.3f;     // 0..1
    float drive = 0.0f;     // 0..1
    float pan = 0.0f;       // -1..1
    float level = 0.0f;     // dB, -60..6
    float velocity = 0.7f;  // 0..1, how much how hard it's hit counts
    float start = 0.0f;     // sample: where it starts, 0..0.95 of the file

    // Effects only this pad's sound goes through, in order, before it joins
    // the other pads. Their parameters are "p<N>.fx<K>.<id>" (K from 1).
    std::vector<PadEffect> effects;

    std::string displayName() const;
    std::string displayColour() const;
};

// What a drum rack holds: its pads (16 per bank) and a volume. Kept as JSON
// in the slot's SlotSpec::code (slot kind "drums"), so it is saved with the
// project, undone with everything else and shared as a preset file:
//   {"format": "signalbox-drums", "name": "...", "banks": 1, "volume": 0,
//    "pads": [{"note": 36, "source": "synth", "model": "kick", ...}, ...]}
struct DrumKit {
    static constexpr int kPadsPerBank = 16;
    static constexpr int kMaxBanks = 8;
    static constexpr int kMaxPads = kPadsPerBank * kMaxBanks;
    // The parameters of each pad, in order ("p1.tune", "p1.decay", ...).
    static const std::vector<std::string>& padParams();

    std::string name;
    int banks = 1;
    float volume = 0.0f;  // dB
    std::vector<DrumPad> pads;  // always banks * 16

    // A kit of `banks` empty pads on notes 36 up.
    static DrumKit empty(int banks = 1);
    // A WAV folder as a kit: each file on a pad, by its name's note ("36
    // kick.wav") or in name order. False when the folder has no WAV files.
    static bool fromFolder(const std::string& folder, DrumKit& out, std::string& error);
    // The built-in kits: synthesized kits with the character of classic
    // machines, and empty pads for samples.
    struct Preset {
        std::string id, name, description;
    };
    static const std::vector<Preset>& presets();
    static bool preset(const std::string& id, DrumKit& out);

    // A pad playing a synth voice, with the sound that suits it (its note is
    // the voice's General MIDI note), or a sample, with neutral sound values.
    static DrumPad voicePad(const std::string& model, const std::string& character = "analog");
    static DrumPad samplePad(const std::string& path);
    static bool parse(const std::string& json, DrumKit& out, std::string& error);
    std::string toJson() const;
    // Keeps pads at banks * 16 (adding empty ones on free notes).
    void fit();
    // The first pad on this note, or -1.
    int padForNote(int note) const;
    // A pad's parameter value by name ("tune", ...); value 0 for unknown names.
    static float padValue(const DrumPad& pad, const std::string& param);
    static bool setPadValue(DrumPad& pad, const std::string& param, float value);
};

// The drum rack instrument (slot kind "drums"). A drum machine track holds
// one with a synthesized kit; the drum rack track holds one with empty pads
// for samples. Its parameters are "volume" and, for every pad,
// "p<N>.tune", "p<N>.decay", ... (DrumKit::padParams()); after those come the
// parameters of the pads' own effects, "p<N>.fx<K>.<id>".
class DrumRack final : public Processor {
public:
    DrumRack();
    ~DrumRack() override;

    // Message thread. Makes the rack play `kit`: samples are read here (and
    // reused when a path stays). Pads whose sample can't be read stay silent,
    // with the reason in padErrors(). Sounds already ringing keep ringing.
    // Parameter values go back to the kit's (the mixer then puts back the
    // ones set by hand or automation).
    // Pads' effects are loaded with `load` (null: pads with effects play
    // without them); an effect that stays in its place on its pad is kept as
    // it is, so it keeps its sound and state. An effect that can't be loaded
    // is left out, with the reason in effectErrors().
    using LoadEffect = std::function<std::unique_ptr<Processor>(const PadEffect&, std::string& error)>;
    void apply(const DrumKit& kit, const LoadEffect& load = nullptr);
    const DrumKit& kit() const { return kit_; }
    const std::map<int, std::string>& padErrors() const { return errors_; }
    // By "p<N>.fx<K>".
    const std::map<std::string, std::string>& effectErrors() const { return fxErrors_; }

    // Message thread: plays a pad now (velocity 0..1), as if its note came
    // in; or stops a gated pad. For panels, the API and pad controllers.
    void hit(int pad, float velocity);
    void release(int pad);

    // Any thread: what each pad is doing, for lights. `hits` counts every
    // time it has started (a change means it was hit), `playing` how many of
    // its sounds are ringing, `peak` its loudest sample since last asked.
    struct PadActivity {
        uint32_t hits = 0;
        int playing = 0;
        float peak = 0.0f;
    };
    PadActivity activity(int pad);

    // Processor.
    void prepare(double sampleRate, int maxBlockSize) override;
    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                 const TimeInfo& time) override;
    void reset() override;
    bool isInstrument() const override { return true; }
    const char* name() const override { return title_.c_str(); }
    void setTitle(std::string t) { title_ = t.empty() ? std::string("Drum Rack") : std::move(t); }
    std::vector<ParameterInfo> parameters() const override;
    void setParameter(int index, float value) override;
    // Each pad effect's own saveState(), by "p<N>.fx<K>".
    std::string saveState() const override;
    void loadState(const std::string& state) override;

private:
    static constexpr int kVoices = 48;
    static constexpr int kParams = 10;  // per pad, in DrumKit::padParams() order
    struct Live;  // a kit ready for the audio thread
    struct Voice;
    struct Chain;  // one pad's effects, with the buffer its sound collects in
    struct Command {
        int pad = 0;
        float velocity = 0.0f;  // 0: release
    };

    void startPad(int pad, float velocity);
    void stopPad(int pad);
    void render(float* const* audio, int numChannels, int from, int to);
    void adopt();  // audio thread: picks up a new Live
    void freeRetired();

    std::string title_ = "Drum Rack";
    DrumKit kit_;
    std::map<int, std::string> errors_;
    std::map<std::string, std::string> fxErrors_;
    // Message thread: each pad's loaded effects with what they were loaded from.
    struct Loaded {
        PadEffect from;
        std::shared_ptr<Processor> processor;
    };
    std::map<int, std::vector<Loaded>> fx_;
    std::vector<std::shared_ptr<Chain>> chains_;  // the chains of the kit given last
    int maxBlock_ = 512;
    bool prepared_ = false;
    std::map<std::string, std::shared_ptr<const AudioData>> cache_;  // message thread
    std::atomic<Live*> pending_{nullptr};
    Live* live_ = nullptr;  // audio thread
    std::array<Live*, 8> old_{};  // audio thread: kits voices still play from
    SpscQueue<Live*> retired_{32};
    SpscQueue<Command> commands_{256};
    std::unique_ptr<Voice[]> voices_;
    uint32_t ageCounter_ = 0;
    uint32_t seed_ = 12345;
    double sampleRate_ = 48000.0;
    std::atomic<float> volume_{1.0f};
    std::unique_ptr<std::array<std::atomic<float>, kParams>[]> values_;  // per pad
    std::unique_ptr<std::atomic<uint32_t>[]> hits_;
    std::unique_ptr<std::atomic<int>[]> playing_;
    std::unique_ptr<std::atomic<float>[]> peaks_;
    std::vector<ParameterInfo> infos_;
    int numPads_ = 16;  // audio thread copy is in Live
};

}  // namespace signalbox
