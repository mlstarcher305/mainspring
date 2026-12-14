// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <string>
#include <vector>

#include "signalbox/Session.h"

namespace signalbox::app {

// The cue list for live playback: markers in play order, each with a follow
// action (go on, stop, wait then go on, or loop until Go). Two faces:
//
// - List: a GO button, what is playing now and next, and the list itself.
//   Click a cue's follow chip to change it, drag a row to reorder, double-click
//   to jump there and play, right-click for jumps at the next bar or the end of
//   the cue, renaming and removing. Editing is locked while show-safe is on;
//   Go and jumps stay live.
// - Stage: the same state in type big enough to read from across a stage:
//   the cue now, the time left in it, what comes next, a wait counting down.
//
// Everything goes through the Session (the same calls the cues.* API makes),
// so the app, a phone on the API and an OSC controller all stay in step.
class CueListView final : public juce::Component, private juce::Timer {
public:
    enum class Mode { List, Stage };
    CueListView(Session& session, Mode mode);
    ~CueListView() override;

    void paint(juce::Graphics& g) override;
    void paintOverChildren(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;
    void lookAndFeelChanged() override;

    // Go, as the toolbar button and the API do it.
    void go();

private:
    class Row;
    void timerCallback() override;
    void refresh(bool force);
    void rebuildRows();
    bool locked() const { return session_.showSafe(); }
    void showAddMenu();
    void select(int index);
    int indexOf(const std::string& id) const;
    void showRowMenu(int index);
    void showFollowMenu(int index, juce::Component* target);
    void jump(const std::string& id, const char* when, bool play);
    void setFollow(int index, CueFollow follow, double wait);
    void setLoopBars(int index, int from, int to);
    void moveRow(int from, int to);
    juce::String titleOf(int index) const;
    juce::String followText(int index) const;
    void paintStage(juce::Graphics& g);
    void paintNow(juce::Graphics& g, juce::Rectangle<int> area);

    Session& session_;
    Mode mode_;
    juce::TextButton goButton_{"GO"}, stopButton_, addButton_{"+ Cue"},
        cancelButton_{"Cancel"};
    juce::Viewport viewport_;
    juce::Component rowsHolder_;
    std::vector<std::unique_ptr<Row>> rows_;
    juce::Rectangle<int> nowArea_;

    // What the list was built from, and the state last drawn.
    uint64_t cuesGen_ = ~0ull, markersGen_ = ~0ull;
    bool lockedShown_ = false;
    CueState state_;
    std::vector<Session::CueSpan> spans_;
    int dragFrom_ = -1, dragTarget_ = -1;
    juce::String lastError_;
};

}  // namespace signalbox::app
