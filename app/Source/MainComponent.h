// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <atomic>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <memory>

#include "PluginScanner.h"
#include "mainspring/Engine.h"

namespace mainspring::app {

class HostedPlugin;

// The spike-stage window: a transport, one row per clock, one row per track,
// and a log. Deliberately plain; the real interface comes later.
class MainComponent final : public juce::Component, private juce::AudioIODeviceCallback, private juce::Timer {
public:
    MainComponent();
    ~MainComponent() override;

    void resized() override;
    void paint(juce::Graphics&) override;

private:
    class ClockRow;
    class TrackRow;
    struct TrackState;

    // Audio thread.
    void audioDeviceIOCallbackWithContext(const float* const* inputs, int numInputs, float* const* outputs,
                                          int numOutputs, int numSamples,
                                          const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;

    // Message thread.
    void timerCallback() override;
    void loadScene(const juce::String& json, const juce::String& name);
    void rebuildRows();
    void showAudioSettings();
    void scanPlugins();
    void choosePlugin(int track);
    void loadPlugin(int track, const juce::PluginDescription& desc);
    void openEditor(int track);
    void closeEditor(int track);
    void chooseFaustFile(int track);
    void log(const juce::String& line);
    juce::File appDataDir() const;

    juce::AudioDeviceManager deviceManager_;
    std::unique_ptr<Engine> engine_;
    juce::String sceneName_;

    juce::AudioPluginFormatManager formats_;
    std::unique_ptr<PluginScanner> scanner_;
    std::atomic<bool> scanning_{false};

    juce::TextButton audioButton_{"Audio settings"}, playButton_{"Play"}, stopButton_{"Stop"},
        sceneButton_{"Open scene..."}, scanButton_{"Scan plugins"};
    juce::ToggleButton toneButton_{"Test tone"};
    juce::Label statusLabel_;
    juce::OwnedArray<ClockRow> clockRows_;
    juce::OwnedArray<TrackRow> trackRows_;
    std::vector<std::unique_ptr<TrackState>> tracks_;
    juce::TextEditor log_;

    std::unique_ptr<juce::FileLogger> sessionLog_;
    juce::uint32 startedMs_ = 0;
    juce::uint32 lastLogMs_ = 0;

    // Written by the audio thread, read by the timer.
    std::atomic<int64_t> callbacks_{0};
    std::atomic<int64_t> lateCallbacks_{0};
    std::atomic<double> cpuLoad_{0.0};
    double sampleRate_ = 48000.0;
    int bufferSize_ = 512;

    std::unique_ptr<juce::FileChooser> chooser_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};

}  // namespace mainspring::app
