// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "SettingsWindow.h"

#include <nlohmann/json.hpp>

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
    }
    void resized() override {
        auto r = body();
        tone_.setBounds(r.removeFromBottom(28).removeFromLeft(220));
        selector_->setBounds(r);
    }

private:
    SettingsHost& host_;
    std::unique_ptr<juce::AudioDeviceSelectorComponent> selector_;
    juce::ToggleButton tone_{"Play a test tone"};
};

// ------------------------------------------------------------------ plugins

class PluginsPage final : public Page, private juce::ListBoxModel, private juce::Timer {
public:
    explicit PluginsPage(SettingsHost& host)
        : Page("Plugins", "Audio Units and VST3 plugins. Each is checked in its own helper process, so a plugin that "
                          "crashes cannot take Signalbox down. Later scans only look at new or changed plugins."),
          host_(host) {
        scan_.onClick = [this] {
            if (host_.scanPlugins) host_.scanPlugins();
        };
        addAndMakeVisible(scan_);
        addAndMakeVisible(status_);
        status_.setColour(juce::Label::textColourId, T().textDim);
        list_.setModel(this);
        list_.setRowHeight(24);
        addAndMakeVisible(list_);
        refresh();
        startTimerHz(4);
    }
    ~PluginsPage() override { list_.setModel(nullptr); }

    void resized() override {
        auto r = body();
        auto top = r.removeFromTop(30);
        scan_.setBounds(top.removeFromLeft(140).reduced(0, 2));
        top.removeFromLeft(10);
        status_.setBounds(top);
        r.removeFromTop(6);
        list_.setBounds(r);
    }

private:
    int getNumRows() override { return static_cast<int>(types_.size()); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool) override {
        if (row < 0 || row >= static_cast<int>(types_.size())) return;
        const auto& d = types_[static_cast<size_t>(row)];
        g.fillAll(row % 2 ? T().panel : T().panelAlt);
        g.setColour(T().text);
        g.setFont(T().font(T().fontSize));
        g.drawText(d.name, 8, 0, w / 2 - 8, h, juce::Justification::centredLeft, true);
        g.setColour(T().textDim);
        g.drawText(d.manufacturerName, w / 2, 0, w / 4, h, juce::Justification::centredLeft, true);
        g.drawText(d.pluginFormatName + (d.isInstrument ? "  instrument" : "  effect"), w * 3 / 4, 0, w / 4 - 8, h,
                   juce::Justification::centredRight, true);
    }

    void refresh() {
        const bool scanning = host_.isScanning && host_.isScanning();
        scan_.setEnabled(!scanning);
        scan_.setButtonText(scanning ? "Scanning..." : "Scan for plugins");
        const auto types = host_.scanner->list().getTypes();
        juce::String status = host_.scanStatus ? host_.scanStatus() : juce::String();
        if (status.isEmpty()) status = juce::String(types.size()) + " plugins found so far.";
        status_.setText(status, juce::dontSendNotification);
        if (types.size() != static_cast<int>(types_.size())) {
            types_.assign(types.begin(), types.end());
            std::sort(types_.begin(), types_.end(), [](const auto& a, const auto& b) {
                return a.name.compareIgnoreCase(b.name) < 0;
            });
            list_.updateContent();
            list_.repaint();
        }
    }
    void timerCallback() override { refresh(); }

    SettingsHost& host_;
    juce::TextButton scan_{"Scan for plugins"};
    juce::Label status_;
    juce::ListBox list_;
    std::vector<juce::PluginDescription> types_;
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
            text << "API docs: " << juce::String(host_.api->localLink()) << "docs/\n";
            text << "Connections now: " << host_.api->connectionCount() << "\n\n";
            if (host_.api->allowRemote()) {
                const auto links = host_.api->pairingLinks();
                if (links.empty()) text << "Other devices are allowed, but this computer has no network address right now.\n";
                for (const auto& l : links) text << "Open on your phone (same Wi-Fi): " << juce::String(l) << "\n";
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

// A page that wraps a component made elsewhere (the extension browser).
class WrapperPage final : public Page {
public:
    WrapperPage(juce::String title, juce::String blurb, std::unique_ptr<juce::Component> inner)
        : Page(std::move(title), std::move(blurb)), inner_(std::move(inner)) {
        if (inner_) addAndMakeVisible(*inner_);
    }
    void resized() override {
        if (inner_) inner_->setBounds(body());
    }

private:
    std::unique_ptr<juce::Component> inner_;
};

struct PageInfo {
    const char* id;
    const char* name;
};
const PageInfo kPages[] = {{"audio", "Audio & MIDI"},     {"plugins", "Plugins"}, {"extensions", "Extensions"},
                           {"appearance", "Appearance"}, {"remote", "Remote control"}};

}  // namespace

// ------------------------------------------------------------------ window content

class SettingsWindow::Content final : public juce::Component {
public:
    explicit Content(SettingsHost host) : host_(std::move(host)) {
        for (const auto& p : kPages) {
            auto* b = tabs_.add(new juce::TextButton(p.name));
            b->setRadioGroupId(9001);
            b->setClickingTogglesState(false);
            b->setWantsKeyboardFocus(false);
            const juce::String id = p.id;
            b->onClick = [this, id] { show(id); };
            addAndMakeVisible(b);
        }
        setSize(860, 600);
    }

    void show(const juce::String& id) {
        int index = 0;
        for (int i = 0; i < static_cast<int>(std::size(kPages)); ++i)
            if (id == kPages[i].id) index = i;
        const juce::String chosen = kPages[index].id;
        if (chosen == current_ && page_) return;
        current_ = chosen;
        for (int i = 0; i < tabs_.size(); ++i) tabs_[i]->setToggleState(i == index, juce::dontSendNotification);
        page_.reset();
        if (chosen == "audio") page_ = std::make_unique<AudioPage>(host_);
        else if (chosen == "plugins") page_ = std::make_unique<PluginsPage>(host_);
        else if (chosen == "appearance") page_ = std::make_unique<AppearancePage>(host_);
        else if (chosen == "remote") page_ = std::make_unique<RemotePage>(host_);
        else
            page_ = std::make_unique<WrapperPage>(
                "", "",
                host_.makeExtensionBrowser ? host_.makeExtensionBrowser() : std::unique_ptr<juce::Component>());
        addAndMakeVisible(*page_);
        resized();
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(T().window);
        g.setColour(T().panel);
        g.fillRect(getLocalBounds().removeFromLeft(kSidebar));
        g.setColour(T().border);
        g.drawVerticalLine(kSidebar, 0.0f, static_cast<float>(getHeight()));
    }

    void resized() override {
        auto r = getLocalBounds();
        auto side = r.removeFromLeft(kSidebar).reduced(8, 12);
        for (auto* b : tabs_) {
            b->setBounds(side.removeFromTop(30));
            side.removeFromTop(4);
        }
        if (page_) page_->setBounds(r.reduced(18, 14));
    }

    void lookAndFeelChanged() override {
        for (auto* b : tabs_) setRole(*b, "accent");
        repaint();
    }

private:
    static constexpr int kSidebar = 170;
    SettingsHost host_;
    juce::OwnedArray<juce::TextButton> tabs_;
    std::unique_ptr<juce::Component> page_;
    juce::String current_;
};

SettingsWindow::SettingsWindow(SettingsHost host)
    : DocumentWindow("Settings", Theme::current().window, DocumentWindow::closeButton) {
    setUsingNativeTitleBar(true);
    content_ = new Content(std::move(host));
    setContentOwned(content_, true);
    setResizable(true, false);
    setResizeLimits(640, 420, 1600, 1200);
    centreWithSize(getWidth(), getHeight());
    content_->lookAndFeelChanged();
}

SettingsWindow::~SettingsWindow() = default;

void SettingsWindow::showPage(const juce::String& id) {
    content_->show(id);
    setVisible(true);
    toFront(true);
}

void SettingsWindow::closeButtonPressed() { setVisible(false); }

bool SettingsWindow::keyPressed(const juce::KeyPress& key) {
    if (key == juce::KeyPress::escapeKey || key == juce::KeyPress('w', juce::ModifierKeys::commandModifier, 0)) {
        setVisible(false);
        return true;
    }
    return DocumentWindow::keyPressed(key);
}

}  // namespace signalbox::app
