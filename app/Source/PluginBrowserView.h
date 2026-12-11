// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "LibrarySection.h"
#include "PluginCatalog.h"
#include "PluginScanner.h"

namespace signalbox::app {

// The plugin browser: every scanned VST3 and Audio Unit, searchable, grouped
// by vendor, category, format or type, with favorites and recently used ones
// a click away. Drag a plugin onto a track or a device slot; double-click to
// put it on the selected track (an instrument replaces the instrument, an
// effect goes in the first free insert). Right-click for presets, favorites,
// turning a plugin off, showing its file, or scanning it again.
//
// It is the "Plugins" section of the library browser (LibraryView), which
// owns the search box. Drags and double-clicks carry LibraryItem::plugin, so
// the library's drop handling puts the plugin where it lands. Favorites and
// tags are the library store's, shared with samples and sounds.
class PluginBrowserView final : public LibrarySection,
                                private juce::ListBoxModel,
                                private juce::ChangeListener,
                                private juce::Timer {
public:
    struct Host {
        // Puts the plugin on the selected track; `state` is a preset's state or empty.
        std::function<void(const juce::PluginDescription&, const std::string& state)> addToSelected;
        std::function<void()> scan;
        std::function<bool()> isScanning;
        std::function<void(const juce::StringArray& files)> retry;
        std::function<void()> openSettings;  // Settings > Plugins
    };

    PluginBrowserView(PluginScanner& scanner, PluginCatalog& catalog, Host host);
    ~PluginBrowserView() override;

    // LibrarySection
    void setSearch(const juce::String& text) override;
    void refresh() override { rebuild(); }
    void focusList() override { list_.grabKeyboardFocus(); }

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    struct Row {
        bool header = false;
        juce::String group;
        int count = 0;     // header rows: how many plugins in the group
        int index = -1;    // plugin rows: index into types_
    };

    void rebuild();
    void timerCallback() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    bool matches(const juce::PluginDescription& d) const;
    juce::String groupOf(const juce::PluginDescription& d) const;
    bool favorite(const juce::PluginDescription& d) const;
    void showRowMenu(int row);
    void showDetails(const juce::PluginDescription& d);
    void showTagMenu(const juce::PluginDescription& d);

    // ListBoxModel
    int getNumRows() override { return static_cast<int>(rows_.size()); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent& e) override;
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent& e) override;
    juce::var getDragSourceDescription(const juce::SparseSet<int>& rows) override;
    juce::String getTooltipForRow(int row) override;

    PluginScanner& scanner_;
    PluginCatalog& catalog_;
    Host host_;
    std::vector<juce::PluginDescription> types_;
    std::vector<Row> rows_;
    std::set<juce::String> collapsed_;
    juce::String search_;
    juce::String signature_;
    juce::ComboBox show_, group_;
    juce::ListBox list_;
    juce::Label footer_;
    juce::TextButton manage_{"Manage..."}, scan_{"Scan"};
};

}  // namespace signalbox::app
