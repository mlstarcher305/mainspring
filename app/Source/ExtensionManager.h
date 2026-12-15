// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "signalbox/api/ApiHost.h"

namespace signalbox::app {

// Settings > Extensions: everything that adds to Signalbox on this computer,
// in one place. Extensions, track kinds, ready-made signal tracks (DMX
// lights and other hardware), themes and layouts each get a row with a plain description, where it came from, and
// a switch; the panel on the right shows what the selected item adds, what
// it may do, where it lives, and buttons to reload, show in Finder or
// remove it. Examples that ship with the app can be installed from here.
//
// The list is library.list and every change goes through library.* and the
// other public methods, so this page, the CLI and MCP clients agree. While
// show-safe is on, nothing here can be switched, installed or removed.
class ExtensionManager final : public juce::Component, private juce::Timer {
public:
    // bundled: the example extensions shipped with the app (one folder each).
    // installRoot: where an example is copied before it is installed, so its
    // config.json can be edited (~/.signalbox/extensions).
    ExtensionManager(api::ApiHost& host, juce::File bundled, juce::File installRoot);
    ~ExtensionManager() override;

    // Shows an extension's view (manifest "views") in the window; false if
    // there is no such view. Unset: panels open in the system browser.
    std::function<bool(const std::string& viewId)> showView;
    // True while show-safe locks editing.
    std::function<bool()> isShowSafe;

    // Which group to show: "all", "extensions", "tracks" or "looks".
    void setFilter(const juce::String& group);
    // Shows only Signalbox's own plugins (Faust and Wasm instruments and
    // effects), for Settings > Plugins > Signalbox. Otherwise they are left out.
    void setSoundsOnly();
    // Selects an item by its library id ("extension:org.signalbox.dmx").
    void select(const std::string& id);

    void resized() override;
    void paint(juce::Graphics& g) override;
    void lookAndFeelChanged() override;

    // Short sentences for what each permission lets an extension do.
    static juce::String describePermission(const std::string& permission);

    class Row;
    class Detail;

private:
    friend class Row;
    friend class Detail;
    struct Example {
        juce::File folder;
        nlohmann::json manifest;
    };

    void timerCallback() override;
    void refresh(bool force = false);
    void rebuildRows();
    bool soundsOnly_ = false;
    bool locked() const { return isShowSafe && isShowSafe(); }
    const nlohmann::json* selectedItem() const;
    const Example* selectedExample() const;
    std::vector<Example> scanExamples() const;
    bool visible(const nlohmann::json& item) const;

    nlohmann::json call(const std::string& method, const nlohmann::json& params);
    bool tryCall(const std::string& method, const nlohmann::json& params);
    void alert(const juce::String& message);

    // Actions from rows and the detail panel.
    void setEnabled(const nlohmann::json& item, bool on);
    void reload(const nlohmann::json& item);
    void allowPermissions(const nlohmann::json& item);
    void reveal(const nlohmann::json& item);
    void remove(const nlohmann::json& item);
    void use(const nlohmann::json& item);
    void openPanel(const std::string& extensionId);
    void installExample(const Example& ex);
    void installFolder(const juce::File& folder);
    void confirmInstall(const juce::String& name, const nlohmann::json& permissions, std::function<void()> then);
    void showAddMenu();
    juce::String logFor(const std::string& extensionId);

    api::ApiHost& host_;
    juce::File bundled_, installRoot_;
    nlohmann::json items_ = nlohmann::json::array();
    nlohmann::json folders_ = nlohmann::json::object();
    std::string lastDump_;
    std::vector<Example> examples_;
    std::string selected_;
    juce::String filter_ = "all";
    bool wasLocked_ = false;

    juce::Label title_, subtitle_, nodeStatus_;
    juce::OwnedArray<juce::TextButton> chips_;
    juce::TextEditor search_;
    juce::TextButton add_{"Add..."};
    juce::Viewport viewport_;
    juce::Component list_;
    std::vector<std::unique_ptr<juce::Component>> rows_;
    std::unique_ptr<Detail> detail_;
    std::unique_ptr<juce::FileChooser> chooser_;
};

}  // namespace signalbox::app
