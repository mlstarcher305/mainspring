// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>
#include <vector>

#include "signalbox/Processor.h"

namespace signalbox::app {

// Wraps a VST3 or AU plugin so it can sit in an engine slot.
//
// Each hosted plugin gets its own play head, filled from the TimeInfo of the
// track it sits on, so a tempo-synced plugin follows its own track's clock.
class HostedPlugin final : public Processor, private juce::AudioPlayHead {
public:
    explicit HostedPlugin(std::unique_ptr<juce::AudioPluginInstance> instance);
    ~HostedPlugin() override;

    void prepare(double sampleRate, int maxBlockSize) override;
    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                 const TimeInfo& time) override;
    void reset() override;
    bool isInstrument() const override { return instrument_; }
    // An AU MIDI FX ('aumi'), or a plugin (a VST3 note effect) with MIDI in
    // and out and no audio out: it goes in the MIDI-effect chain.
    bool isMidiEffect() const override { return midiEffect_; }
    void processMidi(std::span<const MidiEvent> in, MidiSink& out, int numFrames, const TimeInfo& time) override;
    const char* name() const override { return name_.toRawUTF8(); }
    // Plugin parameters in their normalised 0..1 range, by the plugin's own id.
    std::vector<ParameterInfo> parameters() const override;
    void setParameter(int index, float value) override;
    std::string parameterText(int index, float value) const override;
    int latencySamples() const override { return plugin_->getLatencySamples(); }
    // A plugin with a sidechain input bus hears the key there (silence when
    // none is connected, as in any host).
    bool takesSidechain() const override { return keyInputs_ > 0; }
    void setSidechain(const float* const* key, int channels) override {
        key_ = channels > 0 ? key : nullptr;
        keyChannels_ = channels;
    }
    // The plugin's own state blob (getStateInformation), base64 encoded.
    std::string saveState() const override;
    void loadState(const std::string& state) override;

    juce::AudioPluginInstance& instance() { return *plugin_; }

    // What the plugin was last told, for logs and tests.
    double lastBpmSent() const { return lastBpm_.load(); }
    int64_t blocksProcessed() const { return blocks_.load(); }
    double minBpmSent() const { return minBpm_.load(); }
    double maxBpmSent() const { return maxBpm_.load(); }

private:
    juce::Optional<PositionInfo> getPosition() const override;

    std::unique_ptr<juce::AudioPluginInstance> plugin_;
    juce::String name_;
    bool instrument_ = false;
    bool midiEffect_ = false;
    int mainInputs_ = 0;
    int keyInputs_ = 0;
    const float* const* key_ = nullptr;  // audio thread, for the next process()
    int keyChannels_ = 0;
    juce::AudioBuffer<float> scratch_;
    juce::MidiBuffer midi_;
    TimeInfo time_{};
    double sampleRate_ = 48000.0;

    std::atomic<double> lastBpm_{0.0};
    std::atomic<double> minBpm_{1e9};
    std::atomic<double> maxBpm_{0.0};
    std::atomic<int64_t> blocks_{0};
};

}  // namespace signalbox::app
