// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <set>
#include <string>

#include "mainspring/Session.h"

namespace mainspring::app {

// The note editor for one MIDI clip, docked under the arrange view.
//
// The horizontal axis is the clip's content in quarters (what the clip plays
// from, before its offset and loop are applied). Every change goes through
// Session::setClipNotes, so it is undoable and the API sees it like any edit.
//
// Mouse: double-click an empty spot to add a note, double-click or
// right-click a note to delete it; drag a note to move it (pitch and time);
// drag its right end to change its length; drag on an empty spot to select a
// box; Shift-click adds to the selection. Hold Alt to ignore the grid.
// Drag in the velocity lane at the bottom to set velocities.
// Keys: Delete removes the selection, Cmd-A selects all, Up/Down move it a
// semitone (Shift: an octave), Left/Right move it one grid step, Cmd-D
// duplicates it right after itself.
class PianoRoll final : public juce::Component {
public:
    explicit PianoRoll(Session& session);

    void setClip(const std::string& trackId, const std::string& clipId);
    const std::string& trackId() const { return trackId_; }
    const std::string& clipId() const { return clipId_; }
    std::function<void()> onClose;

    // Called by the window's timer with a fresh snapshot. Returns false when
    // the clip is gone (deleted, or undone away).
    bool update(const SessionState& state);

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;
    bool keyPressed(const juce::KeyPress& key) override;

    static constexpr int kToolbarHeight = 28;
    static constexpr int kKeysWidth = 44;
    static constexpr int kVelocityHeight = 48;

private:
    enum class Drag { None, Move, Resize, Box, Velocity };

    juce::Rectangle<int> gridArea() const;
    juce::Rectangle<int> velocityArea() const;
    float quarterToX(double q) const;
    double xToQuarter(float x) const;
    float pitchToY(int pitch) const;
    int yToPitch(float y) const;
    double gridStep() const;
    double snap(double q, bool free) const;
    double contentLength() const;
    int noteAt(juce::Point<float> p, bool* onRightEdge = nullptr) const;
    juce::Rectangle<float> noteBounds(const ClipNote& n) const;
    void commit(std::vector<ClipNote> notes, const char* groupLabel = nullptr);
    void beginDrag(const char* label);
    void endDrag();

    Session& session_;
    std::string trackId_, clipId_, clock_;
    Clip clip_;
    bool hasClip_ = false;
    double playContent_ = -1.0;  // content quarter under the playhead, or < 0

    std::set<int> selected_;  // indices into clip_.notes
    Drag drag_ = Drag::None;
    bool dragging_ = false;
    std::vector<ClipNote> dragOriginal_;
    int dragNote_ = -1;
    juce::Point<float> dragFrom_;
    juce::Rectangle<float> box_;

    double barQuarters_ = 4.0, beatQuarters_ = 1.0;
    float lastVelocity_ = 0.8f;
    double lastLength_ = 0.25;

    double pixelsPerQuarter_ = 80.0;
    double viewStart_ = 0.0;  // content quarter at the left edge
    float rowHeight_ = 10.0f;
    int topPitch_ = 84;  // pitch drawn in the top row

    juce::Label title_;
    juce::ComboBox grid_;
    juce::TextButton loop_{"Loop"}, close_{"Close"};
    juce::Label hint_;
};

}  // namespace mainspring::app
