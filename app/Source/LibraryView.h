// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <vector>

#include "LibraryItem.h"
#include "LibrarySection.h"

namespace signalbox::app {

// The library browser (view id "browser", in the left rail by default): one
// search box, a list of categories, and the chosen category's section.
//
// Built in: Favorites, Recent, Instruments (built-in, Signalbox sounds,
// plugin instruments), Effects (Signalbox sounds, plugin effects) and Tags.
// Other parts of the app add sections with addSection (plugins by vendor,
// samples, folders). Everything in it drags onto tracks, device slots and
// mixer slots as a LibraryItem; double-click puts it on the selected track.
//
// When the view is narrow (a rail) the categories wrap as chips above the
// list; when wide they stand in a column on the left.
class LibraryView final : public juce::Component, public juce::DragAndDropContainer {
public:
    struct Host {
        std::function<juce::Array<juce::PluginDescription>()> plugins;  // the scanned plugins to show
        std::function<std::vector<LibraryItem>()> modules;              // Faust and Wasm sounds turned on
        std::function<std::vector<LibraryItem>(const LibraryItem&)> presets;  // the presets of one of those sounds
        std::function<void(const LibraryItem&)> activate;               // onto the selected track
        std::function<void()> managePlugins;                            // Settings page for plugins
        std::function<void()> manageSounds;                             // Settings > Extensions > Sounds
    };
    explicit LibraryView(Host host);
    ~LibraryView() override;

    void addSection(LibrarySectionSpec spec);
    void showSection(const juce::String& id);
    const juce::String& currentSection() const { return current_; }
    // Something the sections list may have changed (scan, project, modules).
    void refresh();

    void resized() override;
    void paint(juce::Graphics& g) override;
    void visibilityChanged() override;
    bool keyPressed(const juce::KeyPress& key) override;

    const Host& host() const { return host_; }

private:
    struct Entry {
        LibrarySectionSpec spec;
        std::unique_ptr<LibrarySection> section;  // made the first time it is shown
        std::unique_ptr<juce::TextButton> button;
    };
    void saveState() const;
    bool narrow() const { return getWidth() < 440; }

    Host host_;
    juce::TextEditor search_;
    std::vector<Entry> entries_;
    juce::String current_;
    int categoriesHeight_ = 0;
};

}  // namespace signalbox::app
