// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <atomic>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <map>
#include <memory>

#include "SyncDevices.h"
#include "ArrangeView.h"
#include "DeviceView.h"
#include "MixerView.h"
#include "AudioEditor.h"
#include "PianoRoll.h"
#include "PluginScanner.h"
#include "signalbox/Session.h"
#include "signalbox/api/ApiHost.h"

namespace signalbox::app {

// The main window: a toolbar with the transport and project buttons, one
// strip per clock, the arrange view with the tracks, and a log.
//
// Everything goes through a Session, the same interface the public API and
// the tests use. The window only draws what Session::state() says.
class MainComponent final : public juce::Component,
                            public ArrangeHost,
                            private juce::AudioIODeviceCallback,
                            private juce::Timer {
public:
    // Open (or bring to the front) the mixer and extension windows.
    void showMixer();
    void showExtensions();
    MainComponent();
    ~MainComponent() override;

    void resized() override;
    void paint(juce::Graphics&) override;
    void lookAndFeelChanged() override;
    bool keyPressed(const juce::KeyPress& key) override;

    // Asks about unsaved changes, then calls `quit` unless cancelled.
    void requestQuit(std::function<void()> quit);
    juce::String windowTitle() const;

    // ArrangeHost.
    Session& session() override { return *session_; }
    int numAudioInputs() const override { return numInputs_.load(); }
    void toggleSandbox(const std::string& trackId, int slot);
    void showInstrumentMenu(const std::string& trackId, juce::Component& target) override;
    void showEffectsMenu(const std::string& trackId, juce::Component& target) override;
    void showDevices(const std::string& trackId) override;
    void openEditors(const std::string& trackId) override;
    void openPianoRoll(const std::string& trackId, const std::string& clipId) override;
    void openAudioEditor(const std::string& trackId, const std::string& clipId) override;
    void paintOverChildren(juce::Graphics& g) override;
    void log(const juce::String& line) override;

private:
    class ClockRow;

    // Audio thread.
    void audioDeviceIOCallbackWithContext(const float* const* inputs, int numInputs, float* const* outputs,
                                          int numOutputs, int numSamples,
                                          const juce::AudioIODeviceCallbackContext& context) override;
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;

    // Message thread.
    void timerCallback() override;
    void onSessionEvent(const SessionEvent& e);
    void rebuildClockRows();
    void showAudioSettings();
    void scanPlugins();
    void showAddMenu();
    void showDemoMenu();
    void newProject();
    void openProject();
    void saveProject(bool saveAs, std::function<void()> then = {});
    void chooseFaustFile(const std::string& trackId, int slot);
    void setSlot(const std::string& trackId, int slot, const SlotSpec& spec);
    void addPluginItems(juce::PopupMenu& menu, bool instruments, int baseId, std::vector<SlotSpec>& specs);
    void closeEditor(const std::string& key);
    void closeEditorsFor(const std::string& trackId);
    void toggleRecord();
    // The dock under the arrange view shows one of: the mix view, the piano
    // roll, or the log.
    enum class DockTab { Mix, Devices, Editor, Log };
    void setDock(DockTab tab);
    void showTrackSlotMenu(const std::string& trackId, int slot, juce::Component& target);
    void showThemeMenu();
    void showBusSlotMenu(const std::string& busId, int slot, juce::Component& target);
    void startApi();
    void setAllowRemote(bool allow);
    juce::File appDataDir() const;
    juce::File defaultProjectsDir() const;

    juce::AudioDeviceManager deviceManager_;
    juce::AudioPluginFormatManager formats_;
    std::unique_ptr<PluginScanner> scanner_;
    std::atomic<bool> scanning_{false};
    std::unique_ptr<Session> session_;
    std::unique_ptr<SyncDevices> sync_;  // MIDI clock out and Ableton Link
    juce::TextButton syncButton_{"Sync"};
    // Show-safe mode (performance): the button, and what the window last applied.
    juce::TextButton showButton_{"Show"};
    bool showShown_ = false;
    void applyShowSafe(bool on);
    int listenerId_ = 0;
    SessionState state_;

    juce::TextButton newButton_{"New"}, openButton_{"Open..."}, saveButton_{"Save"}, demoButton_{"Demos"}, undoButton_{"Undo"}, redoButton_{"Redo"},
        stopButton_{"Stop"}, playButton_{"Play"}, recordButton_{"Record"}, loopButton_{"Loop"},
        addButton_{"Add track"}, audioButton_{"Audio"}, scanButton_{"Scan"}, mixerButton_{"Mixer"},
        themeButton_{"Theme"}, mixTab_{"Mix"}, devicesTab_{"Devices"}, editorTab_{"Editor"}, logTab_{"Log"}, extensionsButton_{"Extensions"};
    juce::ToggleButton toneButton_{"Test tone"};
    // The public API (M5): WebSocket and OSC, same calls as the window.
    std::unique_ptr<api::ApiHost> api_;
    juce::ToggleButton remoteButton_{"Phone"};
    juce::Label positionLabel_, statusLabel_;
    juce::OwnedArray<ClockRow> clockRows_;
    std::vector<std::string> clockIds_;
    ArrangeView arrange_{*this};
    juce::TextEditor log_;
    std::unique_ptr<PianoRoll> pianoRoll_;  // docked under the arrange view while open
    std::unique_ptr<AudioEditor> audioEditor_;
    juce::Component* editor_ = nullptr;  // the one the Editor tab shows

    std::map<std::string, std::unique_ptr<juce::DocumentWindow>> editors_;
    std::unique_ptr<juce::DocumentWindow> extensionsWindow_;  // M11, ExtensionBrowser.cpp
    std::unique_ptr<MixerView> mixer_;  // docked, MixerView.cpp
    std::unique_ptr<DeviceView> devices_;  // docked, DeviceView.cpp
    class DockGrip;
    std::unique_ptr<DockGrip> dockGrip_;
    DockTab dockTab_ = DockTab::Log;
    int dockHeight_ = 360, logHeight_ = 110;
    // Control changes for MIDI learn and learned controls (message thread).
    class ControlInput;
    std::unique_ptr<ControlInput> controlInput_;
    std::unique_ptr<juce::FileChooser> chooser_;
    std::unique_ptr<juce::FileLogger> sessionLog_;
    juce::uint32 startedMs_ = 0;
    juce::uint32 lastLogMs_ = 0;

    // MIDI in: the collector is fed by device threads and read in the callback.
    juce::MidiMessageCollector midiCollector_;
    juce::MidiBuffer midiBlock_;
    std::vector<MidiEvent> midiEvents_;

    // Written by the audio thread, read by the timer.
    std::atomic<int64_t> lateCallbacks_{0};
    std::atomic<double> cpuLoad_{0.0};
    std::atomic<int> numInputs_{0};
    double sampleRate_ = 48000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};

}  // namespace signalbox::app
