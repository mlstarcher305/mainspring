// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_audio_utils/juce_audio_utils.h>
#include <memory>

#include "PluginScanner.h"
#include "signalbox/api/ApiHost.h"

namespace signalbox::app {

// What the settings pages need from the main window.
struct SettingsHost {
    juce::AudioDeviceManager* devices = nullptr;
    api::ApiHost* api = nullptr;  // may be null when the API could not start
    PluginScanner* scanner = nullptr;
    std::function<void()> scanPlugins;
    std::function<bool()> isScanning;
    std::function<juce::String()> scanStatus;  // the last line the scan reported
    std::function<bool()> testTone;
    std::function<void(bool)> setTestTone;
    std::function<void(bool)> setAllowRemote;
    std::function<std::unique_ptr<juce::Component>()> makeExtensionBrowser;
    std::function<void(const juce::String&)> log;
};

// The Settings window (Cmd-comma): a list of pages on the left, the page on
// the right. Pages: Audio & MIDI, Plugins, Extensions, Appearance, Remote
// control. A new page is a component and one line in SettingsWindow.cpp.
//
// Everything here that the public API already offers (themes, extensions,
// remote access) goes through the same calls, so the window and the API
// never disagree.
class SettingsWindow final : public juce::DocumentWindow {
public:
    explicit SettingsWindow(SettingsHost host);
    ~SettingsWindow() override;

    // Opens a page by id: "audio", "plugins", "extensions", "appearance", "remote".
    void showPage(const juce::String& id);
    void closeButtonPressed() override;
    bool keyPressed(const juce::KeyPress& key) override;

    class Content;

private:
    Content* content_ = nullptr;
};

}  // namespace signalbox::app
