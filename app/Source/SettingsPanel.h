// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_audio_utils/juce_audio_utils.h>
#include <memory>

#include "PluginCatalog.h"
#include "PluginScanner.h"
#include "signalbox/api/ApiHost.h"

namespace signalbox::app {

// What the settings pages need from the main window.
struct SettingsHost {
    juce::AudioDeviceManager* devices = nullptr;
    api::ApiHost* api = nullptr;  // may be null when the API could not start
    PluginScanner* scanner = nullptr;
    PluginCatalog* catalog = nullptr;
    std::function<void()> scanPlugins;
    std::function<void()> rescanAllPlugins;                       // forget everything, then scan
    std::function<void(const juce::StringArray&)> retryPlugins;   // scan these files again
    std::function<bool()> isScanning;
    std::function<juce::String()> scanStatus;  // the last line the scan reported
    std::function<bool()> testTone;
    std::function<void(bool)> setTestTone;
    std::function<void(bool)> setAllowRemote;
    std::function<std::unique_ptr<juce::Component>()> makeExtensionManager;
    std::function<void(const juce::String&)> log;
    // Every menu command and its shortcuts (Settings > Shortcuts edits them).
    juce::ApplicationCommandManager* commands = nullptr;
};

// Settings (Cmd-comma), shown in the window's modal: a list of pages on the
// left, the page on the right. Pages: Audio & MIDI, Plugins, Extensions,
// Appearance, Shortcuts, Remote control. A new page is a component and one line in
// SettingsPanel.cpp.
//
// Everything here that the public API already offers (themes, extensions,
// remote access) goes through the same calls, so the window and the API
// never disagree.
class SettingsPanel final : public juce::Component {
public:
    explicit SettingsPanel(SettingsHost host);
    ~SettingsPanel() override;

    // Opens a page by id: "audio", "plugins", "extensions", "appearance", "shortcuts", "remote".
    // "extensions:<group>" opens Extensions showing one group: extensions,
    // tracks, sounds or looks. "plugins:<part>" opens Plugins at installed,
    // problems or where (formats and folders).
    void showPage(const juce::String& id);

    void paint(juce::Graphics& g) override;
    void resized() override;
    void lookAndFeelChanged() override;

    static constexpr int kWidth = 1060, kHeight = 680;

private:
    static constexpr int kSidebar = 170;
    SettingsHost host_;
    juce::OwnedArray<juce::TextButton> tabs_;
    std::unique_ptr<juce::Component> page_;
    juce::String current_;
};

}  // namespace signalbox::app
