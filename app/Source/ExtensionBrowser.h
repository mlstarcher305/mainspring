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

// The extension browser (M11): what is installed, with its state, switch,
// panel link, restart and remove; the example extensions that ship with the
// app, ready to install after a look at what they may do; and the recent
// output of the selected extension.
//
// Every change goes through the public API (extensions.*), so the browser,
// the CLI, MCP clients and extension panels all see the same thing.
class ExtensionBrowser final : public juce::Component, private juce::Timer {
public:
    // bundled: the example extensions shipped with the app (one folder each).
    // installRoot: where an example is copied before it is installed, so its
    // config.json can be edited (~/.signalbox/extensions).
    ExtensionBrowser(api::ApiHost& host, juce::File bundled, juce::File installRoot);
    ~ExtensionBrowser() override;

    void resized() override;
    void paint(juce::Graphics& g) override;

    // Shows an extension's view (manifest "views") in the window; false if
    // there is no such view. Unset: panels open in the system browser.
    std::function<bool(const std::string& viewId)> showView;

    class Row;

    // Short sentences for what each permission lets an extension do.
    static juce::String describePermission(const std::string& permission);

private:
    friend class Row;
    struct Example {
        juce::File folder;
        nlohmann::json manifest;
    };

    void timerCallback() override;
    void refresh(bool force = false);
    void rebuildRows();
    void select(const std::string& id);
    void showLog();

    nlohmann::json call(const std::string& method, const nlohmann::json& params);
    bool tryCall(const std::string& method, const nlohmann::json& params);
    void alert(const juce::String& message);
    void installExample(const Example& ex);
    void installFolder(const juce::File& folder);
    void confirmInstall(const juce::String& name, const nlohmann::json& permissions, std::function<void()> then);
    void remove(const nlohmann::json& ext);
    void openPanel(const nlohmann::json& ext);
    std::vector<Example> scanExamples() const;

    api::ApiHost& host_;
    juce::File bundled_, installRoot_;
    nlohmann::json installed_ = nlohmann::json::array();
    std::string lastDump_;
    std::vector<Example> examples_;
    std::string selected_;
    std::string lastLogDump_;

    juce::Label title_, nodeStatus_, logTitle_;
    juce::TextButton addFolder_{"Install from folder..."}, openFolder_{"Show extensions folder"};
    juce::Viewport viewport_;
    juce::Component list_;
    std::vector<std::unique_ptr<juce::Component>> rows_;
    juce::TextEditor log_;
    std::unique_ptr<juce::FileChooser> chooser_;
};

}  // namespace signalbox::app
