// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <vector>

#include "LibrarySection.h"
#include "signalbox/SampleLibrary.h"

namespace signalbox {
class Session;
namespace api {
class ApiHost;
}
}  // namespace signalbox

namespace signalbox::app {

// The library's Samples section: every sample in the user's sample folders,
// indexed with tempo, key, loop or one-shot and a category, searchable and
// filterable, with a waveform per row and an audition player that can follow
// the project tempo. Rows drag onto tracks, device slots and mixer slots like
// any library item; double-click puts the sample on the selected track.
//
// The index lives in the API host (samples.* in the public API), so the app,
// extensions and AI agents all see the same library. Favorites and tags are
// mirrored into the shared LibraryStore, so the Favorites and Tags sections
// list samples too.
class SamplesSection final : public LibrarySection, private juce::ListBoxModel, private juce::Timer {
public:
    struct Host {
        std::function<api::ApiHost*()> api;  // null until the API host starts
        Session* session = nullptr;
        // Loads a one-shot into a sampler on a new MIDI track (optional).
        std::function<void(const juce::File&)> loadIntoSampler;
    };
    explicit SamplesSection(Host host);
    ~SamplesSection() override;

    void setSearch(const juce::String& text) override;
    void refresh() override;
    void focusList() override { list_.grabKeyboardFocus(); }

    void resized() override;
    void paint(juce::Graphics& g) override;
    bool keyPressed(const juce::KeyPress& key) override;

    // The waveform and playhead of what is auditioned (or selected).
    class PreviewStrip;

private:
    // ListBoxModel
    int getNumRows() override;
    void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent& e) override;
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override;
    void returnKeyPressed(int row) override;
    void selectedRowsChanged(int row) override;
    juce::var getDragSourceDescription(const juce::SparseSet<int>& rows) override;
    juce::String getTooltipForRow(int row) override;
    void timerCallback() override;

    SampleLibrary* library() const;
    void runQuery(bool keepSelection = true);
    void updateFilterText();
    void updateStatus();
    void showFilterMenu();
    void showFoldersMenu();
    void showRowMenu(int row);
    void addFolder();
    void preview(int row, double start = 0.0);
    void stopPreview();
    void togglePreview();
    void setFavorite(const SampleInfo& s, bool on);
    void editTags(const SampleInfo& s);
    void addToNewCollection(const SampleInfo& s);
    void setTempo(const SampleInfo& s);
    void change(const SampleInfo& s, const SampleLibrary::Change& c);
    bool isFavorite(const SampleInfo& s) const;
    const SampleInfo* selected() const;

    Host host_;
    SampleQuery query_;
    juce::String search_;
    std::vector<SampleInfo> results_;
    size_t total_ = 0;
    uint64_t seenGeneration_ = 0;
    juce::uint32 lastRefreshMs_ = 0;
    bool previewOnSelect_ = true;
    bool syncPreview_ = true;
    float previewGain_ = 0.7f;
    juce::String playingPath_;
    std::string useWhenHere_;  // an away sample that was double-clicked: put on the track when it arrives

    juce::TextButton allButton_{"All"}, loopsButton_{"Loops"}, shotsButton_{"One-shots"};
    juce::TextButton favButton_, filterButton_{"Filters"}, clearButton_{"Clear"};
    juce::Label filterText_, status_;
    juce::TextButton foldersButton_{"Folders"};
    juce::ListBox list_;
    std::unique_ptr<PreviewStrip> strip_;
    juce::TextButton playButton_, syncButton_{"Sync"}, autoButton_{"Auto"};
    juce::Slider gain_;
    juce::TextButton addFolderButton_{"Add a sample folder..."};
    juce::Label emptyHint_;
    std::unique_ptr<juce::FileChooser> chooser_;
    std::unique_ptr<juce::AlertWindow> prompt_;
};

}  // namespace signalbox::app
