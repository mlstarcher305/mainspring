// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Signalbox Sync Delay: a plain tempo-synced delay used to test that each
// plugin hears its own track's tempo. Delay time = note division at the
// host's tempo, rounded to the nearest sample.
#include <cstdlib>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

namespace {

const juce::StringArray kDivisionNames{"1/4", "1/8", "dotted 1/8", "1/16"};
constexpr double kDivisionQuarters[] = {1.0, 0.5, 0.75, 0.25};

class SyncDelay final : public juce::AudioProcessor {
public:
    SyncDelay()
        : AudioProcessor(BusesProperties()
                             .withInput("Input", juce::AudioChannelSet::stereo(), true)
                             .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {
        addParameter(mix_ = new juce::AudioParameterFloat(juce::ParameterID{"mix", 1}, "Mix", 0.0f, 1.0f, 0.35f));
        addParameter(feedback_ =
                         new juce::AudioParameterFloat(juce::ParameterID{"feedback", 1}, "Feedback", 0.0f, 0.95f, 0.4f));
        addParameter(division_ =
                         new juce::AudioParameterChoice(juce::ParameterID{"division", 1}, "Division", kDivisionNames, 1));
        // For testing crash-safe hosting: SIGNALBOX_SYNC_DELAY_FAIL=crash:N
        // aborts in the Nth block, hang:N stalls the Nth block for a second.
        const juce::String fail = juce::SystemStats::getEnvironmentVariable("SIGNALBOX_SYNC_DELAY_FAIL", {});
        failMode_ = fail.upToFirstOccurrenceOf(":", false, false);
        failAfter_ = fail.fromFirstOccurrenceOf(":", false, false).getIntValue();
    }

    const juce::String getName() const override { return "Signalbox Sync Delay"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override { return new juce::GenericAudioProcessorEditor(*this); }

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override {
        const auto out = layouts.getMainOutputChannelSet();
        return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo()) &&
               layouts.getMainInputChannelSet() == out;
    }

    void prepareToPlay(double sampleRate, int) override {
        sampleRate_ = sampleRate;
        buffer_.setSize(2, static_cast<int>(sampleRate * 4.0) + 1);
        buffer_.clear();
        write_ = 0;
    }
    void releaseResources() override {}

    void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer&) override {
        juce::ScopedNoDenormals noDenormals;
        if (failAfter_ > 0 && ++blocks_ == failAfter_) {
            if (failMode_ == "crash") std::abort();
            if (failMode_ == "hang") juce::Thread::sleep(1000);
        }
        double bpm = 120.0;
        if (auto* head = getPlayHead())
            if (auto pos = head->getPosition())
                if (auto b = pos->getBpm()) bpm = *b;
        lastBpm_.store(bpm);

        const double quarters = kDivisionQuarters[division_->getIndex()];
        const int size = buffer_.getNumSamples();
        const int delay = juce::jlimit(1, size - 1, static_cast<int>(std::lround(quarters * 60.0 / bpm * sampleRate_)));
        const float mix = mix_->get();
        const float fb = feedback_->get();
        const int channels = juce::jmin(audio.getNumChannels(), 2);

        for (int i = 0; i < audio.getNumSamples(); ++i) {
            int read = write_ - delay;
            if (read < 0) read += size;
            for (int c = 0; c < channels; ++c) {
                const float in = audio.getSample(c, i);
                const float delayed = buffer_.getSample(c, read);
                buffer_.setSample(c, write_, in + delayed * fb);
                audio.setSample(c, i, in * (1.0f - mix) + delayed * mix);
            }
            if (++write_ >= size) write_ = 0;
        }
    }

    void getStateInformation(juce::MemoryBlock& dest) override {
        juce::MemoryOutputStream s(dest, false);
        s.writeFloat(mix_->get());
        s.writeFloat(feedback_->get());
        s.writeInt(division_->getIndex());
    }
    void setStateInformation(const void* data, int size) override {
        juce::MemoryInputStream s(data, static_cast<size_t>(size), false);
        *mix_ = s.readFloat();
        *feedback_ = s.readFloat();
        *division_ = s.readInt();
    }

private:
    juce::String failMode_;
    int failAfter_ = 0, blocks_ = 0;
    juce::AudioParameterFloat* mix_ = nullptr;
    juce::AudioParameterFloat* feedback_ = nullptr;
    juce::AudioParameterChoice* division_ = nullptr;
    juce::AudioBuffer<float> buffer_;
    int write_ = 0;
    double sampleRate_ = 48000.0;
    std::atomic<double> lastBpm_{0.0};
};

}  // namespace

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SyncDelay(); }
