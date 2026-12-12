// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "HostedPlugin.h"

namespace signalbox::app {

HostedPlugin::HostedPlugin(std::unique_ptr<juce::AudioPluginInstance> instance) : plugin_(std::move(instance)) {
    const auto desc = plugin_->getPluginDescription();
    name_ = desc.name;
    midiEffect_ = plugin_->isMidiEffect() ||
                  (plugin_->acceptsMidi() && plugin_->producesMidi() && plugin_->getTotalNumOutputChannels() == 0);
    instrument_ = !midiEffect_ &&
                  (desc.isInstrument || (plugin_->getTotalNumInputChannels() == 0 && plugin_->acceptsMidi()));
    plugin_->enableAllBuses();
    // Input channels after the main input bus are the plugin's sidechain.
    mainInputs_ = plugin_->getMainBusNumInputChannels();
    keyInputs_ = instrument_ || midiEffect_ ? 0 : juce::jmax(0, plugin_->getTotalNumInputChannels() - mainInputs_);
    plugin_->setPlayHead(this);
}

HostedPlugin::~HostedPlugin() {
    plugin_->setPlayHead(nullptr);
    plugin_->releaseResources();
}

void HostedPlugin::prepare(double sampleRate, int maxBlockSize) {
    sampleRate_ = sampleRate;
    plugin_->setRateAndBufferSizeDetails(sampleRate, maxBlockSize);
    plugin_->prepareToPlay(sampleRate, maxBlockSize);
    const int channels = juce::jmax(2, plugin_->getTotalNumInputChannels(), plugin_->getTotalNumOutputChannels());
    scratch_.setSize(channels, maxBlockSize, false, true, false);
    midi_.ensureSize(16384);
}

void HostedPlugin::reset() { plugin_->reset(); }

std::vector<ParameterInfo> HostedPlugin::parameters() const {
    std::vector<ParameterInfo> out;
    const auto& params = plugin_->getParameters();
    for (int i = 0; i < params.size(); ++i) {
        auto* p = params[i];
        juce::String id = juce::String(i);
        if (auto* hosted = plugin_->getHostedParameter(i)) id = hosted->getParameterID();
        if (id.isEmpty()) id = juce::String(i);
        out.push_back({id.toStdString(), p->getName(100).toStdString(), 0.0f, 1.0f, p->getDefaultValue()});
    }
    return out;
}

std::string HostedPlugin::parameterText(int index, float value) const {
    const auto& params = plugin_->getParameters();
    if (index < 0 || index >= params.size()) return {};
    auto* p = params[index];
    juce::String text = p->getText(juce::jlimit(0.0f, 1.0f, value), 64).trim();
    if (text.isEmpty()) return {};
    // Most plugins leave the unit out of the text and give it separately.
    const juce::String unit = p->getLabel().trim();
    if (unit.isNotEmpty() && !text.endsWithIgnoreCase(unit)) text << " " << unit;
    return text.toStdString();
}

void HostedPlugin::setParameter(int index, float value) {
    const auto& params = plugin_->getParameters();
    if (index >= 0 && index < params.size()) params[index]->setValue(juce::jlimit(0.0f, 1.0f, value));
}

void HostedPlugin::process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                           const TimeInfo& time) {
    time_ = time;
    lastBpm_.store(time.bpm, std::memory_order_relaxed);
    if (time.bpm < minBpm_.load(std::memory_order_relaxed)) minBpm_.store(time.bpm, std::memory_order_relaxed);
    if (time.bpm > maxBpm_.load(std::memory_order_relaxed)) maxBpm_.store(time.bpm, std::memory_order_relaxed);

    const int n = juce::jmin(numFrames, scratch_.getNumSamples());
    const int ch = scratch_.getNumChannels();
    for (int c = 0; c < ch; ++c) {
        const int k = c - mainInputs_;
        if (keyInputs_ > 0 && k >= 0 && k < keyInputs_ && key_)
            scratch_.copyFrom(c, 0, key_[juce::jmin(k, keyChannels_ - 1)], n);
        else if (!instrument_ && c < numChannels && (keyInputs_ == 0 || c < mainInputs_))
            scratch_.copyFrom(c, 0, audio[c], n);
        else
            scratch_.clear(c, 0, n);
    }
    key_ = nullptr;  // good for this block only
    midi_.clear();
    for (const auto& e : midi) {
        const juce::uint8 bytes[3] = {e.status, e.data1, e.data2};
        midi_.addEvent(bytes, 3, e.offset);
    }

    juce::AudioBuffer<float> view(scratch_.getArrayOfWritePointers(), ch, n);
    plugin_->processBlock(view, midi_);

    const int outs = juce::jmin(numChannels, juce::jmax(1, plugin_->getTotalNumOutputChannels()));
    for (int c = 0; c < numChannels; ++c) {
        const float* src = scratch_.getReadPointer(juce::jmin(c, outs - 1));
        if (instrument_)
            juce::FloatVectorOperations::add(audio[c], src, n);
        else
            juce::FloatVectorOperations::copy(audio[c], src, n);
    }
    blocks_.fetch_add(1, std::memory_order_relaxed);
}

void HostedPlugin::processMidi(std::span<const MidiEvent> in, MidiSink& out, int numFrames, const TimeInfo& time) {
    time_ = time;
    lastBpm_.store(time.bpm, std::memory_order_relaxed);
    const int n = juce::jmin(numFrames, scratch_.getNumSamples());
    scratch_.clear(0, n);  // some MIDI effects still want an audio bus; it stays silent
    midi_.clear();
    for (const auto& e : in) {
        const juce::uint8 bytes[3] = {e.status, e.data1, e.data2};
        midi_.addEvent(bytes, 3, e.offset);
    }
    juce::AudioBuffer<float> view(scratch_.getArrayOfWritePointers(), scratch_.getNumChannels(), n);
    plugin_->processBlock(view, midi_);
    // What the plugin left in the buffer is what it plays.
    for (const auto meta : midi_) {
        const auto msg = meta.getMessage();
        const auto* raw = msg.getRawData();
        if (msg.getRawDataSize() < 1 || raw[0] < 0x80 || raw[0] >= 0xF0) continue;  // channel messages only
        out.push(juce::jlimit(0, juce::jmax(0, numFrames - 1), meta.samplePosition), raw[0],
                 msg.getRawDataSize() > 1 ? raw[1] : 0, msg.getRawDataSize() > 2 ? raw[2] : 0);
    }
    blocks_.fetch_add(1, std::memory_order_relaxed);
}

juce::Optional<juce::AudioPlayHead::PositionInfo> HostedPlugin::getPosition() const {
    PositionInfo p;
    p.setBpm(time_.bpm);
    p.setTimeSignature(TimeSignature{time_.meter.numerator, time_.meter.denominator});
    p.setPpqPosition(time_.quarterPosition);
    p.setPpqPositionOfLastBarStart(time_.barStartQuarter);
    p.setTimeInSamples(time_.timelineSample);
    p.setTimeInSeconds(static_cast<double>(time_.timelineSample) / sampleRate_);
    p.setBarCount(static_cast<int64_t>(time_.barStartQuarter / time_.meter.quartersPerBar() + 0.5));
    p.setIsPlaying(time_.playing);
    p.setIsLooping(false);
    return p;
}

std::string HostedPlugin::saveState() const {
    juce::MemoryBlock block;
    plugin_->getStateInformation(block);
    if (block.getSize() == 0) return {};
    return block.toBase64Encoding().toStdString();
}

void HostedPlugin::loadState(const std::string& state) {
    juce::MemoryBlock block;
    if (state.empty() || !block.fromBase64Encoding(juce::String(state))) return;
    plugin_->setStateInformation(block.getData(), static_cast<int>(block.getSize()));
}

}  // namespace signalbox::app
