// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ClapFormat.h"
#if SIGNALBOX_WITH_CLAP
#include "signalbox/ClapModule.h"
#endif
#include "MainComponent.h"

#include "signalbox/Scales.h"
#include "Snap.h"

#include "LibraryStore.h"
#include "MissingAudio.h"
#include "SamplesSection.h"
#include "Importer.h"
#include "ExtensionManager.h"

#include <cmath>

#include "BinaryData.h"
#include "HostedPlugin.h"
#include "PluginSandbox.h"
#include "ClockMapEditor.h"
#include "SlotLoaders.h"
#include "signalbox/Looper.h"
#include "signalbox/MidiEffects.h"
#include "signalbox/Rack.h"
#include "Theme.h"
#include "Widgets.h"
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

        bpm_.setRange(30.0, 300.0, 1.0, 0.01);
        bpm_.setSuffix("BPM");
        bpm_.setTooltip("Tempo. Drag up or down for whole BPM; hold Cmd while dragging for fine steps. "
                        "Double-click to type a value.");
        bpm_.onChange = [this](double v) { owner_.session_->setTempo(id_, v); };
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
        key_.setTooltip("The key of everything on this clock. Scale effects set to Clock follow it, and the piano roll shades the notes outside it.");
        key_.onClick = [this] { showKeyMenu(); };
        addAndMakeVisible(key_);
        addAndMakeVisible(position_);
    }

    void update(const ClockInfo& c, const SessionState& st) {
        // A free clock shows its own base tempo; a linked one the tempo it follows.
        const double shown = c.linkedTo.empty() ? c.baseBpm : c.bpm;
        if (!bpm_.isDragging()) bpm_.setValue(std::round(shown * 100.0) / 100.0);
        // Show-safe: tempo stays live; meters, links and tempo maps don't.
        const bool open = !owner_.session_->showSafe();
        for (juce::Component* w : {static_cast<juce::Component*>(&num_), static_cast<juce::Component*>(&den_),
                                   static_cast<juce::Component*>(&link_), static_cast<juce::Component*>(&ratio_),
                                   static_cast<juce::Component*>(&changes_), static_cast<juce::Component*>(&key_)})
            w->setEnabled(open);
        keyRoot_ = c.keyRoot;
        keyScale_ = c.keyScale;
        keyChanges_ = c.keyChanges;
        tuning_ = c.tuning;
        // Where a key change made here would go: the start of the bar the playhead is in.
        barStart_ = c.map ? c.map->barStartAtOrBefore(std::max(0.0, c.quarter)) : 0.0;
        // The button shows the key in force where the playhead is.
        const auto [nowRoot, nowScale] = c.keyAt(std::max(0.0, c.quarter));
        const ScaleDef* def = findScale(nowScale);
        juce::String keyText = def ? juce::String(signalbox::keyName(nowRoot, def->id)) : juce::String("No key");
        // A clock in a tuning says so with a mark; the tooltip names it.
        if (tuning_.active()) keyText += juce::String::fromUTF8(" \xe2\x89\x88");
        if (key_.getButtonText() != keyText) key_.setButtonText(keyText);
        juce::String tip = keyChanges_.empty() ? juce::String("The key of everything on this clock")
                                               : "The key here. This clock has " + juce::String(static_cast<int>(keyChanges_.size())) +
                                                     (keyChanges_.size() == 1 ? " key change" : " key changes");
        if (!tuning_.cents.empty()) tip += ". Tuning: " + tuningName(tuning_) + " from " + keyName(tuning_.root);
        if (tuning_.a4 != 440.0) tip += ". A = " + juce::String(tuning_.a4, 1).trimCharactersAtEnd("0").trimCharactersAtEnd(".") + " Hz";
        key_.setTooltip(tip);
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
        bpm_.setBounds(r.removeFromLeft(110));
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
        key_.setBounds(r.removeFromLeft(130));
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

    // A root in the key menus: a black key under both its names, "A# / Bb".
    static juce::String rootName(int root) {
        const juce::String sharp = noteName(root), flat = noteName(root, true);
        return sharp == flat ? sharp : sharp + " / " + flat;
    }

    void showKeyMenu() {
        juce::PopupMenu m, roots, scales;
        const bool has = !keyScale_.empty();
        for (int i = 0; i < 12; ++i) roots.addItem(100 + i, rootName(i), true, has && keyRoot_ == i);
        for (size_t i = 0; i < kScales.size(); ++i)
            scales.addItem(200 + static_cast<int>(i), kScales[i].name, true, keyScale_ == kScales[i].id);
        m.addSubMenu("Root", roots);
        m.addSubMenu("Scale", scales);
        m.addSeparator();
        m.addItem(4, "From what the parts play");
        m.addItem(5, "From the chords", !owner_.session_->state().clocks.empty() && [this] {
            for (const auto& c : owner_.session_->state().clocks)
                if (c.id == id_) return !c.chords.empty();
            return false;
        }());
        m.addItem(1, "No key", true, !has);
        // A change of key from the bar the playhead is in (not at the very start: that is the key above).
        for (const auto& c : owner_.session_->state().clocks)
            if (c.id == id_) barStart_ = c.map ? c.map->barStartAtOrBefore(std::max(0.0, c.quarter)) : 0.0;
        ClockInfo shape;
        shape.keyRoot = keyRoot_;
        shape.keyScale = keyScale_;
        shape.keyChanges = keyChanges_;
        const auto [hereRoot, hereScale] = shape.keyAt(barStart_);
        juce::PopupMenu here, hereRoots, hereScales;
        for (int i = 0; i < 12; ++i)
            hereRoots.addItem(300 + i, rootName(i), true, !hereScale.empty() && hereRoot == i);
        for (size_t i = 0; i < kScales.size(); ++i)
            hereScales.addItem(400 + static_cast<int>(i), kScales[i].name, true, hereScale == kScales[i].id);
        here.addSubMenu("Root", hereRoots);
        here.addSubMenu("Scale", hereScales);
        here.addSeparator();
        here.addItem(3, "No key", true, hereScale.empty());
        m.addSeparator();
        m.addSubMenu("Change key from this bar", here, barStart_ > 0.0);
        m.addItem(2, "Remove the key changes", !keyChanges_.empty());
        // The tuning: where the keys sound. Clips on this clock's tracks play in it.
        juce::PopupMenu tuning, tuningRoots, concert;
        const bool scaled = !tuning_.cents.empty();
        tuning.addItem(500, "Twelve equal steps", true, !scaled);
        tuning.addSeparator();
        const auto& presets = tuningPresets();
        for (size_t i = 0; i < presets.size(); ++i)
            tuning.addItem(501 + static_cast<int>(i), presets[i].name, true, scaled && tuning_.name == presets[i].id);
        tuning.addSeparator();
        tuning.addItem(590, "Scala file...", true, scaled && !findTuning(tuning_.name));
        for (int i = 0; i < 12; ++i)
            tuningRoots.addItem(600 + i, kNoteNames[static_cast<size_t>(i)], true, scaled && tuning_.root % 12 == i);
        tuning.addSubMenu("Laid out from", tuningRoots, scaled);
        // Concert pitch: what A above middle C sounds at.
        bool listed = false;
        for (size_t i = 0; i < std::size(kConcertPitches); ++i) {
            listed = listed || tuning_.a4 == kConcertPitches[i];
            concert.addItem(620 + static_cast<int>(i), "A = " + juce::String(kConcertPitches[i]) + " Hz", true, tuning_.a4 == kConcertPitches[i]);
        }
        if (!listed) concert.addItem(619, "A = " + juce::String(tuning_.a4, 1) + " Hz", false, true);
        tuning.addSeparator();
        tuning.addSubMenu("Concert pitch", concert, true, nullptr, tuning_.a4 != 440.0);
        m.addSeparator();
        m.addSubMenu("Tuning", tuning);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(key_),
                        [safe = juce::Component::SafePointer<ClockRow>(this)](int r) {
                            if (!safe || r <= 0) return;
                            if (r >= 500) {
                                safe->chooseTuning(r);
                                return;
                            }
                            if (r == 4 || r == 5) {
                                std::string error;
                                if (!(r == 4 ? safe->owner_.session_->keyFromParts(safe->id_, error) : safe->owner_.session_->keyFromChords(safe->id_, error)))
                                    safe->owner_.log("Couldn't tell the key: " + juce::String(error));
                                return;
                            }
                            if (r == 2 || r == 3 || r >= 300) {
                                std::vector<KeyChange> changes = safe->keyChanges_;
                                if (r == 2) changes.clear();
                                else {
                                    ClockInfo now;
                                    now.keyRoot = safe->keyRoot_;
                                    now.keyScale = safe->keyScale_;
                                    now.keyChanges = changes;
                                    auto [kr, ks] = now.keyAt(safe->barStart_);
                                    if (r == 3) ks.clear();
                                    else if (r >= 400) ks = kScales[static_cast<size_t>(r - 400)].id;
                                    else {
                                        kr = r - 300;
                                        if (ks.empty()) ks = "major";
                                    }
                                    changes.push_back({safe->barStart_, kr, ks});
                                }
                                std::string error;
                                if (!safe->owner_.session_->setKeyChanges(safe->id_, std::move(changes), error))
                                    safe->owner_.log(juce::String(error));
                                return;
                            }
                            int root = safe->keyRoot_;
                            // Picking a root first gives a major key.
                            std::string scale = safe->keyScale_.empty() ? "major" : safe->keyScale_;
                            if (r == 1) scale.clear();
                            else if (r >= 200) scale = kScales[static_cast<size_t>(r - 200)].id;
                            else root = r - 100;
                            std::string error;
                            if (!safe->owner_.session_->setClockKey(safe->id_, root, scale, error))
                                safe->owner_.log(juce::String(error));
                        });
    }

    static constexpr int kConcertPitches[] = {415, 430, 432, 435, 440, 442, 443, 444};

    static juce::String tuningName(const Tuning& t) {
        const TuningPreset* preset = findTuning(t.name);
        return preset ? juce::String(preset->name) : t.name.empty() ? juce::String("Custom") : juce::String(t.name);
    }
    static juce::String keyName(int key) { return juce::String(kNoteNames[static_cast<size_t>(((key % 12) + 12) % 12)]) + juce::String(key / 12 - 1); }

    void setTuning(Tuning t) {
        std::string error;
        if (!owner_.session_->setClockTuning(id_, std::move(t), error)) owner_.log("Couldn't set the tuning: " + juce::String(error));
    }

    void chooseTuning(int r) {
        // A new tuning starts from the root of the clock's key (or middle C); a change of tuning keeps the root.
        const int root = !tuning_.cents.empty() ? tuning_.root : 60 + (keyScale_.empty() ? 0 : keyRoot_);
        // A change of scale keeps the concert pitch, and the other way round.
        if (r == 500) {
            Tuning t;
            t.a4 = tuning_.a4;
            setTuning(std::move(t));
        } else if (r >= 620 && r < 620 + static_cast<int>(std::size(kConcertPitches))) {
            Tuning t = tuning_;
            t.a4 = kConcertPitches[r - 620];
            setTuning(std::move(t));
        } else if (r >= 600 && r < 612) {
            Tuning t = tuning_;
            t.root = 60 + (r - 600);
            setTuning(std::move(t));
        } else if (r == 590) {
            owner_.chooser_ = std::make_unique<juce::FileChooser>("Choose a Scala scale file", juce::File(), "*.scl");
            owner_.chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                         [safe = juce::Component::SafePointer<ClockRow>(this), root, a4 = tuning_.a4](const juce::FileChooser& fc) {
                                             const juce::File file = fc.getResult();
                                             if (!safe || !file.existsAsFile()) return;
                                             if (file.getSize() > 1024 * 1024) {
                                                 safe->owner_.log("That is not a Scala scale file: it is too large");
                                                 return;
                                             }
                                             Tuning t;
                                             std::string error;
                                             if (!parseScala(file.loadFileAsString().toStdString(), t, error)) {
                                                 safe->owner_.log("Couldn't read " + file.getFileName() + ": " + juce::String(error));
                                                 return;
                                             }
                                             if (t.name.empty()) t.name = file.getFileNameWithoutExtension().toStdString();
                                             t.root = root;
                                             t.a4 = a4;
                                             // A keyboard mapping of the same name beside it says where the scale
                                             // starts and what it is tuned to.
                                             const juce::File map = file.withFileExtension("kbm");
                                             if (map.existsAsFile() && map.getSize() <= 1024 * 1024 &&
                                                 !applyKeyboardMapping(map.loadFileAsString().toStdString(), t, error))
                                                 safe->owner_.log("Left " + map.getFileName() + " out: " + juce::String(error));
                                             safe->setTuning(std::move(t));
                                         });
        } else if (r > 500 && r <= 500 + static_cast<int>(tuningPresets().size())) {
            const auto& preset = tuningPresets()[static_cast<size_t>(r - 501)];
            Tuning t;
            t.name = preset.id;
            t.cents = preset.cents;
            t.root = root;
            t.a4 = tuning_.a4;
            setTuning(std::move(t));
        }
    }

    MainComponent& owner_;
    std::string id_;
    std::vector<std::string> others_;
    Tuning tuning_;
    int keyRoot_ = 0;
    std::string keyScale_;
    std::vector<KeyChange> keyChanges_;
    double barStart_ = 0.0;
    juce::TextButton key_{"No key"};
    juce::Label name_, slash_, position_;
    DragNumber bpm_;
    juce::ComboBox num_, den_, link_, ratio_;
    juce::TextButton changes_{"Changes..."};
};

// ------------------------------------------------------------------ header and editor

// The header region: the toolbar and one strip per clock. The buttons and
// strips belong to the window; this only holds and places them.
class MainComponent::Header final : public juce::Component {
public:
    explicit Header(MainComponent& owner) : owner_(owner) {}
    void resized() override {
        auto r = getLocalBounds().reduced(6, 0).withTrimmedTop(6);
        owner_.layoutToolbar(r.removeFromTop(36));
        r.removeFromTop(4);
        for (auto* row : owner_.clockRows_) row->setBounds(r.removeFromTop(kClockRowHeight));
    }

private:
    MainComponent& owner_;
};

int MainComponent::headerHeight() const { return 6 + 36 + 4 + clockRows_.size() * kClockRowHeight + 4; }

// The "editor" view: whichever clip editor is open (piano roll or audio).
class MainComponent::EditorHost final : public juce::Component {
public:
    void setEditor(juce::Component* e) {
        if (editor_ == e) return;
        if (editor_ && editor_->getParentComponent() == this) editor_->setVisible(false);
        editor_ = e;
        if (editor_) addAndMakeVisible(editor_);
        resized();
    }
    void resized() override {
        if (editor_) editor_->setBounds(getLocalBounds());
    }

private:
    juce::Component* editor_ = nullptr;
};

// The status text at the right of the toolbar: CPU and dropouts, or for a
// few seconds the last thing logged. A click opens the log.
class MainComponent::StatusLabel final : public juce::Label {
public:
    std::function<void()> onClick;
    void mouseUp(const juce::MouseEvent& e) override {
        if (onClick && !e.mouseWasDraggedSinceMouseDown()) onClick();
    }
};

// Control changes from every MIDI input, passed to the Session on the
// message thread: MIDI learn and learned mixer controls. (Notes and the
// rest reach tracks through the audio callback as before.)
class MainComponent::ControlInput final : public juce::MidiInputCallback {
public:
    explicit ControlInput(MainComponent& owner) : owner_(&owner) {}
    void handleIncomingMidiMessage(juce::MidiInput* source, const juce::MidiMessage& m) override {
        if (!m.isController()) return;
        juce::MessageManager::callAsync([safe = owner_, ch = m.getChannel(), cc = m.getControllerNumber(),
                                         v = m.getControllerValue(), device = source ? source->getName() : juce::String()] {
            if (!safe) return;
            if (!safe->controlFeedback_.heard(device, ch, cc, v)) return;  // our own message, back through a loopback port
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
    addPluginFormats(formats_);
    scanner_ = std::make_unique<PluginScanner>(formats_, appDataDir().getChildFile("plugins.xml"));
    catalog_ = std::make_unique<PluginCatalog>(
        juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".signalbox/plugins.json"));
    session_ = std::make_unique<Session>();
    registerSlotLoaders(*session_, formats_, *scanner_);
    session_->setScratchDirectory(defaultProjectsDir().getChildFile("Unsaved recordings").getFullPathName().toStdString());
    listenerId_ = session_->addListener([this](const SessionEvent& e) { onSessionEvent(e); });
    sync_ = std::make_unique<SyncDevices>(*session_);
    trackMidiOut_ = std::make_unique<TrackMidiOut>(*session_);
    sync_->restore();
    syncButton_.setLabel(sync_->summary());
    syncButton_.onClick = [this] { sync_->showMenu(syncButton_); };
    setRole(quantizeButton_, "accent");
    quantizeButton_.setLabel("Q: off");
    quantizeButton_.onClick = [this] { showQuantizeMenu(); };
    midiEvents_.reserve(1024);
    midiBlock_.ensureSize(4096);

    // The header and the regions around the arrangement.
    header_ = std::make_unique<Header>(*this);
    addAndMakeVisible(workbench_);
    workbench_.setHeader(header_.get(), [this] { return headerHeight(); });

    // Menus and shortcuts.
    commands_.registerAllCommandsForTarget(this);
    commands_.setFirstCommandTarget(this);
    loadShortcuts();
    addKeyListener(commands_.getKeyMappings());
    setApplicationCommandManagerToWatch(&commands_);
#if JUCE_MAC
    {
        juce::PopupMenu appMenu;
        appMenu.addCommandItem(&commands_, cmdSettings);
        juce::MenuBarModel::setMacMainMenu(this, &appMenu);
    }
    menuButton_.setVisible(false);
#else
    header_->addAndMakeVisible(menuButton_);
#endif
    menuButton_.onClick = [this] {
        juce::PopupMenu m;
        for (const auto& name : getMenuBarNames()) m.addSubMenu(name, menuNamed(name));
        m.addSeparator();
        m.addCommandItem(&commands_, cmdSettings);
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(menuButton_));
    };

    for (auto* b : {&addButton_, &undoButton_, &redoButton_, &stopButton_, &playButton_, &recordButton_, &loopButton_,
                    &metronomeButton_, &syncButton_, &snapButton_, &quantizeButton_, &showButton_, &mixButton_, &devicesButton_, &logButton_, &settingsButton_})
        header_->addAndMakeVisible(*b);
    statusLabel_ = std::make_unique<StatusLabel>();
    statusLabel_->onClick = [this] { toggleLog(); };
    statusLabel_->setTooltip("Click to open the log");
    statusLabel_->setJustificationType(juce::Justification::centredRight);
    header_->addAndMakeVisible(*statusLabel_);
    header_->addAndMakeVisible(positionLabel_);
    positionLabel_.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    positionLabel_.setJustificationType(juce::Justification::centred);
    positionLabel_.setTooltip("Play position (minutes:seconds)");
    setRole(recordButton_, "record");
    setRole(loopButton_, "accent");
    setRole(playButton_, "play");
    setRole(showButton_, "show");
    setRole(mixButton_, "accent");
    setRole(devicesButton_, "accent");
    setRole(logButton_, "accent");
    showButton_.setLabel("Show");
    lookAndFeelChanged();

    addButton_.onClick = [this] { showAddMenu(); };
    undoButton_.onClick = [this] { commands_.invokeDirectly(cmdUndo, true); };
    undoButton_.addMouseListener(this, false);
    metronomeButton_.addMouseListener(this, false);
    redoButton_.addMouseListener(this, false);
    redoButton_.onClick = [this] { commands_.invokeDirectly(cmdRedo, true); };
    playButton_.onClick = [this] { session_->play(); };
    stopButton_.onClick = [this] { session_->stop(); };
    recordButton_.onClick = [this] { toggleRecord(); };
    loopButton_.onClick = [this] { toggleLoop(); };
    setRole(metronomeButton_, "accent");
    metronomeButton_.onClick = [this] { session_->setMetronome(!state_.transport.metronome); };
    setRole(snapButton_, "accent");
    snapButton_.setClickingTogglesState(false);
    snapButton_.onClick = [this] { snap::setOn(!snap::on()); };
    {
        int id = 1;
        for (auto g : snap::grids()) gridBox_.addItem(snap::name(g), id++);
        gridBox_.setTooltip("Snap grid: Adaptive follows the zoom (bars, beats, then finer); or a fixed note value. "
                            "T = triplets.");
        gridBox_.onChange = [this] {
            const int i = gridBox_.getSelectedId() - 1;
            if (i >= 0 && i < static_cast<int>(snap::grids().size())) snap::setGrid(snap::grids()[static_cast<size_t>(i)]);
        };
        header_->addAndMakeVisible(gridBox_);
        snap::load(appDataDir().getChildFile("snap.json"));
        snap::addListener(this, [this] {
            updateSnapControls();
            snap::save(appDataDir().getChildFile("snap.json"));
            commands_.commandStatusChanged();
        });
        updateSnapControls();
    }
    showButton_.onClick = [this] { session_->setShowSafe(!session_->showSafe()); };
    mixButton_.onClick = [this] { showMixer(); };
    devicesButton_.onClick = [this] { workbench_.toggleView("devices"); };
    logButton_.onClick = [this] { toggleLog(); };
    settingsButton_.onClick = [this] { showSettings(); };
    workbench_.setCentre(&arrange_);
    log_.setMultiLine(true);
    log_.setReadOnly(true);
    log_.setScrollbarsShown(true);
    log_.setFont(juce::FontOptions(13.0f));
    MixerView::Host mixHost;
    mixHost.busSlotMenu = [this](const std::string& bus, int slot, juce::Component& t) { showBusSlotMenu(bus, slot, t); };
    mixHost.trackSlotMenu = [this](const std::string& track, int slot, juce::Component& t) { showTrackSlotMenu(track, slot, t); };
    mixHost.openEditors = [this](const std::string& track) { openEditors(track); };
    mixHost.log = [this](const juce::String& line) { log(line); };
    mixHost.numAudioInputs = [this] { return numAudioInputs(); };
    mixHost.showDevices = [this](const std::string& strip) { showDevices(strip); };
    mixHost.showLoudness = [this](const std::string& strip) { showLoudness(strip); };
    mixHost.dropItem = [this](const std::string& strip, int slot, const LibraryItem& item) {
        dropItem(strip, slot, item, state_.transport.positionSeconds);
    };
    mixer_ = std::make_unique<MixerView>(*session_, std::move(mixHost));
    DeviceView::Host devHost;
    devHost.busSlotMenu = [this](const std::string& bus, int slot, juce::Component& t) { showBusSlotMenu(bus, slot, t); };
    devHost.trackSlotMenu = [this](const std::string& track, int slot, juce::Component& t) { showTrackSlotMenu(track, slot, t); };
    devHost.openEditors = [this](const std::string& track) { openEditors(track); };
    devHost.openSlotEditor = [this](const std::string& strip, int slot) { openSlotEditor(strip, slot, false); };
    devHost.chooseDevice = [this](bool instruments, juce::Component& t, std::function<void(const SlotSpec&)> done) {
        chooseRackDevice(instruments, t, std::move(done));
    };
    devHost.openRackDeviceEditor = [this](const std::string& strip, int slot, const std::string& id) {
        openRackDeviceEditor(strip, slot, id);
    };
    devHost.midiFxMenu = [this](const std::string& track, int index, juce::Component& t) { showMidiFxMenu(track, index, t); };
    devHost.openMidiFxEditor = [this](const std::string& track, int index) { openMidiFxEditor(track, index); };
    devHost.midiFxPresetItems = [this](const std::string& track, int index, juce::PopupMenu& menu) { addMidiFxPresetItems(menu, track, index); };
    devHost.log = [this](const juce::String& line) { log(line); };
    devHost.about = [this](const std::string& kind, const std::string& name, const std::string& path) -> juce::String {
        if (kind == "builtin") {
            for (const auto& b : builtinEffects())
                if (name == b.name) return juce::String(b.description);
            return {};
        }
        if ((kind != "faust" && kind != "wasm") || path.empty()) return {};
        // Asked on every redraw of the cards, so each file is looked up once.
        auto it = aboutByPath_.find(path);
        if (it == aboutByPath_.end()) {
            for (const auto& item : moduleItems()) aboutByPath_[item.file.getFullPathName().toStdString()] = item.about;
            it = aboutByPath_.emplace(path, juce::String()).first;
        }
        return it->second;
    };
    devHost.stepPreset = [this](const std::string& strip, int slot, int by) {
        if (!api_) return;
        try {
            api::CallContext ctx;
            api_->api().call("mixer.stepPreset", api::json{{"strip", strip}, {"slot", slot}, {"by", by}}, ctx);
        } catch (const std::exception& e) {
            log("Presets: " + juce::String(e.what()));
        }
    };
    devHost.presetMenu = [this](const std::string& strip, int slot, juce::Component& target, juce::Rectangle<int> at) {
        // The same Presets submenu the slot's menu has, shown by itself under the name.
        juce::PopupMenu holder;
        addModulePresetItems(holder, strip, slot);
        for (juce::PopupMenu::MenuItemIterator it(holder); it.next();)
            if (auto& item = it.getItem(); item.subMenu) {
                juce::PopupMenu presets(*item.subMenu);
                presets.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target).withTargetScreenArea(target.localAreaToGlobal(at)));
                return;
            }
    };
    devHost.preset = [this](const std::string& kind, const std::string& path, const std::vector<ParameterValueInfo>& now) -> juce::String {
        if (!api_ || (kind != "faust" && kind != "wasm") || path.empty() || now.empty()) return {};
        // Asked on every redraw of the cards: the files are read at most every two seconds.
        const auto time = juce::Time::getMillisecondCounter();
        auto it = presetsByPath_.find(path);
        if (it == presetsByPath_.end() || time - it->second.first > 2000) {
            presetsByPath_[path] = {time, api::modulePresets(api_->modulesFolder(), std::filesystem::path(path))};
            it = presetsByPath_.find(path);
        }
        return juce::String(api::currentPreset(it->second.second, now));
    };
    devHost.closeEditors = [this](const std::string& strip) {
        for (auto it = editors_.begin(); it != editors_.end();) {
            const auto& k = it->first;  // "strip:slot"; windows of rack devices and MIDI effects check themselves
            const bool slotWindow = k.rfind(strip + ":", 0) == 0 && k.find('/') == std::string::npos;
            it = slotWindow ? editors_.erase(it) : std::next(it);
        }
    };
    devHost.dropItem = [this](const std::string& strip, int slot, const LibraryItem& item) {
        dropItem(strip, slot, item, state_.transport.positionSeconds);
    };
    devices_ = std::make_unique<DeviceView>(*session_, std::move(devHost));
    LibraryView::Host libraryHost;
    // Turned-off plugins and formats stay out of the library (Settings > Plugins).
    libraryHost.plugins = [this] {
        juce::Array<juce::PluginDescription> out;
        for (const auto& d : scanner_->list().getTypes())
            if (catalog_->isListed(d)) out.add(d);
        return out;
    };
    libraryHost.modules = [this] { return moduleItems(); };
    libraryHost.presets = [this](const LibraryItem& module) {
        std::vector<LibraryItem> out;
        if (!api_ || module.kind != LibraryItem::Kind::Module) return out;
        for (auto& p : api::modulePresets(api_->modulesFolder(), std::filesystem::path(module.file.getFullPathName().toStdString())))
            out.push_back(LibraryItem::presetOf(module, juce::String(p.name), std::move(p.values)));
        return out;
    };
    libraryHost.activate = [this](const LibraryItem& item) {
        dropItem(arrange_.selectedTrack(), -1, item, state_.transport.positionSeconds);
    };
    libraryHost.managePlugins = [this] { showSettings("plugins"); };
    library_ = std::make_unique<LibraryView>(std::move(libraryHost));
    // Folders: the file tree, until a fuller samples section replaces it.
    library_->addSection({"folders", "Folders",
                          [this] {
                              BrowserView::Host browserHost;
                              browserHost.projectAudio = [this] {
                                  const juce::File project(session_->state().projectPath);
                                  return project == juce::File() ? juce::File() : project.getChildFile("audio");
                              };
                              browserHost.modules = [] {
                                  const auto exe = juce::File::getSpecialLocation(juce::File::currentApplicationFile);
#if JUCE_MAC
                                  auto m = exe.getChildFile("Contents/Resources/modules");
#else
                                  auto m = exe.getParentDirectory().getChildFile("modules");
#endif
                                  return m.isDirectory() ? m : juce::File::getCurrentWorkingDirectory().getChildFile("modules");
                              };
                              return std::make_unique<BrowserView>(std::move(browserHost));
                          },
                          80});
    library_->addSection({"plugins", "Plugins",
                          [this]() -> std::unique_ptr<LibrarySection> {
                              PluginBrowserView::Host h;
                              h.addToSelected = [this](const juce::PluginDescription& d, const std::string& state) {
                                  addPluginToSelected(d, state);
                              };
                              h.scan = [this] { scanPlugins(); };
                              h.isScanning = [this] { return scanning_.load(); };
                              h.retry = [this](const juce::StringArray& files) { retryPlugins(files); };
                              h.openSettings = [this] { showSettings("plugins"); };
                              return std::make_unique<PluginBrowserView>(*scanner_, *catalog_, std::move(h));
                          },
                          50});
    struct CatalogWatcher final : juce::ChangeListener {
        explicit CatalogWatcher(MainComponent& m) : main(m) {}
        void changeListenerCallback(juce::ChangeBroadcaster*) override { main.library_->refresh(); }
        MainComponent& main;
    };
    catalogWatcher_ = std::make_unique<CatalogWatcher>(*this);
    catalog_->addChangeListener(catalogWatcher_.get());
    // Samples: the indexed sample library (SamplesSection.cpp, samples.* in the API).
    library_->addSection({"samples", "Samples",
                          [this] {
                              SamplesSection::Host h;
                              h.api = [this] { return api_.get(); };
                              h.session = session_.get();
                              return std::make_unique<SamplesSection>(std::move(h));
                          },
                          60});
    loudness_ = std::make_unique<LoudnessView>(*session_, appDataDir());
    cues_ = std::make_unique<CueListView>(*session_, CueListView::Mode::List);
    stage_ = std::make_unique<CueListView>(*session_, CueListView::Mode::Stage);
    editorHost_ = std::make_unique<EditorHost>();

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
        "File > Open Demo has the two-clocks scene from the first spikes.");

    startApi();

    // The views, and the layout as it was left (api/Layouts.h).
    registerViews();
    workbench_.onLayoutChanged = [this] { layoutChanged(); };
    reloadLayout();
    arrange_.onTrackLayoutChanged = [this](const nlohmann::json& tracks) {
        workbench_.setLayoutPart("tracks", tracks);
        layoutChanged();
    };

    setWantsKeyboardFocus(true);
    setSize(1280, 780);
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
    // Where OSC controllers said they listen (/signalbox/reply), kept between runs.
    opt.oscStateFile = juce::File::getSpecialLocation(juce::File::userHomeDirectory)
                           .getChildFile(".signalbox")
                           .getChildFile("osc-controllers.json")
                           .getFullPathName()
                           .toStdString();
    // The starter sounds sit beside www/; a build run from the repository
    // finds them in modules/.
    auto modules = www.getSiblingFile("modules");
    if (!modules.isDirectory()) modules = juce::File::getCurrentWorkingDirectory().getChildFile("modules");
    if (modules.isDirectory()) opt.bundledModulesDir = modules.getFullPathName().toStdString();
    opt.appVersion = SIGNALBOX_VERSION;
    opt.capabilities = {"plugins"};
#if SIGNALBOX_WITH_FAUST
    opt.capabilities.push_back("faust");
#endif
#if SIGNALBOX_WITH_WASM
    opt.capabilities.push_back("wasm");
#endif
#if SIGNALBOX_WITH_CLAP
    opt.capabilities.push_back("clap");
#endif
    opt.log = [this](const std::string& line) {
        // Server logs come from the message thread (pump) and the network thread.
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<MainComponent>(this), line] {
            if (safe) safe->log("API: " + juce::String(line));
        });
    };
    api_ = std::make_unique<api::ApiHost>(*session_, opt);
    // The sample library reads what JUCE reads (AIFF, FLAC, Ogg, MP3, ...),
    // on its scan thread, so each call has its own format manager.
    api_->samples().setDecoder([](const std::string& path, double maxSeconds, AudioData& out, std::string& error) {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(juce::File(juce::String::fromUTF8(path.c_str()))));
        if (!reader || reader->sampleRate <= 0) {
            error = "can't read this file";
            return false;
        }
        auto frames = reader->lengthInSamples;
        if (maxSeconds > 0) frames = std::min<juce::int64>(frames, static_cast<juce::int64>(maxSeconds * reader->sampleRate));
        frames = std::min<juce::int64>(frames, juce::int64{1} << 28);
        const int channels = static_cast<int>(juce::jlimit(1u, 2u, reader->numChannels));
        juce::AudioBuffer<float> buffer(channels, static_cast<int>(frames));
        reader->read(&buffer, 0, static_cast<int>(frames), 0, true, channels > 1);
        out.sampleRate = reader->sampleRate;
        out.channels.assign(static_cast<size_t>(channels), {});
        for (int c = 0; c < channels; ++c)
            out.channels[static_cast<size_t>(c)].assign(buffer.getReadPointer(c), buffer.getReadPointer(c) + frames);
        return true;
    });
    // Themes: draw with the chosen one now, and again whenever it changes
    // (picked here, set through the API, or its file edited).
    Theme::apply(api_->themes().active());
    api_->themes().addListener([this](const nlohmann::json& theme) {
        Theme::apply(theme);
        log("Theme: " + juce::String(theme.value("name", std::string())));
    });
    std::string error;
    if (api_->start(&error))
        log("API ready at " + juce::String(api_->localLink()) + " (docs at /docs/). Settings > Remote control lets your phone in.");
    else
        log("The API could not start: " + juce::String(error) + ". Everything else works.");
    // The Library was built before the API host, which is where it reads
    // the sounds that are turned on: list them now.
    if (library_) library_->refresh();
}

void MainComponent::setAllowRemote(bool allow) {
    if (!api_) return;
    std::string error;
    if (!api_->setAllowRemote(allow, &error)) {
        log("The API could not restart: " + juce::String(error));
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
    catalog_->removeChangeListener(catalogWatcher_.get());
    snap::removeListener(this);
    layoutChanged();  // floating panels' last positions
#if JUCE_MAC
    juce::MenuBarModel::setMacMainMenu(nullptr);
#endif
    setApplicationCommandManagerToWatch(nullptr);
    shortcutSaver_.reset();
    removeKeyListener(commands_.getKeyMappings());
    editors_.clear();
    workbench_.closeModal(true);
    for (const auto& id : workbench_.viewIds()) workbench_.unregisterView(id);
    extensionPages_.clear();
    mixer_.reset();
    devices_.reset();
    settings_.reset();
    deviceManager_.removeAudioCallback(this);
    deviceManager_.removeMidiInputDeviceCallback({}, &midiCollector_);
    deviceManager_.removeMidiInputDeviceCallback({}, controlInput_.get());
    if (auto xml = deviceManager_.createStateXml()) xml->writeTo(appDataDir().getChildFile("audio-device.xml"));
    api_.reset();  // before the Session it serves
    trackMidiOut_.reset();
    sync_.reset();
    session_->removeListener(listenerId_);
    session_.reset();
}

void MainComponent::lookAndFeelChanged() {
    const auto& t = Theme::current();
    if (statusLabel_) statusLabel_->setColour(juce::Label::textColourId, t.textDim);
    positionLabel_.setFont(t.mono(18.0f, true));
    log_.applyFontToAllText(t.mono(12.0f));
    log_.applyColourToAllText(t.textDim);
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

juce::File MainComponent::importFolder() const {
    const juce::File project(session_->state().projectPath);
    return project == juce::File() ? defaultProjectsDir().getChildFile("Unsaved recordings") : project.getChildFile("audio");
}

void MainComponent::importFiles(const juce::Array<juce::File>& files, const std::string& trackId, double seconds) {
    if (showShown_) {
        log("Show-safe is on: nothing can be added now.");
        return;
    }
    Importer importer{*session_, importFolder(), [this](const std::string& t, int s, const SlotSpec& spec) { setSlot(t, s, spec); },
                      [this](const juce::String& line) { log(line); }};
    // Several files at once: one after another on the same track, or one new track each.
    std::string track = trackId;
    double at = seconds;
    for (const auto& f : files) {
        const auto used = importer.import(f, track, at);
        if (used.empty() || !Importer::isAudio(f) || files.size() == 1) continue;
        if (trackId.empty()) continue;  // each gets its own new track
        // Next file starts where this one ends.
        for (const auto& t : session_->state().tracks)
            if (t.id == used && !t.clips.empty()) {
                const auto& c = t.clips.back();
                const double sr = c.audio ? c.audio->sampleRate : 48000.0;
                at = session_->secondsAt(t.clock, c.start) + static_cast<double>(c.sourceFrames) / sr;
                track = used;
            }
    }
}

void MainComponent::dropItem(const std::string& strip, int slot, const LibraryItem& item, double seconds) {
    if (showShown_) {
        log("Show-safe is on: nothing can be added now.");
        return;
    }
    // A group strip: effects only, into the given or the first free slot.
    for (const auto& b : session_->buses()) {
        if (b.id != strip) continue;
        if (item.instrument || item.midiEffect || !item.loadsIntoSlot()) {
            log("A group takes audio effects only; " + item.name + " can't go on " + juce::String(b.name) + ".");
            return;
        }
        // A given slot past the end grows the chain; none given takes the
        // first gap, or the end.
        int target = slot;
        if (target < 0) {
            for (const auto& s : b.slots)
                if (s.kind.empty()) {
                    target = s.index;
                    break;
                }
            if (target < 0) target = static_cast<int>(b.slots.size());
        }
        if (target >= Session::kMaxSlots) {
            log(juce::String(b.name) + " has no room left for " + item.name + ".");
            return;
        }
        std::string error;
        bool ok = false;
        if (item.preset.isEmpty()) {
            ok = session_->setBusSlot(b.id, target, item.spec, error);
        } else {
            // A preset: the effect and its values go in together.
            DeviceCopy copy;
            copy.spec = item.spec;
            copy.params = item.presetValues;
            ok = session_->pasteDevice(b.id, target, copy, error);
        }
        if (!ok) log("Group effect: " + juce::String(error));
        else LibraryStore::get().noteUsed(item);
        return;
    }
    if (item.kind == LibraryItem::Kind::File && !Importer::isFaust(item.file)) {
        importFiles({item.file}, strip, seconds);
        LibraryStore::get().noteUsed(item);
        return;
    }
    Importer importer{*session_, importFolder(), [this](const std::string& t, int s, const SlotSpec& spec) { setSlot(t, s, spec); },
                      [this](const juce::String& line) { log(line); }};
    if (!importer.importItem(item, strip, seconds, slot).empty()) LibraryStore::get().noteUsed(item);
}

void MainComponent::log(const juce::String& line) {
    const auto stamped = juce::Time::getCurrentTime().toString(false, true, true, true) + "  " + line;
    log_.moveCaretToEnd();
    log_.insertTextAtCaret(stamped + "\n");
    if (sessionLog_) sessionLog_->logMessage(stamped);
    // The toolbar shows it for a few seconds; problems mark the log button
    // until the log is opened.
    // API connection chatter stays in the log, out of the toolbar.
    const bool chatter = line.startsWith("API: API client") || line.startsWith("API: API listening") || line.startsWith("API ready at");
    if (!chatter) {
        flash_ = line.upToFirstOccurrenceOf("\n", false, false);
        flashMs_ = juce::Time::getMillisecondCounter();
    }
    const auto lower = line.toLowerCase();
    if (!workbench_.isShowing("log") && (lower.startsWith("problem") || lower.startsWith("can't") || lower.startsWith("could not") ||
                       lower.contains("failed") || lower.contains(" error")))
        logButton_.setBadge(true);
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
    showButton_.setLabel(on ? "SHOW" : "Show");
    for (juce::Component* b : {static_cast<juce::Component*>(&undoButton_), static_cast<juce::Component*>(&redoButton_),
                               static_cast<juce::Component*>(&addButton_)})
        b->setEnabled(!on);
    arrange_.setLocked(on);
    mixer_->setLocked(on);
    devices_->setLocked(on);
    for (auto& [key, window] : editors_)
        if (auto* drums = dynamic_cast<DrumMachineView*>(window->getContentComponent())) drums->setLocked(on);
    workbench_.setLocked(on);  // views stay where they are; layouts can still be switched
    if (on) workbench_.hideView("editor");
    commands_.commandStatusChanged();
    log(on ? "Show-safe on: editing is locked. Transport, tempo, faders, mutes and knobs stay live."
           : "Show-safe off: editing is back.");
    repaint();
}

void MainComponent::updateSnapControls() {
    snapButton_.setToggleState(snap::on(), juce::dontSendNotification);
    const auto& all = snap::grids();
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i] == snap::grid()) gridBox_.setSelectedId(static_cast<int>(i) + 1, juce::dontSendNotification);
    gridBox_.setEnabled(snap::on());
}

void MainComponent::layoutToolbar(juce::Rectangle<int> top) {
    const int h = top.getHeight();
    auto place = [&](juce::Component& c, int w) { c.setBounds(top.removeFromLeft(w).reduced(2, 2)); };
    auto placeRight = [&](juce::Component& c, int w) { c.setBounds(top.removeFromRight(w).reduced(2, 2)); };
    // Left: menu (where there is no menu bar), add, undo, redo.
    if (menuButton_.isVisible()) {
        place(menuButton_, h);
        top.removeFromLeft(6);
    }
    place(addButton_, h);
    top.removeFromLeft(6);
    place(undoButton_, h);
    place(redoButton_, h);
    top.removeFromLeft(18);
    // The transport, big and in the middle of things.
    for (auto* b : {&stopButton_, &playButton_, &recordButton_, &loopButton_}) place(*b, h + 8);
    place(metronomeButton_, h);
    top.removeFromLeft(8);
    place(positionLabel_, 116);
    top.removeFromLeft(8);
    place(syncButton_, syncButton_.idealWidth(h - 4) + 4);
    top.removeFromLeft(8);
    place(snapButton_, h);
    gridBox_.setBounds(top.removeFromLeft(96).reduced(2, 6));
    place(quantizeButton_, quantizeButton_.idealWidth(h - 4) + 4);
    // Right: settings, the log, the views, show-safe; status fills the gap.
    placeRight(settingsButton_, h);
    placeRight(logButton_, h);
    top.removeFromRight(10);
    placeRight(devicesButton_, h);
    placeRight(mixButton_, h);
    top.removeFromRight(10);
    placeRight(showButton_, showButton_.idealWidth(h - 4) + 4);
    top.removeFromRight(8);
    statusLabel_->setBounds(top);
}

void MainComponent::showCommandPalette() {
    if (!palette_) {
        palette_ = std::make_unique<CommandPalette>();
        palette_->onDone = [this] { workbench_.closeModal(); };
    }
    std::vector<CommandPalette::Entry> entries;
    // Every command, with the name and state its menu item has right now.
    juce::Array<juce::CommandID> ids;
    getAllCommands(ids);
    for (const auto id : ids) {
        if (id == cmdCommandPalette) continue;
        juce::ApplicationCommandInfo info(id);
        getCommandInfo(id, info);
        if (info.shortName.isEmpty()) continue;
        const auto keys = commands_.getKeyMappings()->getKeyPressesAssignedToCommand(id);
        entries.push_back({info.shortName.upToLastOccurrenceOf("...", false, false), info.categoryName,
                           keys.isEmpty() ? juce::String() : keys.getFirst().getTextDescriptionWithIcons(),
                           (info.flags & juce::ApplicationCommandInfo::isDisabled) == 0,
                           [this, id] { commands_.invokeDirectly(id, true); }});
    }
    for (int n : {0, 1, 2, 4})
        entries.push_back({"Count-In: " + (n == 0 ? juce::String("Off") : n == 1 ? juce::String("1 bar") : juce::String(n) + " bars"),
                           "Transport", {}, !showShown_, [this, n] { session_->setCountIn(n); }});
    // Views (extension panels included), layouts and markers have no command of their own.
    for (const auto& id : workbench_.viewIds()) {
        const auto* v = workbench_.view(id);
        if (!v) continue;
        const juce::String title = v->titleNow ? v->titleNow() : v->title;
        entries.push_back({(workbench_.isShowing(id) ? "Hide " : "Show ") + title, "View", {}, true, [this, id] { workbench_.toggleView(id); }});
    }
    if (api_) {
        for (const auto& l : api_->layouts().list()) {
            const auto id = l.value("id", std::string());
            if (id.empty() || l.contains("error")) continue;
            entries.push_back({juce::String(l.value("name", id)), "Layout", {}, !showShown_, [this, id] { applyLayout(id); }});
        }
    }
    for (const auto& t : session_->templates())
        entries.push_back({"New from " + juce::String(t.name), "Template", {}, !showShown_, [this, id = t.id] { newFromTemplate(id); }});
    if (!session_->templateFolder().empty())
        entries.push_back({"Save as Template", "File", {}, true, [this] { saveAsTemplate(); }});
    for (const auto& mk : session_->markers()) {
        const double at = mk.seconds;
        entries.push_back({"Go to " + juce::String(mk.name.empty() ? mk.id : mk.name), "Marker", {}, true,
                           [this, at] { session_->locateSeconds(at); }});
    }
    workbench_.showModal("Commands", *palette_, CommandPalette::kWidth, CommandPalette::kHeight);
    palette_->open(std::move(entries));
}

juce::PopupMenu MainComponent::historyMenu() {
    juce::PopupMenu m;
    const auto h = session_->history();
    const bool editable = !showShown_;
    constexpr int kShown = 40;
    const int redo = static_cast<int>(h.redo.size()), undo = static_cast<int>(h.undo.size());
    for (int i = std::min(redo, kShown) - 1; i >= 0; --i)
        m.addItem(juce::String(h.redo[static_cast<size_t>(i)]), editable, false, [this, i] { session_->redoSteps(i + 1); });
    m.addItem(undo + redo == 0 ? "No changes yet" : "Now", false, undo + redo > 0, [] {});
    for (int i = undo - 1; i >= std::max(0, undo - kShown); --i)
        m.addItem(juce::String(h.undo[static_cast<size_t>(i)]), editable, false, [this, undo, i] { session_->undoSteps(undo - i); });
    return m;
}

void MainComponent::mouseDown(const juce::MouseEvent& e) {
    // Right-click Undo or Redo: the history, to go back several steps at once.
    if (e.mods.isPopupMenu() && (e.eventComponent == &undoButton_ || e.eventComponent == &redoButton_))
        historyMenu().showMenuAsync(juce::PopupMenu::Options().withTargetComponent(e.eventComponent));
    if (e.mods.isPopupMenu() && e.eventComponent == &metronomeButton_)
        clickMenu().showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&metronomeButton_));
}

juce::PopupMenu MainComponent::clickMenu() {
    juce::PopupMenu m, out, level, clock;
    const auto& t = state_.transport;
    juce::Component::SafePointer<MainComponent> safe(this);
    auto set = [safe](int output, double db, std::string clockId) {
        if (safe) safe->session_->setClick(output, db, clockId);
    };
    // The pairs the audio device has, and the chosen one even when it does not.
    const int pairs = std::max(8, (t.clickOutput + 1) / 2);
    for (int p = 0; p < pairs; ++p) {
        const int first = p * 2 + 1;
        out.addItem("Out " + juce::String(first) + "-" + juce::String(first + 1), true, t.clickOutput == first,
                    [set, first, db = t.clickLevelDb, c = t.clickClock] { set(first, db, c); });
    }
    for (int db : {6, 0, -6, -12, -18, -24})
        level.addItem((db > 0 ? "+" : "") + juce::String(db) + " dB", true, std::abs(t.clickLevelDb - db) < 0.01,
                      [set, db, o = t.clickOutput, c = t.clickClock] { set(o, db, c); });
    for (size_t i = 0; i < state_.clocks.size(); ++i) {
        const auto& c = state_.clocks[i];
        const bool chosen = t.clickClock.empty() ? i == 0 : t.clickClock == c.id;
        clock.addItem("Clock " + juce::String(c.id), true, chosen, [set, id = c.id, o = t.clickOutput, db = t.clickLevelDb] { set(o, db, id); });
    }
    m.addSubMenu("Click Output", out);
    m.addSubMenu("Click Level", level);
    m.addSubMenu("Click Follows", clock);
    return m;
}

void MainComponent::showQuantizeMenu() {
    juce::PopupMenu m;
    m.addSectionHeader("Launch quantize (first clock)");
    const char* ids[] = {"none", "1/4", "1/2", "1bar", "2bars", "4bars", "8bars"};
    const char* names[] = {"Off: jump at once", "1/4 note", "1/2 note", "1 bar", "2 bars", "4 bars", "8 bars"};
    const auto now = session_->launchQuantize();
    for (int i = 0; i < 7; ++i) m.addItem(i + 1, names[i], true, now == ids[i]);
    m.addSeparator();
    m.addItem(100, "While playing, a click in the ruler, Stop and cue jumps wait for the next line; press Stop twice to stop now", false);
    juce::Component::SafePointer<MainComponent> safe(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&quantizeButton_), [safe](int r) {
        static const char* idsCopy[] = {"none", "1/4", "1/2", "1bar", "2bars", "4bars", "8bars"};
        if (safe && r >= 1 && r <= 7) safe->session_->setLaunchQuantize(idsCopy[r - 1]);
    });
}

void MainComponent::resized() { workbench_.setBounds(getLocalBounds()); }

void MainComponent::rebuildClockRows() {
    clockRows_.clear();
    for (const auto& id : clockIds_) header_->addAndMakeVisible(clockRows_.add(new ClockRow(*this, id)));
    workbench_.resized();
    header_->resized();
}

bool MainComponent::keyPressed(const juce::KeyPress& key) {
    // Every shortcut is a command (see getCommandInfo); this only catches
    // Escape, which closes the modal, else a floating log, when nothing else wanted it.
    if (key == juce::KeyPress::escapeKey && workbench_.modalShowing()) {
        workbench_.closeModal();
        return true;
    }
    if (key == juce::KeyPress::escapeKey && workbench_.placeOf("log") == "floating" && workbench_.isShowing("log")) {
        workbench_.hideView("log");
        return true;
    }
    return false;
}

void MainComponent::toggleLoop() {
    const auto& t = state_.transport;
    // A range dragged across the lanes becomes the loop (Ableton's Cmd-L);
    // pressed again on the same range, Cmd-L switches the loop off.
    if (auto range = arrange_.loopCandidate()) {
        const bool same = std::abs(range->first - t.loopStartSeconds) < 1e-3 && std::abs(range->second - t.loopEndSeconds) < 1e-3;
        const bool fromSelection = arrange_.hasTimeSelection();
        if (!same && (fromSelection || t.loopEndSeconds <= t.loopStartSeconds)) {
            session_->setLoop(true, range->first, range->second);
            arrange_.clearTimeSelection();
            return;
        }
    }
    double a = t.loopStartSeconds, b = t.loopEndSeconds;
    if (b <= a) {
        // No loop range yet: loop the first four bars of the first clock.
        a = 0.0;
        b = state_.clocks.empty() ? 8.0
                                  : session_->secondsAt(state_.clocks[0].id,
                                                        4.0 * Meter{state_.clocks[0].numerator, state_.clocks[0].denominator}.quartersPerBar());
    }
    session_->setLoop(!t.loopEnabled, a, b);
}

void MainComponent::toggleLog() {
    workbench_.toggleView("log");
    if (workbench_.isShowing("log")) {
        log_.moveCaretToEnd();
        logButton_.setBadge(false);
    }
    logButton_.setToggleState(workbench_.isShowing("log"), juce::dontSendNotification);
    commands_.commandStatusChanged();
}

void MainComponent::togglePunch() {
    const auto& t = state_.transport;
    if (t.punchEnabled) {
        session_->setPunch(false, t.punchInSeconds, t.punchOutSeconds);
        return;
    }
    double a = t.punchInSeconds, b = t.punchOutSeconds;
    if (auto range = arrange_.loopCandidate()) {
        a = range->first;
        b = range->second;
    } else if (b <= a && t.loopEndSeconds > t.loopStartSeconds) {
        a = t.loopStartSeconds;
        b = t.loopEndSeconds;
    }
    if (b <= a) {
        log("Punch needs a range: drag across the lanes (or set a loop), then press P.");
        return;
    }
    session_->setPunch(true, a, b);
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
    if (trackMidiOut_) trackMidiOut_->setOutputLatency(outLatency / sampleRate_);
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
        // A MIDI timecode full frame (F0 7F id 01 01 hh mm ss ff F7) goes in as the pair of events the engine reads.
        if (meta.numBytes == 10 && d[0] == 0xF0 && d[1] == 0x7F && d[3] == 0x01 && d[4] == 0x01 && d[9] == 0xF7 &&
            midiEvents_.size() + 2 <= midiEvents_.capacity()) {
            const int at = juce::jlimit(0, numSamples - 1, meta.samplePosition);
            midiEvents_.push_back({at, 0xF0, d[5], d[6]});
            midiEvents_.push_back({at, 0xF7, d[7], d[8]});
            continue;
        }
        if (meta.numBytes < 1 || meta.numBytes > 3 || midiEvents_.size() >= midiEvents_.capacity()) continue;
        midiEvents_.push_back({juce::jlimit(0, numSamples - 1, meta.samplePosition), d[0],
                               meta.numBytes > 1 ? d[1] : uint8_t{0}, meta.numBytes > 2 ? d[2] : uint8_t{0}});
    }
    session_->process(inputs, numInputs, outputs, numOutputs, numSamples, midiEvents_);
    sync_->afterBlock(numSamples, sampleRate_);
    trackMidiOut_->afterBlock(numSamples, sampleRate_);
    const double took = juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - start);
    const double budget = numSamples / sampleRate_;
    if (took > budget) lateCallbacks_.fetch_add(1, std::memory_order_relaxed);
    cpuLoad_.store(cpuLoad_.load(std::memory_order_relaxed) * 0.95 + (took / budget) * 0.05, std::memory_order_relaxed);
}

// ------------------------------------------------------------------ timer and events

void MainComponent::onSessionEvent(const SessionEvent& e) {
    using K = SessionEvent::Kind;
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
#if SIGNALBOX_WITH_CLAP
    clapIdle();
#endif
    if (api_) api_->tick();
    state_ = session_->state();
    if (session_->showSafe() != showShown_) applyShowSafe(session_->showSafe());
    if (state_.projectPath != recentSeen_) rememberProject(state_.projectPath);
    // The device chain follows the selected track while it shows, like a detail view.
    if (const auto sel = arrange_.selectedTrack(); sel != devicesFollow_) {
        devicesFollow_ = sel;
        if (!sel.empty() && workbench_.isShowing("devices")) devices_->showStrip(sel);
    }
    if (state_.projectPath != missingSeen_) {
        // A project just opened (or was saved somewhere new): are its files there?
        missingSeen_ = state_.projectPath;
        if (!missingSeen_.empty())
            findMissingAudio(*session_, api_ ? &api_->samples() : nullptr, importFolder(),
                             [this](const juce::String& line) { log(line); }, true);
    }
    if (exportWatch_) {
        const auto ex = session_->exportStatus();
        if (!ex.running) {
            exportWatch_ = false;
            if (!ex.error.empty()) log("Export failed: " + juce::String(ex.error));
            else if (!ex.files.empty()) {
                const juce::File out(ex.files.front());
                log("Exported " + out.getFullPathName() + " (" + juce::String(ex.seconds, 1) + " s" +
                    (ex.measured ? ", " + juce::String(ex.lufs, 1) + " LUFS, peak " + juce::String(ex.peakDb, 1) + " dBFS" : juce::String()) + ")");
                out.revealToUser();
            }
        }
    }

    // A listen for levels (Set levels by listening), started here or over the API: say what it did.
    if (const auto heard = session_->listenStatus(); heard.running) {
        listenWatch_ = true;
    } else if (listenWatch_) {
        listenWatch_ = false;
        int moved = 0;
        for (const auto& t : heard.tracks) moved += t.changed ? 1 : 0;
        if (!heard.error.empty()) log("Levels: " + juce::String(heard.error));
        else log(moved == 0 ? juce::String("The tracks already sit where they were heard to belong")
                            : "Set the level of " + juce::String(moved) + (moved == 1 ? " track" : " tracks") + " by listening");
    }

    std::vector<std::string> ids;
    for (const auto& c : state_.clocks) ids.push_back(c.id);
    if (ids != clockIds_) {
        clockIds_ = ids;
        rebuildClockRows();
    }
    for (int i = 0; i < clockRows_.size(); ++i) clockRows_[i]->update(state_.clocks[static_cast<size_t>(i)], state_);

    // Close plugin windows whose track went away, and windows of rack
    // devices that were taken out or replaced.
    for (auto it = rackDeviceWindows_.begin(); it != rackDeviceWindows_.end();) {
        const auto& key = it->first;  // "strip:slot/device"
        const auto colon = key.rfind(':', key.find('/'));
        const auto strip = key.substr(0, colon);
        const int slot = std::atoi(key.substr(colon + 1).c_str());
        auto* rack = dynamic_cast<Rack*>(session_->stripSlotProcessor(strip, slot));
        const bool alive = rack && rack->device(key.substr(key.find('/') + 1)) == it->second;
        if (alive && editors_.count(key)) {
            ++it;
            continue;
        }
        editors_.erase(key);
        it = rackDeviceWindows_.erase(it);
    }
    for (auto it = midiFxWindows_.begin(); it != midiFxWindows_.end();) {
        const auto& key = it->first;  // "track:fx/index"
        const auto track = key.substr(0, key.rfind(":fx/"));
        const int index = std::atoi(key.substr(key.rfind('/') + 1).c_str());
        if (session_->midiEffectProcessor(track, index) == it->second && editors_.count(key)) {
            ++it;
            continue;
        }
        editors_.erase(key);
        it = midiFxWindows_.erase(it);
    }
    for (auto it = editors_.begin(); it != editors_.end();) {
        if (it->first.find('/') != std::string::npos) {
            ++it;
            continue;
        }
        const auto track = it->first.substr(0, it->first.rfind(':'));
        const bool exists = std::any_of(state_.tracks.begin(), state_.tracks.end(), [&](const TrackInfo& t) { return t.id == track; });
        it = exists ? std::next(it) : editors_.erase(it);
    }

    // A layout switched or saved through the API.
    if (api_ && api_->layouts().generation() != layoutGen_) reloadLayout();
    if (++extensionViewsTick_ % 10 == 0) {
        syncExtensionViews();
        trackMidiOut_->refresh();
    }
    controlFeedback_.update(*session_);
    arrange_.update(state_);
    if (editor_ && workbench_.isShowing("editor")) {
        const bool alive = editor_ == pianoRoll_.get() ? pianoRoll_->update(state_)
                           : editor_ == audioEditor_.get() ? audioEditor_->update(state_)
                                                             : false;
        if (!alive) workbench_.hideView("editor");  // its clip is gone
    }
    const auto& t = state_.transport;
    playButton_.setToggleState(t.playing, juce::dontSendNotification);
    recordButton_.setToggleState(t.recording, juce::dontSendNotification);
    loopButton_.setToggleState(t.loopEnabled, juce::dontSendNotification);
    metronomeButton_.setToggleState(t.metronome, juce::dontSendNotification);
    // Counting in, or playing up to the punch-in point: the record button blinks.
    if (t.recordWaiting) recordButton_.setToggleState((juce::Time::getMillisecondCounter() / 250) % 2 == 0, juce::dontSendNotification);
    {
        static const std::map<std::string, juce::String> names{{"none", "Q: off"}, {"1/4", "Q: 1/4"}, {"1/2", "Q: 1/2"},
                                                               {"1bar", "Q: 1 bar"}, {"2bars", "Q: 2 bars"},
                                                               {"4bars", "Q: 4 bars"}, {"8bars", "Q: 8 bars"}};
        const auto q = session_->launchQuantize();
        const auto it = names.find(q);
        const juce::String label = it != names.end() ? it->second : juce::String("Q: off");
        quantizeButton_.setToggleState(q != "none", juce::dontSendNotification);
        if (label != quantizeButton_.label()) {
            quantizeButton_.setLabel(label);
            if (header_) header_->resized();
        }
    }
    positionLabel_.setText(formatPosition(t.positionSeconds), juce::dontSendNotification);
    // Recording: the record button pulses and the play position turns red.
    const bool pulse = t.recording && (juce::Time::getMillisecondCounter() / 500) % 2 == 1;
    recordButton_.setAlpha(pulse ? 0.55f : 1.0f);
    positionLabel_.setColour(juce::Label::textColourId, t.recording ? Theme::current().record : Theme::current().text);
    undoButton_.setEnabled(!showShown_ && session_->canUndo());
    redoButton_.setEnabled(!showShown_ && session_->canRedo());
    mixButton_.setToggleState(workbench_.isShowing("mix"), juce::dontSendNotification);
    devicesButton_.setToggleState(workbench_.isShowing("devices"), juce::dontSendNotification);
    logButton_.setToggleState(workbench_.isShowing("log"), juce::dontSendNotification);
    if (const auto status = commandStatus(); status != lastCommandStatus_) {
        lastCommandStatus_ = status;
        commands_.commandStatusChanged();  // menu ticks and greyed items
    }
    undoButton_.setTooltip(session_->canUndo() ? "Undo " + juce::String(session_->undoLabel()) + " (Cmd-Z). Right-click for the history" : "Nothing to undo");
    redoButton_.setTooltip(session_->canRedo() ? "Redo " + juce::String(session_->redoLabel()) + " (Shift-Cmd-Z). Right-click for the history" : "Nothing to redo");
    if (auto* w = findParentComponentOfClass<juce::DocumentWindow>()) {
        const auto title = windowTitle();
        if (w->getName() != title) w->setName(title);
    }

    int xruns = -1;
    if (auto* d = deviceManager_.getCurrentAudioDevice()) xruns = d->getXRunCount();
    session_->setDeviceDropouts(xruns);
    const auto now = juce::Time::getMillisecondCounter();
    const auto status = juce::String(t.recording ? "Recording" : t.playing ? "Playing" : "Stopped") + "   CPU " +
                        juce::String(static_cast<int>(cpuLoad_.load() * 100.0)) + "%   dropouts " +
                        (xruns >= 0 ? juce::String(xruns) : juce::String("n/a")) + "   late " +
                        juce::String(lateCallbacks_.load()) + "   up " + formatElapsed(now - startedMs_);
    // The last message for a few seconds, then CPU and dropouts.
    const bool flashing = flash_.isNotEmpty() && now - flashMs_ < 6000;
    const auto shown = flashing ? flash_
                                : "CPU " + juce::String(static_cast<int>(cpuLoad_.load() * 100.0)) + "%" +
                                      (xruns > 0 ? "   dropouts " + juce::String(xruns) : juce::String());
    statusLabel_->setText(shown, juce::dontSendNotification);
    statusLabel_->setColour(juce::Label::textColourId, flashing ? Theme::current().text : Theme::current().textDim);
    statusLabel_->setTooltip(status + "\nClick to open the log.");
    if (sync_ && sync_->summary() != syncButton_.label()) {
        syncButton_.setLabel(sync_->summary());
        header_->resized();
    }
    if (sync_) sync_->saveIfChanged();
    if (now - lastLogMs_ >= 60000) {
        lastLogMs_ = now;
        if (sessionLog_) sessionLog_->logMessage(juce::Time::getCurrentTime().toString(true, true) + "  " + status);
    }
}

// ------------------------------------------------------------------ menus

void MainComponent::showAddMenu() {
    // Every kind of track comes from the kind registry: the bundled audio,
    // MIDI and signal kinds and any package or extension's kinds, alike.
    juce::PopupMenu m;
    const auto kinds = session_->kinds().list();
    const auto types = session_->trackTypes();
    for (size_t k = 0; k < kinds.size() && k < 100; ++k) {
        const auto& kind = kinds[k];
        if (!session_->kinds().enabled(kind.id)) continue;
        const juce::String label = juce::String(kind.name) + " track";
        if (kind.id == "signal" && !types.empty()) {
            // Signal track types are presets of the signal kind.
            juce::PopupMenu presets;
            presets.addItem(1000 + static_cast<int>(k), "Plain signal track (one curve)");
            for (size_t i = 0; i < types.size() && i < 100; ++i)
                presets.addItem(500 + static_cast<int>(i), juce::String(types[i].name));
            m.addSubMenu(label, presets);
        } else {
            m.addItem(1000 + static_cast<int>(k), label);
        }
    }
    m.addItem(5, "Drum track (drum machine on a MIDI track)", session_->kinds().enabled("midi"));
    m.addItem(4, "Click track (metronome)");
    juce::PopupMenu onClock;
    for (size_t i = 0; i < state_.clocks.size() && i < 60; ++i) {
        juce::PopupMenu sub;
        for (size_t k = 0; k < kinds.size() && k < 100; ++k)
            if (session_->kinds().enabled(kinds[k].id))
                sub.addItem(2000 + static_cast<int>(i) * 100 + static_cast<int>(k), juce::String(kinds[k].name) + " track");
        sub.addItem(300 + static_cast<int>(i), "Click track");
        onClock.addSubMenu("Clock " + juce::String(state_.clocks[i].id), sub);
    }
    m.addSubMenu("On another clock", onClock, state_.clocks.size() > 1);
    m.addSeparator();
    m.addItem(3, "New clock (its own tempo and meter)");
    m.addSeparator();
    m.addItem("Manage track types...", [safe = juce::Component::SafePointer<MainComponent>(this)] {
        if (safe) safe->showSettings("extensions:tracks");
    });
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(addButton_),
                    [safe = juce::Component::SafePointer<MainComponent>(this), kinds](int r) {
                        if (!safe || r == 0) return;
                        auto& s = *safe->session_;
                        const auto clocks = safe->state_.clocks;
                        auto kindAt = [&](int k) { return static_cast<size_t>(k) < kinds.size() ? kinds[static_cast<size_t>(k)].id : std::string(); };
                        if (r >= 2000) {
                            const int ci = (r - 2000) / 100, k = (r - 2000) % 100;
                            if (static_cast<size_t>(ci) < clocks.size()) s.addTrack(kindAt(k), {}, clocks[static_cast<size_t>(ci)].id);
                        } else if (r >= 1000) {
                            s.addTrack(kindAt(r - 1000));
                        } else if (r >= 500 && r < 600) {
                            const auto types = s.trackTypes();
                            if (static_cast<size_t>(r - 500) < types.size()) s.addSignalTrack(types[static_cast<size_t>(r - 500)].id);
                        } else if (r == 5) {
                            safe->addDrumTrack();
                        } else if (r == 4) {
                            s.addClickTrack();
                        } else if (r == 3) {
                            const auto id = s.addClock(100.0, 4, 4);
                            safe->log("Added clock " + juce::String(id) + ". Pick it in a track's clock menu.");
                        } else if (r >= 300 && static_cast<size_t>(r - 300) < clocks.size()) {
                            s.addClickTrack(clocks[static_cast<size_t>(r - 300)].id);
                        }
                    });
}

// A trigger track playing the built-in Drum Machine (slot kind "drums", the
// "boom" kit), so a first song has drums without a plugin or a file dialog.
// Devices shows it; its card opens the pads and steps.
void MainComponent::addDrumTrack() {
    std::string id;
    if (session_->kinds().enabled("trigger")) {
        id = session_->addTrack("trigger", "Drums");  // a trigger track, starting with the Drum Machine
    } else if (session_->kinds().enabled("midi")) {
        id = session_->addTrack("midi", "Drums");
        if (!id.empty()) {
            SlotSpec drums;
            drums.kind = "drums";
            drums.name = "Drum Machine";
            drums.code = "boom";
            setSlot(id, 0, drums);
        }
    }
    if (id.empty()) return;
    arrange_.selectTrack(id);
    showDevices(id);
    log("Added a drum track.");
}

// File > Export Mix: the export panel (format, stems, the loop or a
// section, normalize, groups to bounce), then a file name. A marker's
// "Export this section..." gives the stretch and the section's name. While an
// export runs, the same command cancels it.
void MainComponent::finishSong() {
    if (!api_) return;
    try {
        api::CallContext ctx;
        const api::json done = api_->api().call("project.finish", api::json{{"listen", true}}, ctx);
        // What was done, in a line: "Finishing touches: fills, crashes, an ending".
        const std::pair<const char*, const char*> words[] = {{"sounds", "instruments by name"}, {"effects", "effects by name"},
                                                             {"setApart", "sections set apart"}, {"fills", "fills"},      {"crashes", "crashes"},
                                                             {"dynamics", "levels by section"},  {"ending", "an ending"}, {"pans", "tracks panned apart"},
                                                             {"levels", "a rough balance"}};
        juce::StringArray said;
        for (const auto& step : done["steps"])
            for (const auto& [key, word] : words)
                if (step["step"] == key) said.add(key == std::string("levels") && done.value("listening", false) ? "levels by ear to follow" : word);
        log(said.isEmpty() ? juce::String("The song already has its finishing touches") : "Finishing touches: " + said.joinIntoString(", "));
    } catch (const std::exception& e) {
        log("Finishing touches: " + juce::String(e.what()));
    }
}

void MainComponent::instrumentsByName() {
    if (!api_) return;
    try {
        api::CallContext ctx;
        const api::json done = api_->api().call("tracks.instrumentsByName", api::json::object(), ctx);
        juce::StringArray said;
        for (const auto& t : done["tracks"]) said.add(juce::String(t.value("instrument", std::string())));
        log(said.isEmpty() ? juce::String("No track's name asks for another instrument") : "Instruments by name: " + said.joinIntoString(", "));
    } catch (const std::exception& e) {
        log("Instruments: " + juce::String(e.what()));
    }
}

void MainComponent::effectsByName() {
    if (!api_) return;
    try {
        api::CallContext ctx;
        const api::json done = api_->api().call("tracks.effectsByName", api::json::object(), ctx);
        juce::StringArray said;
        for (const auto& t : done["tracks"]) said.add(juce::String(t.value("preset", std::string())));
        log(said.isEmpty() ? juce::String("No dry track's name asks for an effect chain") : "Effects by name: " + said.joinIntoString(", "));
    } catch (const std::exception& e) {
        log("Effects: " + juce::String(e.what()));
    }
}

void MainComponent::songFromChart(const juce::String& chart, const juce::String& style) {
    if (!api_) return;
    try {
        api::CallContext ctx;
        const api::json made = api_->api().call("project.fromChart", api::json{{"text", chart.toStdString()}, {"listen", true}, {"band", true}, {"style", style.toStdString()}}, ctx);
        const int sections = static_cast<int>(made["markers"].size()), parts = static_cast<int>(made["parts"].size());
        const int added = made.contains("added") ? static_cast<int>(made["added"].size()) : 0;
        log("Sketched a song: " + juce::String(sections) + (sections == 1 ? " section, " : " sections, ") + juce::String(parts) + (parts == 1 ? " part" : " parts") +
            (added > 0 ? ", " + juce::String(added) + (added == 1 ? " track added" : " tracks added") : juce::String()));
    } catch (const std::exception& e) {
        log("Song from a chart: " + juce::String(e.what()));
    }
}

void MainComponent::exportMix(double fromSeconds, double toSeconds, const juce::String& part) {
    if (session_->exportStatus().running) {
        session_->cancelExport();
        log("Export cancelled.");
        return;
    }
    if (workbench_.modalShowing()) workbench_.closeModal(true);
    exportPanel_ = std::make_unique<ExportPanel>(
        *session_, exportBounce_, fromSeconds, toSeconds, part, [this](const juce::String& line) { log(line); },
        [this] {
            exportWatch_ = true;
            workbench_.closeModal();
        });
    workbench_.showModal("Export", *exportPanel_, ExportPanel::kWidth, exportPanel_->preferredHeight());
}

void MainComponent::openDemo() {
    auto go = [safe = juce::Component::SafePointer<MainComponent>(this)] {
        if (!safe) return;
        safe->editors_.clear();
        std::string error;
        const auto json = juce::String::createStringFromData(BinaryData::twoclocks_json, BinaryData::twoclocks_jsonSize);
        if (!safe->session_->loadJson(json.toStdString(), {}, error))
            safe->log("Could not open the demo: " + juce::String(error));
        else
            safe->log("Opened the two-clocks demo. Press Play.");
    };
    confirmUnsaved(go);
}

void MainComponent::addPluginItems(juce::PopupMenu& menu, bool instruments, int baseId, std::vector<SlotSpec>& specs) {
    // Turned-off plugins and formats are left out (Settings > Plugins).
    std::vector<juce::PluginDescription> types;
    for (const auto& d : scanner_->list().getTypes())
        if (d.isInstrument == instruments && catalog_->isListed(d)) types.push_back(d);
    std::sort(types.begin(), types.end(), [](const auto& a, const auto& b) {
        const int v = a.manufacturerName.compareNatural(b.manufacturerName, false);
        return v != 0 ? v < 0 : a.name.compareNatural(b.name, false) < 0;
    });
    auto add = [&](juce::PopupMenu& into, const juce::PluginDescription& d, bool withVendor) {
        SlotSpec spec;
        spec.kind = "plugin";
        spec.name = d.name.toStdString();
        spec.pluginId = PluginCatalog::idOf(d).toStdString();
        const auto format = d.pluginFormatName == "AudioUnit" ? juce::String("AU") : d.pluginFormatName;
        into.addItem(baseId + static_cast<int>(specs.size()),
                     d.name + "  (" + (withVendor ? d.manufacturerName + ", " : juce::String()) + format + ")");
        specs.push_back(spec);
    };
    // Recently used ones first.
    int recentShown = 0;
    for (const auto& id : catalog_->recent(8))
        for (const auto& d : types)
            if (PluginCatalog::idOf(d) == id && recentShown < 5) {
                if (recentShown++ == 0) menu.addSectionHeader("Recently used");
                add(menu, d, true);
            }
    if (recentShown > 0) menu.addSectionHeader("All");
    // A long list goes in one submenu per vendor.
    if (types.size() > 24) {
        juce::String vendor;
        juce::PopupMenu sub;
        for (size_t i = 0; i < types.size(); ++i) {
            const auto v = types[i].manufacturerName.isEmpty() ? juce::String("Unknown vendor") : types[i].manufacturerName;
            if (i > 0 && v != vendor) {
                menu.addSubMenu(vendor, sub);
                sub = {};
            }
            vendor = v;
            add(sub, types[i], false);
        }
        menu.addSubMenu(vendor, sub);
    } else {
        for (const auto& d : types) add(menu, d, true);
    }
    if (types.empty()) menu.addItem(-1, scanner_->list().getNumTypes() == 0 ? "No plugins yet: press Scan plugins" : "None turned on", false);
    menu.addSeparator();
    menu.addItem("Browse plugins...", [safe = juce::Component::SafePointer<MainComponent>(this)] {
        if (safe) safe->showLibrary("plugins");
    });
    menu.addItem("Manage plugins...", [safe = juce::Component::SafePointer<MainComponent>(this)] {
        if (safe) safe->showSettings("plugins");
    });
}

void MainComponent::addPluginToSelected(const juce::PluginDescription& d, const std::string& state) {
    const auto trackId = arrange_.selectedTrack();
    const TrackInfo* track = nullptr;
    for (const auto& t : state_.tracks)
        if (t.id == trackId) track = &t;
    if (!track) {
        log("Select a track first, or drag " + d.name + " onto one.");
        return;
    }
    SlotSpec spec;
    spec.kind = "plugin";
    spec.name = d.name.toStdString();
    spec.pluginId = PluginCatalog::idOf(d).toStdString();
    spec.state = state;
    int slot = 0;
    if (!d.isInstrument) {
        slot = -1;
        for (size_t i = 1; i < track->slots.size(); ++i)
            if (track->slots[i].spec.empty()) {
                slot = static_cast<int>(i);
                break;
            }
        if (slot < 0) {
            log("No free effect slot on " + juce::String(track->name) + ". Clear one first.");
            return;
        }
    }
    setSlot(trackId, slot, spec);
    log("Loaded " + d.name + (slot == 0 ? " as the instrument of " : " into effect slot " + juce::String(slot) + " of ") +
        juce::String(track->name) + ".");
}

void MainComponent::addPresetItems(juce::PopupMenu& menu, const std::string& trackId, int slot) {
    SlotSpec spec;
    for (const auto& t : state_.tracks)
        if (t.id == trackId && slot >= 0 && slot < static_cast<int>(t.slots.size())) spec = t.slots[static_cast<size_t>(slot)].spec;
    if (spec.kind != "plugin") {
        addModulePresetItems(menu, trackId, slot);
        return;
    }
    std::optional<juce::PluginDescription> desc;
    for (const auto& d : scanner_->list().getTypes())
        if (PluginCatalog::idOf(d) == juce::String(spec.pluginId)) desc = d;
    if (!desc) return;
    juce::PopupMenu presets;
    juce::Component::SafePointer<MainComponent> safe(this);
    // The plugin's own programs, when it runs in Signalbox's process.
    if (auto* hosted = dynamic_cast<HostedPlugin*>(session_->slotProcessor(trackId, slot))) {
        auto& p = hosted->instance();
        juce::PopupMenu factory;
        const int n = juce::jmin(p.getNumPrograms(), 512);
        for (int i = 0; i < n; ++i) {
            const auto name = p.getProgramName(i);
            if (n <= 1 && name.isEmpty()) continue;
            factory.addItem(name.isEmpty() ? "Program " + juce::String(i + 1) : name, true, p.getCurrentProgram() == i,
                            [safe, trackId, slot, i] {
                                if (!safe) return;
                                if (auto* h = dynamic_cast<HostedPlugin*>(safe->session_->slotProcessor(trackId, slot)))
                                    h->instance().setCurrentProgram(i);
                            });
        }
        if (factory.getNumItems() > 0) presets.addSubMenu("Factory", factory);
    }
    for (const auto& pr : catalog_->presets(*desc)) {
        const auto file = pr.file;
        presets.addItem(pr.name, [safe, trackId, slot, file, spec] {
            if (!safe) return;
            auto s = spec;
            s.state = PluginCatalog::loadPreset(file);
            safe->setSlot(trackId, slot, s);
        });
    }
    presets.addSeparator();
    const auto d = *desc;
    presets.addItem("Save preset...", [safe, trackId, slot, d] {
        if (!safe) return;
        auto* aw = new juce::AlertWindow("Save preset", "A name for this " + d.name + " preset:", juce::MessageBoxIconType::NoIcon);
        aw->addTextEditor("name", "My preset");
        aw->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
        aw->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        aw->enterModalState(true, juce::ModalCallbackFunction::create([safe, aw, trackId, slot, d](int r) {
                                if (!safe || r != 1) return;
                                auto* p = safe->session_->slotProcessor(trackId, slot);
                                const auto name = aw->getTextEditorContents("name");
                                if (p && safe->catalog_->savePreset(d, name, p->saveState()))
                                    safe->log("Saved preset \"" + name + "\" for " + d.name + ".");
                                else
                                    safe->log("Could not save the preset.");
                            }),
                            true);
    });
    presets.addItem("Show presets folder", [safe, d] {
        if (!safe) return;
        const auto folder = safe->catalog_->presetFolder(d);
        folder.createDirectory();
        folder.startAsProcess();
    });
    menu.addSubMenu("Presets", presets);
}

// Presets of the sound module in a slot (a track's or a group's), through the
// same calls outside programs use (mixer.presets and friends).
void MainComponent::addModulePresetItems(juce::PopupMenu& menu, const std::string& strip, int slot) {
    if (!api_) return;
    juce::Component::SafePointer<MainComponent> safe(this);
    // Runs one of the preset calls as the app itself and says what went wrong, if anything.
    auto call = [safe, strip, slot](const char* method, const juce::String& name) -> api::json {
        if (!safe || !safe->api_) return nullptr;
        api::json params{{"strip", strip}, {"slot", slot}};
        if (name.isNotEmpty()) params["name"] = name.toStdString();
        try {
            api::CallContext ctx;
            return safe->api_->api().call(method, params, ctx);
        } catch (const std::exception& e) {
            safe->log("Presets: " + juce::String(e.what()));
            return nullptr;
        }
    };
    const api::json list = call("mixer.presets", {});
    if (!list.is_object() || !list.value("canSave", false)) return;
    juce::PopupMenu presets, remove, halfway;
    // Stepping through them from the preset the sound is on, round the ends (mixer.stepPreset).
    if (list["presets"].size() > 1) {
        auto step = [safe, strip, slot](int by) {
            if (!safe || !safe->api_) return;
            try {
                api::CallContext ctx;
                safe->api_->api().call("mixer.stepPreset", api::json{{"strip", strip}, {"slot", slot}, {"by", by}}, ctx);
            } catch (const std::exception& e) {
                safe->log("Presets: " + juce::String(e.what()));
            }
        };
        presets.addItem("Next preset", [step] { step(1); });
        presets.addItem("Previous preset", [step] { step(-1); });
        presets.addSeparator();
    }
    for (const auto& one : list["presets"]) {
        const juce::String name(one.value("name", std::string()));
        presets.addItem(name, true, one.value("current", false), [call, name] { call("mixer.applyPreset", name); });
        // A sound between the one there is and the preset: every knob goes half of the way.
        halfway.addItem(name, [safe, strip, slot, name] {
            if (!safe || !safe->api_) return;
            try {
                api::CallContext ctx;
                safe->api_->api().call("mixer.applyPreset", api::json{{"strip", strip}, {"slot", slot}, {"name", name.toStdString()}, {"amount", 0.5}}, ctx);
            } catch (const std::exception& e) {
                safe->log("Presets: " + juce::String(e.what()));
            }
        });
        if (one.value("source", std::string()) == "user")
            remove.addItem(name, [safe, call, name] {
                if (call("mixer.removePreset", name).is_object() && safe) safe->log("Removed the preset \"" + name + "\".");
            });
    }
    if (halfway.getNumItems() > 0) presets.addSubMenu("Halfway to", halfway);
    if (presets.getNumItems() > 0) presets.addSeparator();
    presets.addItem("Back to how it starts", [call] { call("mixer.resetParameters", {}); });
    // A roll of the dice: a variation of the sound as it is, or a new one. Undo brings the old one back.
    auto vary = [safe, strip, slot](double amount) {
        if (!safe || !safe->api_) return;
        try {
            api::CallContext ctx;
            safe->api_->api().call("mixer.varyParameters", api::json{{"strip", strip}, {"slot", slot}, {"amount", amount}}, ctx);
        } catch (const std::exception& e) {
            safe->log("Presets: " + juce::String(e.what()));
        }
    };
    presets.addItem("Vary a little", [vary] { vary(0.1); });
    presets.addItem("Surprise me", [vary] { vary(1.0); });
    presets.addItem("Save preset...", [safe, call] {
        if (!safe) return;
        auto* aw = new juce::AlertWindow("Save preset", "A name for this preset:", juce::MessageBoxIconType::NoIcon);
        aw->addTextEditor("name", "My preset");
        aw->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
        aw->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        aw->enterModalState(true, juce::ModalCallbackFunction::create([safe, aw, call](int r) {
                                if (!safe || r != 1) return;
                                const auto name = aw->getTextEditorContents("name").trim();
                                if (call("mixer.savePreset", name).is_object()) safe->log("Saved the preset \"" + name + "\".");
                            }),
                            true);
    });
    if (remove.getNumItems() > 0) presets.addSubMenu("Remove", remove);
    menu.addSubMenu("Presets", presets);
}

// The Presets submenu of a MIDI effect's card: the effect's own and the ones people saved (midifx.presets).
void MainComponent::addMidiFxPresetItems(juce::PopupMenu& menu, const std::string& track, int index) {
    if (!api_) return;
    juce::Component::SafePointer<MainComponent> safe(this);
    auto call = [safe, track, index](const char* method, const juce::String& name) -> api::json {
        if (!safe || !safe->api_) return nullptr;
        api::json params{{"track", track}, {"index", index}};
        if (name.isNotEmpty()) params["name"] = name.toStdString();
        try {
            api::CallContext ctx;
            return safe->api_->api().call(method, params, ctx);
        } catch (const std::exception& e) {
            safe->log("Presets: " + juce::String(e.what()));
            return nullptr;
        }
    };
    const api::json list = call("midifx.presets", {});
    if (!list.is_object() || !list.value("canSave", false)) return;
    juce::PopupMenu presets, remove;
    for (const auto& one : list["presets"]) {
        const juce::String name(one.value("name", std::string()));
        presets.addItem(name, true, one.value("current", false), [call, name] { call("midifx.applyPreset", name); });
        if (one.value("source", std::string()) == "user")
            remove.addItem(name, [safe, call, name] {
                if (call("midifx.removePreset", name).is_object() && safe) safe->log("Removed the preset \"" + name + "\".");
            });
    }
    if (presets.getNumItems() > 0) presets.addSeparator();
    presets.addItem("Save preset...", [safe, call] {
        if (!safe) return;
        auto* aw = new juce::AlertWindow("Save preset", "A name for this preset:", juce::MessageBoxIconType::NoIcon);
        aw->addTextEditor("name", "My preset");
        aw->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
        aw->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        aw->enterModalState(true, juce::ModalCallbackFunction::create([safe, aw, call](int r) {
                                if (!safe || r != 1) return;
                                const auto name = aw->getTextEditorContents("name").trim();
                                if (call("midifx.savePreset", name).is_object()) safe->log("Saved the preset \"" + name + "\".");
                            }),
                            true);
    });
    if (remove.getNumItems() > 0) presets.addSubMenu("Remove", remove);
    menu.addSubMenu("Presets", presets);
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

// The Faust and Wasm sounds turned on in Settings > Extensions, as the
// Library shows them.
std::vector<LibraryItem> MainComponent::moduleItems() const {
    std::vector<LibraryItem> out;
    if (!api_) return out;
    for (const auto& m : api_->enabledModules()) {
        const auto kind = m.value("kind", std::string());
#if !SIGNALBOX_WITH_FAUST
        if (kind == "faust") continue;
#endif
#if !SIGNALBOX_WITH_WASM
        if (kind == "wasm") continue;
#endif
        auto item = LibraryItem::module(juce::String(m.value("name", std::string())),
                                        juce::File(juce::String(m.value("path", std::string()))), kind,
                                        m.value("instrument", false));
        item.midiEffect = m.value("role", std::string()) == "midi-effect";
        if (item.midiEffect) item.instrument = false;
        item.about = juce::String(m.value("description", std::string()));
        // The kind of effect it is, where the module says, beside its name and found by search.
        if (const auto category = m.value("category", std::string()); !category.empty()) item.detail = "Signalbox, " + juce::String(category);
        out.push_back(item);
    }
    return out;
}

// A sound picked from a menu counts as used, like one dragged from the
// Library, so it turns up under Recent there and at the foot of the menus.
void MainComponent::noteSoundUsed(const SlotSpec& spec) {
    if ((spec.kind != "faust" && spec.kind != "wasm") || spec.path.empty()) return;
    const juce::File file{juce::String(spec.path)};
    for (const auto& item : moduleItems())
        if (item.file == file && !item.midiEffect) {
            LibraryStore::get().noteUsed(item);
            return;
        }
}

// The Faust and Wasm sounds turned on in Settings > Extensions: instruments
// or effects, as slot specs, with their menu items added from baseId.
void MainComponent::addModuleItems(juce::PopupMenu& menu, bool instruments, int baseId, std::vector<SlotSpec>& specs, bool builtins) {
    // The engine's own effects come first (the looper).
    if (!instruments && builtins)
        for (const auto& b : builtinEffects()) {
            SlotSpec spec;
            spec.kind = "builtin";
            spec.name = b.name;
            menu.addItem(baseId + static_cast<int>(specs.size()), juce::String(b.title));
            specs.push_back(spec);
        }
    if (!api_) return;
    // Modules that say what kind they are (Dynamics, Modulation...) go in a
    // submenu for that kind, so a long list of effects stays easy to read.
    std::map<std::string, std::vector<std::pair<int, juce::String>>> kinds;
    const auto modules = api_->enabledModules();
    // A handful of instruments stay in one list, a click away; more than that
    // are grouped by kind too (Keys, Wind...), and the usual ones are still a
    // click away under "Recently used".
    const auto isInstrument = [](const api::json& m) { return m.value("instrument", false) && m.value("role", std::string()) != "midi-effect"; };
    const bool grouped = !instruments || std::count_if(modules.begin(), modules.end(), isInstrument) > 8;
    for (const auto& m : modules) {
        if (m.value("instrument", false) != instruments) continue;
        if (m.value("role", std::string()) == "midi-effect") continue;  // these go in the MIDI-effect menu
        SlotSpec spec;
        spec.kind = m.value("kind", std::string());
#if !SIGNALBOX_WITH_FAUST
        if (spec.kind == "faust") continue;
#endif
#if !SIGNALBOX_WITH_WASM
        if (spec.kind == "wasm") continue;
#endif
        spec.name = m.value("name", std::string());
        spec.path = m.value("path", std::string());
        const auto category = m.value("category", std::string());
        const int id = baseId + static_cast<int>(specs.size());
        if (category.empty() || !grouped)
            menu.addItem(id, juce::String(spec.name));
        else
            kinds[category].emplace_back(id, juce::String(spec.name));
        specs.push_back(spec);
    }
    // A kind with one sound in it is that sound, without a submenu to open.
    for (const auto& [title, items] : kinds)
        if (items.size() == 1) menu.addItem(items[0].first, items[0].second);
    for (const auto& [title, items] : kinds) {
        if (items.size() == 1) continue;
        juce::PopupMenu sub;
        for (const auto& [id, name] : items) sub.addItem(id, name);
        menu.addSubMenu(juce::String(title), sub);
    }
    // The last few that were used, so the usual ones are one click away.
    const auto known = moduleItems();
    bool header = false;
    for (const auto& item : LibraryStore::get().recentModules(instruments, 5)) {
        if (std::none_of(known.begin(), known.end(), [&](const LibraryItem& k) { return k.key() == item.key(); })) continue;
        if (!header) menu.addSectionHeader("Recently used");
        header = true;
        menu.addItem(baseId + static_cast<int>(specs.size()), item.name);
        specs.push_back(item.spec);
    }
    menu.addSeparator();
    menu.addItem("Manage plugins...", [safe = juce::Component::SafePointer<MainComponent>(this)] {
        if (safe) safe->showSettings("plugins:signalbox");
    });
}

void MainComponent::showInstrumentMenu(const std::string& trackId, juce::Component& target) {
    auto specs = std::make_shared<std::vector<SlotSpec>>();
    juce::PopupMenu m, plugins;
    // Every instrument is a plugin. Signalbox's own come first and at the top
    // level, so a new user finds a synth, a sampler and drums without opening
    // a submenu; AU, VST3 and CLAP follow in a submenu of their own.
    m.addSectionHeader("Signalbox");
    m.addItem(1, "Synth");
    {
        // The Drum Machine, on any MIDI track: pick its starting kit.
        juce::PopupMenu kits;
        int id = 20;
        for (const auto& k : DrumKit::presets()) kits.addItem(id++, juce::String(k.name));
        m.addSubMenu("Drum Machine", kits);
    }
    m.addItem(2, "Click");
    addModuleItems(m, true, 1000, *specs);
    addPluginItems(plugins, true, 1000, *specs);
    m.addSubMenu("AU, VST3 and CLAP", plugins);
    m.addItem(3, "Faust file...");
    m.addSeparator();
    m.addItem(6, "Sampler: load a sample...");
    m.addItem(7, "Sampler: load a kit folder...");
    m.addSeparator();
    addRackItems(m, trackId, 0, true, [safe = juce::Component::SafePointer<MainComponent>(this), trackId](const SlotSpec& spec) {
        if (safe) safe->setSlot(trackId, 0, spec);
    });
    m.addSeparator();
    {
        SlotSpec current;
        for (const auto& t : state_.tracks)
            if (t.id == trackId) current = t.slots[0].spec;
        m.addItem(5, "Run the plugin in its own process (crash-safe)", current.kind == "plugin", current.sandbox);
    }
    addPresetItems(m, trackId, 0);
    m.addItem(4, "None");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target),
                    [safe = juce::Component::SafePointer<MainComponent>(this), trackId, specs](int r) {
                        // Items that act on their own (presets, racks) come back as -1: they are done already.
                        if (!safe || r <= 0) return;
                        if (r == 5) {
                            safe->toggleSandbox(trackId, 0);
                            return;
                        }
                        SlotSpec spec;
                        if (r == 1 || r == 2) {
                            spec.kind = "builtin";
                            spec.name = r == 1 ? "synth" : "click";
                        } else if (r >= 20 && r < 20 + static_cast<int>(DrumKit::presets().size())) {
                            spec.kind = "drums";
                            spec.name = "Drum Machine";
                            spec.code = DrumKit::presets()[static_cast<size_t>(r - 20)].id;
                        } else if (r == 3) {
                            safe->chooseFaustFile(trackId, 0);
                            return;
                        } else if (r == 6 || r == 7) {
                            safe->chooseSamplerSource(trackId, r == 7);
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
        sub.addSectionHeader("Signalbox");
        addModuleItems(sub, false, slot * 100000 + 1000, (*specs)[static_cast<size_t>(slot)]);
        addPluginItems(plugins, false, slot * 100000 + 1000, (*specs)[static_cast<size_t>(slot)]);
        sub.addSubMenu("AU, VST3 and CLAP", plugins);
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

void MainComponent::showMixer() { workbench_.toggleView("mix"); }

void MainComponent::showLoudness(const std::string& strip) {
    loudness_->showStrip(strip);
    workbench_.showView("loudness");
}

void MainComponent::showDevices(const std::string& trackId) {
    devices_->showStrip(trackId);
    workbench_.showView("devices");
}

void MainComponent::openInstrumentEditor(std::string trackId) {
    // The selected track, or else the first with a Drum Machine (or any instrument).
    if (trackId.empty()) trackId = arrange_.selectedTrack();
    if (trackId.empty())
        for (const auto& t : state_.tracks)
            if (session_->drumSlot(t.id) >= 0) {
                trackId = t.id;
                break;
            }
    if (trackId.empty()) return;
    openSlotEditor(trackId, Session::kInstrumentSlot, false);
}

// The Drum Machine's own window: the instrument's editor, like a plugin's.
void MainComponent::openDrumMachine(const std::string& trackId, int slot, const juce::String& trackName) {
    const auto key = slotKey(trackId, slot);
    DrumMachineView::Host host;
    host.openClip = [this](const std::string& track) {
        return pianoRoll_ && pianoRoll_->trackId() == track ? pianoRoll_->clipId() : std::string();
    };
    host.openPianoRoll = [this](const std::string& track, const std::string& clip) { openPianoRoll(track, clip); };
    host.log = [this](const juce::String& line) { log(line); };
    host.chooseDevice = [this](bool instruments, juce::Component& t, std::function<void(const SlotSpec&)> done) {
        chooseRackDevice(instruments, t, std::move(done));
    };
    auto view = std::make_unique<DrumMachineView>(*session_, std::move(host));
    view->setLocked(showShown_);
    view->pinTo(trackId);
    view->setSize(980, 560);
    auto close = [safe = juce::Component::SafePointer<MainComponent>(this), key] {
        // Delete the window after this callback returns.
        juce::MessageManager::callAsync([safe, key] {
            if (safe) safe->closeEditor(key);
        });
    };
    view->onGone = close;
    auto window = std::make_unique<EditorWindow>("Drum Machine on " + trackName);
    window->onClose = close;
    window->setResizable(true, false);
    window->setResizeLimits(640, 380, 4000, 3000);
    window->setContentOwned(view.release(), true);
    window->centreWithSize(window->getWidth(), window->getHeight());
    window->setVisible(true);
    editors_[key] = std::move(window);
}

// ------------------------------------------------------------------ views and layouts

void MainComponent::registerViews() {
    // The built-in views register exactly like an extension's would: an id,
    // a title, where they go by default and their component.
    workbench_.registerView({"mix", "Mix", "bottom", [this] { return static_cast<juce::Component*>(mixer_.get()); }, {}, {}, "mixer"});
    workbench_.registerView(
        {"devices", "Devices", "bottom", [this] { return static_cast<juce::Component*>(devices_.get()); }, {}, {}, "devices"});
    workbench_.registerView({"editor", "Editor", "bottom", [this] { return static_cast<juce::Component*>(editorHost_.get()); },
                             [this] {
                                 return juce::String(editor_ == pianoRoll_.get() ? "Piano roll" : "Audio editor");
                             },
                             [this] { return editor_ != nullptr && !showShown_; }, "editor"});
    workbench_.registerView({"browser", "Library", "right", [this] { return static_cast<juce::Component*>(library_.get()); }, {}, {}, "library"});
    workbench_.registerView({"log", "Log", "floating", [this] { return static_cast<juce::Component*>(&log_); }, {}, {}, "log"});
    workbench_.registerView(
        {"loudness", "Loudness", "right", [this] { return static_cast<juce::Component*>(loudness_.get()); }, {}, {}, "loudness"});
    workbench_.registerView({"cues", "Cues", "right", [this] { return static_cast<juce::Component*>(cues_.get()); }, {}, {}, "cues"});
    workbench_.registerView({"stage", "Stage", "floating", [this] { return static_cast<juce::Component*>(stage_.get()); }, {}, {}, "show"});
    // Icon tooltips on the rails name the key that toggles the view.
    workbench_.shortcutFor = [this](const std::string& id) {
        const int cmd = id == "browser" ? cmdViewBrowser : id == "mix" ? cmdViewMix : id == "devices" ? cmdViewDevices
                        : id == "log"   ? cmdViewLog : id == "cues" ? cmdViewCues : id == "stage" ? cmdViewStage
                        : id == "loudness" ? cmdViewLoudness : 0;
        if (cmd == 0) return juce::String();
        const auto keys = commands_.getKeyMappings()->getKeyPressesAssignedToCommand(cmd);
        return keys.isEmpty() ? juce::String() : keys.getFirst().getTextDescriptionWithIcons();
    };
}

void MainComponent::syncExtensionViews() {
    if (!api_ || !api_->extensions()) return;
    // What enabled extensions want to show: [{id, title, region, url}].
    nlohmann::json wanted = nlohmann::json::array();
    for (const auto& ext : api_->extensions()->list())
        if (ext.value("enabled", false))
            for (const auto& v : ext.value("views", nlohmann::json::array())) wanted.push_back(v);
    auto key = wanted.dump() + api_->localLink();
    if (key == extensionViewsKey_) return;
    extensionViewsKey_ = std::move(key);

    juce::String base(api_->localLink());
    if (base.endsWithChar('/')) base = base.dropLastCharacters(1);
    std::map<std::string, nlohmann::json> byId;
    for (auto v : wanted) {
        v["base"] = base.toStdString();  // the API's port can change
        byId[v.value("id", std::string())] = v;
    }
    for (auto it = extensionPages_.begin(); it != extensionPages_.end();) {
        if (byId.count(it->first)) {
            ++it;
            continue;
        }
        workbench_.unregisterView(it->first);
        it = extensionPages_.erase(it);
    }
    for (const auto& [id, v] : byId) {
        if (auto it = extensionViewSpecs_.find(id); it != extensionViewSpecs_.end() && it->second == v &&
                                                     extensionPages_.count(id))
            continue;  // unchanged: keep the page as it is
        if (extensionPages_.count(id)) workbench_.unregisterView(id);
        const auto url = base + juce::String(v.value("url", std::string()));
        const auto home = url.upToLastOccurrenceOf("/", true, false);
        auto& page = extensionPages_[id];
        page = std::make_unique<ExtensionPage>(url, home);
        auto* raw = page.get();
        // The same call the built-in views make.
        workbench_.registerView({id, juce::String(v.value("title", id)), v.value("region", std::string("right")),
                                 [raw] { return static_cast<juce::Component*>(raw); }, {}, {},
                                 juce::String(v.value("icon", std::string()))});
    }
    extensionViewSpecs_ = std::move(byId);
    commands_.commandStatusChanged();
}

void MainComponent::reloadLayout() {
    if (!api_) return;
    workbench_.setLayout(api_->layouts().current());
    arrange_.setTrackLayout(workbench_.layoutPart("tracks"));
    layoutGen_ = api_->layouts().generation();
    migrateLibraryRight();
}

// Once: the Library moved from the left rail to the right by default (track
// headers stay left, like Pro Tools and Ableton). A saved layout whose left
// rail holds the Library and nothing else was never customized there, so the
// Library moves; any other arrangement is the user's and stays as it is.
void MainComponent::migrateLibraryRight() {
    const auto marker = juce::File::getSpecialLocation(juce::File::userHomeDirectory)
                            .getChildFile(".signalbox")
                            .getChildFile("migrations")
                            .getChildFile("library-right");
    if (marker.existsAsFile()) return;
    const auto layout = workbench_.layout();
    const auto left = layout["regions"].value("left", nlohmann::json::object()).value("views", nlohmann::json::array());
    if (left == nlohmann::json::array({"browser"})) {
        const bool wasOpen = workbench_.isShowing("browser");
        workbench_.moveViewTo("browser", "right", 0);
        if (!wasOpen) workbench_.hideView("browser");
        layoutChanged();
    }
    marker.getParentDirectory().createDirectory();
    marker.replaceWithText("done\n");
}

void MainComponent::layoutChanged() {
    if (!api_) return;
    try {
        api_->layouts().setCurrent(workbench_.layout());
        layoutGen_ = api_->layouts().generation();
    } catch (const std::exception& e) {
        log("Couldn't keep the layout: " + juce::String(e.what()));
    }
    commands_.commandStatusChanged();
}

void MainComponent::applyLayout(const std::string& id) {
    if (!api_) return;
    try {
        api_->layouts().apply(id);
        reloadLayout();
        log("Layout: " + juce::String(api_->layouts().current().value("name", id)));
    } catch (const std::exception& e) {
        log("Can't use layout " + juce::String(id) + ": " + juce::String(e.what()));
    }
    commands_.commandStatusChanged();
}

void MainComponent::saveLayoutAs() {
    if (!api_) return;
    auto* w = new juce::AlertWindow("Save layout", "A name for this layout. It goes in View > Layouts.",
                                    juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("name", juce::String(api_->layouts().current().value("name", std::string("My layout"))));
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    w->enterModalState(true, juce::ModalCallbackFunction::create([safe = juce::Component::SafePointer<MainComponent>(this), w](int r) {
        const auto name = w->getTextEditorContents("name").trim();
        if (!safe || r != 1 || name.isEmpty()) return;
        try {
            safe->api_->layouts().setCurrent(safe->workbench_.layout());
            const auto id = safe->api_->layouts().saveCurrentAs(name.toStdString());
            safe->reloadLayout();
            safe->log("Saved layout " + name + " (" + juce::String(id) + ".json in ~/.signalbox/layouts)");
        } catch (const std::exception& e) {
            safe->log("Couldn't save the layout: " + juce::String(e.what()));
        }
    }), true);
}

juce::PopupMenu MainComponent::layoutsMenu() {
    juce::PopupMenu m;
    if (!api_) return m;
    auto& store = api_->layouts();
    const auto base = store.baseId();
    const bool modified = store.modified();
    for (const auto& l : store.list()) {
        const auto id = l.value("id", std::string());
        juce::String label = l.value("name", id);
        if (id == base && modified) label << " (changed)";
        const bool usable = !l.contains("error");
        m.addItem(label, usable, id == base, [this, id] { applyLayout(id); });
    }
    m.addSeparator();
    m.addItem("Save Layout As...", [this] { saveLayoutAs(); });
    juce::String baseName = base;
    for (const auto& l : store.list())
        if (l.value("id", std::string()) == base) baseName = l.value("name", base);
    m.addItem("Reset \"" + baseName + "\"", modified, false, [this, base] { applyLayout(base); });
    bool userLayout = false;
    for (const auto& l : store.list())
        if (l.value("id", std::string()) == base && l.value("source", std::string()) == "user") userLayout = true;
    m.addItem("Delete \"" + baseName + "\"", userLayout, false, [this, base, baseName] {
        try {
            api_->layouts().remove(base);
            applyLayout("default");
            log("Deleted layout " + baseName);
        } catch (const std::exception& e) {
            log("Couldn't delete the layout: " + juce::String(e.what()));
        }
    });
    m.addItem("Show Layouts Folder", [] {
        auto dir = juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".signalbox/layouts");
        dir.createDirectory();
        dir.revealToUser();
    });
    return m;
}

juce::PopupMenu MainComponent::viewsMenu() {
    juce::PopupMenu m;
    for (const auto& id : workbench_.viewIds()) {
        const auto* v = workbench_.view(id);
        m.addSubMenu(v->titleNow ? v->titleNow() : v->title, workbench_.viewMenu(id), true, nullptr, workbench_.isShowing(id));
    }
    return m;
}

void MainComponent::showTrackSlotMenu(const std::string& trackId, int slot, juce::Component& target) {
    if (slot == 0) {
        showInstrumentMenu(trackId, target);
        return;
    }
    const TrackInfo* track = nullptr;
    for (const auto& t : state_.tracks)
        if (t.id == trackId) track = &t;
    // slot == the chain's length adds a slot at the end.
    if (!track || slot > static_cast<int>(track->slots.size())) return;
    const bool existing = slot < static_cast<int>(track->slots.size());
    const bool filled = existing && !track->slots[static_cast<size_t>(slot)].spec.empty();
    auto specs = std::make_shared<std::vector<SlotSpec>>();
    juce::PopupMenu m, plugins;
    m.addSectionHeader("Built-in");
    addModuleItems(m, false, 1000, *specs);
    addPluginItems(plugins, false, 1000, *specs);
    m.addSubMenu("AU, VST3 and CLAP", plugins);
    m.addItem(1, "Faust file...");
    m.addSeparator();
    addRackItems(m, trackId, slot, false, [safe = juce::Component::SafePointer<MainComponent>(this), trackId, slot](const SlotSpec& spec) {
        if (safe) safe->setSlot(trackId, slot, spec);
    });
    if (existing) {
        m.addSeparator();
        m.addItem(2, "Clear", filled);
        if (filled) m.addItem(3, "Open editor");
        m.addItem(4, "Remove this slot");
        if (const auto* looper = dynamic_cast<const Looper*>(session_->slotProcessor(trackId, slot)))
            m.addItem(5, "Keep the loop as a clip", looper->loopLength() > 0 && looper->mode() != Looper::Record);
        addPresetItems(m, trackId, slot);
    }
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target),
                    [safe = juce::Component::SafePointer<MainComponent>(this), trackId, slot, specs](int r) {
                        if (!safe || r <= 0) return;
                        if (r == 5) {
                            Session::ClipRef made;
                            std::string error;
                            if (safe->session_->looperToClip(trackId, slot, "", -1.0, made, error))
                                safe->log("The loop is now a clip at the bar the playhead is in");
                            else
                                safe->log("Keep the loop: " + juce::String(error));
                            return;
                        }
                        if (r == 1) safe->chooseFaustFile(trackId, slot);
                        else if (r == 2) safe->setSlot(trackId, slot, {});
                        else if (r == 3) safe->openEditors(trackId);
                        else if (r == 4) {
                            std::string error;
                            if (!safe->session_->removeSlot(trackId, slot, error)) safe->log("Remove slot: " + juce::String(error));
                        } else if (r >= 1000 && static_cast<size_t>(r - 1000) < specs->size())
                            safe->setSlot(trackId, slot, (*specs)[static_cast<size_t>(r - 1000)]);
                    });
}

void MainComponent::showSettings(const juce::String& page) {
    if (!settings_) {
        SettingsHost host;
        host.devices = &deviceManager_;
        host.api = api_.get();
        host.scanner = scanner_.get();
        host.catalog = catalog_.get();
        host.scanPlugins = [this] { scanPlugins(); };
        host.rescanAllPlugins = [this] { rescanAllPlugins(); };
        host.retryPlugins = [this](const juce::StringArray& files) { retryPlugins(files); };
        host.isScanning = [this] { return scanning_.load(); };
        host.scanStatus = [this] { return scanStatus_; };
        host.testTone = [this] { return session_->engine().testTone.load(); };
        host.setTestTone = [this](bool on) { session_->engine().testTone.store(on); };
        host.setAllowRemote = [this](bool allow) { setAllowRemote(allow); };
        host.log = [this](const juce::String& line) { log(line); };
        host.commands = &commands_;
        host.makeExtensionManager = [this]() -> std::unique_ptr<juce::Component> {
            if (!api_) return {};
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
            auto browser = std::make_unique<ExtensionManager>(*api_, bundled, installRoot);
            browser->isShowSafe = [this] { return showShown_; };
            // "Panel" shows the extension's first view in the window when it has one.
            browser->showView = [this](const std::string& id) {
                syncExtensionViews();
                if (!workbench_.view(id)) return false;
                workbench_.closeModal();
                workbench_.showView(id);
                layoutChanged();
                return true;
            };
            return browser;
        };
        settings_ = std::make_unique<SettingsPanel>(std::move(host));
    }
    settings_->showPage(page.isEmpty() ? juce::String("audio") : page);
    workbench_.showModal("Settings", *settings_, SettingsPanel::kWidth, SettingsPanel::kHeight);
}

void MainComponent::showBusSlotMenu(const std::string& busId, int slot, juce::Component& target) {
    auto specs = std::make_shared<std::vector<SlotSpec>>();
    juce::PopupMenu m, plugins;
    m.addSectionHeader("Built-in");
    addModuleItems(m, false, 1000, *specs);
    addPluginItems(plugins, false, 1000, *specs);
    m.addSubMenu("AU, VST3 and CLAP", plugins);
#if SIGNALBOX_WITH_FAUST
    m.addItem(2, "Faust file...");
#endif
    m.addSeparator();
    addRackItems(m, busId, slot, false, [safe = juce::Component::SafePointer<MainComponent>(this), busId, slot](const SlotSpec& spec) {
        std::string error;
        if (!safe) return;
        if (!safe->session_->setBusSlot(busId, slot, spec, error)) safe->log("Bus effect: " + juce::String(error));
        else safe->noteSoundUsed(spec);
    });
    bool existing = false;
    for (const auto& b : session_->buses())
        if (b.id == busId) existing = slot < static_cast<int>(b.slots.size());
    if (existing) {
        m.addSeparator();
        m.addItem(3, "Clear");
        m.addItem(4, "Remove this slot");
        addModulePresetItems(m, busId, slot);
    }
    m.showMenuAsync(
        juce::PopupMenu::Options().withTargetComponent(target),
        [safe = juce::Component::SafePointer<MainComponent>(this), busId, slot, specs](int r) {
            if (!safe || r <= 0) return;
            if (r == 4) {
                std::string error;
                if (!safe->session_->removeSlot(busId, slot, error)) safe->log("Remove slot: " + juce::String(error));
                return;
            }
            auto apply = [safe, busId, slot](const SlotSpec& spec) {
                std::string error;
                if (!safe->session_->setBusSlot(busId, slot, spec, error)) safe->log("Bus effect: " + juce::String(error));
                else safe->noteSoundUsed(spec);
            };
            if (r == 3) apply({});
            else if (r >= 1000) {
                const auto i = static_cast<size_t>(r - 1000);
                if (i < specs->size()) apply((*specs)[i]);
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

// ------------------------------------------------------------------ racks

namespace {
juce::File rackPresetDir() {
    return juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".signalbox").getChildFile("racks");
}
}  // namespace

void MainComponent::addRackItems(juce::PopupMenu& m, const std::string& strip, int slot, bool instrument,
                                 std::function<void(const SlotSpec&)> load) {
    RackSpec current;
    const bool isRack = session_->rack(strip, slot, current);
    const bool filled = session_->stripSlotProcessor(strip, slot) != nullptr;
    const bool open = !showShown_;
    m.addItem(instrument ? "Instrument Rack" : "Audio Effect Rack", open, false, [load, instrument] {
        SlotSpec spec;
        spec.kind = "rack";
        spec.name = instrument ? "instrument" : "audio";
        load(spec);
    });
    m.addItem("Group into rack", open && filled && !isRack, false, [this, strip, slot] {
        std::string error;
        if (!session_->groupIntoRack(strip, slot, error)) log("Rack: " + juce::String(error));
    });
    m.addItem("Save rack as preset...", isRack, false, [this, strip, slot] { saveRackPreset(strip, slot); });
    juce::PopupMenu presets;
    // The ones that come with Signalbox first, then the person's own.
    for (const auto& preset : session_->rackPresets()) {
        if ((preset.type == "instrument") != instrument) continue;
        SlotSpec spec;
        spec.kind = "rack";
        spec.name = preset.type;
        spec.code = preset.rack;
        juce::PopupMenu::Item item(preset.name);
        item.setEnabled(open);
        item.setAction([load, spec] { load(spec); });
        presets.addItem(item);
    }
    const bool bundled = presets.getNumItems() > 0;
    bool own = false;
    for (const auto& f : rackPresetDir().findChildFiles(juce::File::findFiles, false, "*.json")) {
        nlohmann::json j = nlohmann::json::parse(f.loadFileAsString().toStdString(), nullptr, false);
        if (!j.is_object() || !j.contains("slot") || !j["slot"].is_object()) continue;
        const auto& sj = j["slot"];
        RackSpec rs;
        std::string error;
        if (!RackSpec::parse(sj.value("code", std::string()), rs, error)) continue;
        if ((rs.type == "instrument") != instrument) continue;  // instrument racks go in the instrument slot
        SlotSpec spec;
        spec.kind = "rack";
        spec.name = sj.value("name", std::string(rs.type));
        spec.code = sj.value("code", std::string());
        spec.state = sj.value("state", std::string());
        if (bundled && !own) presets.addSeparator();
        own = true;
        presets.addItem(f.getFileNameWithoutExtension(), open, false, [load, spec] { load(spec); });
    }
    if (presets.getNumItems() == 0) presets.addItem("None saved yet", false, false, [] {});
    presets.addSeparator();
    presets.addItem("Show Rack Presets Folder", [] {
        rackPresetDir().createDirectory();
        rackPresetDir().revealToUser();
    });
    m.addSubMenu(instrument ? "Instrument rack presets" : "Audio effect rack presets", presets);
}

void MainComponent::saveRackPreset(const std::string& strip, int slot) {
    RackSpec spec;
    auto* p = session_->stripSlotProcessor(strip, slot);
    if (!p || !session_->rack(strip, slot, spec)) return;
    auto* w = new juce::AlertWindow("Save rack as preset", "A name for this rack. It goes in the slot menus, under rack presets.",
                                    juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("name", juce::String(p->name()));
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    w->enterModalState(true, juce::ModalCallbackFunction::create([safe = juce::Component::SafePointer<MainComponent>(this), w, strip, slot](int r) {
        const auto name = w->getTextEditorContents("name").trim();
        if (!safe || r != 1 || name.isEmpty()) return;
        RackSpec spec;
        auto* proc = safe->session_->stripSlotProcessor(strip, slot);
        if (!proc || !safe->session_->rack(strip, slot, spec)) return;
        // The rack's devices keep their settings: the preset carries their state.
        nlohmann::json j = {{"format", "signalbox-rack"},
                            {"version", 1},
                            {"slot", {{"kind", "rack"}, {"name", name.toStdString()}, {"code", spec.toJson()}, {"state", proc->saveState()}}}};
        auto dir = rackPresetDir();
        dir.createDirectory();
        const auto file = dir.getChildFile(juce::File::createLegalFileName(name) + ".json");
        if (file.replaceWithText(juce::String(j.dump(2)))) safe->log("Saved rack preset " + name + " (" + file.getFullPathName() + ")");
        else safe->log("Couldn't save the rack preset to " + file.getFullPathName());
    }), true);
}

void MainComponent::chooseRackDevice(bool instruments, juce::Component& target, std::function<void(const SlotSpec&)> done) {
    auto specs = std::make_shared<std::vector<SlotSpec>>();
    juce::PopupMenu m, plugins, sounds;
    if (instruments) {
        m.addItem(1, "Built-in synth");
        m.addItem(2, "Built-in click");
    }
    addPluginItems(plugins, instruments, 1000, *specs);
    m.addSubMenu("AU, VST3 and CLAP", plugins);
    addModuleItems(sounds, instruments, 1000, *specs);
    m.addSubMenu(instruments ? "Faust and Wasm instruments" : "Faust and Wasm effects", sounds);
#if SIGNALBOX_WITH_FAUST
    m.addItem(3, "Faust file...");
#endif
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target),
                    [safe = juce::Component::SafePointer<MainComponent>(this), specs, done](int r) {
                        if (!safe || r <= 0) return;
                        if (r == 1 || r == 2) {
                            SlotSpec spec;
                            spec.kind = "builtin";
                            spec.name = r == 1 ? "synth" : "click";
                            done(spec);
                        } else if (r == 3) {
                            safe->chooser_ = std::make_unique<juce::FileChooser>("Choose a Faust .dsp file", juce::File(), "*.dsp");
                            safe->chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                                        [done](const juce::FileChooser& fc) {
                                                            const auto f = fc.getResult();
                                                            if (!f.existsAsFile()) return;
                                                            SlotSpec spec;
                                                            spec.kind = "faust";
                                                            spec.name = f.getFileNameWithoutExtension().toStdString();
                                                            spec.path = f.getFullPathName().toStdString();
                                                            done(spec);
                                                        });
                        } else if (r >= 1000 && static_cast<size_t>(r - 1000) < specs->size()) {
                            done((*specs)[static_cast<size_t>(r - 1000)]);
                        }
                    });
}

void MainComponent::showMidiFxMenu(const std::string& trackId, int index, juce::Component& target) {
    auto specs = std::make_shared<std::vector<SlotSpec>>();
    juce::PopupMenu m, modules, plugins;
    m.addSectionHeader(index < 0 ? "Add a MIDI effect" : "Replace with");
    for (const auto& b : builtinMidiEffects()) {
        SlotSpec spec;
        spec.kind = "builtin";
        spec.name = b.name;
        m.addItem(1000 + static_cast<int>(specs->size()), juce::String(b.title) + "  -  " + juce::String(b.description));
        specs->push_back(spec);
    }
#if SIGNALBOX_WITH_WASM
    if (api_)
        for (const auto& mod : api_->enabledModules()) {
            if (mod.value("role", std::string()) != "midi-effect" || mod.value("kind", std::string()) != "wasm") continue;
            SlotSpec spec;
            spec.kind = "wasm";
            spec.name = mod.value("name", std::string());
            spec.path = mod.value("path", std::string());
            modules.addItem(1000 + static_cast<int>(specs->size()), juce::String(spec.name));
            specs->push_back(spec);
        }
#endif
    if (modules.getNumItems() == 0) modules.addItem(-1, "None turned on", false);
    modules.addSeparator();
    modules.addItem("Manage plugins...", [safe = juce::Component::SafePointer<MainComponent>(this)] {
        if (safe) safe->showSettings("plugins:signalbox");
    });
    m.addSubMenu("Wasm MIDI effects", modules);
    // Plugins that play MIDI out (AU MIDI FX, some VST3s) show with the effects.
    addPluginItems(plugins, false, 1000 + 100000, *specs);
    m.addSubMenu("Plugin (AU MIDI FX or a VST3 that plays MIDI)", plugins);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target),
                    [safe = juce::Component::SafePointer<MainComponent>(this), trackId, index, specs](int r) {
                        if (!safe || r <= 0) return;
                        const int i = r >= 101000 ? r - 101000 : r - 1000;
                        if (i < 0 || static_cast<size_t>(i) >= specs->size()) return;
                        std::string error;
                        const auto& spec = (*specs)[static_cast<size_t>(i)];
                        const bool ok = index < 0 ? safe->session_->addMidiEffect(trackId, -1, spec, error)
                                                  : safe->session_->setMidiEffect(trackId, index, spec, error);
                        if (!ok) safe->log("MIDI effects: " + juce::String(error));
                    });
}

void MainComponent::openMidiFxEditor(const std::string& trackId, int index) {
    auto* p = session_->midiEffectProcessor(trackId, index);
    if (!p) return;
    const auto key = trackId + ":fx/" + std::to_string(index);
    if (auto it = editors_.find(key); it != editors_.end()) {
        it->second->toFront(true);
        return;
    }
    if (auto* sandboxed = dynamic_cast<SandboxedPlugin*>(p)) {
        sandboxed->showEditor(juce::String(p->name()));
        return;
    }
    auto* hosted = dynamic_cast<HostedPlugin*>(p);
    if (!hosted) return;
    auto* editor = hosted->instance().createEditorAndMakeActive();
    if (!editor) editor = new juce::GenericAudioProcessorEditor(hosted->instance());
    auto window = std::make_unique<EditorWindow>(hosted->instance().getName() + " (MIDI effect)");
    window->onClose = [safe = juce::Component::SafePointer<MainComponent>(this), key] {
        juce::MessageManager::callAsync([safe, key] {
            if (safe) safe->closeEditor(key);
        });
    };
    window->setContentOwned(editor, true);
    window->centreWithSize(editor->getWidth(), editor->getHeight());
    window->setVisible(true);
    editors_[key] = std::move(window);
    midiFxWindows_[key] = p;
}

void MainComponent::openRackDeviceEditor(const std::string& strip, int slot, const std::string& deviceId) {
    auto* rack = dynamic_cast<Rack*>(session_->stripSlotProcessor(strip, slot));
    if (!rack) return;
    auto* device = rack->device(deviceId);
    const auto key = slotKey(strip, slot) + "/" + deviceId;
    if (auto it = editors_.find(key); it != editors_.end()) {
        it->second->toFront(true);
        return;
    }
    const juce::String title = juce::String(device ? device->name() : "") + " in " + juce::String(rack->name());
    if (auto* sandboxed = dynamic_cast<SandboxedPlugin*>(device)) {
        sandboxed->showEditor(title);
        return;
    }
    auto* hosted = dynamic_cast<HostedPlugin*>(device);
    if (!hosted) return;
    auto* editor = hosted->instance().createEditorAndMakeActive();
    if (!editor) editor = new juce::GenericAudioProcessorEditor(hosted->instance());
    auto window = std::make_unique<EditorWindow>(title);
    window->onClose = [safe = juce::Component::SafePointer<MainComponent>(this), key] {
        juce::MessageManager::callAsync([safe, key] {
            if (safe) safe->closeEditor(key);
        });
    };
    window->setContentOwned(editor, true);
    window->centreWithSize(editor->getWidth(), editor->getHeight());
    window->setVisible(true);
    editors_[key] = std::move(window);
    rackDeviceWindows_[key] = device;
}

void MainComponent::setSlot(const std::string& trackId, int slot, const SlotSpec& spec) {
    if (spec.kind == "plugin") catalog_->noteUsed(juce::String(spec.pluginId));
    noteSoundUsed(spec);
    closeEditor(slotKey(trackId, slot));
    session_->setSlot(trackId, slot, spec);
}

void MainComponent::chooseSamplerSource(const std::string& trackId, bool kit) {
    chooser_ = std::make_unique<juce::FileChooser>(kit ? "Choose a folder of WAV files (one per note)"
                                                       : "Choose a WAV file to play across the keyboard",
                                                   juce::File(), kit ? juce::String() : juce::String("*.wav"));
    const int flags = juce::FileBrowserComponent::openMode |
                      (kit ? juce::FileBrowserComponent::canSelectDirectories : juce::FileBrowserComponent::canSelectFiles);
    chooser_->launchAsync(flags, [safe = juce::Component::SafePointer<MainComponent>(this), trackId](const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (!safe || !f.exists()) return;
        safe->setSlot(trackId, 0, samplerSpec(f));
    });
}

SlotSpec MainComponent::samplerSpec(const juce::File& source) {
    SlotSpec spec;
    spec.kind = "builtin";
    spec.name = "sampler";
    spec.path = source.getFullPathName().toStdString();
    return spec;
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
        pianoRoll_->onClose = [this] { workbench_.hideView("editor"); };
    }
    pianoRoll_->setClip(trackId, clipId);
    editor_ = pianoRoll_.get();
    editorHost_->setEditor(editor_);
    workbench_.refresh();
    workbench_.showView("editor");
}

void MainComponent::openAudioEditor(const std::string& trackId, const std::string& clipId) {
    if (showShown_) {
        log("Editors are closed while show-safe is on.");
        return;
    }
    if (!audioEditor_) {
        audioEditor_ = std::make_unique<AudioEditor>(*session_);
        audioEditor_->onClose = [this] { workbench_.hideView("editor"); };
    }
    editor_ = audioEditor_.get();
    editorHost_->setEditor(editor_);
    workbench_.refresh();
    workbench_.showView("editor");  // shown first, so setClip can measure and focus it
    audioEditor_->setClip(trackId, clipId);
}

void MainComponent::openEditors(const std::string& trackId) {
    for (int slot = 0; slot < Session::kNumSlots; ++slot) openSlotEditor(trackId, slot, false);
}

void MainComponent::openSlotEditor(const std::string& trackId, int slot, bool genericIfNone) {
    const TrackInfo* track = nullptr;
    for (const auto& t : state_.tracks)
        if (t.id == trackId) track = &t;
    if (!track || slot < 0 || slot >= static_cast<int>(track->slots.size())) return;
    const auto& kind = track->slots[static_cast<size_t>(slot)].spec.kind;
    if (kind != "plugin" && kind != "drums" && !genericIfNone) return;
    const auto key = slotKey(trackId, slot);
    if (auto it = editors_.find(key); it != editors_.end()) {
        it->second->toFront(true);
        return;
    }
    if (kind == "drums") {
        openDrumMachine(trackId, slot, juce::String(track->name));
        return;
    }
    if (auto* sandboxed = dynamic_cast<SandboxedPlugin*>(session_->slotProcessor(trackId, slot))) {
        // Its window belongs to the helper process.
        sandboxed->showEditor(juce::String(sandboxed->name()) + " on " + juce::String(track->name));
        return;
    }
    auto* hosted = dynamic_cast<HostedPlugin*>(session_->slotProcessor(trackId, slot));
    if (!hosted) return;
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

void MainComponent::closeEditor(const std::string& key) { editors_.erase(key); }

void MainComponent::closeEditorsFor(const std::string& trackId) {
    for (int slot = 0; slot < Session::kNumSlots; ++slot) closeEditor(slotKey(trackId, slot));
}

// ------------------------------------------------------------------ project files

namespace {
juce::File recentFile() {
    return juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".signalbox").getChildFile("recent.json");
}
}  // namespace

void MainComponent::rememberProject(const std::string& path) {
    if (recentSeen_ == "\x01") {
        // First call: read the saved list.
        try {
            const auto j = nlohmann::json::parse(recentFile().loadFileAsString().toStdString());
            for (const auto& p : j.value("projects", nlohmann::json::array()))
                if (p.is_string()) recent_.add(juce::String(p.get<std::string>()));
        } catch (...) {
        }
    }
    recentSeen_ = path;
    if (!path.empty()) {
        recent_.removeString(juce::String(path));
        recent_.insert(0, juce::String(path));
    }
    // Projects that moved or were deleted drop out.
    for (int i = recent_.size(); --i >= 0;)
        if (!juce::File(recent_[i]).exists()) recent_.remove(i);
    while (recent_.size() > 10) recent_.remove(recent_.size() - 1);
    nlohmann::json j = {{"projects", nlohmann::json::array()}};
    for (const auto& p : recent_) j["projects"].push_back(p.toStdString());
    recentFile().getParentDirectory().createDirectory();
    recentFile().replaceWithText(juce::String(j.dump(2)));
}

void MainComponent::openRecent(const juce::File& project) {
    if (showShown_) return;
    auto go = [safe = juce::Component::SafePointer<MainComponent>(this), project] {
        if (!safe) return;
        safe->editors_.clear();
        std::string error;
        if (safe->session_->open(project.getFullPathName().toStdString(), error)) {
            safe->log("Opened " + project.getFullPathName());
        } else
            safe->log("Could not open " + project.getFullPathName() + ": " + juce::String(error));
    };
    confirmUnsaved(go);
}

void MainComponent::newProject() {
    auto go = [safe = juce::Component::SafePointer<MainComponent>(this)] {
        if (!safe) return;
        safe->editors_.clear();
        safe->session_->newProject();
        safe->log("New project.");
    };
    confirmUnsaved(go);
}

void MainComponent::newFromTemplate(const std::string& id) {
    if (showShown_) return;
    auto go = [safe = juce::Component::SafePointer<MainComponent>(this), id] {
        if (!safe) return;
        safe->editors_.clear();
        std::string error;
        if (safe->session_->newFromTemplate(id, error))
            safe->log("New project from the template " + juce::String(id) + ".");
        else
            safe->log("Could not start from the template " + juce::String(id) + ": " + juce::String(error));
    };
    confirmUnsaved(go);
}

void MainComponent::saveAsTemplate(bool replace, juce::String preset) {
    if (replace) {
        std::string error;
        if (session_->saveTemplate(preset.toStdString(), true, error))
            log("Saved the template " + preset + ". It is in File > New from Template.");
        else
            log("Couldn't save the template: " + juce::String(error));
        return;
    }
    auto* w = new juce::AlertWindow("Save as template", "A name for this template. It goes in File > New from Template.",
                                    juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor("name", preset);
    w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    w->enterModalState(true, juce::ModalCallbackFunction::create([safe = juce::Component::SafePointer<MainComponent>(this), w](int r) {
        const auto name = w->getTextEditorContents("name").trim();
        if (!safe || r != 1 || name.isEmpty()) return;
        std::string error, id;
        if (safe->session_->saveTemplate(name.toStdString(), false, error, &id)) {
            safe->log("Saved the template " + juce::String(id) + ". It is in File > New from Template.");
            return;
        }
        if (juce::String(error).contains("already")) {
            auto options = juce::MessageBoxOptions()
                               .withIconType(juce::MessageBoxIconType::QuestionIcon)
                               .withTitle("Replace the template?")
                               .withMessage("There is a template called " + name + " already.")
                               .withButton("Replace", 1)
                               .withButton("Cancel", 0)
                               .withAssociatedComponent(safe.getComponent());
            juce::AlertWindow::showAsync(options, [safe, name](int result) {
                if (safe && result == 1) safe->saveAsTemplate(true, name);
            });
            return;
        }
        safe->log("Couldn't save the template: " + juce::String(error));
    }), true);
}

void MainComponent::openProject() {
    confirmUnsaved([safe = juce::Component::SafePointer<MainComponent>(this)] {
        if (safe) safe->chooseProjectToOpen();
    });
}

void MainComponent::chooseProjectToOpen() {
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
            if (safe->session_->open(f.getFullPathName().toStdString(), error)) {
                    safe->log("Opened " + f.getFullPathName());
            } else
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

void MainComponent::requestQuit(std::function<void()> quit) { confirmUnsaved(std::move(quit)); }

// Before the project is replaced or the app quits: Save, Don't save or Cancel
// when there are unsaved changes; straight on when there are none.
void MainComponent::confirmUnsaved(std::function<void()> then) {
    state_ = session_->state();
    if (!state_.dirty) {
        then();
        return;
    }
    auto quit = std::move(then);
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

void MainComponent::showAudioSettings() { showSettings("audio"); }

void MainComponent::scanPlugins() {
    if (scanning_.exchange(true)) return;
    scanStatus_ = "Scanning...";
    log("Scanning plugins in helper processes, so a crashing plugin cannot take Signalbox down. "
        "The first scan of a large collection takes a minute or two; later scans only check new or changed plugins.");
    juce::Component::SafePointer<MainComponent> safe(this);
    auto* scanner = scanner_.get();
    // Where to look and which formats, from Settings > Plugins.
    juce::StringArray paths = catalog_->folders();
    // Also look next to the app, so plugins unzipped alongside it are found.
    paths.add(juce::File::getSpecialLocation(juce::File::currentApplicationFile).getParentDirectory().getFullPathName());
    const bool standard = catalog_->useStandardFolders();
    juce::StringArray skip;
    for (auto* f : formats_.getFormats())
        if (!catalog_->isFormatOn(f->getName())) skip.add(f->getName());
    juce::Thread::launch([safe, scanner, paths, standard, skip] {
        auto progress = [safe](const juce::String& s) {
            juce::MessageManager::callAsync([safe, s] {
                if (!safe) return;
                safe->scanStatus_ = s;
                safe->log(s);
            });
        };
        const auto r = scanner->scan(paths, standard, progress, [safe] { return safe == nullptr; }, skip);
        juce::MessageManager::callAsync([safe, r] {
            if (safe) safe->finishScan(r, "Scan done");
        });
    });
}

void MainComponent::retryPlugins(const juce::StringArray& files) {
    if (files.isEmpty() || scanning_.exchange(true)) return;
    for (const auto& f : files) catalog_->clearFailure(f);
    scanStatus_ = "Trying " + juce::String(files.size()) + " plugin" + (files.size() == 1 ? "" : "s") + " again...";
    log(scanStatus_);
    juce::Component::SafePointer<MainComponent> safe(this);
    auto* scanner = scanner_.get();
    juce::Thread::launch([safe, scanner, files] {
        const auto r = scanner->retry(files, {}, [safe] { return safe == nullptr; });
        juce::MessageManager::callAsync([safe, r] {
            if (safe) safe->finishScan(r, "Tried again");
        });
    });
}

void MainComponent::rescanAllPlugins() {
    if (scanning_) return;
    scanner_->forgetAll();
    log("Forgot earlier plugin scans; checking every plugin again.");
    scanPlugins();
}

void MainComponent::finishScan(const PluginScanner::Result& r, const juce::String& what) {
    scanning_ = false;
    for (const auto& file : r.blocked) catalog_->recordFailure(file, r.reasons[file]);
    scanStatus_ = what + ": " + juce::String(r.scanned) + " checked, " + juce::String(r.added) + " added, " +
                  juce::String(r.blocked.size()) + " blocked";
    if (r.removed > 0) scanStatus_ << ", " << r.removed << " removed (no longer installed)";
    scanStatus_ << ". " << scanner_->list().getNumTypes() << " plugins available.";
    if (!r.blocked.isEmpty()) scanStatus_ << " See Settings > Plugins > Problems.";
    log(scanStatus_);
    library_->refresh();
}

// ------------------------------------------------------------------ commands and menus

// Saves the shortcuts whenever Settings > Shortcuts changes one.
struct MainComponent::ShortcutSaver final : juce::ChangeListener {
    explicit ShortcutSaver(MainComponent& m) : main(m) { main.commands_.getKeyMappings()->addChangeListener(this); }
    ~ShortcutSaver() override { main.commands_.getKeyMappings()->removeChangeListener(this); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { main.saveShortcuts(); }
    MainComponent& main;
};

namespace {
juce::File shortcutsFile() {
    return juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".signalbox/shortcuts.xml");
}
}  // namespace

void MainComponent::loadShortcuts() {
    if (const auto f = shortcutsFile(); f.existsAsFile())
        if (auto xml = juce::XmlDocument::parse(f)) commands_.getKeyMappings()->restoreFromXml(*xml);
    shortcutSaver_ = std::make_unique<ShortcutSaver>(*this);
}

void MainComponent::saveShortcuts() {
    // Only what differs from the defaults, so new default keys still arrive.
    if (auto xml = commands_.getKeyMappings()->createXml(true)) {
        const auto f = shortcutsFile();
        f.getParentDirectory().createDirectory();
        if (!xml->writeTo(f)) log("Could not save shortcuts to " + f.getFullPathName());
    }
}

void MainComponent::getAllCommands(juce::Array<juce::CommandID>& ids) {
    ids.addArray({cmdNew, cmdOpen, cmdSave, cmdSaveAs, cmdExportMix, cmdDemoTwoClocks, cmdUndo, cmdRedo, cmdAddAudio, cmdAddMidi, cmdAddDrums,
                  cmdAddClick, cmdAddSignal, cmdAddClock, cmdPlayStop, cmdRecord, cmdLoop, cmdShowSafe, cmdViewMix,
                  cmdViewDevices, cmdInstrumentEditor, cmdViewLog, cmdCloseDock, cmdSettings, cmdExtensions, cmdScanPlugins,
                  cmdAudioSettings, cmdGoToStart, cmdGoToEnd, cmdZoomIn, cmdZoomOut, cmdZoomFit, cmdSplit,
                  cmdCopy, cmdPaste, cmdSnap, cmdDuplicate, cmdDelete, cmdFoldGroups, cmdUnfoldGroups, cmdShortcuts,
                  cmdAddMarker, cmdPrevMarker, cmdNextMarker, cmdViewBrowser, cmdImport, cmdCueGo, cmdViewCues, cmdViewLoudness,
                  cmdViewStage, cmdFindMissing, cmdJoin, cmdBounceNew, cmdBounceSame, cmdSplitTool, cmdGroupTracks,
                  cmdMetronome, cmdPunch, cmdQuantize, cmdCrossfade, cmdCommandPalette, cmdCaptureMidi, cmdTapTempo});
}

void MainComponent::getCommandInfo(juce::CommandID id, juce::ApplicationCommandInfo& info) {
    using K = juce::KeyPress;
    const auto cmd = juce::ModifierKeys::commandModifier;
    const auto shift = juce::ModifierKeys::shiftModifier;
    const bool editable = !showShown_;
    switch (id) {
        case cmdNew:
            info.setInfo("New Project", "Start an empty project", "File", 0);
            info.addDefaultKeypress('n', cmd);
            info.setActive(editable);
            break;
        case cmdOpen:
            info.setInfo("Open...", "Open a project", "File", 0);
            info.addDefaultKeypress('o', cmd);
            break;
        case cmdSave:
            info.setInfo("Save", "Save the project", "File", 0);
            info.addDefaultKeypress('s', cmd);
            break;
        case cmdSaveAs:
            info.setInfo("Save As...", "Save the project under a new name", "File", 0);
            info.addDefaultKeypress('s', cmd | shift);
            break;
        case cmdExportMix:
            info.setInfo("Export Mix...", "Render the song (or the loop) to WAV or FLAC, with stems and bounced groups if you like", "File", 0);
            info.addDefaultKeypress('e', cmd | shift);
            break;
        case cmdDemoTwoClocks:
            info.setInfo("Open Demo: Two Clocks", "120 BPM 4/4 against 90 BPM 7/8", "File", 0);
            info.setActive(editable);
            break;
        case cmdUndo:
            info.setInfo(session_->canUndo() ? "Undo " + juce::String(session_->undoLabel()) : juce::String("Undo"),
                         "Undo the last change", "Edit", 0);
            info.addDefaultKeypress('z', cmd);
            info.setActive(editable && session_->canUndo());
            break;
        case cmdRedo:
            info.setInfo(session_->canRedo() ? "Redo " + juce::String(session_->redoLabel()) : juce::String("Redo"),
                         "Redo what was undone", "Edit", 0);
            info.addDefaultKeypress('z', cmd | shift);
            info.setActive(editable && session_->canRedo());
            break;
        case cmdAddAudio:
            info.setInfo("New Audio Track", "Add an audio track on the first clock", "Track", 0);
            info.addDefaultKeypress('t', cmd);
            info.setActive(editable && session_->kinds().enabled("audio"));
            break;
        case cmdAddMidi:
            info.setInfo("New MIDI Track", "Add a MIDI track on the first clock", "Track", 0);
            info.addDefaultKeypress('t', cmd | shift);
            info.setActive(editable && session_->kinds().enabled("midi"));
            break;
        case cmdAddDrums:
            info.setInfo("New Drum Track", "Add a MIDI track playing the built-in drum machine", "Track", 0);
            info.addDefaultKeypress('d', cmd | shift);
            info.setActive(editable && session_->kinds().enabled("midi"));
            break;
        case cmdAddClick:
            info.setInfo("New Click Track", "Add a metronome track", "Track", 0);
            info.setActive(editable);
            break;
        case cmdAddSignal:
            info.setInfo("New Signal Track", "Add a plain signal track (one curve) for lights or machines", "Track", 0);
            info.setActive(editable && session_->kinds().enabled("signal"));
            break;
        case cmdAddClock:
            info.setInfo("New Clock", "A clock with its own tempo and meter", "Track", 0);
            info.setActive(editable);
            break;
        case cmdPlayStop:
            info.setInfo(state_.transport.playing ? "Stop" : "Play", "Play or stop", "Transport", 0);
            info.addDefaultKeypress(K::spaceKey, 0);
            break;
        case cmdRecord:
            info.setInfo("Record", "Record on armed tracks", "Transport", 0);
            info.addDefaultKeypress('r', 0);
            info.setTicked(state_.transport.recording);
            break;
        case cmdLoop:
            info.setInfo("Loop", "Loop on or off; with a range selected, loop that range", "Transport", 0);
            info.addDefaultKeypress('l', cmd);
            info.setTicked(state_.transport.loopEnabled);
            break;
        case cmdMetronome:
            info.setInfo("Metronome", "A click on every beat of the first clock while playing (never exported)", "Transport", 0);
            info.addDefaultKeypress('k', shift);
            info.setTicked(state_.transport.metronome);
            break;
        case cmdTapTempo:
            info.setInfo("Tap Tempo", "Press it in time, twice or more: the first clock takes the tempo of the taps", "Transport", 0);
            info.addDefaultKeypress('t', shift);
            info.setActive(editable && !state_.clocks.empty());
            break;
        case cmdPunch:
            info.setInfo("Punch In/Out", "Record only inside a range: the range dragged across the lanes, or the loop", "Transport", 0);
            info.addDefaultKeypress('p', 0);
            info.setTicked(state_.transport.punchEnabled);
            break;
        case cmdCaptureMidi:
            info.setInfo("Capture MIDI", "Make a clip of what was just played on the keyboard, though nothing was recording", "Transport", 0);
            info.addDefaultKeypress('r', cmd | shift);
            info.setActive(editable && session().canCaptureMidi());
            break;
        case cmdShowSafe:
            info.setInfo("Show-Safe Mode", "Lock the project's structure for playing live", "Transport", 0);
            info.setTicked(showShown_);
            break;
        case cmdViewMix:
            info.setInfo("Mix", "Show the mix view under the tracks", "View", 0);
            info.addDefaultKeypress('m', 0);
            info.setTicked(workbench_.isShowing("mix"));
            break;
        case cmdViewDevices:
            info.setInfo("Devices", "Show the device chain of the selected track", "View", 0);
            info.addDefaultKeypress('d', 0);
            info.setTicked(workbench_.isShowing("devices"));
            break;
        case cmdInstrumentEditor:
            info.setInfo("Instrument Window", "Open the selected track's instrument in its own window (a plugin's editor, the Drum Machine's pads and steps)", "View", 0);
            info.addDefaultKeypress('k', 0);
            break;
        case cmdViewLog:
            info.setInfo("Log", "Show the log in a floating panel", "View", 0);
            info.addDefaultKeypress('l', cmd | juce::ModifierKeys::altModifier);
            info.setTicked(workbench_.isShowing("log"));
            break;
        case cmdCloseDock:
            info.setInfo("Close Bottom Dock", "Hide whatever the bottom dock shows", "View", 0);
            info.setActive(workbench_.regionShowing("bottom"));
            break;
        case cmdSettings:
            info.setInfo("Settings...", "Audio and MIDI, plugins, extensions, appearance, remote control", "App", 0);
            info.addDefaultKeypress(',', cmd);
            break;
        case cmdExtensions:
            info.setInfo("Extensions...", "Install, switch on and off, and remove extensions", "App", 0);
            break;
        case cmdScanPlugins:
            info.setInfo("Scan for Plugins", "Find new and changed plugins", "App", 0);
            info.setActive(!scanning_.load());
            break;
        case cmdAudioSettings:
            info.setInfo("Audio and MIDI Settings...", "Audio interface and MIDI inputs", "App", 0);
            break;
        case cmdShortcuts:
            info.setInfo("Keyboard Shortcuts...", "See and change every command's keys", "App", 0);
            break;
        case cmdCommandPalette:
            info.setInfo("Command Palette...", "Search everything the app can do and run it", "View", 0);
            info.addDefaultKeypress('p', cmd | shift);
            break;
        case cmdGoToStart:
            info.setInfo("Go to Start", "Move the playhead to the start", "Transport", 0);
            info.addDefaultKeypress(K::returnKey, 0);
            info.addDefaultKeypress(K::homeKey, 0);
            break;
        case cmdViewBrowser:
            info.setInfo("Browser", "Audio files and Faust modules to drag onto tracks", "View", 0);
            info.addDefaultKeypress('b', 0);
            info.setTicked(workbench_.isShowing("browser"));
            break;
        case cmdFindMissing:
            info.setInfo("Find Missing Audio...", "Look for audio files this project uses that have moved", "File", 0);
            info.setActive(editable);
            break;
        case cmdCueGo:
            info.setInfo("Go", "Cue list: play the cue that is ready, or go on to the next cue at the end of this one", "Transport", 0);
            info.addDefaultKeypress('g', 0);
            break;
        case cmdViewCues:
            info.setInfo("Cues", "The cue list: markers in play order with follow actions", "View", 0);
            info.addDefaultKeypress('q', 0);
            info.setTicked(workbench_.isShowing("cues"));
            break;
        case cmdViewLoudness:
            info.setInfo("Loudness", "Loudness meter: LUFS, loudness range, true peak and phase of the mix or a group", "View", 0);
            info.addDefaultKeypress('l', cmd | juce::ModifierKeys::shiftModifier);
            info.setTicked(workbench_.isShowing("loudness"));
            break;
        case cmdViewStage:
            info.setInfo("Stage View", "The cue now, the time left and what comes next, in big type", "View", 0);
            info.setTicked(workbench_.isShowing("stage"));
            break;
        case cmdImport:
            info.setInfo("Import Audio...", "Put audio files on the selected track at the playhead (or new tracks)", "File", 0);
            info.addDefaultKeypress('i', cmd);
            info.setActive(editable);
            break;
        case cmdAddMarker:
            info.setInfo("Add Marker", "Put a marker where the playhead is", "Transport", 0);
            info.addDefaultKeypress('m', shift);
            info.setActive(editable);
            break;
        case cmdPrevMarker:
            info.setInfo("Previous Marker", "Jump to the marker before the playhead", "Transport", 0);
            info.addDefaultKeypress(K::leftKey, juce::ModifierKeys::altModifier);
            info.setActive(!session_->markers().empty());
            break;
        case cmdNextMarker:
            info.setInfo("Next Marker", "Jump to the marker after the playhead", "Transport", 0);
            info.addDefaultKeypress(K::rightKey, juce::ModifierKeys::altModifier);
            info.setActive(!session_->markers().empty());
            break;
        case cmdGoToEnd:
            info.setInfo("Go to End", "Move the playhead to where the last clip ends", "Transport", 0);
            info.addDefaultKeypress(K::endKey, 0);
            break;
        case cmdZoomIn:
            info.setInfo("Zoom In", "Zoom in on the timeline, around the playhead", "View", 0);
            info.addDefaultKeypress('=', cmd);
            info.addDefaultKeypress('+', cmd | juce::ModifierKeys::shiftModifier);  // Cmd-+ as typed
            info.addDefaultKeypress(K::numberPadAdd, cmd);
            break;
        case cmdZoomOut:
            info.setInfo("Zoom Out", "Zoom out on the timeline", "View", 0);
            info.addDefaultKeypress('-', cmd);
            info.addDefaultKeypress(K::numberPadSubtract, cmd);
            break;
        case cmdZoomFit:
            info.setInfo("Zoom to Fit", "Show the whole song", "View", 0);
            info.addDefaultKeypress('0', cmd);
            break;
        case cmdGroupTracks:
            info.setInfo("Group Selected Tracks", "Put the selected tracks and groups in a new group", "Track", 0);
            info.addDefaultKeypress('g', cmd);
            info.setActive(editable && arrange_.canGroupSelection());
            break;
        case cmdFoldGroups:
            info.setInfo("Fold All Groups", "Hide the tracks inside every group", "View", 0);
            break;
        case cmdUnfoldGroups:
            info.setInfo("Unfold All Groups", "Show the tracks inside every group", "View", 0);
            break;
        case cmdSplit:
            info.setInfo("Split", "Cut the selected clips at the playhead, or every clip at the edges of the time selection", "Edit", 0);
            info.addDefaultKeypress('e', cmd);
            info.setActive(editable && (arrange_.hasSelectedClip() || arrange_.hasTimeSelection()));
            break;
        case cmdJoin:
            info.setInfo("Join Clips", "Join the selected clips on each track, or what lies in the time selection, into one clip", "Edit", 0);
            info.addDefaultKeypress('j', cmd);
            info.setActive(editable && arrange_.canJoin());
            break;
        case cmdSplitTool:
            info.setInfo("Split Tool", "Clicking a clip cuts it there (hold Alt to cut off the grid)", "Edit", 0);
            info.addDefaultKeypress('c', 0);
            info.setTicked(arrange_.splitTool());
            info.setActive(editable);
            break;
        case cmdQuantize: {
            const bool roll = editor_ == pianoRoll_.get() && editor_ != nullptr && workbench_.isShowing("editor");
            info.setInfo("Quantize", "Pull notes onto the grid: the selected notes in the piano roll, or the selected MIDI clips (snap grid; sixteenths when it is Adaptive)", "Edit", 0);
            info.addDefaultKeypress('u', cmd);
            info.setActive(editable && (roll || arrange_.canQuantize()));
            break;
        }
        case cmdCrossfade:
            info.setInfo("Crossfade", "Crossfade each selected audio clip into the clip that follows it (20 ms; other lengths in the clip's menu)", "Edit", 0);
            info.addDefaultKeypress('x', 0);
            info.setActive(editable && arrange_.canCrossfade());
            break;
        case cmdBounceNew:
            info.setInfo("Bounce Selection to New Track", "Render the time selection or the selected clips to audio on a new track and mute the source", "Edit", 0);
            info.addDefaultKeypress('b', cmd | shift);
            info.setActive(editable && arrange_.canBounce());
            break;
        case cmdBounceSame:
            info.setInfo("Bounce Selection in Place", "Render the time selection or the selected clips to audio on the same track and mute the source", "Edit", 0);
            info.addDefaultKeypress('b', cmd | juce::ModifierKeys::altModifier);
            info.setActive(editable && arrange_.canBounce());
            break;
        case cmdSnap:
            info.setInfo("Snap to Grid", "Clips, notes, the loop and markers snap to the grid (hold Alt to move freely)",
                         "Edit", 0);
            info.addDefaultKeypress('4', cmd);
            info.setTicked(snap::on());
            break;
        case cmdCopy:
            info.setInfo("Copy Clip", "Copy the selected clip", "Edit", 0);
            info.addDefaultKeypress('c', cmd);
            info.setActive(arrange_.hasSelectedClip());
            break;
        case cmdPaste:
            info.setInfo("Paste Clip", "Paste the copied clip at the playhead on the selected track", "Edit", 0);
            info.addDefaultKeypress('v', cmd);
            info.setActive(editable && arrange_.canPaste());
            break;
        case cmdDuplicate:
            info.setInfo("Duplicate Clip", "Put a copy of the selected clip right after it", "Edit", 0);
            info.addDefaultKeypress('d', cmd);
            info.setActive(editable && arrange_.hasSelectedClip());
            break;
        case cmdDelete:
            // The selected tracks and groups when a header was clicked last,
            // else the selected clips.
            if (arrange_.rowsHaveFocus())
                info.setInfo("Delete Tracks", "Delete the selected tracks and groups, with what is inside the groups",
                             "Edit", 0);
            else
                info.setInfo("Delete Clip", "Remove the selected clip", "Edit", 0);
            info.addDefaultKeypress(K::deleteKey, 0);
            info.addDefaultKeypress(K::backspaceKey, 0);
            info.setActive(editable && (arrange_.rowsHaveFocus() ? arrange_.canDeleteSelectedRows()
                                                                 : arrange_.hasSelectedClip()));
            break;
        default:
            break;
    }
}

bool MainComponent::perform(const InvocationInfo& info) {
    auto& s = *session_;
    switch (info.commandID) {
        case cmdNew: newProject(); break;
        case cmdOpen: openProject(); break;
        case cmdSave: saveProject(false); break;
        case cmdSaveAs: saveProject(true); break;
        case cmdExportMix: exportMix(); break;
        case cmdDemoTwoClocks: openDemo(); break;
        case cmdUndo:
            if (!showShown_) s.undo();
            break;
        case cmdRedo:
            if (!showShown_) s.redo();
            break;
        case cmdAddAudio: s.addTrack("audio"); break;
        case cmdAddMidi: s.addTrack("midi"); break;
        case cmdAddDrums: addDrumTrack(); break;
        case cmdAddClick: s.addClickTrack(); break;
        case cmdAddSignal: s.addSignalTrack(""); break;
        case cmdAddClock: {
            const auto id = s.addClock(100.0, 4, 4);
            log("Added clock " + juce::String(id) + ". Pick it in a track's clock menu.");
            break;
        }
        case cmdPlayStop: state_.transport.playing ? s.stop() : s.play(); break;
        case cmdRecord: toggleRecord(); break;
        case cmdLoop: toggleLoop(); break;
        case cmdMetronome: session_->setMetronome(!state_.transport.metronome); break;
        case cmdPunch: togglePunch(); break;
        case cmdTapTempo: {
            // The tempo follows the taps as they come; taps less than a second apart are one undo step.
            if (state_.clocks.empty()) break;
            const double bpm = tapTempo_.tap(juce::Time::getMillisecondCounterHiRes() / 1000.0);
            if (bpm > 0.0) s.setTempo(state_.clocks.front().id, bpm);
            break;
        }
        case cmdCaptureMidi: {
            std::string error;
            const auto made = s.captureMidi({}, error);
            if (made.empty()) log("Capture MIDI: " + juce::String(error));
            break;
        }
        case cmdShowSafe: s.setShowSafe(!s.showSafe()); break;
        case cmdViewMix: showMixer(); break;
        case cmdViewDevices: workbench_.toggleView("devices"); break;
        case cmdInstrumentEditor: openInstrumentEditor({}); break;
        case cmdViewLog: toggleLog(); break;
        case cmdCloseDock: workbench_.closeRegion("bottom"); break;
        case cmdSettings: showSettings(); break;
        case cmdExtensions: showSettings("extensions"); break;
        case cmdScanPlugins:
            scanPlugins();
            showSettings("plugins");
            break;
        case cmdAudioSettings: showSettings("audio"); break;
        case cmdShortcuts: showSettings("shortcuts"); break;
        case cmdCommandPalette: showCommandPalette(); break;
        case cmdGoToStart: s.locateSeconds(0.0); break;
        case cmdAddMarker: arrange_.addMarkerAtPlayhead(); break;
        case cmdViewBrowser: workbench_.toggleView("browser"); break;
        case cmdCueGo: cues_->go(); break;
        case cmdViewCues: workbench_.toggleView("cues"); break;
        case cmdViewLoudness: workbench_.toggleView("loudness"); break;
        case cmdViewStage: workbench_.toggleView("stage"); break;
        case cmdImport: {
            chooser_ = std::make_unique<juce::FileChooser>("Import audio or Faust files", juce::File(),
                                                           Importer::audioPattern() + ";*.dsp");
            chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles |
                                      juce::FileBrowserComponent::canSelectMultipleItems,
                                  [safe = juce::Component::SafePointer<MainComponent>(this)](const juce::FileChooser& fc) {
                                      if (!safe || fc.getResults().isEmpty()) return;
                                      safe->importFiles(fc.getResults(), safe->arrange_.selectedTrack(),
                                                        safe->state_.transport.positionSeconds);
                                  });
            break;
        }
        case cmdFindMissing:
            findMissingAudio(*session_, api_ ? &api_->samples() : nullptr, importFolder(),
                             [this](const juce::String& line) { log(line); }, false);
            break;
        case cmdPrevMarker: arrange_.jumpToMarker(-1); break;
        case cmdNextMarker: arrange_.jumpToMarker(1); break;
        case cmdGoToEnd: s.locateSeconds(arrange_.contentEndSeconds()); break;
        case cmdZoomIn: arrange_.zoomBy(1.4f); break;
        case cmdZoomOut: arrange_.zoomBy(1.0f / 1.4f); break;
        case cmdZoomFit: arrange_.zoomToFit(); break;
        case cmdGroupTracks: arrange_.groupSelection(); break;
        case cmdFoldGroups: arrange_.foldAll(true); break;
        case cmdUnfoldGroups: arrange_.foldAll(false); break;
        case cmdSplit: arrange_.editSelectedClip(ArrangeView::ClipEdit::Split); break;
        case cmdDuplicate: arrange_.editSelectedClip(ArrangeView::ClipEdit::Duplicate); break;
        case cmdJoin: arrange_.editSelectedClip(ArrangeView::ClipEdit::Join); break;
        case cmdSplitTool: arrange_.setSplitTool(!arrange_.splitTool()); break;
        case cmdQuantize: {
            const bool roll = editor_ == pianoRoll_.get() && editor_ != nullptr && workbench_.isShowing("editor");
            // The piano roll takes it when it holds the selection or the keyboard;
            // otherwise the clips selected in the arrangement.
            if (roll && (pianoRoll_->hasSelectedNotes() || pianoRoll_->hasKeyboardFocus(true) || !arrange_.canQuantize()))
                pianoRoll_->quantize();
            else
                arrange_.quantizeSelection();
            break;
        }
        case cmdCrossfade: arrange_.crossfadeSelection(); break;
        case cmdBounceNew: arrange_.bounceSelection(false); break;
        case cmdBounceSame: arrange_.bounceSelection(true); break;
        case cmdCopy: arrange_.copySelectedClip(); break;
        case cmdSnap: snap::setOn(!snap::on()); break;
        case cmdPaste: arrange_.pasteClip(); break;
        case cmdDelete:
            // A text box being typed in keeps its own Delete and Backspace.
            if (info.invocationMethod == InvocationInfo::fromKeyPress && dynamic_cast<juce::TextEditor*>(juce::Component::getCurrentlyFocusedComponent()))
                return false;
            if (arrange_.rowsHaveFocus()) arrange_.deleteSelectedRows();
            else arrange_.editSelectedClip(ArrangeView::ClipEdit::Delete);
            break;
        default: return false;
    }
    return true;
}

juce::String MainComponent::commandStatus() const {
    const auto& t = state_.transport;
    juce::String out;
    out << static_cast<int>(t.playing) << static_cast<int>(t.recording) << static_cast<int>(t.loopEnabled)
        << static_cast<int>(showShown_) << static_cast<int>(workbench_.isShowing("mix"))
        << static_cast<int>(workbench_.isShowing("devices")) << static_cast<int>(workbench_.isShowing("log"))
        << static_cast<int>(workbench_.isShowing("browser"))
        << static_cast<int>(workbench_.regionShowing("bottom"))
        << static_cast<int>(scanning_.load()) << static_cast<int>(session_->canUndo())
        << static_cast<int>(session_->canRedo()) << static_cast<int>(arrange_.hasSelectedClip())
        << static_cast<int>(session_->markers().empty())
        << static_cast<int>(t.metronome) << static_cast<int>(t.punchEnabled) << t.countInBars
        << juce::String(session_->undoLabel()) << "|"
        << juce::String(session_->redoLabel());
    return out;
}

juce::StringArray MainComponent::getMenuBarNames() { return {"File", "Edit", "Track", "Transport", "View"}; }

juce::PopupMenu MainComponent::getMenuForIndex(int index, const juce::String&) {
    return menuNamed(getMenuBarNames()[index]);
}

juce::PopupMenu MainComponent::menuNamed(const juce::String& name) {
    juce::PopupMenu m;
    auto* c = &commands_;
    if (name == "File") {
        m.addCommandItem(c, cmdNew);
        m.addCommandItem(c, cmdOpen);
        juce::PopupMenu recent;
        for (const auto& path : recent_)
            recent.addItem(juce::File(path).getFileNameWithoutExtension(), !showShown_,
                           false, [this, path] { openRecent(juce::File(path)); });
        if (!recent_.isEmpty()) {
            recent.addSeparator();
            recent.addItem("Clear the list", [this] {
                recent_.clear();
                rememberProject({});
            });
        }
        m.addSubMenu("Open Recent", recent, !recent_.isEmpty());
        juce::PopupMenu fromTemplate;
        bool ownHeader = false;
        for (const auto& t : session_->templates()) {
            if (!t.builtin && !ownHeader) {
                fromTemplate.addSeparator();
                ownHeader = true;
            }
            fromTemplate.addItem(juce::String(t.name), !showShown_, false, [this, id = t.id] { newFromTemplate(id); });
        }
        if (!session_->templateFolder().empty()) {
            fromTemplate.addSeparator();
            fromTemplate.addItem("Show Templates Folder", [this] {
                juce::File dir(session_->templateFolder());
                dir.createDirectory();
                dir.revealToUser();
            });
        }
        m.addSubMenu("New from Template", fromTemplate);
        m.addSeparator();
        m.addCommandItem(c, cmdSave);
        m.addCommandItem(c, cmdSaveAs);
        m.addItem("Save as Template...", !session_->templateFolder().empty(), false, [this] { saveAsTemplate(); });
        m.addSeparator();
        m.addCommandItem(c, cmdImport);
        m.addCommandItem(c, cmdFindMissing);
        m.addCommandItem(c, cmdExportMix);
        m.addSeparator();
        m.addCommandItem(c, cmdDemoTwoClocks);
    } else if (name == "Edit") {
        m.addCommandItem(c, cmdUndo);
        m.addCommandItem(c, cmdRedo);
        m.addSubMenu("Undo History", historyMenu());
        m.addSeparator();
        m.addCommandItem(c, cmdSplit);
        m.addCommandItem(c, cmdJoin);
        m.addCommandItem(c, cmdSplitTool);
        m.addCommandItem(c, cmdSnap);
        m.addCommandItem(c, cmdCopy);
        m.addCommandItem(c, cmdPaste);
        m.addCommandItem(c, cmdDuplicate);
        m.addCommandItem(c, cmdDelete);
        m.addCommandItem(c, cmdQuantize);
        m.addCommandItem(c, cmdCrossfade);
        {
            // The whole song in another key: keys, chords and the notes of every track that plays pitches.
            juce::PopupMenu key;
            const std::pair<int, const char*> moves[] = {{1, "Up a semitone"},  {-1, "Down a semitone"}, {2, "Up a whole tone"}, {-2, "Down a whole tone"},
                                                         {5, "Up a fourth"},    {-5, "Down a fourth"},   {12, "Up an octave"},   {-12, "Down an octave"}};
            for (const auto& [steps, label] : moves)
                key.addItem(label, !showShown_, false, [this, steps = steps] {
                    std::string error;
                    if (session_->transposeSong(steps, {}, error) < 0) log("Transpose: " + juce::String(error));
                });
            m.addSubMenu("Transpose the Song", key);
            juce::PopupMenu loose;
            const struct {
                const char* label;
                double timing;
                float velocity;
            } amounts[] = {{"A little", 0.01, 0.05f}, {"More", 0.025, 0.1f}, {"Only the velocities", 0.0, 0.08f}};
            for (const auto& amount : amounts)
                loose.addItem(amount.label, !showShown_, false, [this, amount] {
                    std::string error;
                    int notes = 0;
                    const auto seed = static_cast<uint32_t>(juce::Random::getSystemRandom().nextInt());
                    const int clips = session_->humanizeSong(amount.timing, amount.velocity, seed, {}, notes, error);
                    if (clips < 0) log("Humanize: " + juce::String(error));
                    else if (clips == 0) log("Humanize: no notes to loosen");
                    else log("Humanize: " + juce::String(notes) + " notes in " + juce::String(clips) + " clips");
                });
            m.addSubMenu("Humanize the Song", loose);
            juce::PopupMenu swings;
            const struct {
                const char* label;
                double swing, grid;
            } feels[] = {{"Straight", 0.0, 0.5},
                         {"Eighths, a light swing", 0.17, 0.5},
                         {"Eighths, triplet swing", 1.0 / 3.0, 0.5},
                         {"Eighths, a hard shuffle", 0.5, 0.5},
                         {"Sixteenths, a touch", 0.1, 0.25},
                         {"Sixteenths, drum machine swing", 0.2, 0.25},
                         {"Sixteenths, triplet swing", 1.0 / 3.0, 0.25}};
            for (const auto& feel : feels) {
                if (feel.swing > 0.0 && (feel.swing == 0.17 || feel.swing == 0.1)) swings.addSeparator();
                swings.addItem(feel.label, !showShown_, false, [this, feel] {
                    std::string error;
                    const int tracks = session_->swingSong(feel.swing, feel.grid, {}, error);
                    if (tracks < 0) log("Swing: " + juce::String(error));
                    else if (tracks == 0) log("Swing: every track plays that way already");
                    else log("Swing: " + juce::String(tracks) + (tracks == 1 ? " track changed" : " tracks changed"));
                });
            }
            m.addSubMenu("Swing the Song", swings);
        }
        m.addSeparator();
        m.addCommandItem(c, cmdBounceNew);
        m.addCommandItem(c, cmdBounceSame);
    } else if (name == "Track") {
        m.addCommandItem(c, cmdAddAudio);
        m.addCommandItem(c, cmdAddMidi);
        m.addCommandItem(c, cmdAddDrums);
        m.addCommandItem(c, cmdAddClick);
        m.addCommandItem(c, cmdAddSignal);
        m.addSeparator();
        m.addCommandItem(c, cmdAddClock);
        m.addSeparator();
        m.addCommandItem(c, cmdGroupTracks);
        m.addSeparator();
        m.addItem("More track types and clocks...", !showShown_, false, [this] { showAddMenu(); });
        m.addItem("Manage track types...", [this] { showSettings("extensions:tracks"); });
    } else if (name == "Transport") {
        m.addCommandItem(c, cmdPlayStop);
        m.addCommandItem(c, cmdRecord);
        m.addCommandItem(c, cmdLoop);
        m.addSeparator();
        m.addCommandItem(c, cmdMetronome);
        m.addCommandItem(c, cmdTapTempo);
        {
            juce::PopupMenu count;
            const int bars = state_.transport.countInBars;
            for (int n : {0, 1, 2, 4})
                count.addItem(n == 0 ? juce::String("Off") : n == 1 ? juce::String("1 bar") : juce::String(n) + " bars", true,
                              bars == n, [this, n] { session_->setCountIn(n); });
            m.addSubMenu("Count-In Before Recording", count);
        }
        {
            juce::PopupMenu click = clickMenu();
            for (juce::PopupMenu::MenuItemIterator it(click); it.next();) m.addItem(it.getItem());
        }
        m.addCommandItem(c, cmdPunch);
        m.addCommandItem(c, cmdCaptureMidi);
        m.addSeparator();
        m.addCommandItem(c, cmdGoToStart);
        m.addCommandItem(c, cmdGoToEnd);
        m.addSeparator();
        m.addCommandItem(c, cmdAddMarker);
        m.addCommandItem(c, cmdPrevMarker);
        m.addCommandItem(c, cmdNextMarker);
        m.addSeparator();
        m.addCommandItem(c, cmdCueGo);
        m.addCommandItem(c, cmdShowSafe);
        m.addSeparator();
        m.addItem("Sync (Link, MIDI clock)...", [this] { sync_->showMenu(syncButton_); });
    } else if (name == "View") {
        m.addCommandItem(c, cmdCommandPalette);
        m.addSeparator();
        m.addCommandItem(c, cmdViewMix);
        m.addCommandItem(c, cmdViewDevices);
        m.addCommandItem(c, cmdInstrumentEditor);
        m.addCommandItem(c, cmdViewBrowser);
        m.addCommandItem(c, cmdViewCues);
        m.addCommandItem(c, cmdViewLoudness);
        m.addCommandItem(c, cmdViewStage);
        m.addCommandItem(c, cmdCloseDock);
        m.addSeparator();
        m.addCommandItem(c, cmdZoomIn);
        m.addCommandItem(c, cmdZoomOut);
        m.addCommandItem(c, cmdZoomFit);
        m.addCommandItem(c, cmdFoldGroups);
        m.addCommandItem(c, cmdUnfoldGroups);
        m.addSeparator();
        m.addCommandItem(c, cmdViewLog);
        m.addSubMenu("Panels", viewsMenu());
        m.addSubMenu("Layouts", layoutsMenu());
        m.addSeparator();
        m.addCommandItem(c, cmdExtensions);
        m.addCommandItem(c, cmdScanPlugins);
        m.addCommandItem(c, cmdAudioSettings);
        m.addCommandItem(c, cmdShortcuts);
#if !JUCE_MAC
        m.addCommandItem(c, cmdSettings);
#endif
    }
    return m;
}

}  // namespace signalbox::app
