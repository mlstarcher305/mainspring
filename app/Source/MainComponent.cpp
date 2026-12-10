// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "MainComponent.h"
#include "ExtensionBrowser.h"

#include <cmath>

#include "BinaryData.h"
#include "HostedPlugin.h"
#include "PluginSandbox.h"
#include "ClockMapEditor.h"
#include "SlotLoaders.h"
#include "Theme.h"
#include <nlohmann/json.hpp>

namespace signalbox::app {

namespace {

constexpr int kClockRowHeight = 32;

struct Ratio {
    const char* label;
    double value;
};
const Ratio kRatios[] = {{"1:1", 1.0},  {"3:4", 0.75}, {"4:3", 4.0 / 3.0}, {"2:3", 2.0 / 3.0}, {"3:2", 1.5},
                         {"1:2", 0.5},  {"2:1", 2.0},  {"4:5", 0.8},       {"5:4", 1.25}};
const int kDenominators[] = {1, 2, 4, 8, 16};

juce::String formatElapsed(juce::uint32 ms) {
    const auto s = static_cast<int>(ms / 1000);
    return juce::String::formatted("%02d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
}

juce::String formatPosition(double seconds) {
    const auto ms = static_cast<int64_t>(std::floor(seconds * 1000.0));
    return juce::String::formatted("%d:%02d.%03d", static_cast<int>(ms / 60000), static_cast<int>((ms / 1000) % 60),
                                   static_cast<int>(ms % 1000));
}

std::string slotKey(const std::string& track, int slot) { return track + ":" + std::to_string(slot); }

class EditorWindow final : public juce::DocumentWindow {
public:
    explicit EditorWindow(const juce::String& title)
        : DocumentWindow(title, Theme::current().window, juce::DocumentWindow::closeButton) {
        setUsingNativeTitleBar(true);
    }
    void closeButtonPressed() override {
        if (onClose) onClose();
    }
    std::function<void()> onClose;
};

}  // namespace

// ------------------------------------------------------------------ clock strip

class MainComponent::ClockRow final : public juce::Component {
public:
    ClockRow(MainComponent& owner, std::string id) : owner_(owner), id_(std::move(id)) {
        name_.setText("Clock " + juce::String(id_), juce::dontSendNotification);
        name_.setFont(juce::FontOptions(14.0f, juce::Font::bold));
        addAndMakeVisible(name_);

        bpm_.setSliderStyle(juce::Slider::LinearHorizontal);
        bpm_.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 64, 22);
        bpm_.setRange(30.0, 300.0, 0.1);
        bpm_.setTextValueSuffix(" BPM");
        bpm_.onValueChange = [this] { owner_.session_->setTempo(id_, bpm_.getValue()); };
        addAndMakeVisible(bpm_);

        for (int n = 1; n <= 16; ++n) num_.addItem(juce::String(n), n);
        for (int d : kDenominators) den_.addItem(juce::String(d), d);
        num_.onChange = den_.onChange = [this] {
            owner_.session_->setMeter(id_, num_.getSelectedId(), den_.getSelectedId());
        };
        addAndMakeVisible(num_);
        slash_.setText("/", juce::dontSendNotification);
        addAndMakeVisible(slash_);
        addAndMakeVisible(den_);

        link_.onChange = [this] { applyLink(); };
        addAndMakeVisible(link_);
        for (int i = 0; i < static_cast<int>(std::size(kRatios)); ++i) ratio_.addItem(kRatios[i].label, i + 1);
        ratio_.setSelectedId(2, juce::dontSendNotification);
        ratio_.setTooltip("This clock's tempo = the other clock's tempo times this ratio");
        ratio_.onChange = [this] {
            if (link_.getSelectedId() != 1) applyLink();
        };
        addAndMakeVisible(ratio_);
        changes_.setTooltip("Tempo and meter changes along this clock: steps, ramps, new meters from a bar on");
        changes_.onClick = [this] {
            auto editor = std::make_unique<ClockMapEditor>(*owner_.session_, id_);
            juce::CallOutBox::launchAsynchronously(std::move(editor), changes_.getScreenBounds(), nullptr);
        };
        addAndMakeVisible(changes_);
        addAndMakeVisible(position_);
    }

    void update(const ClockInfo& c, const SessionState& st) {
        // A free clock shows its own base tempo; a linked one the tempo it follows.
        const double shown = c.linkedTo.empty() ? c.baseBpm : c.bpm;
        if (!bpm_.isMouseButtonDown()) bpm_.setValue(std::round(shown * 10.0) / 10.0, juce::dontSendNotification);
        // Show-safe: tempo stays live; meters, links and tempo maps don't.
        const bool open = !owner_.session_->showSafe();
        for (juce::Component* w : {static_cast<juce::Component*>(&num_), static_cast<juce::Component*>(&den_),
                                   static_cast<juce::Component*>(&link_), static_cast<juce::Component*>(&ratio_),
                                   static_cast<juce::Component*>(&changes_)})
            w->setEnabled(open);
        num_.setSelectedId(c.baseMeter.numerator, juce::dontSendNotification);
        den_.setSelectedId(c.baseMeter.denominator, juce::dontSendNotification);
        const int changes = static_cast<int>(c.tempos.size() + c.meters.size()) - 2;
        changes_.setButtonText(changes > 0 ? "Changes (" + juce::String(changes) + ")" : "Changes...");
        std::vector<std::string> others;
        for (const auto& o : st.clocks)
            if (o.id != id_) others.push_back(o.id);
        if (others != others_ || link_.getNumItems() == 0) {
            others_ = others;
            link_.clear(juce::dontSendNotification);
            link_.addItem("free", 1);
            for (size_t i = 0; i < others_.size(); ++i) link_.addItem("linked to " + juce::String(others_[i]), 100 + static_cast<int>(i));
        }
        int sel = 1;
        for (size_t i = 0; i < others_.size(); ++i)
            if (others_[i] == c.linkedTo) sel = 100 + static_cast<int>(i);
        link_.setSelectedId(sel, juce::dontSendNotification);
        ratio_.setEnabled(sel != 1);
        const Meter m{c.numerator, c.denominator};
        int bar = 0;
        double barStart = 0.0;
        if (c.map) {
            bar = c.map->barAt(c.quarter);
            barStart = c.map->barQuarter(bar);
        } else {
            bar = static_cast<int>(std::floor(c.quarter / m.quartersPerBar() + 1e-9));
            barStart = bar * m.quartersPerBar();
        }
        const auto beat = static_cast<int>(std::floor((c.quarter - barStart) / m.quartersPerMeterBeat() + 1e-9));
        juce::String text = "bar " + juce::String(bar + 1) + "  beat " + juce::String(beat + 1);
        if (std::abs(c.bpm - c.baseBpm) > 0.05 || c.numerator != c.baseMeter.numerator ||
            c.denominator != c.baseMeter.denominator)
            text << "   now " << juce::String(c.bpm, 1) << " BPM, " << c.numerator << "/" << c.denominator;
        position_.setText(text, juce::dontSendNotification);
    }

    void resized() override {
        auto r = getLocalBounds().reduced(4, 3);
        name_.setBounds(r.removeFromLeft(80));
        bpm_.setBounds(r.removeFromLeft(240));
        r.removeFromLeft(8);
        num_.setBounds(r.removeFromLeft(56));
        slash_.setBounds(r.removeFromLeft(14));
        den_.setBounds(r.removeFromLeft(56));
        r.removeFromLeft(8);
        link_.setBounds(r.removeFromLeft(130));
        ratio_.setBounds(r.removeFromLeft(64));
        r.removeFromLeft(8);
        changes_.setBounds(r.removeFromLeft(110));
        r.removeFromLeft(8);
        position_.setBounds(r);
    }

private:
    void applyLink() {
        const int id = link_.getSelectedId();
        if (id == 1) {
            owner_.session_->unlink(id_);
            return;
        }
        const std::string parent = others_[static_cast<size_t>(id - 100)];
        if (owner_.session_->link(id_, parent, kRatios[ratio_.getSelectedId() - 1].value))
            owner_.log("Clock " + juce::String(id_) + " links to " + juce::String(parent) + " at " + ratio_.getText() +
                       " on the next bar line");
        else
            owner_.log("Can't link " + juce::String(id_) + " to " + juce::String(parent) + ": that would make a loop of links");
    }

    MainComponent& owner_;
    std::string id_;
    std::vector<std::string> others_;
    juce::Label name_, slash_, position_;
    juce::Slider bpm_;
    juce::ComboBox num_, den_, link_, ratio_;
    juce::TextButton changes_{"Changes..."};
};

// ------------------------------------------------------------------ dock

// The bar on top of the dock: the tabs sit on it, and dragging it changes
// the dock's height. A double-click folds the dock down to the log.
class MainComponent::DockGrip final : public juce::Component {
public:
    explicit DockGrip(MainComponent& owner) : owner_(owner) { setMouseCursor(juce::MouseCursor::UpDownResizeCursor); }
    void paint(juce::Graphics& g) override {
        const auto& t = Theme::current();
        g.setColour(t.header);
        g.fillRect(getLocalBounds());
        g.setColour(t.border);
        g.drawHorizontalLine(0, 0.0f, static_cast<float>(getWidth()));
        g.setColour(t.textDim);
        const float cx = static_cast<float>(getWidth()) * 0.5f, cy = static_cast<float>(getHeight()) * 0.5f;
        for (int i = -1; i <= 1; ++i) g.fillEllipse(cx + static_cast<float>(i) * 6.0f - 1.5f, cy - 1.5f, 3.0f, 3.0f);
    }
    void mouseDown(const juce::MouseEvent&) override {
        startHeight_ = owner_.dockTab_ == DockTab::Log ? owner_.logHeight_ : owner_.dockHeight_;
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        const int maxH = std::max(120, owner_.getHeight() - 220);
        const int h = juce::jlimit(60, maxH, startHeight_ - e.getDistanceFromDragStartY());
        (owner_.dockTab_ == DockTab::Log ? owner_.logHeight_ : owner_.dockHeight_) = h;
        owner_.resized();
    }
    void mouseDoubleClick(const juce::MouseEvent&) override { owner_.setDock(DockTab::Log); }

private:
    MainComponent& owner_;
    int startHeight_ = 0;
};

// Control changes from every MIDI input, passed to the Session on the
// message thread: MIDI learn and learned mixer controls. (Notes and the
// rest reach tracks through the audio callback as before.)
class MainComponent::ControlInput final : public juce::MidiInputCallback {
public:
    explicit ControlInput(MainComponent& owner) : owner_(&owner) {}
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& m) override {
        if (!m.isController()) return;
        juce::MessageManager::callAsync([safe = owner_, ch = m.getChannel(), cc = m.getControllerNumber(),
                                         v = m.getControllerValue()] {
            if (!safe) return;
            const auto learning = safe->session_->learning();
            if (safe->session_->handleMidiControl(ch, cc, v) && !learning.first.empty())
                safe->log("MIDI learn: ch" + juce::String(ch) + " cc" + juce::String(cc) + " now moves " +
                          juce::String(learning.first) + " " + juce::String(learning.second));
        });
    }

private:
    juce::Component::SafePointer<MainComponent> owner_;
};

// ------------------------------------------------------------------ setup

MainComponent::MainComponent() {
    juce::addDefaultFormatsToManager(formats_);
    scanner_ = std::make_unique<PluginScanner>(formats_, appDataDir().getChildFile("plugins.xml"));
    session_ = std::make_unique<Session>();
    registerSlotLoaders(*session_, formats_, *scanner_);
    session_->setScratchDirectory(defaultProjectsDir().getChildFile("Unsaved recordings").getFullPathName().toStdString());
    listenerId_ = session_->addListener([this](const SessionEvent& e) { onSessionEvent(e); });
    sync_ = std::make_unique<SyncDevices>(*session_);
    sync_->restore();
    addAndMakeVisible(syncButton_);
    syncButton_.setButtonText(sync_->summary());
    syncButton_.setTooltip("Ableton Link, MIDI clock in and MIDI clock out");
    syncButton_.onClick = [this] { sync_->showMenu(syncButton_); };
    midiEvents_.reserve(1024);
    midiBlock_.ensureSize(4096);

    for (auto* b : {&newButton_, &openButton_, &saveButton_, &demoButton_, &undoButton_, &redoButton_, &stopButton_, &playButton_, &recordButton_,
                    &loopButton_, &addButton_, &audioButton_, &scanButton_, &themeButton_, &mixTab_,
                    &devicesTab_, &editorTab_, &logTab_, &extensionsButton_})
        addAndMakeVisible(*b);
    addAndMakeVisible(toneButton_);
    addAndMakeVisible(remoteButton_);
    addAndMakeVisible(positionLabel_);
    addAndMakeVisible(statusLabel_);
    positionLabel_.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    positionLabel_.setJustificationType(juce::Justification::centred);
    setRole(recordButton_, "record");
    setRole(loopButton_, "accent");
    setRole(playButton_, "play");
    addAndMakeVisible(showButton_);
    setRole(showButton_, "show");
    showButton_.setTooltip("Show-safe mode for playing live: the project's structure is locked (no editing, adding or "
                           "removing) while transport, tempo, faders, mutes and knobs stay live. The API follows it too.");
    showButton_.onClick = [this] { session_->setShowSafe(!session_->showSafe()); };
    lookAndFeelChanged();

    newButton_.onClick = [this] { newProject(); };
    openButton_.onClick = [this] { openProject(); };
    saveButton_.onClick = [this] { saveProject(false); };
    demoButton_.onClick = [this] { showDemoMenu(); };
    undoButton_.onClick = [this] { session_->undo(); };
    redoButton_.onClick = [this] { session_->redo(); };
    playButton_.onClick = [this] { session_->play(); };
    stopButton_.onClick = [this] { session_->stop(); };
    recordButton_.onClick = [this] { toggleRecord(); };
    loopButton_.onClick = [this] {
        auto t = state_.transport;
        double a = t.loopStartSeconds, b = t.loopEndSeconds;
        if (b <= a) {
            // No loop range yet: loop the first four bars of the first clock.
            a = 0.0;
            b = state_.clocks.empty() ? 8.0
                                      : session_->secondsAt(state_.clocks[0].id,
                                                            4.0 * Meter{state_.clocks[0].numerator, state_.clocks[0].denominator}.quartersPerBar());
        }
        session_->setLoop(!t.loopEnabled, a, b);
    };
    addButton_.onClick = [this] { showAddMenu(); };
    audioButton_.onClick = [this] { showAudioSettings(); };
    scanButton_.onClick = [this] { scanPlugins(); };
    mixerButton_.onClick = [this] { showMixer(); };
    extensionsButton_.onClick = [this] { showExtensions(); };
    mixTab_.onClick = [this] { setDock(DockTab::Mix); };
    editorTab_.onClick = [this] { setDock(DockTab::Editor); };
    devicesTab_.onClick = [this] { setDock(DockTab::Devices); };
    devicesTab_.setTooltip("The device chain of a track or bus: bypass, wet/dry, every knob, drag to reorder (D)");
    logTab_.onClick = [this] { setDock(DockTab::Log); };
    mixTab_.setTooltip("The mix view: channel strips, groups, meters and loudness (M)");
    editorTab_.setTooltip("The clip editor: double-click a clip to open it (notes for MIDI, waveform for audio)");
    for (auto* b : {&mixTab_, &devicesTab_, &editorTab_, &logTab_}) {
        b->setRadioGroupId(7001);
        b->setClickingTogglesState(false);
        setRole(*b, "accent");
    }
    logTab_.setToggleState(true, juce::dontSendNotification);
    audioButton_.setTooltip("Audio device settings");
    scanButton_.setTooltip("Scan for plugins (each in its own helper process)");
    themeButton_.onClick = [this] { showThemeMenu(); };
    themeButton_.setTooltip("Choose a theme. Theme files in ~/.signalbox/themes are reloaded as you save them.");
    toneButton_.onClick = [this] { session_->engine().testTone.store(toneButton_.getToggleState()); };
    remoteButton_.onClick = [this] { setAllowRemote(remoteButton_.getToggleState()); };
    remoteButton_.setTooltip("Allow your phone and other devices on this network to control Signalbox "
                             "through the public API. The log shows the link to open on your phone.");
    playButton_.setTooltip("Play (space)");
    stopButton_.setTooltip("Stop: back to where play started; press again for the start (space)");
    recordButton_.setTooltip("Record armed tracks (R)");
    loopButton_.setTooltip("Loop the range dragged in the ruler");

    addAndMakeVisible(arrange_);
    log_.setMultiLine(true);
    log_.setReadOnly(true);
    log_.setScrollbarsShown(true);
    log_.setFont(juce::FontOptions(13.0f));
    addAndMakeVisible(log_);
    dockGrip_ = std::make_unique<DockGrip>(*this);
    addAndMakeVisible(*dockGrip_);
    dockGrip_->toBack();
    MixerView::Host mixHost;
    mixHost.busSlotMenu = [this](const std::string& bus, int slot, juce::Component& t) { showBusSlotMenu(bus, slot, t); };
    mixHost.trackSlotMenu = [this](const std::string& track, int slot, juce::Component& t) { showTrackSlotMenu(track, slot, t); };
    mixHost.openEditors = [this](const std::string& track) { openEditors(track); };
    mixHost.log = [this](const juce::String& line) { log(line); };
    mixHost.showDevices = [this](const std::string& strip) { showDevices(strip); };
    mixer_ = std::make_unique<MixerView>(*session_, std::move(mixHost));
    addChildComponent(*mixer_);
    DeviceView::Host devHost;
    devHost.busSlotMenu = [this](const std::string& bus, int slot, juce::Component& t) { showBusSlotMenu(bus, slot, t); };
    devHost.trackSlotMenu = [this](const std::string& track, int slot, juce::Component& t) { showTrackSlotMenu(track, slot, t); };
    devHost.openEditors = [this](const std::string& track) { openEditors(track); };
    devHost.log = [this](const juce::String& line) { log(line); };
    devices_ = std::make_unique<DeviceView>(*session_, std::move(devHost));
    addChildComponent(*devices_);

    sessionLog_.reset(juce::FileLogger::createDateStampedLogger("Signalbox", "session_", ".log",
                                                                "Signalbox " SIGNALBOX_VERSION " session log"));
    startedMs_ = lastLogMs_ = juce::Time::getMillisecondCounter();

    std::unique_ptr<juce::XmlElement> saved = juce::parseXML(appDataDir().getChildFile("audio-device.xml"));
    const auto err = deviceManager_.initialise(2, 2, saved.get(), true);
    if (err.isNotEmpty()) log("Audio device problem: " + err);
    // Listen to every MIDI input; tracks choose whether to use it.
    for (const auto& d : juce::MidiInput::getAvailableDevices()) {
        deviceManager_.setMidiInputDeviceEnabled(d.identifier, true);
        log("MIDI in: " + d.name);
    }
    deviceManager_.addMidiInputDeviceCallback({}, &midiCollector_);
    controlInput_ = std::make_unique<ControlInput>(*this);
    deviceManager_.addMidiInputDeviceCallback({}, controlInput_.get());
    deviceManager_.addAudioCallback(this);
    if (sessionLog_) log("Session log: " + sessionLog_->getLogFile().getFullPathName());
    log("New project. Arm a track (R), press Record, play something. Space plays and stops. "
        "The Demos menu has the two-clocks scene from the first spikes.");

    startApi();

    // The dock comes back as it was left.
    if (auto ui = juce::JSON::parse(appDataDir().getChildFile("dock.json")); ui.isObject()) {
        dockHeight_ = juce::jlimit(120, 2000, static_cast<int>(ui.getProperty("height", dockHeight_)));
        logHeight_ = juce::jlimit(60, 2000, static_cast<int>(ui.getProperty("logHeight", logHeight_)));
        const auto tab = ui.getProperty("tab", "log").toString();
        if (tab == "mix") dockTab_ = DockTab::Mix;
        if (tab == "devices") dockTab_ = DockTab::Devices;
    }

    setWantsKeyboardFocus(true);
    setSize(1200, 760);
    setDock(dockTab_);
    startTimerHz(25);
}

void MainComponent::startApi() {
    // The phone page, the SDK and the API docs are copied into the app at
    // build time (Contents/Resources/www on macOS, www/ next to the binary elsewhere).
    const auto exe = juce::File::getSpecialLocation(juce::File::currentApplicationFile);
#if JUCE_MAC
    const auto www = exe.getChildFile("Contents/Resources/www");
#else
    const auto www = exe.getParentDirectory().getChildFile("www");
#endif
    api::ApiHost::Options opt;
    opt.mounts = api::ApiHost::mountsUnder(www.getFullPathName().toStdString());
    opt.appVersion = SIGNALBOX_VERSION;
    opt.capabilities = {"plugins"};
#if SIGNALBOX_WITH_FAUST
    opt.capabilities.push_back("faust");
#endif
#if SIGNALBOX_WITH_WASM
    opt.capabilities.push_back("wasm");
#endif
    opt.log = [this](const std::string& line) {
        // Server logs come from the message thread (pump) and the network thread.
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<MainComponent>(this), line] {
            if (safe) safe->log("API: " + juce::String(line));
        });
    };
    api_ = std::make_unique<api::ApiHost>(*session_, opt);
    // Themes: draw with the chosen one now, and again whenever it changes
    // (picked here, set through the API, or its file edited).
    Theme::apply(api_->themes().active());
    api_->themes().addListener([this](const nlohmann::json& theme) {
        Theme::apply(theme);
        log("Theme: " + juce::String(theme.value("name", std::string())));
    });
    std::string error;
    if (api_->start(&error))
        log("API ready at " + juce::String(api_->localLink()) + " (docs at /docs/). Tick Phone to allow other devices.");
    else
        log("The API could not start: " + juce::String(error) + ". Everything else works.");
}

void MainComponent::setAllowRemote(bool allow) {
    if (!api_) return;
    std::string error;
    if (!api_->setAllowRemote(allow, &error)) {
        log("The API could not restart: " + juce::String(error));
        remoteButton_.setToggleState(false, juce::dontSendNotification);
        return;
    }
    if (!allow) {
        log("Other devices can no longer reach the API.");
        return;
    }
    const auto links = api_->pairingLinks();
    if (links.empty()) log("Other devices are allowed, but this computer has no network address right now.");
    for (const auto& l : links) log("Open this on your phone (same Wi-Fi): " + juce::String(l));
    log("OSC from other devices: send /signalbox/pair " + juce::String(api_->token()) + " to UDP port " +
        juce::String(api_->oscPort()) + " once.");
}

MainComponent::~MainComponent() {
    stopTimer();
    {
        auto* ui = new juce::DynamicObject();
        ui->setProperty("tab", dockTab_ == DockTab::Mix ? "mix" : dockTab_ == DockTab::Devices ? "devices" : "log");
        ui->setProperty("height", dockHeight_);
        ui->setProperty("logHeight", logHeight_);
        appDataDir().getChildFile("dock.json").replaceWithText(juce::JSON::toString(juce::var(ui)));
    }
    editors_.clear();
    mixer_.reset();
    devices_.reset();
    extensionsWindow_.reset();
    deviceManager_.removeAudioCallback(this);
    deviceManager_.removeMidiInputDeviceCallback({}, &midiCollector_);
    deviceManager_.removeMidiInputDeviceCallback({}, controlInput_.get());
    if (auto xml = deviceManager_.createStateXml()) xml->writeTo(appDataDir().getChildFile("audio-device.xml"));
    api_.reset();  // before the Session it serves
    sync_.reset();
    session_->removeListener(listenerId_);
    session_.reset();
}

void MainComponent::lookAndFeelChanged() {
    const auto& t = Theme::current();
    statusLabel_.setColour(juce::Label::textColourId, t.textDim);
    positionLabel_.setFont(t.mono(18.0f, true));
    log_.applyFontToAllText(t.mono(12.0f));
    log_.applyColourToAllText(t.textDim);
}

void MainComponent::showThemeMenu() {
    if (!api_) return;
    auto& store = api_->themes();
    juce::PopupMenu menu;
    const auto list = store.list();
    std::vector<std::string> ids;
    for (const auto& th : list) {
        ids.push_back(th["id"].get<std::string>());
        juce::String label = th["name"].get<std::string>();
        const auto source = th["source"].get<std::string>();
        if (source.rfind("extension:", 0) == 0) label << "  (" << source.substr(10) << ")";
        const bool broken = th.contains("error");
        if (broken) label << "  - " << th["error"].get<std::string>();
        menu.addItem(static_cast<int>(ids.size()), label, !broken, th["active"].get<bool>());
    }
    menu.addSeparator();
    menu.addItem(1000, "Open themes folder");
    menu.addItem(1001, "New theme from this one...");
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(themeButton_), [this, ids](int r) {
        if (!api_) return;
        auto& themes = api_->themes();
        const auto dir = juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".signalbox/themes");
        if (r >= 1 && r <= static_cast<int>(ids.size())) {
            try {
                themes.setActive(ids[static_cast<size_t>(r - 1)]);
            } catch (const std::exception& e) {
                log("Can't use that theme: " + juce::String(e.what()));
            }
        } else if (r == 1000) {
            dir.createDirectory();
            dir.revealToUser();
        } else if (r == 1001) {
            // A copy of the theme in use, every token written out, ready to edit.
            auto theme = themes.active();
            const std::string base = theme["id"].get<std::string>();
            std::string id = "my-" + base.substr(base.find('/') == std::string::npos ? 0 : base.find('/') + 1);
            for (int n = 2; dir.getChildFile(id + ".json").exists(); ++n) id = "my-theme-" + std::to_string(n);
            nlohmann::json file = {{"id", id}, {"name", "My " + theme["name"].get<std::string>()},
                                   {"dark", theme["dark"]}, {"colors", theme["colors"]}, {"fonts", theme["fonts"]},
                                   {"metrics", theme["metrics"]}};
            try {
                themes.save(file);
                themes.setActive(id);
                const auto f = dir.getChildFile(id + ".json");
                log("Saved " + f.getFullPathName() + ". Edit it and save: Signalbox redraws within a second.");
                f.revealToUser();
            } catch (const std::exception& e) {
                log("Can't save the theme: " + juce::String(e.what()));
            }
        }
    });
}

juce::File MainComponent::appDataDir() const {
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Signalbox");
    dir.createDirectory();
    return dir;
}

juce::File MainComponent::defaultProjectsDir() const {
    auto dir = juce::File::getSpecialLocation(juce::File::userMusicDirectory).getChildFile("Signalbox");
    dir.createDirectory();
    return dir;
}

void MainComponent::log(const juce::String& line) {
    const auto stamped = juce::Time::getCurrentTime().toString(false, true, true, true) + "  " + line;
    log_.moveCaretToEnd();
    log_.insertTextAtCaret(stamped + "\n");
    if (sessionLog_) sessionLog_->logMessage(stamped);
}

juce::String MainComponent::windowTitle() const {
    juce::String name = state_.projectPath.empty() ? juce::String("Untitled")
                                                   : juce::File(state_.projectPath).getFileNameWithoutExtension();
    return name + (state_.dirty ? " (edited)" : "") + " - Signalbox";
}

// ------------------------------------------------------------------ layout

void MainComponent::paint(juce::Graphics& g) {
    g.fillAll(Theme::current().window);
}

void MainComponent::paintOverChildren(juce::Graphics& g) {
    // Show-safe: a frame in the show colour, visible from across a stage.
    if (!showShown_) return;
    g.setColour(Theme::current().show);
    g.drawRect(getLocalBounds(), 3);
}

void MainComponent::applyShowSafe(bool on) {
    showShown_ = on;
    showButton_.setToggleState(on, juce::dontSendNotification);
    showButton_.setButtonText(on ? "SHOW" : "Show");
    for (auto* b : {&newButton_, &undoButton_, &redoButton_, &addButton_}) b->setEnabled(!on);
    arrange_.setLocked(on);
    mixer_->setLocked(on);
    devices_->setLocked(on);
    if (on && dockTab_ == DockTab::Editor) setDock(DockTab::Log);
    log(on ? "Show-safe on: editing is locked. Transport, tempo, faders, mutes and knobs stay live."
           : "Show-safe off: editing is back.");
    repaint();
}

void MainComponent::resized() {
    auto r = getLocalBounds().reduced(6);
    auto top = r.removeFromTop(32);
    for (auto* b : {&newButton_, &openButton_, &saveButton_, &demoButton_, &undoButton_, &redoButton_})
        b->setBounds(top.removeFromLeft(b == &openButton_ ? 70 : 56).reduced(2, 1));
    top.removeFromLeft(12);
    for (auto* b : {&stopButton_, &playButton_, &recordButton_, &loopButton_})
        b->setBounds(top.removeFromLeft(64).reduced(2, 1));
    positionLabel_.setBounds(top.removeFromLeft(120));
    addButton_.setBounds(top.removeFromLeft(86).reduced(2, 1));
    themeButton_.setBounds(top.removeFromLeft(64).reduced(2, 1));
    extensionsButton_.setBounds(top.removeFromLeft(86).reduced(2, 1));
    showButton_.setBounds(top.removeFromLeft(60).reduced(2, 1));
    top.removeFromLeft(12);
    audioButton_.setBounds(top.removeFromLeft(60).reduced(2, 1));
    scanButton_.setBounds(top.removeFromLeft(56).reduced(2, 1));
    toneButton_.setBounds(top.removeFromLeft(88));
    remoteButton_.setBounds(top.removeFromLeft(70));
    syncButton_.setBounds(top.removeFromLeft(130).reduced(2, 1));
    statusLabel_.setBounds(top);
    r.removeFromTop(4);
    for (auto* row : clockRows_) row->setBounds(r.removeFromTop(kClockRowHeight));
    r.removeFromTop(4);
    // The dock: its content, with the tab bar (which is also the grip) on top.
    const int maxDock = std::max(80, r.getHeight() - 140);
    const int dockH = std::min(maxDock, dockTab_ == DockTab::Log ? logHeight_ : dockHeight_);
    auto dock = r.removeFromBottom(dockH);
    auto bar = r.removeFromBottom(24);
    dockGrip_->setBounds(bar);
    auto tabs = bar.reduced(4, 2);
    for (auto* b : {&mixTab_, &devicesTab_, &editorTab_, &logTab_}) b->setBounds(tabs.removeFromLeft(b == &devicesTab_ ? 72 : 64).reduced(1, 0));
    log_.setVisible(dockTab_ == DockTab::Log);
    mixer_->setVisible(dockTab_ == DockTab::Mix);
    devices_->setVisible(dockTab_ == DockTab::Devices);
    devices_->setBounds(dock);
    const bool editorShown = dockTab_ == DockTab::Editor;
    if (pianoRoll_) pianoRoll_->setVisible(editorShown && editor_ == pianoRoll_.get());
    if (audioEditor_) audioEditor_->setVisible(editorShown && editor_ == audioEditor_.get());
    log_.setBounds(dock);
    mixer_->setBounds(dock);
    if (pianoRoll_) pianoRoll_->setBounds(dock);
    if (audioEditor_) audioEditor_->setBounds(dock);
    r.removeFromBottom(2);
    arrange_.setBounds(r);
}

void MainComponent::rebuildClockRows() {
    clockRows_.clear();
    for (const auto& id : clockIds_) addAndMakeVisible(clockRows_.add(new ClockRow(*this, id)));
    resized();
}

bool MainComponent::keyPressed(const juce::KeyPress& key) {
    if (key == juce::KeyPress::spaceKey) {
        state_.transport.playing ? session_->stop() : session_->play();
        return true;
    }
    if (key.getTextCharacter() == 'd' && !key.getModifiers().isAnyModifierKeyDown()) {
        setDock(dockTab_ == DockTab::Devices ? DockTab::Log : DockTab::Devices);
        return true;
    }
    if (key.getTextCharacter() == 'm' && !key.getModifiers().isAnyModifierKeyDown()) {
        showMixer();
        return true;
    }
    if (key.getTextCharacter() == 'r' && !key.getModifiers().isAnyModifierKeyDown()) {
        toggleRecord();
        return true;
    }
    if (key == juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)) {
        if (!showShown_) session_->undo();
        return true;
    }
    if (key == juce::KeyPress('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)) {
        if (!showShown_) session_->redo();
        return true;
    }
    if (key == juce::KeyPress('s', juce::ModifierKeys::commandModifier, 0)) {
        saveProject(false);
        return true;
    }
    return false;
}

void MainComponent::toggleRecord() {
    const bool anyArmed = std::any_of(state_.tracks.begin(), state_.tracks.end(), [](const TrackInfo& t) { return t.armed; });
    if (!state_.transport.recording && !anyArmed) {
        log("Arm a track first: press its R button.");
        return;
    }
    session_->record(!state_.transport.recording);
}

// ------------------------------------------------------------------ audio

void MainComponent::audioDeviceAboutToStart(juce::AudioIODevice* device) {
    sampleRate_ = device->getCurrentSampleRate();
    const int ins = device->getActiveInputChannels().countNumberOfSetBits();
    const int outs = device->getActiveOutputChannels().countNumberOfSetBits();
    numInputs_.store(ins);
    // Prepare for at least 512 frames; the engine splits larger buffers.
    session_->prepare(sampleRate_, juce::jmax(512, device->getCurrentBufferSizeSamples()), ins, outs);
    const int inLatency = device->getInputLatencyInSamples();
    const int outLatency = device->getOutputLatencyInSamples();
    session_->setLatency(inLatency + outLatency, outLatency);
    sync_->setOutputLatency(outLatency / sampleRate_);
    midiCollector_.reset(sampleRate_);
    juce::MessageManager::callAsync([safe = juce::Component::SafePointer<MainComponent>(this), name = device->getName(),
                                     sr = sampleRate_, bs = device->getCurrentBufferSizeSamples(), ins, outs, inLatency,
                                     outLatency] {
        if (!safe) return;
        safe->log("Audio: " + name + " at " + juce::String(sr) + " Hz, " + juce::String(bs) + " samples per buffer, " +
                  juce::String(ins) + " in / " + juce::String(outs) + " out. Recordings are moved earlier by " +
                  juce::String(inLatency + outLatency) + " samples (" +
                  juce::String((inLatency + outLatency) * 1000.0 / sr, 1) + " ms) of reported latency.");
    });
}

void MainComponent::audioDeviceStopped() {}

void MainComponent::audioDeviceIOCallbackWithContext(const float* const* inputs, int numInputs, float* const* outputs,
                                                     int numOutputs, int numSamples,
                                                     const juce::AudioIODeviceCallbackContext&) {
    const auto start = juce::Time::getHighResolutionTicks();
    midiBlock_.clear();
    midiCollector_.removeNextBlockOfMessages(midiBlock_, numSamples);
    midiEvents_.clear();
    for (const auto meta : midiBlock_) {
        const auto* d = meta.data;
        if (meta.numBytes < 1 || meta.numBytes > 3 || midiEvents_.size() >= midiEvents_.capacity()) continue;
        midiEvents_.push_back({juce::jlimit(0, numSamples - 1, meta.samplePosition), d[0],
                               meta.numBytes > 1 ? d[1] : uint8_t{0}, meta.numBytes > 2 ? d[2] : uint8_t{0}});
    }
    session_->process(inputs, numInputs, outputs, numOutputs, numSamples, midiEvents_);
    sync_->afterBlock(numSamples, sampleRate_);
    const double took = juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - start);
    const double budget = numSamples / sampleRate_;
    if (took > budget) lateCallbacks_.fetch_add(1, std::memory_order_relaxed);
    cpuLoad_.store(cpuLoad_.load(std::memory_order_relaxed) * 0.95 + (took / budget) * 0.05, std::memory_order_relaxed);
}

// ------------------------------------------------------------------ timer and events

void MainComponent::onSessionEvent(const SessionEvent& e) {
    using K = SessionEvent::Kind;
    if (e.kind == K::Clocks && sync_) syncButton_.setButtonText(sync_->summary());
    if (e.kind == K::Error) {
        log("Problem on " + juce::String(e.trackId) + (e.slot >= 0 ? " slot " + juce::String(e.slot) : juce::String()) +
            ": " + juce::String(e.message));
    } else if (e.kind == K::Recorded) {
        log("Recorded a take on " + juce::String(e.trackId));
    } else if (e.kind == K::Slot && e.slot >= 0) {
        const auto st = session_->state();
        for (const auto& t : st.tracks)
            if (t.id == e.trackId) {
                const auto& s = t.slots[static_cast<size_t>(e.slot)];
                if (!s.loading && !s.loadedName.empty() && s.error.empty())
                    log("Loaded " + juce::String(s.loadedName) + " on " + juce::String(t.name) +
                        (e.slot == 0 ? " as its instrument" : " in effect slot " + juce::String(e.slot)));
            }
    }
}

void MainComponent::timerCallback() {
    session_->idle();
    if (api_) api_->tick();
    state_ = session_->state();
    if (session_->showSafe() != showShown_) applyShowSafe(session_->showSafe());

    std::vector<std::string> ids;
    for (const auto& c : state_.clocks) ids.push_back(c.id);
    if (ids != clockIds_) {
        clockIds_ = ids;
        rebuildClockRows();
    }
    for (int i = 0; i < clockRows_.size(); ++i) clockRows_[i]->update(state_.clocks[static_cast<size_t>(i)], state_);

    // Close plugin windows whose track went away.
    for (auto it = editors_.begin(); it != editors_.end();) {
        const auto track = it->first.substr(0, it->first.rfind(':'));
        const bool exists = std::any_of(state_.tracks.begin(), state_.tracks.end(), [&](const TrackInfo& t) { return t.id == track; });
        it = exists ? std::next(it) : editors_.erase(it);
    }

    arrange_.update(state_);
    if (dockTab_ == DockTab::Editor) {
        const bool alive = editor_ == pianoRoll_.get() ? pianoRoll_->update(state_)
                           : editor_ == audioEditor_.get() ? audioEditor_->update(state_)
                                                             : false;
        if (!alive) setDock(DockTab::Log);  // its clip is gone
    }
    const auto& t = state_.transport;
    playButton_.setToggleState(t.playing, juce::dontSendNotification);
    recordButton_.setToggleState(t.recording, juce::dontSendNotification);
    loopButton_.setToggleState(t.loopEnabled, juce::dontSendNotification);
    positionLabel_.setText(formatPosition(t.positionSeconds), juce::dontSendNotification);
    undoButton_.setEnabled(!showShown_ && session_->canUndo());
    redoButton_.setEnabled(!showShown_ && session_->canRedo());
    undoButton_.setTooltip(session_->canUndo() ? "Undo " + juce::String(session_->undoLabel()) + " (Cmd-Z)" : "Nothing to undo");
    redoButton_.setTooltip(session_->canRedo() ? "Redo " + juce::String(session_->redoLabel()) + " (Shift-Cmd-Z)" : "Nothing to redo");
    if (auto* w = findParentComponentOfClass<juce::DocumentWindow>()) {
        const auto title = windowTitle();
        if (w->getName() != title) w->setName(title);
    }

    int xruns = -1;
    if (auto* d = deviceManager_.getCurrentAudioDevice()) xruns = d->getXRunCount();
    const auto now = juce::Time::getMillisecondCounter();
    const auto status = juce::String(t.recording ? "Recording" : t.playing ? "Playing" : "Stopped") + "   CPU " +
                        juce::String(static_cast<int>(cpuLoad_.load() * 100.0)) + "%   dropouts " +
                        (xruns >= 0 ? juce::String(xruns) : juce::String("n/a")) + "   late " +
                        juce::String(lateCallbacks_.load()) + "   up " + formatElapsed(now - startedMs_);
    statusLabel_.setText(status, juce::dontSendNotification);
    if (now - lastLogMs_ >= 60000) {
        lastLogMs_ = now;
        if (sessionLog_) sessionLog_->logMessage(juce::Time::getCurrentTime().toString(true, true) + "  " + status);
    }
}

// ------------------------------------------------------------------ menus

void MainComponent::showAddMenu() {
    juce::PopupMenu m;
    m.addItem(1, "Audio track");
    m.addItem(2, "MIDI track");
    m.addItem(4, "Click track (metronome)");
    const auto types = session_->trackTypes();
    juce::PopupMenu signals;
    signals.addItem(5, "Plain signal track (one curve)");
    for (size_t i = 0; i < types.size() && i < 100; ++i) signals.addItem(500 + static_cast<int>(i), juce::String(types[i].name));
    m.addSubMenu("Signal track (lights, machines)", signals);
    juce::PopupMenu onClock;
    for (size_t i = 0; i < state_.clocks.size(); ++i) {
        onClock.addItem(100 + static_cast<int>(i), "Audio track on clock " + juce::String(state_.clocks[i].id));
        onClock.addItem(200 + static_cast<int>(i), "MIDI track on clock " + juce::String(state_.clocks[i].id));
        onClock.addItem(300 + static_cast<int>(i), "Click track on clock " + juce::String(state_.clocks[i].id));
    }
    m.addSubMenu("On another clock", onClock, state_.clocks.size() > 1);
    m.addSeparator();
    m.addItem(3, "New clock (its own tempo and meter)");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(addButton_),
                    [safe = juce::Component::SafePointer<MainComponent>(this)](int r) {
                        if (!safe || r == 0) return;
                        auto& s = *safe->session_;
                        const auto clocks = safe->state_.clocks;
                        if (r == 1) s.addTrack(TrackKind::Audio);
                        else if (r == 2) s.addTrack(TrackKind::Midi);
                        else if (r == 4) s.addClickTrack();
                        else if (r == 5) s.addSignalTrack("");
                        else if (r >= 500 && r < 600) {
                            const auto types = s.trackTypes();
                            if (static_cast<size_t>(r - 500) < types.size()) s.addSignalTrack(types[static_cast<size_t>(r - 500)].id);
                        }
                        else if (r == 3) {
                            const auto id = s.addClock(100.0, 4, 4);
                            safe->log("Added clock " + juce::String(id) + ". Pick it in a track's clock menu.");
                        } else if (r >= 300) s.addClickTrack(clocks[static_cast<size_t>(r - 300)].id);
                        else if (r >= 200) s.addTrack(TrackKind::Midi, {}, clocks[static_cast<size_t>(r - 200)].id);
                        else if (r >= 100) s.addTrack(TrackKind::Audio, {}, clocks[static_cast<size_t>(r - 100)].id);
                    });
}

void MainComponent::showDemoMenu() {
    juce::PopupMenu m;
    m.addItem(1, "Two clocks: 120 BPM 4/4 against 90 BPM 7/8 (M1)");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(demoButton_),
                    [safe = juce::Component::SafePointer<MainComponent>(this)](int r) {
                        if (!safe || r != 1) return;
                        auto go = [safe] {
                            if (!safe) return;
                            safe->editors_.clear();
                            std::string error;
                            const auto json = juce::String::createStringFromData(BinaryData::twoclocks_json,
                                                                                 BinaryData::twoclocks_jsonSize);
                            if (!safe->session_->loadJson(json.toStdString(), {}, error))
                                safe->log("Could not open the demo: " + juce::String(error));
                            else
                                safe->log("Opened the two-clocks demo. Press Play.");
                        };
                        if (safe->state_.dirty) safe->saveProject(false, go);
                        else go();
                    });
}

void MainComponent::addPluginItems(juce::PopupMenu& menu, bool instruments, int baseId, std::vector<SlotSpec>& specs) {
    const auto types = scanner_->list().getTypes();
    for (const auto& d : types) {
        if (d.isInstrument != instruments) continue;
        SlotSpec spec;
        spec.kind = "plugin";
        spec.name = d.name.toStdString();
        spec.pluginId = d.createIdentifierString().toStdString();
        menu.addItem(baseId + static_cast<int>(specs.size()), d.name + "  (" + d.manufacturerName + ", " + d.pluginFormatName + ")");
        specs.push_back(spec);
    }
    if (types.isEmpty()) menu.addItem(-1, "No plugins yet: press Scan plugins", false);
}

void MainComponent::toggleSandbox(const std::string& trackId, int slot) {
    for (const auto& t : state_.tracks) {
        if (t.id != trackId) continue;
        SlotSpec spec = t.slots[static_cast<size_t>(slot)].spec;
        if (spec.kind != "plugin") return;
        spec.sandbox = !spec.sandbox;
        // Keep the plugin's sound: carry its current state over to the new instance.
        if (auto* p = session_->slotProcessor(trackId, slot)) spec.state = p->saveState();
        closeEditor(slotKey(trackId, slot));
        setSlot(trackId, slot, spec);
    }
}

void MainComponent::showInstrumentMenu(const std::string& trackId, juce::Component& target) {
    auto specs = std::make_shared<std::vector<SlotSpec>>();
    juce::PopupMenu m, plugins;
    m.addItem(1, "Built-in synth");
    m.addItem(2, "Built-in click");
    addPluginItems(plugins, true, 1000, *specs);
    m.addSubMenu("Plugin instruments", plugins);
    m.addItem(3, "Faust file...");
    m.addSeparator();
    {
        SlotSpec current;
        for (const auto& t : state_.tracks)
            if (t.id == trackId) current = t.slots[0].spec;
        m.addItem(5, "Run the plugin in its own process (crash-safe)", current.kind == "plugin", current.sandbox);
    }
    m.addItem(4, "None");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target),
                    [safe = juce::Component::SafePointer<MainComponent>(this), trackId, specs](int r) {
                        if (!safe || r == 0) return;
                        if (r == 5) {
                            safe->toggleSandbox(trackId, 0);
                            return;
                        }
                        SlotSpec spec;
                        if (r == 1 || r == 2) {
                            spec.kind = "builtin";
                            spec.name = r == 1 ? "synth" : "click";
                        } else if (r == 3) {
                            safe->chooseFaustFile(trackId, 0);
                            return;
                        } else if (r >= 1000) {
                            spec = (*specs)[static_cast<size_t>(r - 1000)];
                        }
                        safe->setSlot(trackId, 0, spec);
                    });
}

void MainComponent::showEffectsMenu(const std::string& trackId, juce::Component& target) {
    const TrackInfo* track = nullptr;
    for (const auto& t : state_.tracks)
        if (t.id == trackId) track = &t;
    if (!track) return;
    auto specs = std::make_shared<std::vector<std::vector<SlotSpec>>>(Session::kNumSlots);
    juce::PopupMenu m;
    for (int slot = 1; slot < Session::kNumSlots; ++slot) {
        const auto& s = track->slots[static_cast<size_t>(slot)];
        juce::PopupMenu sub, plugins;
        // Each slot's item ids start at slot * 100000.
        addPluginItems(plugins, false, slot * 100000 + 1000, (*specs)[static_cast<size_t>(slot)]);
        sub.addSubMenu("Plugin effects", plugins);
        sub.addItem(slot * 100000 + 1, "Faust file...");
        sub.addItem(slot * 100000 + 2, "Clear", !s.spec.empty());
        sub.addItem(slot * 100000 + 3, "Run in its own process (crash-safe)", s.spec.kind == "plugin", s.spec.sandbox);
        const juce::String label = s.spec.empty() ? juce::String("empty")
                                                  : juce::String(s.loadedName.empty() ? s.spec.name : s.loadedName);
        m.addSubMenu("Slot " + juce::String(slot) + ": " + label, sub);
    }
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target),
                    [safe = juce::Component::SafePointer<MainComponent>(this), trackId, specs](int r) {
                        if (!safe || r <= 0) return;
                        const int slot = r / 100000, code = r % 100000;
                        if (code == 1) safe->chooseFaustFile(trackId, slot);
                        else if (code == 2) safe->setSlot(trackId, slot, {});
                        else if (code == 3) safe->toggleSandbox(trackId, slot);
                        else if (code >= 1000) {
                            const auto& list = (*specs)[static_cast<size_t>(slot)];
                            const auto i = static_cast<size_t>(code - 1000);
                            if (i < list.size()) safe->setSlot(trackId, slot, list[i]);
                        }
                    });
}

// ------------------------------------------------------------------ mixer (M8)

void MainComponent::showMixer() { setDock(dockTab_ == DockTab::Mix ? DockTab::Log : DockTab::Mix); }

void MainComponent::showDevices(const std::string& trackId) {
    devices_->showStrip(trackId);
    setDock(DockTab::Devices);
}

void MainComponent::setDock(DockTab tab) {
    if (tab == DockTab::Editor && !editor_) {
        log("The editor opens when you double-click a clip.");
        tab = DockTab::Log;
    }
    dockTab_ = tab;
    mixTab_.setToggleState(tab == DockTab::Mix, juce::dontSendNotification);
    devicesTab_.setToggleState(tab == DockTab::Devices, juce::dontSendNotification);
    editorTab_.setToggleState(tab == DockTab::Editor, juce::dontSendNotification);
    logTab_.setToggleState(tab == DockTab::Log, juce::dontSendNotification);
    resized();
}

void MainComponent::showTrackSlotMenu(const std::string& trackId, int slot, juce::Component& target) {
    if (slot == 0) {
        showInstrumentMenu(trackId, target);
        return;
    }
    const TrackInfo* track = nullptr;
    for (const auto& t : state_.tracks)
        if (t.id == trackId) track = &t;
    if (!track || slot >= static_cast<int>(track->slots.size())) return;
    auto specs = std::make_shared<std::vector<SlotSpec>>();
    juce::PopupMenu m, plugins;
    addPluginItems(plugins, false, 1000, *specs);
    m.addSubMenu("Plugin effects", plugins);
    m.addItem(1, "Faust file...");
    m.addItem(2, "Clear", !track->slots[static_cast<size_t>(slot)].spec.empty());
    if (!track->slots[static_cast<size_t>(slot)].spec.empty()) m.addItem(3, "Open editor");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target),
                    [safe = juce::Component::SafePointer<MainComponent>(this), trackId, slot, specs](int r) {
                        if (!safe || r <= 0) return;
                        if (r == 1) safe->chooseFaustFile(trackId, slot);
                        else if (r == 2) safe->setSlot(trackId, slot, {});
                        else if (r == 3) safe->openEditors(trackId);
                        else if (r >= 1000 && static_cast<size_t>(r - 1000) < specs->size())
                            safe->setSlot(trackId, slot, (*specs)[static_cast<size_t>(r - 1000)]);
                    });
}

namespace {
class ExtensionsWindow final : public juce::DocumentWindow {
public:
    explicit ExtensionsWindow(juce::Component* content)
        : DocumentWindow("Extensions", Theme::current().window, DocumentWindow::closeButton) {
        setUsingNativeTitleBar(true);
        setContentOwned(content, true);
        setResizable(true, false);
        setResizeLimits(560, 420, 2000, 1600);
        centreWithSize(getWidth(), getHeight());
    }
    void closeButtonPressed() override { setVisible(false); }
};
}  // namespace

void MainComponent::showExtensions() {
    if (!api_) return;
    if (!extensionsWindow_) {
        // The examples are copied into the app at build time, next to www/;
        // a build run from the repository finds them in extensions/.
        const auto exe = juce::File::getSpecialLocation(juce::File::currentApplicationFile);
#if JUCE_MAC
        auto bundled = exe.getChildFile("Contents/Resources/extensions");
#else
        auto bundled = exe.getParentDirectory().getChildFile("extensions");
#endif
        if (!bundled.isDirectory()) bundled = juce::File::getCurrentWorkingDirectory().getChildFile("extensions");
        const auto installRoot =
            juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".signalbox/extensions");
        extensionsWindow_ = std::make_unique<ExtensionsWindow>(new ExtensionBrowser(*api_, bundled, installRoot));
    }
    extensionsWindow_->setVisible(true);
    extensionsWindow_->toFront(true);
}

void MainComponent::showBusSlotMenu(const std::string& busId, int slot, juce::Component& target) {
    auto specs = std::make_shared<std::vector<SlotSpec>>();
    juce::PopupMenu m, plugins, faust;
    addPluginItems(plugins, false, 1000, *specs);
    m.addSubMenu("Plugin effects", plugins);
#if SIGNALBOX_WITH_FAUST
    // The starter effects next to the app, then any .dsp file.
    const auto effectsDir = juce::File::getSpecialLocation(juce::File::currentApplicationFile)
                                .getSiblingFile("modules").getChildFile("effects");
    std::vector<juce::File> starters;
    for (auto dir : {effectsDir, juce::File::getCurrentWorkingDirectory().getChildFile("modules/effects")})
        if (starters.empty() && dir.isDirectory())
            for (const auto& f : dir.findChildFiles(juce::File::findFiles, false, "*.dsp")) starters.push_back(f);
    std::sort(starters.begin(), starters.end());
    for (size_t i = 0; i < starters.size(); ++i)
        faust.addItem(static_cast<int>(i) + 100, starters[i].getFileNameWithoutExtension());
    faust.addItem(2, "Faust file...");
    m.addSubMenu("Faust effects", faust);
#else
    std::vector<juce::File> starters;
#endif
    m.addItem(3, "Clear");
    m.showMenuAsync(
        juce::PopupMenu::Options().withTargetComponent(target),
        [safe = juce::Component::SafePointer<MainComponent>(this), busId, slot, specs, starters](int r) {
            if (!safe || r <= 0) return;
            auto apply = [safe, busId, slot](const SlotSpec& spec) {
                std::string error;
                if (!safe->session_->setBusSlot(busId, slot, spec, error)) safe->log("Bus effect: " + juce::String(error));
            };
            if (r == 3) apply({});
            else if (r >= 1000) {
                const auto i = static_cast<size_t>(r - 1000);
                if (i < specs->size()) apply((*specs)[i]);
            } else if (r >= 100) {
                const auto& f = starters[static_cast<size_t>(r - 100)];
                SlotSpec spec;
                spec.kind = "faust";
                spec.name = f.getFileNameWithoutExtension().toStdString();
                spec.path = f.getFullPathName().toStdString();
                apply(spec);
            } else if (r == 2) {
                safe->chooser_ = std::make_unique<juce::FileChooser>("Choose a Faust .dsp effect", juce::File(), "*.dsp");
                safe->chooser_->launchAsync(
                    juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                    [apply](const juce::FileChooser& fc) {
                        const auto f = fc.getResult();
                        if (!f.existsAsFile()) return;
                        SlotSpec spec;
                        spec.kind = "faust";
                        spec.name = f.getFileNameWithoutExtension().toStdString();
                        spec.path = f.getFullPathName().toStdString();
                        apply(spec);
                    });
            }
        });
}

void MainComponent::setSlot(const std::string& trackId, int slot, const SlotSpec& spec) {
    closeEditor(slotKey(trackId, slot));
    session_->setSlot(trackId, slot, spec);
}

void MainComponent::chooseFaustFile(const std::string& trackId, int slot) {
#if SIGNALBOX_WITH_FAUST
    chooser_ = std::make_unique<juce::FileChooser>("Choose a Faust .dsp file to live-code", juce::File(), "*.dsp");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe = juce::Component::SafePointer<MainComponent>(this), trackId, slot](const juce::FileChooser& fc) {
                              const auto f = fc.getResult();
                              if (!safe || !f.existsAsFile()) return;
                              SlotSpec spec;
                              spec.kind = "faust";
                              spec.name = f.getFileNameWithoutExtension().toStdString();
                              spec.path = f.getFullPathName().toStdString();
                              safe->setSlot(trackId, slot, spec);
                              safe->log("Watching " + f.getFullPathName() +
                                        ". Edit and save it in any editor to hear the change.");
                          });
#else
    juce::ignoreUnused(trackId, slot);
    log("This build was made without Faust support.");
#endif
}

// ------------------------------------------------------------------ plugin windows

void MainComponent::openPianoRoll(const std::string& trackId, const std::string& clipId) {
    if (showShown_) {
        log("Editors are closed while show-safe is on.");
        return;
    }
    if (!pianoRoll_) {
        pianoRoll_ = std::make_unique<PianoRoll>(*session_);
        pianoRoll_->onClose = [this] { setDock(DockTab::Log); };
        addChildComponent(*pianoRoll_);
    }
    pianoRoll_->setClip(trackId, clipId);
    editor_ = pianoRoll_.get();
    setDock(DockTab::Editor);
}

void MainComponent::openAudioEditor(const std::string& trackId, const std::string& clipId) {
    if (showShown_) {
        log("Editors are closed while show-safe is on.");
        return;
    }
    if (!audioEditor_) {
        audioEditor_ = std::make_unique<AudioEditor>(*session_);
        audioEditor_->onClose = [this] { setDock(DockTab::Log); };
        addChildComponent(*audioEditor_);
    }
    editor_ = audioEditor_.get();
    setDock(DockTab::Editor);  // shown first, so setClip can measure and focus it
    audioEditor_->setClip(trackId, clipId);
}

void MainComponent::openEditors(const std::string& trackId) {
    const TrackInfo* track = nullptr;
    for (const auto& t : state_.tracks)
        if (t.id == trackId) track = &t;
    if (!track) return;
    for (int slot = 0; slot < Session::kNumSlots; ++slot) {
        if (track->slots[static_cast<size_t>(slot)].spec.kind != "plugin") continue;
        const auto key = slotKey(trackId, slot);
        if (auto it = editors_.find(key); it != editors_.end()) {
            it->second->toFront(true);
            continue;
        }
        if (auto* sandboxed = dynamic_cast<SandboxedPlugin*>(session_->slotProcessor(trackId, slot))) {
            // Its window belongs to the helper process.
            sandboxed->showEditor(juce::String(sandboxed->name()) + " on " + juce::String(track->name));
            continue;
        }
        auto* hosted = dynamic_cast<HostedPlugin*>(session_->slotProcessor(trackId, slot));
        if (!hosted) continue;
        auto* editor = hosted->instance().createEditorAndMakeActive();
        if (!editor) editor = new juce::GenericAudioProcessorEditor(hosted->instance());
        auto window = std::make_unique<EditorWindow>(hosted->instance().getName() + " on " + juce::String(track->name));
        window->onClose = [safe = juce::Component::SafePointer<MainComponent>(this), key] {
            // Delete the window after this callback returns.
            juce::MessageManager::callAsync([safe, key] {
                if (safe) safe->closeEditor(key);
            });
        };
        window->setContentOwned(editor, true);
        window->centreWithSize(editor->getWidth(), editor->getHeight());
        window->setVisible(true);
        editors_[key] = std::move(window);
    }
}

void MainComponent::closeEditor(const std::string& key) { editors_.erase(key); }

void MainComponent::closeEditorsFor(const std::string& trackId) {
    for (int slot = 0; slot < Session::kNumSlots; ++slot) closeEditor(slotKey(trackId, slot));
}

// ------------------------------------------------------------------ project files

void MainComponent::newProject() {
    auto go = [safe = juce::Component::SafePointer<MainComponent>(this)] {
        if (!safe) return;
        safe->editors_.clear();
        safe->session_->newProject();
        safe->log("New project.");
    };
    if (state_.dirty) saveProject(false, go);
    else go();
}

void MainComponent::openProject() {
    chooser_ = std::make_unique<juce::FileChooser>("Open a Signalbox project (a .signalbox folder) or scene",
                                                   defaultProjectsDir(), "*.signalbox;*.mainspring;*.json");
    chooser_->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles |
            juce::FileBrowserComponent::canSelectDirectories,
        [safe = juce::Component::SafePointer<MainComponent>(this)](const juce::FileChooser& fc) {
            const auto f = fc.getResult();
            if (!safe || f == juce::File()) return;
            safe->editors_.clear();
            std::string error;
            if (safe->session_->open(f.getFullPathName().toStdString(), error))
                safe->log("Opened " + f.getFullPathName());
            else
                safe->log("Could not open " + f.getFullPathName() + ": " + juce::String(error));
        });
}

void MainComponent::saveProject(bool saveAs, std::function<void()> then) {
    auto writeTo = [this, then](const juce::File& folder) {
        std::string error;
        if (session_->save(folder.getFullPathName().toStdString(), error)) {
            log("Saved " + folder.getFullPathName());
            if (then) then();
        } else {
            log("Could not save: " + juce::String(error));
        }
    };
    if (!saveAs && !state_.projectPath.empty()) {
        writeTo(juce::File(state_.projectPath));
        return;
    }
    chooser_ = std::make_unique<juce::FileChooser>("Save the project as a .signalbox folder",
                                                   defaultProjectsDir().getChildFile("Untitled.signalbox"), "*.signalbox");
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
                              juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe = juce::Component::SafePointer<MainComponent>(this), writeTo](const juce::FileChooser& fc) {
                              auto f = fc.getResult();
                              if (!safe || f == juce::File()) return;
                              if (!f.hasFileExtension("signalbox")) f = f.withFileExtension("signalbox");
                              writeTo(f);
                          });
}

void MainComponent::requestQuit(std::function<void()> quit) {
    state_ = session_->state();
    if (!state_.dirty) {
        quit();
        return;
    }
    auto options = juce::MessageBoxOptions()
                       .withIconType(juce::MessageBoxIconType::QuestionIcon)
                       .withTitle("Save changes?")
                       .withMessage("This project has changes that are not saved.")
                       .withButton("Save", 1)
                       .withButton("Don't save", 2)
                       .withButton("Cancel", 0);
    juce::AlertWindow::showAsync(options, [safe = juce::Component::SafePointer<MainComponent>(this), quit](int result) {
        if (!safe || result == 0) return;  // cancel
        if (result == 1) safe->saveProject(false, quit);
        else quit();
    });
}

// ------------------------------------------------------------------ devices and plugins

void MainComponent::showAudioSettings() {
    auto* selector = new juce::AudioDeviceSelectorComponent(deviceManager_, 0, 16, 0, 2, true, false, true, false);
    selector->setSize(520, 440);
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned(selector);
    o.dialogTitle = "Audio and MIDI settings";
    o.useNativeTitleBar = true;
    o.resizable = false;
    o.launchAsync();
}

void MainComponent::scanPlugins() {
    if (scanning_.exchange(true)) return;
    scanButton_.setEnabled(false);
    log("Scanning plugins in helper processes, so a crashing plugin cannot take Signalbox down. "
        "The first scan of a large collection takes a minute or two; later scans only check new or changed plugins.");
    juce::Component::SafePointer<MainComponent> safe(this);
    auto* scanner = scanner_.get();
    juce::Thread::launch([safe, scanner] {
        auto progress = [safe](const juce::String& s) {
            juce::MessageManager::callAsync([safe, s] {
                if (safe) safe->log(s);
            });
        };
        // Also look next to the app, so plugins unzipped alongside it are found.
        const auto app = juce::File::getSpecialLocation(juce::File::currentApplicationFile);
        const auto r = scanner->scan({app.getParentDirectory().getFullPathName()}, true, progress,
                                     [safe] { return safe == nullptr; });
        juce::MessageManager::callAsync([safe, r] {
            if (!safe) return;
            safe->scanning_ = false;
            safe->scanButton_.setEnabled(true);
            safe->log("Scan done: " + juce::String(r.scanned) + " checked, " + juce::String(r.added) + " added, " +
                      juce::String(r.blocked.size()) + " blocked. " +
                      juce::String(safe->scanner_->list().getNumTypes()) + " plugins available.");
        });
    });
}

}  // namespace signalbox::app
