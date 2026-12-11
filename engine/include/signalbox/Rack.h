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
// Chain and device ids ("c1", "d4") never change once given out.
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

    std::string type = "audio";  // "audio" or "instrument"
    std::vector<Chain> chains;
    std::vector<Macro> macros;  // 1 .. 16; a new rack has 8
    int nextId = 1;             // for new chain and device ids

    static constexpr int kMaxMacros = 16;
    static constexpr int kMaxChains = 32;
    static constexpr int kMaxDevices = 64;  // per chain

    // A new, empty rack: one chain, 8 macros.
    static RackSpec empty(const std::string& type);
    // Reads and checks the JSON in SlotSpec::code; false with a reason when it is not a rack.
    static bool parse(const std::string& json, RackSpec& out, std::string& error);
    std::string toJson() const;
    // The next unused id with this prefix ("c" or "d"); bumps nextId.
    std::string newId(const char* prefix);
    const Chain* chain(const std::string& id) const;
    Chain* chain(const std::string& id);
    const Device* device(const std::string& id) const;
    Device* device(const std::string& id);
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
    // Each device's own saveState(), by device id.
    std::string saveState() const override;
    void loadState(const std::string& state) override;

private:
    struct Layout;
    void publish(std::unique_ptr<Layout> next, std::vector<std::unique_ptr<Processor>> removed);
    void applyMacro(Layout& l, int macro, float value);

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

    // Audio thread scratch, sized in prepare().
    std::vector<std::vector<float>> chain_, dry_, sum_;
    std::vector<MidiEvent> midi_;

    std::atomic<Layout*> layout_{nullptr};
    AudioEpoch epoch_;
    RetireList retired_{epoch_};
};

}  // namespace signalbox
