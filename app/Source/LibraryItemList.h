// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

#include "LibraryItem.h"

namespace signalbox::app {

// A list of library items under group headings, the way every library
// section shows things: a kind badge, the name, details on the right and a
// star for favorites. Drag a row anywhere that takes items; double-click or
// Return activates it; right-click for favorite, tags and reveal (sections
// add their own entries with extendMenu).
class LibraryItemList final : public juce::Component, private juce::ListBoxModel, private juce::ChangeListener {
public:
    struct Group {
        juce::String title;  // empty: no heading
        std::vector<LibraryItem> items;
        bool whenSearching = false;  // shown only while something is typed in the search box
    };

    LibraryItemList();
    ~LibraryItemList() override;

    void setGroups(std::vector<Group> groups);
    void setEmptyText(const juce::String& text);
    void focusList() { list_.grabKeyboardFocus(); }
    const LibraryItem* selectedItem() const;

    std::function<void(const LibraryItem&)> onActivate;  // double-click, Return
    std::function<void(const LibraryItem*)> onSelect;    // selection changed (nullptr: none)
    // Add entries to an item's right-click menu (after favorite and tags).
    std::function<void(const LibraryItem&, juce::PopupMenu&)> extendMenu;

    void resized() override;
    void paint(juce::Graphics& g) override;

    static constexpr int kRowHeight = 22;

private:
    struct Row {
        bool header = false;
        juce::String title;
        LibraryItem item;
    };

    int getNumRows() override { return static_cast<int>(rows_.size()); }
    void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent& e) override;
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override;
    void returnKeyPressed(int lastRowSelected) override;
    void selectedRowsChanged(int lastRowSelected) override;
    juce::var getDragSourceDescription(const juce::SparseSet<int>& rows) override;
    juce::String getTooltipForRow(int row) override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override { list_.repaint(); }

    void showMenu(const LibraryItem& item);
    void editTags(const LibraryItem& item);

    juce::ListBox list_;
    std::vector<Row> rows_;
    juce::String emptyText_ = "Nothing here yet.";
    std::unique_ptr<juce::AlertWindow> tagWindow_;
};

}  // namespace signalbox::app
