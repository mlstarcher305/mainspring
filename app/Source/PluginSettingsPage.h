// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

#include "SettingsPanel.h"

namespace signalbox::app {

// Settings > Plugins: every instrument and effect, whatever its format.
//  - Signalbox: Signalbox's own plugins (Faust and WebAssembly), in the same
//    list the extension manager uses (ExtensionManager::setSoundsOnly).
//  - AU, VST3 and CLAP: every scanned plugin in a sortable table, each with an on/off
//    switch (off = left out of the browser and the slot menus).
//  - Problems: plugins a scan blocked, with why (crashed, hung, nothing
//    inside) and when, and buttons to try them again.
//  - Formats and folders: which formats to scan (VST3, Audio Units) and
//    where: the standard folders plus any folders the user adds.
class PluginSettingsPage final : public juce::Component, private juce::Timer, private juce::ChangeListener {
public:
    explicit PluginSettingsPage(SettingsHost& host);
    ~PluginSettingsPage() override;

    // "signalbox", "installed", "problems" or "where".
    void showSection(const juce::String& id);

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    class Installed;
    class Problems;
    class Where;

    void timerCallback() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void refreshHeader();

    SettingsHost& host_;
    juce::TextButton signalboxTab_{"Signalbox"}, installedTab_, problemsTab_, whereTab_;
    juce::TextButton scan_{"Scan for new plugins"}, rescanAll_{"Rescan everything"};
    juce::Label status_;
    std::unique_ptr<Installed> installed_;
    std::unique_ptr<Problems> problems_;
    std::unique_ptr<Where> where_;
    std::unique_ptr<juce::Component> signalbox_;  // an ExtensionManager showing only Signalbox plugins
    juce::String section_;
    juce::String signature_;
};

}  // namespace signalbox::app
