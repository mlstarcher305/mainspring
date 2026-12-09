// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "MainComponent.h"

#include <cmath>

#include "BinaryData.h"
#include "HostedPlugin.h"
#include "mainspring/Scene.h"
#if MAINSPRING_WITH_FAUST
#include "mainspring/FaustModule.h"
#endif

namespace mainspring::app {

namespace {

constexpr int kRowHeight = 34;
constexpr int kPluginSlot = 0;
constexpr int kFaustSlot = 1;

struct Ratio {
    const char* label;
    double value;
};
const Ratio kRatios[] = {{"1:1", 1.0},       {"3:4", 0.75}, {"4:3", 4.0 / 3.0}, {"2:3", 2.0 / 3.0}, {"3:2", 1.5},
                         {"1:2", 0.5},       {"2:1", 2.0},  {"4:5", 0.8},       {"5:4", 1.25}};
const int kDenominators[] = {1, 2, 4, 8, 16};

juce::String formatElapsed(juce::uint32 ms) {
    const auto s = static_cast<int>(ms / 1000);
    return juce::String::formatted("%02d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
}

}  // namespace

// ------------------------------------------------------------------ rows

class EditorWindow final : public juce::DocumentWindow {
public:
    explicit EditorWindow(const juce::String& title)
        : DocumentWindow(title, juce::Colours::darkgrey, juce::DocumentWindow::closeButton) {
        setUsingNativeTitleBar(true);
    }
    void closeButtonPressed() override {
        if (onClose) onClose();
    }
    std::function<void()> onClose;
};

struct MainComponent::TrackState {
    HostedPlugin* plugin = nullptr;  // owned by the engine slot
    std::unique_ptr<juce::DocumentWindow> editor;
    juce::File faustFile;
    juce::Time faustModified;
    bool faustCompiling = false;
    juce::String faustStatus;
};

class MainComponent::ClockRow final : public juce::Component {
public:
    ClockRow(MainComponent& owner, int index) : owner_(owner), index_(index) {
        Engine& e = *owner.engine_;
        const Clock& c = e.clock(index);
        name_.setText("Clock " + juce::String(e.clockId(index)), juce::dontSendNotification);
        addAndMakeVisible(name_);

        bpm_.setSliderStyle(juce::Slider::LinearHorizontal);
        bpm_.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 64, 22);
        bpm_.setRange(30.0, 300.0, 0.1);
        bpm_.setTextValueSuffix(" BPM");
        bpm_.setValue(c.bpm(), juce::dontSendNotification);
        bpm_.onValueChange = [this] {
            owner_.engine_->setTempo(index_, bpm_.getValue());
            link_.setSelectedId(1, juce::dontSendNotification);  // setting a tempo unlinks
        };
        addAndMakeVisible(bpm_);

        for (int n = 1; n <= 16; ++n) num_.addItem(juce::String(n), n);
        for (int d : kDenominators) den_.addItem(juce::String(d), d);
        num_.setSelectedId(c.meter().numerator, juce::dontSendNotification);
        den_.setSelectedId(c.meter().denominator, juce::dontSendNotification);
        num_.onChange = den_.onChange = [this] { applyMeter(); };
        addAndMakeVisible(num_);
        addAndMakeVisible(slash_);
        slash_.setText("/", juce::dontSendNotification);
        addAndMakeVisible(den_);

        link_.addItem("free", 1);
        for (int i = 0; i < e.numClocks(); ++i)
            if (i != index) link_.addItem("linked to " + juce::String(e.clockId(i)), 100 + i);
        link_.setSelectedId(1, juce::dontSendNotification);
        link_.onChange = [this] { applyLink(); };
        addAndMakeVisible(link_);

        for (int i = 0; i < static_cast<int>(std::size(kRatios)); ++i) ratio_.addItem(kRatios[i].label, i + 1);
        ratio_.setSelectedId(2, juce::dontSendNotification);
        ratio_.setTooltip("This clock's tempo = the other clock's tempo times this ratio");
        ratio_.onChange = [this] { applyLink(); };
        addAndMakeVisible(ratio_);

        addAndMakeVisible(position_);
    }

    void refresh() {
        Engine& e = *owner_.engine_;
        const double q = e.clockQuarter(index_);
        const Meter m{num_.getSelectedId(), den_.getSelectedId()};
        const double qpb = m.quartersPerBar();
        const auto bar = static_cast<int>(std::floor(q / qpb + 1e-9));
        const auto beat = static_cast<int>(std::floor((q - bar * qpb) / m.quartersPerMeterBeat() + 1e-9));
        position_.setText("bar " + juce::String(bar + 1) + "  beat " + juce::String(beat + 1), juce::dontSendNotification);
        if (link_.getSelectedId() != 1)
            bpm_.setValue(std::round(e.clockBpm(index_) * 10.0) / 10.0, juce::dontSendNotification);
    }

    void resized() override {
        auto r = getLocalBounds().reduced(4, 4);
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
        position_.setBounds(r);
    }

private:
    void applyMeter() { owner_.engine_->setMeter(index_, num_.getSelectedId(), den_.getSelectedId()); }

    void applyLink() {
        const int id = link_.getSelectedId();
        if (id == 1) {
            owner_.engine_->unlink(index_);
            return;
        }
        const double ratio = kRatios[ratio_.getSelectedId() - 1].value;
        owner_.engine_->link(index_, id - 100, ratio);
        owner_.log("Clock " + juce::String(owner_.engine_->clockId(index_)) + " links to " +
                   juce::String(owner_.engine_->clockId(id - 100)) + " at " + ratio_.getText() +
                   " on the next bar line");
    }

    MainComponent& owner_;
    int index_;
    juce::Label name_, slash_, position_;
    juce::Slider bpm_;
    juce::ComboBox num_, den_, link_, ratio_;
};

class MainComponent::TrackRow final : public juce::Component {
public:
    TrackRow(MainComponent& owner, int index) : owner_(owner), index_(index) {
        Engine& e = *owner.engine_;
        Track& t = e.track(index);
        name_.setText(juce::String(t.id()) + "  (clock " + juce::String(e.clockId(t.clockIndex())) + ")",
                      juce::dontSendNotification);
        addAndMakeVisible(name_);

        mute_.setToggleState(t.muted.load(), juce::dontSendNotification);
        mute_.onClick = [this] { owner_.engine_->track(index_).muted.store(mute_.getToggleState()); };
        addAndMakeVisible(mute_);

        gain_.setSliderStyle(juce::Slider::LinearHorizontal);
        gain_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        gain_.setRange(0.0, 1.5, 0.01);
        gain_.setValue(t.gain.load(), juce::dontSendNotification);
        gain_.onValueChange = [this] { owner_.engine_->track(index_).gain.store(static_cast<float>(gain_.getValue())); };
        addAndMakeVisible(gain_);

        plugin_.onClick = [this] { owner_.choosePlugin(index_); };
        edit_.onClick = [this] { owner_.openEditor(index_); };
        faust_.onClick = [this] { owner_.chooseFaustFile(index_); };
        addAndMakeVisible(plugin_);
        addAndMakeVisible(edit_);
        addAndMakeVisible(faust_);
#if !MAINSPRING_WITH_FAUST
        faust_.setEnabled(false);
        faust_.setTooltip("This build was made without Faust support");
#endif
        status_.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
        addAndMakeVisible(status_);
    }

    void refresh() {
        auto& st = *owner_.tracks_[static_cast<size_t>(index_)];
        Track& t = owner_.engine_->track(index_);
        juce::StringArray parts;
        if (st.plugin) parts.add(juce::String(st.plugin->name()) + " hears " + juce::String(st.plugin->lastBpmSent(), 1) + " BPM");
        if (!st.faustStatus.isEmpty()) parts.add(st.faustStatus);
        if (t.insert(kFaustSlot).bypassedForCpu()) parts.add("Faust module BYPASSED: too slow for real time");
        status_.setText(parts.joinIntoString("  |  "), juce::dontSendNotification);
        edit_.setEnabled(st.plugin != nullptr);
    }

    void resized() override {
        auto r = getLocalBounds().reduced(4, 4);
        name_.setBounds(r.removeFromLeft(170));
        mute_.setBounds(r.removeFromLeft(64));
        gain_.setBounds(r.removeFromLeft(110));
        r.removeFromLeft(6);
        plugin_.setBounds(r.removeFromLeft(80));
        edit_.setBounds(r.removeFromLeft(50));
        faust_.setBounds(r.removeFromLeft(70));
        r.removeFromLeft(8);
        status_.setBounds(r);
    }

private:
    MainComponent& owner_;
    int index_;
    juce::Label name_, status_;
    juce::ToggleButton mute_{"Mute"};
    juce::Slider gain_;
    juce::TextButton plugin_{"Plugin..."}, edit_{"Edit"}, faust_{"Faust..."};
};

// ------------------------------------------------------------------ main

MainComponent::MainComponent() {
    juce::addDefaultFormatsToManager(formats_);
    scanner_ = std::make_unique<PluginScanner>(formats_, appDataDir().getChildFile("plugins.xml"));

    for (auto* b : {&audioButton_, &playButton_, &stopButton_, &sceneButton_, &scanButton_})
        addAndMakeVisible(*b);
    addAndMakeVisible(toneButton_);
    addAndMakeVisible(statusLabel_);
    audioButton_.onClick = [this] { showAudioSettings(); };
    playButton_.onClick = [this] { engine_->play(); };
    stopButton_.onClick = [this] { engine_->stop(); };
    toneButton_.onClick = [this] { engine_->testTone.store(toneButton_.getToggleState()); };
    scanButton_.onClick = [this] { scanPlugins(); };
    sceneButton_.onClick = [this] {
        chooser_ = std::make_unique<juce::FileChooser>("Open a Mainspring scene", juce::File(), "*.json");
        chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this](const juce::FileChooser& fc) {
                                  const auto f = fc.getResult();
                                  if (f.existsAsFile()) loadScene(f.loadFileAsString(), f.getFileName());
                              });
    };

    log_.setMultiLine(true);
    log_.setReadOnly(true);
    log_.setScrollbarsShown(true);
    log_.setFont(juce::FontOptions(13.0f));
    addAndMakeVisible(log_);

    sessionLog_.reset(juce::FileLogger::createDateStampedLogger("Mainspring", "session_", ".log",
                                                                "Mainspring " MAINSPRING_VERSION " session log"));
    startedMs_ = lastLogMs_ = juce::Time::getMillisecondCounter();

    loadScene(juce::String::createStringFromData(BinaryData::twoclocks_json, BinaryData::twoclocks_jsonSize),
              "two-clocks (built in)");

    std::unique_ptr<juce::XmlElement> saved = juce::parseXML(appDataDir().getChildFile("audio-device.xml"));
    const auto err = deviceManager_.initialise(0, 2, saved.get(), true);
    if (err.isNotEmpty()) log("Audio device problem: " + err);
    deviceManager_.addAudioCallback(this);
    if (auto* d = deviceManager_.getCurrentAudioDevice())
        log("Audio out: " + d->getName() + " at " + juce::String(d->getCurrentSampleRate()) + " Hz, " +
            juce::String(d->getCurrentBufferSizeSamples()) + " samples per buffer");
    if (sessionLog_) log("Session log: " + sessionLog_->getLogFile().getFullPathName());
    log("Press Play to hear both clocks. Leave it running to soak-test: dropouts and late buffers are counted above "
        "and written to the session log every minute.");

    setSize(1060, 560);
    startTimerHz(20);
}

MainComponent::~MainComponent() {
    stopTimer();
    for (int i = 0; i < static_cast<int>(tracks_.size()); ++i) closeEditor(i);
    deviceManager_.removeAudioCallback(this);
    if (auto xml = deviceManager_.createStateXml()) xml->writeTo(appDataDir().getChildFile("audio-device.xml"));
    if (engine_) engine_->collectGarbage();
}

juce::File MainComponent::appDataDir() const {
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Mainspring");
    dir.createDirectory();
    return dir;
}

void MainComponent::log(const juce::String& line) {
    const auto stamped = juce::Time::getCurrentTime().toString(false, true, true, true) + "  " + line;
    log_.moveCaretToEnd();
    log_.insertTextAtCaret(stamped + "\n");
    if (sessionLog_) sessionLog_->logMessage(stamped);
}

void MainComponent::loadScene(const juce::String& json, const juce::String& name) {
    std::unique_ptr<Engine> next;
    try {
        Scene scene = mainspring::loadScene(json.toStdString());
        next = std::move(scene.engine);
    } catch (const std::exception& e) {
        log("Could not open scene " + name + ": " + e.what());
        return;
    }
    // Swap engines with audio detached, so the audio thread never sees a
    // half-built engine.
    const bool attached = engine_ != nullptr;
    if (attached) deviceManager_.removeAudioCallback(this);
    for (int i = 0; i < static_cast<int>(tracks_.size()); ++i) closeEditor(i);
    engine_ = std::move(next);
    for (int i = 0; i < engine_->numTracks(); ++i) engine_->track(i).insert(kFaustSlot).setCpuBudget(0.5);
    engine_->prepare(sampleRate_, bufferSize_, 2);
    sceneName_ = name;
    tracks_.clear();
    for (int i = 0; i < engine_->numTracks(); ++i) tracks_.push_back(std::make_unique<TrackState>());
    rebuildRows();
    if (attached) deviceManager_.addAudioCallback(this);
    log("Opened scene " + name);
}

void MainComponent::rebuildRows() {
    clockRows_.clear();
    trackRows_.clear();
    for (int i = 0; i < engine_->numClocks(); ++i) addAndMakeVisible(clockRows_.add(new ClockRow(*this, i)));
    for (int i = 0; i < engine_->numTracks(); ++i) addAndMakeVisible(trackRows_.add(new TrackRow(*this, i)));
    resized();
}

void MainComponent::paint(juce::Graphics& g) {
    g.fillAll(getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
    g.setColour(juce::Colours::grey);
    const int clocksTop = 44;
    g.drawText("Clocks", 8, clocksTop, 200, 18, juce::Justification::left);
    const int tracksTop = clocksTop + 20 + clockRows_.size() * kRowHeight + 6;
    g.drawText("Tracks", 8, tracksTop, 200, 18, juce::Justification::left);
}

void MainComponent::resized() {
    auto r = getLocalBounds().reduced(8);
    auto top = r.removeFromTop(30);
    for (auto* b : {&audioButton_, &playButton_, &stopButton_})
        b->setBounds(top.removeFromLeft(b == &audioButton_ ? 120 : 70).reduced(2, 0));
    toneButton_.setBounds(top.removeFromLeft(100));
    sceneButton_.setBounds(top.removeFromLeft(110).reduced(2, 0));
    scanButton_.setBounds(top.removeFromLeft(110).reduced(2, 0));
    statusLabel_.setBounds(top.withTrimmedLeft(8));
    r.removeFromTop(26);
    for (auto* row : clockRows_) row->setBounds(r.removeFromTop(kRowHeight));
    r.removeFromTop(26);
    for (auto* row : trackRows_) row->setBounds(r.removeFromTop(kRowHeight));
    r.removeFromTop(8);
    log_.setBounds(r);
}

// ------------------------------------------------------------------ audio

void MainComponent::audioDeviceAboutToStart(juce::AudioIODevice* device) {
    sampleRate_ = device->getCurrentSampleRate();
    bufferSize_ = device->getCurrentBufferSizeSamples();
    // Prepare for at least 512 frames; the engine splits larger buffers.
    engine_->prepare(sampleRate_, juce::jmax(512, bufferSize_), 2);
}

void MainComponent::audioDeviceStopped() {}

void MainComponent::audioDeviceIOCallbackWithContext(const float* const*, int, float* const* outputs, int numOutputs,
                                                     int numSamples, const juce::AudioIODeviceCallbackContext&) {
    const auto start = juce::Time::getHighResolutionTicks();
    engine_->process(outputs, numOutputs, numSamples);
    const double took = juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - start);
    const double budget = numSamples / sampleRate_;
    if (took > budget) lateCallbacks_.fetch_add(1, std::memory_order_relaxed);
    cpuLoad_.store(cpuLoad_.load(std::memory_order_relaxed) * 0.95 + (took / budget) * 0.05, std::memory_order_relaxed);
    callbacks_.fetch_add(1, std::memory_order_relaxed);
}

// ------------------------------------------------------------------ timer

void MainComponent::timerCallback() {
    engine_->collectGarbage();
    for (auto* row : clockRows_) row->refresh();
    for (auto* row : trackRows_) row->refresh();

    int xruns = -1;
    if (auto* d = deviceManager_.getCurrentAudioDevice()) xruns = d->getXRunCount();
    const auto now = juce::Time::getMillisecondCounter();
    const auto status = juce::String(engine_->isPlaying() ? "Playing" : "Stopped") + "   CPU " +
                        juce::String(static_cast<int>(cpuLoad_.load() * 100.0)) + "%   dropouts " +
                        (xruns >= 0 ? juce::String(xruns) : juce::String("n/a")) + "   late buffers " +
                        juce::String(lateCallbacks_.load()) + "   running " + formatElapsed(now - startedMs_);
    statusLabel_.setText(status, juce::dontSendNotification);
    if (now - lastLogMs_ >= 60000) {
        lastLogMs_ = now;
        if (sessionLog_) sessionLog_->logMessage(juce::Time::getCurrentTime().toString(true, true) + "  " + status);
    }

#if MAINSPRING_WITH_FAUST
    // Watch Faust files and recompile when they change.
    for (int i = 0; i < static_cast<int>(tracks_.size()); ++i) {
        auto& st = *tracks_[static_cast<size_t>(i)];
        if (st.faustCompiling || !st.faustFile.existsAsFile()) continue;
        const auto modified = st.faustFile.getLastModificationTime();
        if (modified == st.faustModified) continue;
        st.faustModified = modified;
        st.faustCompiling = true;
        st.faustStatus = "compiling " + st.faustFile.getFileName() + "...";
        const auto code = st.faustFile.loadFileAsString().toStdString();
        const auto name = st.faustFile.getFileNameWithoutExtension().toStdString();
        const double sr = sampleRate_;
        juce::Component::SafePointer<MainComponent> safe(this);
        juce::Thread::launch([safe, i, code, name, sr] {
            auto result = std::make_shared<FaustCompileResult>(compileFaust(code, name, sr));
            juce::MessageManager::callAsync([safe, i, result] {
                if (safe == nullptr || i >= static_cast<int>(safe->tracks_.size())) return;
                auto& state = *safe->tracks_[static_cast<size_t>(i)];
                state.faustCompiling = false;
                if (!result->processor) {
                    state.faustStatus = "Faust error, still playing the last good version";
                    safe->log("Faust error in " + state.faustFile.getFileName() + ":\n" + juce::String(result->error));
                    return;
                }
                const double ms = result->compileSeconds * 1000.0;
                safe->engine_->track(i).insert(kFaustSlot).requestSwap(std::move(result->processor), 30.0);
                state.faustStatus = "Faust " + state.faustFile.getFileName() + " live (compiled in " +
                                    juce::String(ms, 0) + " ms)";
                safe->log("Swapped in " + state.faustFile.getFileName() + " on " +
                          juce::String(safe->engine_->track(i).id()) + " (compiled in " + juce::String(ms, 0) + " ms)");
            });
        });
    }
#endif
}

// ------------------------------------------------------------------ devices and plugins

void MainComponent::showAudioSettings() {
    auto* selector = new juce::AudioDeviceSelectorComponent(deviceManager_, 0, 2, 0, 2, false, false, true, false);
    selector->setSize(500, 360);
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned(selector);
    o.dialogTitle = "Audio settings";
    o.useNativeTitleBar = true;
    o.resizable = false;
    o.launchAsync();
}

void MainComponent::scanPlugins() {
    if (scanning_.exchange(true)) return;
    scanButton_.setEnabled(false);
    log("Scanning plugins in a separate helper process, so a crashing plugin cannot take Mainspring down. "
        "The first scan of a large collection takes a few minutes; later scans only check new or changed plugins.");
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

void MainComponent::choosePlugin(int track) {
    juce::PopupMenu menu;
    menu.addItem(1, "None");
    const auto types = scanner_->list().getTypes();
    juce::PopupMenu effects, instruments;
    for (int i = 0; i < types.size(); ++i) {
        const auto& d = types.getReference(i);
        const auto label = d.name + "  (" + d.manufacturerName + ", " + d.pluginFormatName + ")";
        (d.isInstrument ? instruments : effects).addItem(100 + i, label);
    }
    if (types.isEmpty()) menu.addItem(2, "No plugins yet: press Scan plugins", false);
    menu.addSubMenu("Effects", effects, effects.getNumItems() > 0);
    menu.addSubMenu("Instruments (replace the built-in sound)", instruments, instruments.getNumItems() > 0);
    juce::Component::SafePointer<MainComponent> safe(this);
    menu.showMenuAsync({}, [safe, track, types](int result) {
        if (!safe || result == 0) return;
        if (result == 1) {
            safe->closeEditor(track);
            auto& st = *safe->tracks_[static_cast<size_t>(track)];
            if (st.plugin) {
                Track& t = safe->engine_->track(track);
                (st.plugin->isInstrument() ? t.instrument() : t.insert(kPluginSlot)).requestSwap(nullptr, 20.0);
                st.plugin = nullptr;
            }
            return;
        }
        if (result >= 100) safe->loadPlugin(track, types.getReference(result - 100));
    });
}

void MainComponent::loadPlugin(int track, const juce::PluginDescription& desc) {
    juce::String err;
    auto instance = formats_.createPluginInstance(desc, sampleRate_, juce::jmax(512, bufferSize_), err);
    if (!instance) {
        log("Could not load " + desc.name + ": " + err);
        return;
    }
    closeEditor(track);
    auto& st = *tracks_[static_cast<size_t>(track)];
    Track& t = engine_->track(track);
    if (st.plugin && !st.plugin->isInstrument()) t.insert(kPluginSlot).requestSwap(nullptr, 20.0);
    auto hosted = std::make_unique<HostedPlugin>(std::move(instance));
    st.plugin = hosted.get();
    const bool instrument = hosted->isInstrument();
    (instrument ? t.instrument() : t.insert(kPluginSlot)).requestSwap(std::move(hosted), 20.0);
    log("Loaded " + desc.name + " on " + juce::String(t.id()) + (instrument ? " as its instrument" : " as an effect") +
        "; it follows clock " + juce::String(engine_->clockId(t.clockIndex())));
}

void MainComponent::openEditor(int track) {
    auto& st = *tracks_[static_cast<size_t>(track)];
    if (!st.plugin) return;
    if (st.editor) {
        st.editor->toFront(true);
        return;
    }
    auto* editor = st.plugin->instance().createEditorIfNeeded();
    if (!editor) editor = new juce::GenericAudioProcessorEditor(st.plugin->instance());
    auto window = std::make_unique<EditorWindow>(st.plugin->instance().getName() + " on " +
                                                 juce::String(engine_->track(track).id()));
    juce::Component::SafePointer<MainComponent> safe(this);
    window->onClose = [safe, track] {
        // Delete the window after this callback returns.
        juce::MessageManager::callAsync([safe, track] {
            if (safe) safe->closeEditor(track);
        });
    };
    window->setContentOwned(editor, true);
    window->centreWithSize(editor->getWidth(), editor->getHeight());
    window->setVisible(true);
    st.editor = std::move(window);
}

void MainComponent::closeEditor(int track) {
    if (track < 0 || track >= static_cast<int>(tracks_.size())) return;
    auto& st = *tracks_[static_cast<size_t>(track)];
    st.editor.reset();
}

void MainComponent::chooseFaustFile(int track) {
#if MAINSPRING_WITH_FAUST
    chooser_ = std::make_unique<juce::FileChooser>("Choose a Faust .dsp file to live-code", juce::File(), "*.dsp");
    juce::Component::SafePointer<MainComponent> safe(this);
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe, track](const juce::FileChooser& fc) {
                              const auto f = fc.getResult();
                              if (!safe || !f.existsAsFile()) return;
                              auto& st = *safe->tracks_[static_cast<size_t>(track)];
                              st.faustFile = f;
                              st.faustModified = juce::Time();  // compile on the next timer tick
                              safe->log("Watching " + f.getFullPathName() +
                                        ". Edit and save it in any editor to hear the change.");
                          });
#else
    juce::ignoreUnused(track);
#endif
}

}  // namespace mainspring::app
