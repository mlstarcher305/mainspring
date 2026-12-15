// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "SettingsPanel.h"

#include "ExportPanel.h"

#include <nlohmann/json.hpp>

#include "ExtensionManager.h"
#include "PluginSettingsPage.h"
#include "Theme.h"

namespace signalbox::app {

namespace {

const Theme& T() { return Theme::current(); }

// A page title and a line of explanation above the page's controls.
class Page : public juce::Component {
public:
    Page(juce::String title, juce::String blurb) : title_(std::move(title)), blurb_(std::move(blurb)) {}
    void paint(juce::Graphics& g) override {
        if (title_.isEmpty()) return;  // the content brings its own heading
        g.setColour(T().text);
        g.setFont(T().font(T().titleFontSize + 3.0f, true));
        g.drawText(title_, 0, 0, getWidth(), 26, juce::Justification::centredLeft);
        g.setColour(T().textDim);
        g.setFont(T().font(T().fontSize));
        g.drawFittedText(blurb_, 0, 28, getWidth(), 34, juce::Justification::topLeft, 2);
    }
    // The area under the title and blurb.
    juce::Rectangle<int> body() const {
        if (title_.isEmpty()) return getLocalBounds();
        return getLocalBounds().withTrimmedTop(blurb_.isEmpty() ? 34 : 66);
    }

private:
    juce::String title_, blurb_;
};

// ------------------------------------------------------------------ audio and MIDI

class AudioPage final : public Page {
public:
    explicit AudioPage(SettingsHost& host)
        : Page("Audio & MIDI", "The audio interface, its inputs and outputs, and the MIDI inputs Signalbox listens to."),
          host_(host) {
        selector_ = std::make_unique<juce::AudioDeviceSelectorComponent>(*host.devices, 0, 16, 0, 2, true, false, true, false);
        addAndMakeVisible(*selector_);
        tone_.setTooltip("A quiet sine wave on the outputs, to check that sound comes out");
        tone_.setToggleState(host_.testTone && host_.testTone(), juce::dontSendNotification);
        tone_.onClick = [this] {
            if (host_.setTestTone) host_.setTestTone(tone_.getToggleState());
        };
        addAndMakeVisible(tone_);
        // The format File > Export Mix starts with.
        const auto prefs = loadExportPrefs();
        int id = 1;
        for (const auto& f : exportFormats()) {
            exportFormat_.addItem(f.label, id);
            if (prefs.format == f.id) exportFormat_.setSelectedId(id, juce::dontSendNotification);
            ++id;
        }
        exportFormat_.setTooltip("The format File > Export Mix starts with");
        exportFormat_.onChange = [this] {
            const auto& formats = exportFormats();
            const int i = exportFormat_.getSelectedId() - 1;
            if (i < 0 || i >= static_cast<int>(formats.size())) return;
            auto p = loadExportPrefs();
            p.format = formats[static_cast<size_t>(i)].id;
            saveExportPrefs(p);
        };
        addAndMakeVisible(exportFormat_);
        exportLabel_.setText("Export format", juce::dontSendNotification);
        addAndMakeVisible(exportLabel_);
    }
    void resized() override {
        auto r = body();
        auto bottom = r.removeFromBottom(28);
        tone_.setBounds(bottom.removeFromLeft(220));
        exportFormat_.setBounds(bottom.removeFromRight(170).reduced(0, 2));
        exportLabel_.setBounds(bottom.removeFromRight(100));
        selector_->setBounds(r);
    }

private:
    SettingsHost& host_;
    std::unique_ptr<juce::AudioDeviceSelectorComponent> selector_;
    juce::ToggleButton tone_{"Play a test tone"};
    juce::ComboBox exportFormat_;
    juce::Label exportLabel_;
};

// ------------------------------------------------------------------ appearance

class AppearancePage final : public Page, private juce::ListBoxModel, private juce::Timer {
public:
    explicit AppearancePage(SettingsHost& host)
        : Page("Appearance", "Themes restyle every view. Theme files in ~/.signalbox/themes are reloaded as you save "
                             "them; extensions can ship themes too."),
          host_(host) {
        list_.setModel(this);
        list_.setRowHeight(28);
        addAndMakeVisible(list_);
        folder_.onClick = [] {
            const auto dir = juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".signalbox/themes");
            dir.createDirectory();
            dir.revealToUser();
        };
        copy_.setTooltip("Writes the theme in use to a file with every token spelled out, ready to edit");
        copy_.onClick = [this] { newThemeFromCurrent(); };
        addAndMakeVisible(folder_);
        addAndMakeVisible(copy_);
        refresh();
        startTimer(1000);  // theme files can change on disk
    }
    ~AppearancePage() override { list_.setModel(nullptr); }

    void resized() override {
        auto r = body();
        auto bottom = r.removeFromBottom(30);
        folder_.setBounds(bottom.removeFromLeft(170).reduced(0, 2));
        bottom.removeFromLeft(8);
        copy_.setBounds(bottom.removeFromLeft(200).reduced(0, 2));
        r.removeFromBottom(8);
        list_.setBounds(r);
    }

private:
    int getNumRows() override { return static_cast<int>(themes_.size()); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool) override {
        if (row < 0 || row >= static_cast<int>(themes_.size())) return;
        const auto& th = themes_[static_cast<size_t>(row)];
        const bool active = th.value("active", false);
        g.fillAll(active ? T().accent.withAlpha(0.25f) : row % 2 ? T().panel : T().panelAlt);
        g.setColour(T().text);
        g.setFont(T().font(T().fontSize, active));
        juce::String name = th.value("name", th.value("id", std::string()));
        const auto source = th.value("source", std::string());
        if (source.rfind("extension:", 0) == 0) name << "  (" << source.substr(10) << ")";
        g.drawText(name, 10, 0, w - 120, h, juce::Justification::centredLeft, true);
        g.setColour(th.contains("error") ? T().error : T().textDim);
        g.drawText(th.contains("error") ? juce::String(th["error"].get<std::string>()) : active ? juce::String("in use") : juce::String(),
                   w - 260, 0, 250, h, juce::Justification::centredRight, true);
    }
    void listBoxItemClicked(int row, const juce::MouseEvent&) override {
        if (!host_.api || row < 0 || row >= static_cast<int>(themes_.size())) return;
        const auto& th = themes_[static_cast<size_t>(row)];
        if (th.contains("error")) return;
        try {
            host_.api->themes().setActive(th["id"].get<std::string>());
        } catch (const std::exception& e) {
            if (host_.log) host_.log("Can't use that theme: " + juce::String(e.what()));
        }
        refresh();
    }

    void refresh() {
        if (!host_.api) return;
        auto list = host_.api->themes().list();
        std::vector<nlohmann::json> next(list.begin(), list.end());
        if (next != themes_) {
            themes_ = std::move(next);
            list_.updateContent();
            list_.repaint();
        }
    }
    void timerCallback() override { refresh(); }

    void newThemeFromCurrent() {
        if (!host_.api) return;
        auto& themes = host_.api->themes();
        const auto dir = juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".signalbox/themes");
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
            if (host_.log) host_.log("Saved " + f.getFullPathName() + ". Edit it and save: Signalbox redraws within a second.");
            f.revealToUser();
        } catch (const std::exception& e) {
            if (host_.log) host_.log("Can't save the theme: " + juce::String(e.what()));
        }
        refresh();
    }

    SettingsHost& host_;
    juce::ListBox list_;
    std::vector<nlohmann::json> themes_;
    juce::TextButton folder_{"Open themes folder"}, copy_{"New theme from this one"};
};

// ------------------------------------------------------------------ remote control

class RemotePage final : public Page, private juce::Timer {
public:
    explicit RemotePage(SettingsHost& host)
        : Page("Remote control", "The public API (WebSocket and OSC) that phones, web pages, scripts, MCP clients and "
                                 "extensions use. This computer can always reach it."),
          host_(host) {
        allow_.setTooltip("Let phones and other devices on this network control Signalbox. They need the pairing "
                          "link below (it carries a secret token).");
        allow_.onClick = [this] {
            if (host_.setAllowRemote) host_.setAllowRemote(allow_.getToggleState());
            refresh();
        };
        addAndMakeVisible(allow_);
        info_.setMultiLine(true);
        info_.setReadOnly(true);
        info_.setScrollbarsShown(true);
        info_.setCaretVisible(false);
        addAndMakeVisible(info_);
        refresh();
        startTimer(1000);
    }
    void resized() override {
        auto r = body();
        allow_.setBounds(r.removeFromTop(28).removeFromLeft(360));
        r.removeFromTop(8);
        info_.setBounds(r);
    }

private:
    void refresh() {
        juce::String text;
        if (!host_.api || !host_.api->running()) {
            text = "The API is not running. The log says why.";
        } else {
            allow_.setToggleState(host_.api->allowRemote(), juce::dontSendNotification);
            text << "On this computer: " << juce::String(host_.api->localLink()) << "\n";
            text << "Control surface (mix, cues, loopers): " << juce::String(host_.api->localLink()) << "surface/\n";
            text << "API docs: " << juce::String(host_.api->localLink()) << "docs/\n";
            text << "Connections now: " << host_.api->connectionCount() << "\n\n";
            if (host_.api->allowRemote()) {
                const auto links = host_.api->pairingLinks();
                if (links.empty()) text << "Other devices are allowed, but this computer has no network address right now.\n";
                for (const auto& l : links) {
                    text << "Open on your phone (same Wi-Fi): " << juce::String(l) << "\n";
                    text << "Control surface for a tablet: " << juce::String(l).replace("/?token=", "/surface/?token=") << "\n";
                }
                text << "\nOSC from other devices: send /signalbox/pair " << juce::String(host_.api->token())
                     << " to UDP port " << host_.api->oscPort() << " once.\n";
            } else {
                text << "Other devices can't connect. Switch it on above to get a pairing link for your phone.\n";
            }
        }
        if (text != info_.getText()) info_.setText(text, false);
        info_.applyFontToAllText(T().mono(T().fontSize));
    }
    void timerCallback() override { refresh(); }

    SettingsHost& host_;
    juce::ToggleButton allow_{"Allow other devices on this network"};
    juce::TextEditor info_;
};

// ------------------------------------------------------------------ shortcuts

// Every command in the menus with its keys, grouped like the menus. Click a
// key to change or remove it, + to add one. Changes save themselves
// (~/.signalbox/shortcuts.xml, only what differs from the defaults).
class ShortcutsPage final : public Page {
public:
    explicit ShortcutsPage(SettingsHost& host)
        : Page("Shortcuts", "Every command and its keys. Changes are kept for next time."),
          host_(host) {
        if (host_.commands) {
            editor_ = std::make_unique<juce::KeyMappingEditorComponent>(*host_.commands->getKeyMappings(), true);
            editor_->setColours(T().window, T().text);
            addAndMakeVisible(*editor_);
        }
    }
    void resized() override {
        if (editor_) editor_->setBounds(body());
    }

private:
    SettingsHost& host_;
    std::unique_ptr<juce::KeyMappingEditorComponent> editor_;
};

// A page that wraps a component made elsewhere (the extension manager).
class WrapperPage final : public Page {
public:
    WrapperPage(juce::String title, juce::String blurb, std::unique_ptr<juce::Component> inner)
        : Page(std::move(title), std::move(blurb)), inner_(std::move(inner)) {
        if (inner_) addAndMakeVisible(*inner_);
    }
    void resized() override {
        if (inner_) inner_->setBounds(body());
    }
    juce::Component* inner() const { return inner_.get(); }

private:
    std::unique_ptr<juce::Component> inner_;
};

struct PageInfo {
    const char* id;
    const char* name;
};
const PageInfo kPages[] = {{"audio", "Audio & MIDI"},     {"plugins", "Plugins"}, {"extensions", "Extensions"},
                           {"appearance", "Appearance"}, {"shortcuts", "Shortcuts"}, {"remote", "Remote control"}};

}  // namespace

// ------------------------------------------------------------------ the panel

SettingsPanel::SettingsPanel(SettingsHost host) : host_(std::move(host)) {
    for (const auto& p : kPages) {
        auto* b = tabs_.add(new juce::TextButton(p.name));
        b->setRadioGroupId(9001);
        b->setClickingTogglesState(false);
        b->setWantsKeyboardFocus(false);
        const juce::String id = p.id;
        b->onClick = [this, id] { showPage(id); };
        addAndMakeVisible(b);
    }
    setSize(kWidth, kHeight);
    lookAndFeelChanged();
}

SettingsPanel::~SettingsPanel() = default;

void SettingsPanel::showPage(const juce::String& idAndGroup) {
    juce::String id = idAndGroup.upToFirstOccurrenceOf(":", false, false);
    juce::String group = idAndGroup.fromFirstOccurrenceOf(":", false, false);
    // Signalbox's own instruments and effects moved from Extensions to Plugins.
    if (id == "extensions" && group == "sounds") {
        id = "plugins";
        group = "signalbox";
    }
    int index = 0;
    for (int i = 0; i < static_cast<int>(std::size(kPages)); ++i)
        if (id == kPages[i].id) index = i;
    const juce::String chosen = kPages[index].id;
    auto showGroup = [this, &group] {
        if (group.isEmpty()) return;
        if (auto* w = dynamic_cast<WrapperPage*>(page_.get())) {
            if (auto* m = dynamic_cast<ExtensionManager*>(w->inner())) m->setFilter(group);
            if (auto* p = dynamic_cast<PluginSettingsPage*>(w->inner())) p->showSection(group);
        }
    };
    if (chosen == current_ && page_) {
        showGroup();
        return;
    }
    current_ = chosen;
    for (int i = 0; i < tabs_.size(); ++i) tabs_[i]->setToggleState(i == index, juce::dontSendNotification);
    page_.reset();
    if (chosen == "audio") page_ = std::make_unique<AudioPage>(host_);
    else if (chosen == "plugins")
        page_ = std::make_unique<WrapperPage>("", "", std::make_unique<PluginSettingsPage>(host_));
    else if (chosen == "appearance") page_ = std::make_unique<AppearancePage>(host_);
    else if (chosen == "remote") page_ = std::make_unique<RemotePage>(host_);
    else if (chosen == "shortcuts") page_ = std::make_unique<ShortcutsPage>(host_);
    else
        page_ = std::make_unique<WrapperPage>(
            "", "", host_.makeExtensionManager ? host_.makeExtensionManager() : std::unique_ptr<juce::Component>());
    addAndMakeVisible(*page_);
    resized();
    showGroup();
}

void SettingsPanel::paint(juce::Graphics& g) {
    g.fillAll(T().window);
    g.setColour(T().panel);
    g.fillRect(getLocalBounds().removeFromLeft(kSidebar));
    g.setColour(T().border);
    g.drawVerticalLine(kSidebar, 0.0f, static_cast<float>(getHeight()));
}

void SettingsPanel::resized() {
    auto r = getLocalBounds();
    auto side = r.removeFromLeft(kSidebar).reduced(8, 12);
    for (auto* b : tabs_) {
        b->setBounds(side.removeFromTop(30));
        side.removeFromTop(4);
    }
    if (page_) page_->setBounds(r.reduced(18, 14));
}

void SettingsPanel::lookAndFeelChanged() {
    for (auto* b : tabs_) setRole(*b, "accent");
    repaint();
}

}  // namespace signalbox::app
