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
#include "ControlFeedback.h"
#include "TrackMidiOut.h"
#include "ArrangeView.h"
#include "BrowserView.h"
#include "LibraryView.h"
#include "CueListView.h"
#include "LoudnessView.h"
#include "DeviceView.h"
#include "DrumMachineView.h"
#include "ExtensionPage.h"
#include "ExportPanel.h"
#include "MixerView.h"
#include "AudioEditor.h"
#include "FloatingPanel.h"
#include "Icons.h"
#include "CommandPalette.h"
#include "SettingsPanel.h"
#include "Workbench.h"
#include "PianoRoll.h"
#include "PluginBrowserView.h"
#include "PluginCatalog.h"
#include "PluginScanner.h"
#include "signalbox/Session.h"
#include "signalbox/TapTempo.h"
#include "signalbox/api/ApiHost.h"

namespace signalbox::app {

// The main window: a header (toolbar and one strip per clock), the arrange
// view with the tracks, and around it the Workbench's regions (left rail,
// right rail, bottom dock, floating panels, the modal) holding views: the
// mixer, the device chain, the clip editor, the log. Where views go is the
// layout, saved and switched from View > Layouts. Menus (the Mac menu bar,
// or the menu button elsewhere) hold the rest: files, demos, track types,
// settings.
//
// Everything goes through a Session, the same interface the public API and
// the tests use. The window only draws what Session::state() says.
class MainComponent final : public juce::Component,
                            public ArrangeHost,
                            public juce::ApplicationCommandTarget,
                            public juce::MenuBarModel,
                            private juce::AudioIODeviceCallback,
                            private juce::Timer {
public:
    // Shows or hides the mix view (M).
    void showMixer();
    // Shows a registered view ("cues", "stage", an extension's) by id.
    void showView(const std::string& id) { workbench_.showView(id); }
    // Opens the Settings window at a page ("audio", "plugins", "extensions",
    // "appearance", "remote").
    void showSettings(const juce::String& page = {});
    void showExtensions() { showSettings("extensions"); }
    // Shows or hides the log.
    void toggleLog();
    Workbench& workbench() { return workbench_; }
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
    void showLoudness(const std::string& strip) override;
    // Opens a track's instrument window (the selected track's when empty):
    // a plugin's editor or the Drum Machine's pads and steps.
    void openInstrumentEditor(std::string trackId);
    void openEditors(const std::string& trackId) override;
    // One slot's plugin window (brought to front if open already).
    void openSlotEditor(const std::string& trackId, int slot, bool genericIfNone);
    void openPianoRoll(const std::string& trackId, const std::string& clipId) override;
    void openAudioEditor(const std::string& trackId, const std::string& clipId) override;
    void paintOverChildren(juce::Graphics& g) override;
    void log(const juce::String& line) override;
    void importFiles(const juce::Array<juce::File>& files, const std::string& trackId, double seconds) override;
    void importItem(const LibraryItem& item, const std::string& trackId, double seconds) override {
        dropItem(trackId, -1, item, seconds);
    }
    // A library item dropped on a strip (track or group), into `slot` when it
    // is >= 0 and fits. An empty strip means a new track.
    void dropItem(const std::string& strip, int slot, const LibraryItem& item, double seconds);
    // Opens the library (view "browser"), on `section` when given.
    void showLibrary(const juce::String& section = {}) {
        if (section.isNotEmpty()) library_->showSection(section);
        workbench_.showView("browser");
    }
    void openRecent(const juce::File& project);

    // Commands: the menu items and their shortcuts. Every command is also a
    // menu item, so everything stays reachable from the keyboard and the menus.
    enum Command : juce::CommandID {
        cmdNew = 0x2001, cmdOpen, cmdSave, cmdSaveAs, cmdDemoTwoClocks,
        cmdUndo, cmdRedo,
        cmdAddAudio, cmdAddMidi, cmdAddClick, cmdAddSignal, cmdAddClock,
        cmdPlayStop, cmdRecord, cmdLoop, cmdShowSafe,
        cmdViewMix, cmdViewDevices, cmdInstrumentEditor, cmdViewLog, cmdCloseDock,
        cmdSettings, cmdExtensions, cmdScanPlugins, cmdAudioSettings,
        cmdGoToStart, cmdGoToEnd, cmdZoomIn, cmdZoomOut, cmdZoomFit,
        cmdSplit, cmdDuplicate, cmdDelete, cmdFoldGroups, cmdUnfoldGroups,
        cmdShortcuts, cmdAddMarker, cmdPrevMarker, cmdNextMarker, cmdViewBrowser, cmdImport,
        cmdCueGo, cmdViewCues, cmdViewStage, cmdViewLoudness,
        cmdExportMix, cmdCopy, cmdPaste, cmdAddDrums, cmdSnap,
        cmdFindMissing, cmdMetronome, cmdPunch, cmdQuantize, cmdCrossfade, cmdCommandPalette,
        cmdJoin, cmdBounceNew, cmdBounceSame, cmdSplitTool, cmdGroupTracks, cmdCaptureMidi,
        cmdTapTempo,
    };
    juce::ApplicationCommandManager& commands() { return commands_; }

    // ApplicationCommandTarget.
    ApplicationCommandTarget* getNextCommandTarget() override { return nullptr; }
    void getAllCommands(juce::Array<juce::CommandID>& ids) override;
    void getCommandInfo(juce::CommandID id, juce::ApplicationCommandInfo& info) override;
    bool perform(const InvocationInfo& info) override;

    // MenuBarModel.
    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex(int index, const juce::String& name) override;
    void menuItemSelected(int, int) override {}

private:
    class ClockRow;
    // Shortcuts the user changed, kept in ~/.signalbox/shortcuts.xml.
    void loadShortcuts();
    // Projects opened or saved lately, newest first (~/.signalbox/recent.json).
    void rememberProject(const std::string& path);
    juce::StringArray recent_;
    std::string recentSeen_ = "\x01";  // forces a first read
    std::string missingSeen_;           // the project last checked for missing audio
    void saveShortcuts();
    struct ShortcutSaver;
    std::unique_ptr<ShortcutSaver> shortcutSaver_;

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
    // Scans these plugin files again (Settings > Plugins > Problems, the browser).
    void retryPlugins(const juce::StringArray& files);
    // Forgets every scan result and block, then scans everything.
    void rescanAllPlugins();
    // Records why plugins were blocked and reports a finished scan.
    void finishScan(const PluginScanner::Result& r, const juce::String& what);
    // Puts a plugin on the selected track: an instrument in the instrument
    // slot, an effect in the first free insert. `state` is a preset or empty.
    void addPluginToSelected(const juce::PluginDescription& d, const std::string& state);
    // Factory programs, saved presets and "Save preset..." for a plugin slot.
    void addPresetItems(juce::PopupMenu& menu, const std::string& trackId, int slot);
    void addModulePresetItems(juce::PopupMenu& menu, const std::string& strip, int slot);
    void addMidiFxPresetItems(juce::PopupMenu& menu, const std::string& track, int index);
    void showAddMenu();
    void openDemo();
    void toggleLoop();
    // Punch on or off; switching it on takes the range dragged across the
    // lanes (or the selected clip), else the loop, else keeps its own.
    void togglePunch();
    // Cmd-Shift-P: every command, layout, view and marker in one searchable list.
    void showCommandPalette();
    // The undo history as a menu: steps undone at the top, then where the
    // project is now, then the steps that can be undone, newest first.
    // Picking one goes straight to it.
    juce::PopupMenu historyMenu();
    juce::PopupMenu clickMenu();  // where the metronome clicks: output pair, level, clock
    void mouseDown(const juce::MouseEvent& e) override;
    void layoutToolbar(juce::Rectangle<int> bar);
    juce::PopupMenu menuNamed(const juce::String& name);
    juce::String commandStatus() const;  // changes whenever a menu tick or enable changes
    void newProject();
    void newFromTemplate(const std::string& id);
    void saveAsTemplate(bool replace = false, juce::String preset = {});
    void openProject();
    void saveProject(bool saveAs, std::function<void()> then = {});
    void chooseFaustFile(const std::string& trackId, int slot);
    // The built-in sampler on a track's instrument slot: one WAV across the keys, or a kit folder.
    void chooseSamplerSource(const std::string& trackId, bool kit);
    static SlotSpec samplerSpec(const juce::File& source);
    void setSlot(const std::string& trackId, int slot, const SlotSpec& spec);
    void addPluginItems(juce::PopupMenu& menu, bool instruments, int baseId, std::vector<SlotSpec>& specs);
    void addModuleItems(juce::PopupMenu& menu, bool instruments, int baseId, std::vector<SlotSpec>& specs, bool builtins = true);
    std::vector<LibraryItem> moduleItems() const;
    std::map<std::string, juce::String> aboutByPath_;  // what each sound file is, once looked up
    // Each sound file's presets, read again every couple of seconds so a saved or removed one shows.
    std::map<std::string, std::pair<juce::uint32, std::vector<api::ModulePreset>>> presetsByPath_;
    void noteSoundUsed(const SlotSpec& spec);
    void closeEditor(const std::string& key);
    void closeEditorsFor(const std::string& trackId);
    void toggleRecord();
    // Views and layouts (Workbench, api/Layouts.h).
    void registerViews();
    // Registers the views of enabled extensions (manifest "views") and drops
    // the views of extensions turned off or removed.
    void syncExtensionViews();
    std::map<std::string, std::unique_ptr<ExtensionPage>> extensionPages_;
    std::map<std::string, nlohmann::json> extensionViewSpecs_;
    std::string extensionViewsKey_;
    int extensionViewsTick_ = 0;
    void applyLayout(const std::string& id);
    void saveLayoutAs();
    void layoutChanged();
    juce::PopupMenu layoutsMenu();
    juce::PopupMenu viewsMenu();
    void reloadLayout();  // from the store, after a change made elsewhere (the API)
    void migrateLibraryRight();  // once: the Library moves to the right rail unless customized
    int layoutGen_ = -1;  // the store's generation the window last matched
    void showTrackSlotMenu(const std::string& trackId, int slot, juce::Component& target);
    void addDrumTrack();
    void openDrumMachine(const std::string& trackId, int slot, const juce::String& trackName);
    void confirmUnsaved(std::function<void()> then);
    void chooseProjectToOpen();
    void exportMix(double fromSeconds = 0.0, double toSeconds = -1.0, const juce::String& part = {});
    void exportStretch(double fromSeconds, double toSeconds, const juce::String& name) override { exportMix(fromSeconds, toSeconds, name); }
    void finishSong() override;
    void instrumentsByName() override;
    void effectsByName() override;
    void songFromChart(const juce::String& chart, const juce::String& style) override;
    bool exportWatch_ = false;
    bool listenWatch_ = false;
    std::unique_ptr<ExportPanel> exportPanel_;
    std::vector<std::string> exportBounce_;  // groups to bounce, kept between exports
    void showBusSlotMenu(const std::string& busId, int slot, juce::Component& target);
    // Racks (RackPanel): devices to add to a chain, a device's own window,
    // and the rack items of a slot menu (new rack, group into rack, presets).
    void chooseRackDevice(bool instruments, juce::Component& target, std::function<void(const SlotSpec&)> done);
    void openRackDeviceEditor(const std::string& strip, int slot, const std::string& deviceId);
    void addRackItems(juce::PopupMenu& m, const std::string& strip, int slot, bool instrument,
                      std::function<void(const SlotSpec&)> load);
    void saveRackPreset(const std::string& strip, int slot);
    // MIDI effects: add one (index -1) or replace one; a plugin effect's window.
    void showMidiFxMenu(const std::string& trackId, int index, juce::Component& target);
    void openMidiFxEditor(const std::string& trackId, int index);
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
    std::unique_ptr<TrackMidiOut> trackMidiOut_;  // MIDI tracks play into outputs
    juce::ApplicationCommandManager commands_;
    TapTempo tapTempo_;
    juce::String lastCommandStatus_;
    // The toolbar. Icons with tooltips; rarely used things live in the menus
    // and the Settings window.
    IconButton menuButton_{"menu", "Menu: files, demos, tracks, transport, view, settings"};
    IconButton addButton_{"add", "Add a track or a clock"};
    IconButton undoButton_{"undo", "Undo (Cmd-Z)"}, redoButton_{"redo", "Redo (Shift-Cmd-Z)"};
    IconButton stopButton_{"stop", "Stop: back to where play started; press again for the start (Space)"};
    IconButton playButton_{"play", "Play (Space)"};
    IconButton recordButton_{"record", "Record armed tracks (R)"};
    IconButton loopButton_{"loop", "Loop on or off (Cmd-L). Drag in the top of the ruler to set the loop; drag across "
                                   "the lanes and press Cmd-L to loop that range."};
    IconButton metronomeButton_{"metronome", "Metronome (Shift-K). Right-click for its output, level and clock. Count-in and punch are in the Transport menu."};
    IconButton syncButton_{"sync", "Ableton Link, MIDI clock in and MIDI clock out"};
    IconButton quantizeButton_{"quantize", "Launch quantize: while playing, clicks in the ruler, Stop and cue jumps wait for the "
                                       "next beat or bar of the first clock, so playback stays in time"};
    void showQuantizeMenu();
    IconButton snapButton_{"snap", "Snap to grid on or off (Cmd-4). Hold Alt (Option) while dragging to move freely."};
    juce::ComboBox gridBox_;
    void updateSnapControls();
    // Show-safe mode (performance): the button, and what the window last applied.
    IconButton showButton_{"show", "Show-safe mode for playing live: the project's structure is locked (no editing, "
                                   "adding or removing) while transport, tempo, faders, mutes and knobs stay live. "
                                   "The API follows it too."};
    IconButton mixButton_{"mixer", "Mix view: channel strips, groups, meters and loudness (M)"};
    IconButton devicesButton_{"devices", "Device chain of the selected track: bypass, wet/dry, every knob (D)"};
    IconButton logButton_{"log", "Log: what Signalbox has been doing, problems, links"};
    IconButton settingsButton_{"settings", "Settings: audio and MIDI, plugins, extensions, appearance, remote control (Cmd-,)"};
    bool showShown_ = false;
    void applyShowSafe(bool on);
    int listenerId_ = 0;
    SessionState state_;

    // The public API (M5): WebSocket and OSC, same calls as the window.
    std::unique_ptr<api::ApiHost> api_;
    class StatusLabel;
    juce::Label positionLabel_;
    std::unique_ptr<StatusLabel> statusLabel_;
    // The last thing logged, shown in the toolbar for a few seconds.
    juce::String flash_;
    juce::uint32 flashMs_ = 0;
    juce::String scanStatus_;
    juce::OwnedArray<ClockRow> clockRows_;
    class Header;
    std::unique_ptr<Header> header_;
    int headerHeight() const;
    Workbench workbench_;
    std::vector<std::string> clockIds_;
    ArrangeView arrange_{*this};
    juce::TextEditor log_;
    std::unique_ptr<PianoRoll> pianoRoll_;  // docked under the arrange view while open
    std::unique_ptr<AudioEditor> audioEditor_;
    juce::Component* editor_ = nullptr;  // the one the "editor" view shows
    class EditorHost;
    std::unique_ptr<EditorHost> editorHost_;

    std::map<std::string, std::unique_ptr<juce::DocumentWindow>> editors_;
    std::map<std::string, Processor*> rackDeviceWindows_;
    std::map<std::string, Processor*> midiFxWindows_;  // editors_ key -> the MIDI effect it shows  // editors_ key -> the rack device it shows
    std::unique_ptr<SettingsPanel> settings_;  // shown in the modal
    std::unique_ptr<CommandPalette> palette_;  // shown in the modal
    std::unique_ptr<MixerView> mixer_;  // docked, MixerView.cpp
    std::unique_ptr<DeviceView> devices_;
    std::unique_ptr<LibraryView> library_;  // view "browser", left rail by default, LibraryView.cpp
    std::unique_ptr<PluginCatalog> catalog_;  // ~/.signalbox/plugins.json
    std::unique_ptr<juce::ChangeListener> catalogWatcher_;  // refreshes the library when plugins turn on or off
    std::unique_ptr<LoudnessView> loudness_;  // the full loudness meter (view "loudness")
    std::unique_ptr<CueListView> cues_, stage_;  // the cue list (right rail) and its stage view (floating)
    juce::File importFolder() const;  // where converted audio goes
    // Control changes for MIDI learn and learned controls (message thread).
    class ControlInput;
    std::unique_ptr<ControlInput> controlInput_;
    ControlFeedback controlFeedback_;  // tells controllers where learned controls stand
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

    std::string devicesFollow_;  // the selected track the device chain last followed

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};

}  // namespace signalbox::app
