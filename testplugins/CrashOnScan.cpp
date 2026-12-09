// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A test plugin that crashes the process that loads it, but only when the
// environment variable MAINSPRING_CRASH_TEST_PLUGIN is set to 1. Mainspring's
// tests set it to prove that a crashing plugin cannot take the app down while
// plugins are scanned. Without the variable it is a harmless pass-through.
#include <cstdlib>
#include <juce_audio_processors/juce_audio_processors.h>

namespace {

bool crashArmed() {
    const char* v = std::getenv("MAINSPRING_CRASH_TEST_PLUGIN");
    return v != nullptr && std::string(v) == "1";
}

// Crash as soon as the plugin binary is loaded, like a plugin with a broken
// static initializer or a failed copy-protection check.
const bool crashedOnLoad = [] {
    if (crashArmed()) std::abort();
    return false;
}();

class PassThrough final : public juce::AudioProcessor {
public:
    PassThrough()
        : AudioProcessor(BusesProperties()
                             .withInput("Input", juce::AudioChannelSet::stereo(), true)
                             .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {}
    const juce::String getName() const override { return "Mainspring Crash On Scan"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    bool hasEditor() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    void getStateInformation(juce::MemoryBlock&) override {}
    void setStateInformation(const void*, int) override {}
};

}  // namespace

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    if (crashArmed()) std::abort();
    juce::ignoreUnused(crashedOnLoad);
    return new PassThrough();
}
