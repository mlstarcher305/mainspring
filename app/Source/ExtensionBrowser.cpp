// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ExtensionBrowser.h"

#include <algorithm>
#include <ctime>

#include "Theme.h"
#include "signalbox/api/Api.h"
#include "signalbox/api/ExtensionHost.h"

namespace signalbox::app {

using json = nlohmann::json;

namespace {

const Theme& T() { return Theme::current(); }

constexpr int kRowHeight = 74;
constexpr int kSectionHeight = 28;

juce::String str(const json& j, const char* key) {
    return juce::String::fromUTF8(j.value(key, std::string()).c_str());
}

juce::String permissionList(const json& permissions) {
    juce::StringArray names;
    for (const auto& p : permissions) names.add(juce::String(p.get<std::string>()));
    return names.isEmpty() ? juce::String("no permissions") : names.joinIntoString(", ");
}

juce::Colour stateColour(const std::string& state) {
    if (state == "running") return T().meterLow;
    if (state == "crashed") return T().record;
    if (state == "waiting" || state == "starting") return T().solo;
    return T().textDim;
}

class SectionHeader final : public juce::Component {
public:
    explicit SectionHeader(juce::String text) : text_(std::move(text)) {}
    void paint(juce::Graphics& g) override {
        g.setColour(T().textDim);
        g.setFont(T().font(T().smallFontSize, true));
        g.drawText(text_.toUpperCase(), getLocalBounds().reduced(12, 0), juce::Justification::bottomLeft);
    }

private:
    juce::String text_;
};

}  // namespace

juce::String ExtensionBrowser::describePermission(const std::string& p) {
    if (p == "transport") return "start, stop and move the transport";
    if (p == "clocks") return "read and change clocks (tempo, meter, links)";
    if (p == "tracks") return "add, change and remove tracks";
    if (p == "clips") return "add, edit and remove clips";
    if (p == "slots") return "load instruments and effects, including code";
    if (p == "project") return "open, save and start projects";
    if (p == "extensions") return "install, switch and remove other extensions";
    if (p == "mixer") return "change the mix: levels, sends, buses, automation";
    if (p == "export") return "render the mix and stems to files";
    if (p == "signals") return "send signals to devices (lights, OSC, serial) and define signal tracks";
    if (p == "show") return "turn show-safe mode on and off and preload the next song";
    if (p == "theme") return "switch and save themes";
    if (p == "sync") return "change sync (MIDI clock, Link)";
    return juce::String(p);
}

// ------------------------------------------------------------------ Row

// One extension: installed (with its controls) or an example (with Install).
class ExtensionBrowser::Row final : public juce::Component {
public:
    Row(ExtensionBrowser& owner, json ext, const Example* example)
        : owner_(owner), ext_(std::move(ext)), example_(example ? std::make_unique<Example>(*example) : nullptr) {
        const json& m = example_ ? example_->manifest : ext_;
        id_ = m.value("id", std::string());
        name_.setText(str(m, "name") + "  " + str(m, "version"), juce::dontSendNotification);
        name_.setFont(T().font(T().fontSize + 1.0f, true));
        name_.setInterceptsMouseClicks(false, false);
        description_.setText(str(m, "description"), juce::dontSendNotification);
        description_.setFont(T().font(T().smallFontSize));
        description_.setColour(juce::Label::textColourId, T().textDim);
        description_.setInterceptsMouseClicks(false, false);
        description_.setMinimumHorizontalScale(0.8f);
        permissions_.setText("May: " + permissionList(m.value("permissions", json::array())),
                             juce::dontSendNotification);
        permissions_.setFont(T().font(T().smallFontSize));
        permissions_.setColour(juce::Label::textColourId, T().textDim);
        permissions_.setInterceptsMouseClicks(false, false);
        juce::StringArray tips;
        for (const auto& p : m.value("permissions", json::array())) tips.add(describePermission(p.get<std::string>()));
        permissions_.setTooltip(tips.joinIntoString("\n"));
        for (auto* c : {&name_, &description_, &permissions_, &state_}) addAndMakeVisible(c);

        if (example_) {
            primary_.setButtonText("Install");
            primary_.onClick = [this] { owner_.installExample(*example_); };
            addAndMakeVisible(primary_);
            return;
        }
        const bool enabled = ext_.value("enabled", false);
        const std::string state = ext_.value("state", std::string());
        juce::String stateText = juce::String(state);
        if (!enabled) stateText = "off";
        if (const auto error = str(ext_, "error"); error.isNotEmpty()) stateText << ": " << error;
        state_.setText(stateText, juce::dontSendNotification);
        state_.setFont(T().font(T().smallFontSize, true));
        state_.setColour(juce::Label::textColourId, enabled ? stateColour(state) : T().textDim);
        state_.setInterceptsMouseClicks(false, false);
        state_.setMinimumHorizontalScale(0.7f);

        enabled_.setButtonText("On");
        enabled_.setToggleState(enabled, juce::dontSendNotification);
        enabled_.setTooltip(enabled ? "Turn this extension off" : "Turn this extension on");
        enabled_.onClick = [this] {
            owner_.tryCall("extensions.setEnabled", {{"extension", id_}, {"enabled", enabled_.getToggleState()}});
        };
        primary_.setButtonText("Panel");
        primary_.setTooltip(ext_.value("views", json::array()).empty() ? "Open the extension's panel in your browser"
                                                                        : "Show the extension's panel in the window");
        primary_.setEnabled(!str(ext_, "panel").isEmpty() && enabled);
        primary_.onClick = [this] { owner_.openPanel(ext_); };
        restart_.onClick = [this] { owner_.tryCall("extensions.restart", {{"extension", id_}}); };
        remove_.onClick = [this] { owner_.remove(ext_); };
        for (juce::Component* c : std::initializer_list<juce::Component*>{&enabled_, &primary_, &restart_, &remove_}) addAndMakeVisible(c);
    }

    const std::string& id() const { return id_; }

    void resized() override {
        auto r = getLocalBounds().reduced(12, 8);
        auto buttons = r.removeFromRight(example_ ? 90 : 290);
        if (example_) {
            primary_.setBounds(buttons.removeFromTop(26).removeFromRight(90));
        } else {
            auto top = buttons.removeFromTop(26);
            remove_.setBounds(top.removeFromRight(70));
            top.removeFromRight(6);
            restart_.setBounds(top.removeFromRight(70));
            top.removeFromRight(6);
            primary_.setBounds(top.removeFromRight(70));
            top.removeFromRight(6);
            enabled_.setBounds(top.removeFromRight(56));
            state_.setBounds(buttons.removeFromTop(24).withTrimmedTop(4));
        }
        r.removeFromRight(12);
        name_.setBounds(r.removeFromTop(22));
        description_.setBounds(r.removeFromTop(18));
        permissions_.setBounds(r.removeFromTop(18));
    }

    void paint(juce::Graphics& g) override {
        const bool selected = !example_ && owner_.selected_ == id_;
        const auto box = getLocalBounds().reduced(6, 3).toFloat();
        g.setColour(selected ? T().panelAlt : T().panel);
        g.fillRoundedRectangle(box, T().radius);
        if (selected) {
            g.setColour(T().accent.withAlpha(0.6f));
            g.drawRoundedRectangle(box.reduced(0.5f), T().radius, 1.0f);
        }
        if (!example_) {
            g.setColour(ext_.value("enabled", false) ? stateColour(ext_.value("state", std::string())) : T().textDim);
            g.fillRoundedRectangle(getLocalBounds().reduced(6, 3).removeFromLeft(4).toFloat(), 2.0f);
        }
    }

    void mouseUp(const juce::MouseEvent&) override {
        if (!example_) owner_.select(id_);
    }

private:
    ExtensionBrowser& owner_;
    json ext_;
    std::unique_ptr<Example> example_;
    std::string id_;
    juce::Label name_, description_, permissions_, state_;
    juce::ToggleButton enabled_;
    juce::TextButton primary_, restart_{"Restart"}, remove_{"Remove"};
};

// ------------------------------------------------------------------ browser

ExtensionBrowser::ExtensionBrowser(api::ApiHost& host, juce::File bundled, juce::File installRoot)
    : host_(host), bundled_(std::move(bundled)), installRoot_(std::move(installRoot)) {
    title_.setText("Extensions", juce::dontSendNotification);
    title_.setFont(T().font(T().titleFontSize, true));
    nodeStatus_.setFont(T().font(T().smallFontSize));
    nodeStatus_.setJustificationType(juce::Justification::centredRight);
    logTitle_.setFont(T().font(T().smallFontSize, true));
    logTitle_.setColour(juce::Label::textColourId, T().textDim);
    log_.setMultiLine(true);
    log_.setReadOnly(true);
    log_.setScrollbarsShown(true);
    log_.setFont(T().mono(T().smallFontSize));
    viewport_.setViewedComponent(&list_, false);
    viewport_.setScrollBarsShown(true, false);
    addFolder_.onClick = [this] {
        chooser_ = std::make_unique<juce::FileChooser>("Choose an extension folder (it holds signalbox-extension.json)",
                                                       installRoot_);
        chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this](const juce::FileChooser& fc) {
                                  const auto f = fc.getResult();
                                  if (f.isDirectory()) installFolder(f);
                              });
    };
    openFolder_.onClick = [this] {
        installRoot_.createDirectory();
        installRoot_.revealToUser();
    };
    for (auto* c : std::initializer_list<juce::Component*>{&title_, &nodeStatus_, &addFolder_, &openFolder_, &viewport_,
                                                           &logTitle_, &log_})
        addAndMakeVisible(c);

    examples_ = scanExamples();
    if (auto* ext = host_.extensions()) {
        const auto node = ext->findNode();
        nodeStatus_.setText(node.empty() ? "Extensions need Node.js 22 or later (nodejs.org, or brew install node)"
                                         : "Node.js: " + juce::String(node),
                            juce::dontSendNotification);
        nodeStatus_.setColour(juce::Label::textColourId, node.empty() ? T().record : T().textDim);
    } else {
        nodeStatus_.setText("Extensions are turned off in this Signalbox", juce::dontSendNotification);
    }
    refresh(true);
    startTimer(500);
    setSize(780, 640);
}

ExtensionBrowser::~ExtensionBrowser() { stopTimer(); }

std::vector<ExtensionBrowser::Example> ExtensionBrowser::scanExamples() const {
    std::vector<Example> out;
    if (!bundled_.isDirectory()) return out;
    for (const auto& dir : bundled_.findChildFiles(juce::File::findDirectories, false)) {
        const auto manifest = dir.getChildFile("signalbox-extension.json");
        if (!manifest.existsAsFile()) continue;
        json m = json::parse(manifest.loadFileAsString().toStdString(), nullptr, false);
        if (m.is_discarded() || !m.is_object() || !m.contains("id")) continue;
        out.push_back({dir, std::move(m)});
    }
    std::sort(out.begin(), out.end(),
              [](const Example& a, const Example& b) { return a.manifest.value("name", "") < b.manifest.value("name", ""); });
    return out;
}

json ExtensionBrowser::call(const std::string& method, const json& params) {
    api::CallContext ctx;  // the app itself: local, every permission
    ctx.peer = "app";
    return host_.api().call(method, params, ctx);
}

void ExtensionBrowser::alert(const juce::String& message) {
    juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                     .withIconType(juce::MessageBoxIconType::WarningIcon)
                                     .withTitle("Extensions")
                                     .withMessage(message)
                                     .withButton("OK", 0),
                                 nullptr);
}

bool ExtensionBrowser::tryCall(const std::string& method, const json& params) {
    bool ok = true;
    try {
        call(method, params);
    } catch (const std::exception& e) {
        alert(e.what());
        ok = false;
    }
    // Rebuild later: this often runs inside a row's own button handler.
    juce::MessageManager::callAsync([safe = juce::Component::SafePointer<ExtensionBrowser>(this)] {
        if (safe) safe->refresh(true);
    });
    return ok;
}

void ExtensionBrowser::refresh(bool force) {
    json list = json::array();
    try {
        list = call("extensions.list", json::object()).value("extensions", json::array());
    } catch (const std::exception&) {
    }
    std::sort(list.begin(), list.end(),
              [](const json& a, const json& b) { return a.value("name", "") < b.value("name", ""); });
    const std::string dump = list.dump();
    if (force || dump != lastDump_) {
        lastDump_ = dump;
        installed_ = std::move(list);
        if (selected_.empty() && !installed_.empty()) selected_ = installed_[0].value("id", "");
        rebuildRows();
    }
    showLog();
}

void ExtensionBrowser::rebuildRows() {
    const int scroll = viewport_.getViewPositionY();
    rows_.clear();
    list_.removeAllChildren();
    int y = 0;
    auto add = [&](std::unique_ptr<juce::Component> c, int h) {
        c->setBounds(0, y, viewport_.getMaximumVisibleWidth(), h);
        y += h;
        list_.addAndMakeVisible(*c);
        rows_.push_back(std::move(c));
    };
    add(std::make_unique<SectionHeader>("Installed"), kSectionHeight);
    for (const auto& e : installed_) add(std::make_unique<Row>(*this, e, nullptr), kRowHeight);
    if (installed_.empty()) add(std::make_unique<SectionHeader>("  Nothing yet: install an example below"), kSectionHeight);

    std::vector<const Example*> available;
    for (const auto& ex : examples_) {
        const std::string id = ex.manifest.value("id", "");
        const bool have = std::any_of(installed_.begin(), installed_.end(),
                                      [&](const json& e) { return e.value("id", "") == id; });
        if (!have) available.push_back(&ex);
    }
    if (!available.empty()) {
        add(std::make_unique<SectionHeader>("Examples that come with Signalbox"), kSectionHeight + 8);
        for (const auto* ex : available) add(std::make_unique<Row>(*this, json::object(), ex), kRowHeight);
    }
    list_.setSize(viewport_.getMaximumVisibleWidth(), y + 8);
    viewport_.setViewPosition(0, std::min(scroll, std::max(0, list_.getHeight() - viewport_.getHeight())));
}

void ExtensionBrowser::select(const std::string& id) {
    selected_ = id;
    lastLogDump_.clear();
    list_.repaint();
    for (auto& r : rows_) r->repaint();
    showLog();
}

void ExtensionBrowser::showLog() {
    if (selected_.empty()) {
        logTitle_.setText("OUTPUT", juce::dontSendNotification);
        log_.setText({}, false);
        return;
    }
    json lines;
    try {
        lines = call("extensions.logs", {{"extension", selected_}, {"lines", 200}}).value("lines", json::array());
    } catch (const std::exception&) {
        selected_.clear();
        return;
    }
    const std::string dump = lines.dump();
    if (dump == lastLogDump_) return;
    lastLogDump_ = dump;
    logTitle_.setText("OUTPUT OF " + juce::String(selected_).toUpperCase(), juce::dontSendNotification);
    juce::String text;
    for (const auto& l : lines) {
        const auto at = static_cast<std::time_t>(l.value("atMs", int64_t{0}) / 1000);
        char stamp[16] = {0};
        if (std::tm tm{}; localtime_r(&at, &tm)) std::strftime(stamp, sizeof stamp, "%H:%M:%S", &tm);
        const std::string stream = l.value("stream", "");
        text << stamp << (stream == "stderr" ? "  ! " : stream == "host" ? "  - " : "    ")
             << juce::String::fromUTF8(l.value("line", "").c_str()) << "\n";
    }
    log_.setText(text, false);
    log_.moveCaretToEnd();
}

void ExtensionBrowser::confirmInstall(const juce::String& name, const json& permissions, std::function<void()> then) {
    juce::String message;
    if (permissions.empty()) {
        message = name + " asks for no permissions: it can only listen to events.";
    } else {
        message = name + " will be able to:\n";
        for (const auto& p : permissions) message << "\n  - " << describePermission(p.get<std::string>());
    }
    message << "\n\nIt runs as its own Node.js process with these permissions only, and can be turned off or "
               "removed at any time.";
    juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                     .withIconType(juce::MessageBoxIconType::QuestionIcon)
                                     .withTitle("Install " + name + "?")
                                     .withMessage(message)
                                     .withButton("Install", 1)
                                     .withButton("Cancel", 0),
                                 [safe = juce::Component::SafePointer<ExtensionBrowser>(this), then](int result) {
                                     if (safe && result == 1) then();
                                 });
}

void ExtensionBrowser::installExample(const Example& ex) {
    const juce::String name = str(ex.manifest, "name");
    confirmInstall(name, ex.manifest.value("permissions", json::array()), [this, ex] {
        // Install a copy, so the example's config.json can be edited and the
        // app's own files stay untouched. An earlier copy keeps its config.
        const auto dest = installRoot_.getChildFile(ex.folder.getFileName());
        const auto config = dest.getChildFile("config.json");
        const juce::String keep = config.existsAsFile() ? config.loadFileAsString() : juce::String();
        installRoot_.createDirectory();
        if (!ex.folder.copyDirectoryTo(dest)) {
            alert("Could not copy " + ex.folder.getFileName() + " to " + dest.getFullPathName());
            return;
        }
        for (const auto& t : dest.findChildFiles(juce::File::findFiles, true, "*.test.mjs")) t.deleteFile();
        if (keep.isNotEmpty()) config.replaceWithText(keep);
        if (tryCall("extensions.install", {{"path", dest.getFullPathName().toStdString()}}))
            select(ex.manifest.value("id", ""));
    });
}

void ExtensionBrowser::installFolder(const juce::File& folder) {
    const auto manifestFile = folder.getChildFile("signalbox-extension.json");
    json m = json::parse(manifestFile.loadFileAsString().toStdString(), nullptr, false);
    if (!manifestFile.existsAsFile() || m.is_discarded() || !m.is_object()) {
        tryCall("extensions.install", {{"path", folder.getFullPathName().toStdString()}});  // explains what is wrong
        return;
    }
    confirmInstall(str(m, "name").isEmpty() ? folder.getFileName() : str(m, "name"),
                   m.value("permissions", json::array()), [this, folder, id = m.value("id", std::string())] {
                       if (tryCall("extensions.install", {{"path", folder.getFullPathName().toStdString()}}))
                           select(id);
                   });
}

void ExtensionBrowser::remove(const json& ext) {
    const auto name = str(ext, "name");
    juce::AlertWindow::showAsync(
        juce::MessageBoxOptions()
            .withIconType(juce::MessageBoxIconType::QuestionIcon)
            .withTitle("Remove " + name + "?")
            .withMessage("Signalbox stops it and forgets it. Its folder stays where it is:\n" + str(ext, "path"))
            .withButton("Remove", 1)
            .withButton("Cancel", 0),
        [safe = juce::Component::SafePointer<ExtensionBrowser>(this), id = ext.value("id", std::string())](int result) {
            if (!safe || result != 1) return;
            if (safe->selected_ == id) safe->selected_.clear();
            safe->tryCall("extensions.uninstall", {{"extension", id}});
        });
}

void ExtensionBrowser::openPanel(const json& ext) {
    const std::string panel = ext.value("panel", "");
    if (panel.empty() || !host_.running()) return;
    if (showView)
        for (const auto& v : ext.value("views", json::array()))
            if (showView(v.value("id", std::string()))) return;
    juce::String base(host_.localLink());
    if (base.endsWithChar('/')) base = base.dropLastCharacters(1);
    juce::URL(base + juce::String(panel)).launchInDefaultBrowser();
}

void ExtensionBrowser::timerCallback() { refresh(false); }

void ExtensionBrowser::resized() {
    auto r = getLocalBounds().reduced(12);
    auto top = r.removeFromTop(32);
    title_.setBounds(top.removeFromLeft(160));
    openFolder_.setBounds(top.removeFromRight(170));
    top.removeFromRight(8);
    addFolder_.setBounds(top.removeFromRight(170));
    r.removeFromTop(4);
    nodeStatus_.setBounds(r.removeFromTop(20));
    r.removeFromTop(6);
    auto bottom = r.removeFromBottom(std::max(140, r.getHeight() / 3));
    logTitle_.setBounds(bottom.removeFromTop(22));
    log_.setBounds(bottom);
    r.removeFromBottom(8);
    viewport_.setBounds(r);
    rebuildRows();
}

void ExtensionBrowser::paint(juce::Graphics& g) { g.fillAll(T().window); }

}  // namespace signalbox::app
