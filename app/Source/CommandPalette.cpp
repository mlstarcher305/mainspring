// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "CommandPalette.h"

#include <algorithm>

#include "Theme.h"
#include "signalbox/Fuzzy.h"

namespace signalbox::app {

namespace {
const Theme& T() { return Theme::current(); }
}

CommandPalette::CommandPalette() {
    search_.setTextToShowWhenEmpty("Search commands", T().textDim);
    search_.setFont(juce::FontOptions(16.0f));
    search_.addListener(this);
    search_.setEscapeAndReturnKeysConsumed(true);
    addAndMakeVisible(search_);
    list_.setModel(this);
    list_.setRowHeight(26);
    list_.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    addAndMakeVisible(list_);
}

void CommandPalette::open(std::vector<Entry> entries) {
    entries_ = std::move(entries);
    search_.setText({}, juce::dontSendNotification);
    filter();
    search_.grabKeyboardFocus();
}

void CommandPalette::resized() {
    auto r = getLocalBounds().reduced(10);
    search_.setBounds(r.removeFromTop(32));
    r.removeFromTop(8);
    list_.setBounds(r);
}

void CommandPalette::paint(juce::Graphics& g) {
    if (shown_.empty()) {
        g.setColour(T().textDim);
        g.setFont(juce::FontOptions(13.0f));
        g.drawText("Nothing matches", list_.getBounds().removeFromTop(40), juce::Justification::centred);
    }
}

bool CommandPalette::keyPressed(const juce::KeyPress& key) {
    // The arrows move the list while the caret stays in the search box.
    const int rows = getNumRows();
    if (rows > 0 && (key == juce::KeyPress::downKey || key == juce::KeyPress::upKey)) {
        const int step = key == juce::KeyPress::downKey ? 1 : -1;
        list_.selectRow((std::max(0, list_.getSelectedRow()) + step + rows) % rows);
        return true;
    }
    if (rows > 0 && (key == juce::KeyPress::pageDownKey || key == juce::KeyPress::pageUpKey)) {
        const int step = key == juce::KeyPress::pageDownKey ? 10 : -10;
        list_.selectRow(std::clamp(list_.getSelectedRow() + step, 0, rows - 1));
        return true;
    }
    return false;
}

void CommandPalette::filter() {
    const std::string query = search_.getText().trim().toStdString();
    std::vector<std::pair<int, int>> scored;  // score, index
    for (size_t i = 0; i < entries_.size(); ++i) {
        const auto& e = entries_[i];
        // The name counts most; the group lets "view mix" or "layout" narrow it.
        int s = fuzzyScore(query, e.name.toStdString());
        const int withGroup = fuzzyScore(query, (e.group + " " + e.name).toStdString());
        if (withGroup >= 0) s = std::max(s, withGroup - 4);
        if (s < 0) continue;
        if (!e.enabled) s -= 15;  // what can't be done now sinks, but stays findable
        scored.emplace_back(s, static_cast<int>(i));
    }
    std::stable_sort(scored.begin(), scored.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    shown_.clear();
    for (const auto& s : scored) shown_.push_back(s.second);
    list_.updateContent();
    list_.selectRow(0);
    list_.scrollToEnsureRowIsOnscreen(0);
    repaint();
}

void CommandPalette::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) {
    if (row < 0 || row >= getNumRows()) return;
    const auto& e = entries_[static_cast<size_t>(shown_[static_cast<size_t>(row)])];
    if (selected) {
        g.setColour(T().selection.withAlpha(0.25f));
        g.fillRoundedRectangle(juce::Rectangle<float>(0.0f, 1.0f, static_cast<float>(width), static_cast<float>(height - 2)), 4.0f);
    }
    auto r = juce::Rectangle<int>(0, 0, width, height).reduced(8, 0);
    g.setFont(juce::FontOptions(12.0f));
    g.setColour(T().textDim);
    if (e.shortcut.isNotEmpty()) g.drawText(e.shortcut, r.removeFromRight(110), juce::Justification::centredRight);
    g.drawText(e.group, r.removeFromLeft(86), juce::Justification::centredLeft);
    g.setFont(juce::FontOptions(14.0f));
    g.setColour(e.enabled ? T().text : T().textDim);
    g.drawText(e.name, r, juce::Justification::centredLeft);
}

void CommandPalette::listBoxItemClicked(int row, const juce::MouseEvent&) { choose(row); }

void CommandPalette::choose(int row) {
    std::function<void()> run;
    if (row >= 0 && row < getNumRows()) {
        const auto& e = entries_[static_cast<size_t>(shown_[static_cast<size_t>(row)])];
        if (!e.enabled) return;  // stays open: pick something that can be done
        run = e.run;
    }
    // Close first: the command may open a dialog or the modal of its own.
    if (onDone) onDone();
    if (run) run();
}

}  // namespace signalbox::app
