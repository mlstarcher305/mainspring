// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

namespace signalbox::app {

// The browser: audio files and Faust modules in a folder tree, to drag onto
// a track (or below the tracks, for a new one). Double-click a file to put
// it on the selected track at the playhead. Places: the Music, Desktop and
// Documents folders, the project's audio, the bundled modules, and any
// folder added from the place menu (kept in ~/.signalbox/browser.json).
class BrowserView final : public juce::Component,
                          public juce::DragAndDropContainer,
                          private juce::FileBrowserListener {
public:
    struct Host {
        std::function<juce::File()> projectAudio;   // empty when the project was never saved
        std::function<juce::File()> modules;        // the bundled Faust modules
        std::function<void(const juce::File&)> importToSelected;
    };
    explicit BrowserView(Host host);
    ~BrowserView() override;

    void resized() override;
    void paint(juce::Graphics& g) override;

    // The drag description a file from this browser carries; the file is the
    // tree's selection (see fileBeingDragged).
    static constexpr const char* kDragDescription = "signalbox-file";
    static juce::File fileBeingDragged(const juce::DragAndDropTarget::SourceDetails& d);

private:
    class Filter;
    void selectionChanged() override {}
    void fileClicked(const juce::File&, const juce::MouseEvent&) override {}
    void fileDoubleClicked(const juce::File& f) override;
    void browserRootChanged(const juce::File&) override {}
    void rebuildPlaces();
    void showPlace(const juce::File& folder);
    void addFolder();
    void savePlaces() const;

    Host host_;
    juce::TimeSliceThread thread_{"Signalbox browser"};
    std::unique_ptr<Filter> filter_;
    std::unique_ptr<juce::DirectoryContentsList> list_;
    std::unique_ptr<juce::FileTreeComponent> tree_;
    juce::ComboBox placeBox_;
    juce::TextEditor search_;
    juce::Label hint_;
    juce::Array<juce::File> places_, userPlaces_;
    juce::File current_;
    std::unique_ptr<juce::FileChooser> chooser_;
};

}  // namespace signalbox::app
