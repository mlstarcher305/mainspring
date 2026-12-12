// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

namespace signalbox::app {

// The command palette (Cmd-Shift-P): type a few letters of anything the app
// can do, see the matches with their shortcuts, press Return to do it. It
// lists what the window hands it, so every menu command, view and layout is
// there without the palette knowing about any of them. Shown in the
// workbench's modal; Escape closes it.
class CommandPalette final : public juce::Component, private juce::ListBoxModel, private juce::TextEditor::Listener {
public:
    struct Entry {
        juce::String name;      // "Bounce Selection in Place"
        juce::String group;     // "Edit", "View", "Layout" ...
        juce::String shortcut;  // "Cmd-B", may be empty
        bool enabled = true;
        std::function<void()> run;
    };

    CommandPalette();

    // Fills the list fresh and puts the caret in the search box.
    void open(std::vector<Entry> entries);
    // Called once something was chosen (or nothing matched and Return was pressed): close the modal.
    std::function<void()> onDone;

    void resized() override;
    void paint(juce::Graphics& g) override;
    bool keyPressed(const juce::KeyPress& key) override;

    static constexpr int kWidth = 560, kHeight = 420;

private:
    int getNumRows() override { return static_cast<int>(shown_.size()); }
    void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    void textEditorTextChanged(juce::TextEditor&) override { filter(); }
    void textEditorReturnKeyPressed(juce::TextEditor&) override { choose(list_.getSelectedRow()); }
    void textEditorEscapeKeyPressed(juce::TextEditor&) override {
        if (onDone) onDone();
    }
    void filter();
    void choose(int row);

    juce::TextEditor search_;
    juce::ListBox list_;
    std::vector<Entry> entries_;
    std::vector<int> shown_;  // indices into entries_, best match first
};

}  // namespace signalbox::app
