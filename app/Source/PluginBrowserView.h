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
// It works on its own as the "plugins" view and as the plugin section of the
// library browser, which feeds it the shared search text with setSearch().
class PluginBrowserView final : public juce::Component,
                                public juce::DragAndDropContainer,
                                private juce::ListBoxModel,
                                private juce::ChangeListener,
                                private juce::Timer {
public:
    struct Host {
        // Puts the plugin on the selected track; `state` is a preset's state or empty.
        std::function<void(const juce::PluginDescription&, const std::string& state)> addToSelected;
        // Favorites and tags come from the shared library store when it is there.
        std::function<bool(const juce::String& id)> isFavorite;
        std::function<void(const juce::String& id, bool on)> setFavorite;
        std::function<juce::StringArray(const juce::String& id)> tagsOf;
        std::function<void()> scan;
        std::function<bool()> isScanning;
        std::function<void(const juce::StringArray& files)> retry;
        std::function<void()> openSettings;  // Settings > Plugins
    };

    PluginBrowserView(PluginScanner& scanner, PluginCatalog& catalog, Host host);
    ~PluginBrowserView() override;

    // The text to filter by. Hides the view's own search box (the library
    // shell has one shared box) until setOwnSearchBox(true) shows it again.
    void setSearch(const juce::String& text);
    void setOwnSearchBox(bool show);

    // The drag description a plugin row carries.
    static juce::var dragDescription(const juce::PluginDescription& d);
    // The plugin a drag from this browser carries, if it is one.
    static std::optional<juce::PluginDescription> pluginBeingDragged(const juce::var& description, PluginScanner& scanner);
    static constexpr const char* kDragPrefix = "signalbox-plugin:";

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
    bool ownSearch_ = true;

    juce::TextEditor searchBox_;
    juce::ComboBox show_, group_;
    juce::ListBox list_;
    juce::Label footer_;
    juce::TextButton manage_{"Manage..."}, scan_{"Scan"};
};

}  // namespace signalbox::app
