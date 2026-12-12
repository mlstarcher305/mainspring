// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "signalbox/Processor.h"
#include "signalbox/Retire.h"
#include "signalbox/Session.h"

namespace signalbox {

// A rack: several chains of devices side by side inside one slot.
//
// An audio rack gives every chain a copy of the slot's input and adds their
// outputs together (parallel processing: a dry chain next to a crushed
// one). An instrument rack sends MIDI to each chain whose key and velocity
// zones take the note, so chains can layer or split the keyboard; each
// chain's first device is its instrument. A chain selector (0 to 127) turns
// on only the chains whose selector zone holds it.
//
// Macros are knobs on the rack itself. Each one moves any number of the
// devices' parameters, each over its own range. Everything a person can turn
// is a parameter of the rack's slot, so automation, MIDI learn and the mix
// strip work with no extra plumbing:
//   macro1 .. macroN       the macros (0 .. 1)
//   select                 the chain selector (0 .. 127)
//   <chain>.vol            a chain's volume (linear gain 0 .. 2)
//   <chain>.pan            a chain's pan (-1 .. 1)
//   <chain>.on             a chain on (1) or off (0)
//   <device>.on            a device on (1) or bypassed (0)
//   <device>.<param id>    any parameter of a device in the rack
//   <mod>.<setting>        a modulator's settings (rate, depth, ...)
// Chain, device and modulator ids ("c1", "d4", "m2") never change once given out.
//
// Modulators move macros by themselves: an LFO (free in Hz or locked to the
// track's own clock), random (sample and hold, smoothable), a step
// sequencer, an envelope from the notes the rack hears, an envelope
// follower on the audio, and "signal", a plain 0..1 input that anything able
// to set a parameter can drive (automation and signal lanes, MIDI, OSC and
// the API, extensions). Each modulator adds its output times an amount
// (-1..1) to the macros it targets, on top of where the macro knob sits.
//
// The structure is a RackSpec, kept as JSON in the slot's SlotSpec::code
// (slot kind "rack"). Changing it with apply() reuses the devices that stay
// and loads only new ones, so a running plugin keeps its sound and state.
struct RackSpec {
    struct Device {
        std::string id;  // "d1", "d2", ...
        SlotSpec spec;   // what to load, as for a slot
    };
    struct Chain {
        std::string id;  // "c1", "c2", ...
        std::string name;
        int keyLo = 0, keyHi = 127;    // notes this chain plays (instrument racks)
        int velLo = 1, velHi = 127;    // velocities this chain plays (instrument racks)
        int selectLo = 0, selectHi = 127;  // chain selector values that turn it on
        std::vector<Device> devices;
    };
    struct Mapping {
        std::string device;  // a device id
        std::string param;   // that device's parameter id
        float min = 0.0f, max = 1.0f;  // the parameter's value at macro 0 and macro 1
    };
    struct Macro {
        std::string name;  // "" shows "Macro N"
        std::vector<Mapping> maps;
    };
    struct ModTarget {
        int macro = 0;        // macro index (0-based; "macro": 1 in JSON is the first)
        float amount = 0.5f;  // -1 .. 1, how far the modulator moves it
    };
    struct Modulator {
        std::string id;   // "m1", "m2", ...
        std::string type; // "lfo", "random", "steps", "envelope", "follower", "signal"
        std::string name;
        int steps = 8;    // steps: how many (1 .. 32)
        std::vector<ModTarget> targets;
    };

    std::string type = "audio";  // "audio" or "instrument"
    std::vector<Chain> chains;
    std::vector<Macro> macros;  // 1 .. 16; a new rack has 8
    std::vector<Modulator> modulators;
    int nextId = 1;             // for new chain and device ids

    static constexpr int kMaxMacros = 16;
    static constexpr int kMaxChains = 32;
    static constexpr int kMaxDevices = 64;  // per chain
    static constexpr int kMaxModulators = 16;
    static constexpr int kMaxSteps = 32;
    // The modulator types, and the settings (parameter ids after "<mod>.") each has.
    static const std::vector<std::string>& modulatorTypes();

    // A new, empty rack: one chain, 8 macros.
    static RackSpec empty(const std::string& type);
    // Reads and checks the JSON in SlotSpec::code; false with a reason when it is not a rack.
    static bool parse(const std::string& json, RackSpec& out, std::string& error);
    std::string toJson() const;
    // The next unused id with this prefix ("c", "d" or "m"); bumps nextId.
    std::string newId(const char* prefix);
    const Chain* chain(const std::string& id) const;
    Chain* chain(const std::string& id);
    const Device* device(const std::string& id) const;
    Device* device(const std::string& id);
    const Modulator* modulator(const std::string& id) const;
};

class Rack final : public Processor {
public:
    // Loads one device (on the message thread) for apply().
    using Load = std::function<SlotLoadResult(const SlotSpec&)>;

    Rack();
    ~Rack() override;

    // Message thread. Makes the rack match `spec`: devices with the same id
    // and source stay as they are, new ones are loaded with `load`, removed
    // ones are freed once the audio thread lets go. A device that fails to
    // load leaves a gap (its chain passes audio through) and its error in
    // deviceErrors(). Returns false only when the spec itself is unusable,
    // or would change a playing rack's type (load a new rack for that).
    bool apply(const RackSpec& spec, const Load& load, std::string& error);
    const RackSpec& spec() const { return spec_; }
    // Message thread: the loaded device with this id, or null.
    Processor* device(const std::string& id) const;
    const std::map<std::string, std::string>& deviceErrors() const { return errors_; }
    // Message thread. Frees what the audio thread has finished with.
    int collectGarbage() { return retired_.collect(); }

    // Processor.
    void prepare(double sampleRate, int maxBlockSize) override;
    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                 const TimeInfo& time) override;
    void reset() override;
    bool isInstrument() const override { return instrument_.load(std::memory_order_relaxed); }
    const char* name() const override { return title_.c_str(); }
    // Message thread, before it goes live: what name() says.
    void setTitle(std::string title) { title_ = title.empty() ? std::string("Rack") : std::move(title); }
    std::vector<ParameterInfo> parameters() const override { return infos_; }
    void setParameter(int index, float value) override;
    int latencySamples() const override;
    // What the rack's devices show, in chain and device order: ids are "DEVICE.ID" ("d2.gain reduction", as its parameters are "d2.gain"),
    // names "Device: Name". Both are for the message thread here, because a rack's devices can change
    // while it is live.
    std::vector<ReadoutInfo> readouts() const override;
    float readout(int index) const override;
    // A rack takes a sidechain key when a device in it does; every such
    // device hears the same key.
    bool takesSidechain() const override { return takesKey_.load(std::memory_order_relaxed); }
    void setSidechain(const float* const* key, int channels) override {
        key_ = channels > 0 ? key : nullptr;
        keyChannels_ = channels;
    }
    // Any thread, for meters and knob rings: where each macro is now with its
    // modulation (0..1), and each modulator's output (lfo and random -1..1,
    // the others 0..1), by index.
    float macroNow(int macro) const;
    float modulatorNow(int modulator) const;
    // Each device's own saveState(), by device id.
    std::string saveState() const override;
    void loadState(const std::string& state) override;

private:
    struct Layout;
    void publish(std::unique_ptr<Layout> next, std::vector<std::unique_ptr<Processor>> removed);
    void applyMacro(Layout& l, int macro, float value);
    void runModulators(Layout& l, const float* const* in, int nch, int n, std::span<const MidiEvent> midi, const TimeInfo& time);

    RackSpec spec_;
    std::string title_ = "Rack";
    std::vector<ParameterInfo> infos_;
    std::map<std::string, std::unique_ptr<Processor>> devices_;  // by device id
    std::map<std::string, SlotSpec> loadedFrom_;                 // what each device was loaded from
    std::map<std::string, std::string> errors_;
    double sampleRate_ = 48000.0;
    int maxBlock_ = 512;
    bool prepared_ = false;
    std::atomic<bool> instrument_{false};
    std::atomic<bool> takesKey_{false};
    const float* const* key_ = nullptr;  // audio thread, for the next process()
    int keyChannels_ = 0;

    // Audio thread scratch, sized in prepare().
    std::vector<std::vector<float>> chain_, dry_, sum_;
    std::vector<MidiEvent> midi_;

    std::atomic<float> macroNow_[RackSpec::kMaxMacros] = {};
    std::atomic<float> modNow_[RackSpec::kMaxModulators] = {};
    float lastOut_ = 0.0f;  // audio thread: the rack's output level last block (followers in instrument racks)

    std::atomic<Layout*> layout_{nullptr};
    AudioEpoch epoch_;
    RetireList retired_{epoch_};
};

}  // namespace signalbox
