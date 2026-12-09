// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "signalbox/Processor.h"

namespace signalbox::app {

namespace sandbox {
struct Shared;
}

// A plugin running in its own process (M11): the same Signalbox binary,
// started with --plugin-sandbox, loads the plugin and processes each block
// that this side hands it through shared memory. If the plugin crashes or
// stops answering, only that helper goes; the slot then goes silent (an
// instrument) or passes audio through (an effect), and the rest of the
// session keeps playing.
//
// Per block the audio thread writes the input, MIDI, parameter changes and
// the track's time into shared memory, wakes the helper through a pipe and
// waits for its answer up to a deadline (80% of the block's length, at
// least 2 ms). A late answer costs that slot's block, not the session.
//
// Everything else (loading, state, the editor window) goes through a second
// pipe pair from the message thread.
class SandboxedPlugin final : public Processor {
public:
    // Starts a helper and loads the plugin in it. Returns null with `error`
    // set when the helper could not start or the plugin would not load
    // (including a plugin that crashes while loading).
    static std::unique_ptr<SandboxedPlugin> create(const juce::PluginDescription& description, double sampleRate,
                                                   int maxBlock, std::string& error);
    ~SandboxedPlugin() override;

    void prepare(double sampleRate, int maxBlockSize) override;
    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                 const TimeInfo& time) override;
    void reset() override;
    bool isInstrument() const override { return instrument_; }
    const char* name() const override { return name_.c_str(); }
    std::vector<ParameterInfo> parameters() const override { return params_; }
    void setParameter(int index, float value) override;
    int latencySamples() const override;
    std::string saveState() const override;
    void loadState(const std::string& state) override;

    // Opens (or brings forward) the plugin's own window, shown by the helper.
    bool showEditor(const juce::String& title);
    // True once the helper has crashed or quit; the slot stays silent or
    // passes audio through until the plugin is loaded again.
    bool failed() const { return dead_.load(std::memory_order_relaxed); }
    // Blocks that got no answer in time.
    int64_t lateBlocks() const { return late_.load(std::memory_order_relaxed); }
    int pid() const { return pid_; }

private:
    SandboxedPlugin() = default;
    bool start(std::string& error);
    // A control request from a non-audio thread: JSON (and optional raw
    // bytes) in, the same out. Returns false if the helper did not answer.
    bool control(int op, const std::string& request, std::string& reply, int timeoutMs) const;
    void bypass(float* const* audio, int numChannels, int numFrames) const;

    int pid_ = -1;
    int audioReq_ = -1, audioResp_ = -1, ctlReq_ = -1, ctlResp_ = -1;
    sandbox::Shared* shared_ = nullptr;
    size_t sharedBytes_ = 0;
    mutable std::mutex ctlMutex_;

    std::string name_;
    bool instrument_ = false;
    std::vector<ParameterInfo> params_;
    double sampleRate_ = 48000.0;

    // Audio thread only.
    struct Pending {
        int index;
        float value;
    };
    std::vector<Pending> pending_;
    bool inFlight_ = false;
    bool resetRequested_ = false;

    std::atomic<bool> dead_{false};
    std::atomic<int64_t> late_{0};
};

// The helper process's side: call from the app's initialise() when the
// command line has --plugin-sandbox. The returned object serves the host
// until the host goes away, then quits the app; keep it until shutdown().
struct PluginSandboxHelper {
    virtual ~PluginSandboxHelper() = default;
};
std::unique_ptr<PluginSandboxHelper> startPluginSandbox(const juce::StringArray& args);

}  // namespace signalbox::app
