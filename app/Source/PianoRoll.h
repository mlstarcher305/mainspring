// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <map>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <set>
#include <string>

#include "signalbox/Session.h"

namespace signalbox::app {

// The note editor for one MIDI clip, docked under the arrange view.
//
// The horizontal axis is the clip's content in quarters (what the clip plays
// from, before its offset and loop are applied). Every change goes through
// Session::setClipNotes, so it is undoable and the API sees it like any edit.
//
// Mouse: double-click an empty spot to add a note, double-click or
// right-click a note to delete it; drag a note to move it (pitch and time);
// drag its right end to change its length; drag on an empty spot to select a
// box, which also selects that stretch of time (empty space included); Shift-click adds to the selection. Hold Alt to ignore the grid.
// The lane at the bottom shows velocity or a controller (CC, pitch bend,
// pressure): drag in it to draw, right-drag to erase. Tools quantizes,
// humanizes, makes notes legato, fits them to the scale, or stacks chords.
// With a scale chosen, rows outside it are shaded and new or moved notes
// land on it. Notes of the track's other clips show faintly; double-click
// one to edit that clip.
// Lanes (the editor of trigger tracks, or the Lanes button): one named row
// per trigger instead of piano keys, e.g. a drum kit's sounds in pad order.
// Up/Down then move notes a lane; right-click a lane name to add, rename or
// remove triggers.
// Keys: Delete removes the selection, Cmd-A selects all, Up/Down move it a
// semitone (Shift: an octave), Left/Right move it one grid step, Cmd-D
// duplicates it right after itself (after a box: the whole boxed stretch of
// time, so empty space repeats too), Escape clears the selection.
class PianoRoll final : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit PianoRoll(Session& session);

    void setClip(const std::string& trackId, const std::string& clipId);
    const std::string& trackId() const { return trackId_; }
    const std::string& clipId() const { return clipId_; }
    // Pulls the selected notes (every note when none is selected) toward the
    // editor's grid. `ends` moves note ends too.
    void quantize(double strength = 1.0, bool ends = false);
    bool hasSelectedNotes() const { return hasClip_ && !selected_.empty(); }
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
    static constexpr int kPatternHeight = 26;  // the pattern text row, when the clip is written as a pattern
    static constexpr int kKeysWidth = 44;
    static constexpr int kRulerHeight = 16;  // bar numbers; drag up/down to zoom, sideways to scroll
    static constexpr int kVelocityHeight = 72;

private:
    enum class Drag { None, Move, Resize, Box, Velocity, Controller, Expression, Zoom, Lane };

    juce::Rectangle<int> gridArea() const;
    juce::Rectangle<int> velocityArea() const;
    juce::Rectangle<int> rulerArea() const;
    void zoomX(double factor, float anchorX);
    void zoomY(float factor, float anchorY);
    void zoomToFit();
    void mouseMagnify(const juce::MouseEvent& e, float scale) override;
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
    void commitControls(std::vector<ClipControl> controls);
    int laneController() const;  // -1: velocity; below that a note's own expression (see laneExpression)
    int laneExpression() const;  // NoteExpression kind the lane shows (bend, pressure, timbre), or -1
    void drawExpression(juce::Graphics& g);
    // The notes a drag in an expression lane shapes: the selected ones, or those sounding where it began.
    std::vector<int> expressionTargets(double quarter) const;
    std::vector<int> expressionDrag_;
    bool inScale(int pitch) const;
    int toScale(int pitch) const;  // nearest pitch in the scale
    int scaleMask() const;         // the notes of the chosen scale as bits above its root; 0 = none
    int scaleRoot() const;
    int clockMask_ = 0, clockRoot_ = 0;  // the clock's key
    std::vector<ChordPoint> chords_;      // the clock's chords: their tones are tinted
    Tuning tuning_;                       // the clock's tuning: the keys are drawn where they sound
    // In a tuning with other than twelve steps the keys are coloured by the note each sounds nearest to,
    // and the rows where the tuning starts again are the ones that are named.
    bool darkKey(int pitch) const;
    bool namedKey(int pitch) const;
    juce::String keyName(int pitch) const;
    void showTools();
    void drawController(juce::Graphics& g);
    void drawGhosts(juce::Graphics& g);
    int ghostAt(juce::Point<float> p) const;  // index into ghosts_
    struct Ghost {
        std::string clip;
        ClipNote note;  // in this clip's content quarters
    };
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
    double zoomFromPpq_ = 0.0, zoomFromStart_ = 0.0;  // the ruler drag's starting view
    juce::Rectangle<float> box_;
    // The stretch of time the last box covered, in content quarters (empty: equal).
    double rangeStart_ = 0.0, rangeEnd_ = 0.0;
    bool hasRange() const { return rangeEnd_ > rangeStart_; }
    double growTo_ = 0.0;  // commit grows the clip to at least here (content quarters)

    double barQuarters_ = 4.0, beatQuarters_ = 1.0;
    float lastVelocity_ = 0.8f;
    double lastLength_ = 0.25;

    double pixelsPerQuarter_ = 80.0;
    double viewStart_ = 0.0;  // content quarter at the left edge
    float rowHeight_ = 10.0f;
    int topPitch_ = 84;  // pitch drawn in the top row
    bool drums_ = false;  // the track plays a drum kit: rows are named
    std::map<int, std::string> padNames_;  // a drum rack's pad names by note (else General MIDI names)
    std::map<int, juce::Colour> padColours_;
    // Lanes: one row per trigger, named, instead of piano keys. On by
    // default on a trigger track (kind editor "triggers"); the Lanes button
    // switches. Rows: a drum rack's pads, the track's own triggers (project
    // ui JSON "triggers": {track: [{note, name}]}) and other notes the clip
    // plays, from the lowest note at the top to the highest, unless the
    // track keeps its own order (ui JSON "laneOrder": {track: [note, ...]},
    // set by dragging a lane's name; see signalbox/LaneOrder.h).
    bool triggers_ = false, lanesOn_ = false;
    std::vector<int> lanes_;  // pitch of each row, top to bottom
    int topRow_ = 0;
    bool laneMode() const { return lanesOn_ && !lanes_.empty(); }
    std::vector<std::pair<int, std::string>> userTriggers() const;
    void setUserTriggers(const std::vector<std::pair<int, std::string>>& triggers);
    std::vector<int> savedLaneOrder() const;
    void setLaneOrder(const std::vector<int>& order);  // empty: low to high
    int laneRowAt(float y) const;                      // the row under y, unclamped
    int laneDragRow_ = -1, laneDropRow_ = -1;          // a lane being dragged by its name
    void laneMenu(int pitch);
    int keysWidth() const { return laneMode() ? 116 : kKeysWidth; }
    float rowH() const { return laneMode() ? std::max(rowHeight_, 18.0f) : rowHeight_; }
    int laneOf(int pitch) const;
    int shiftPitch(int pitch, int rows) const;  // rows up (lanes in lane mode, semitones otherwise)
    void paintLanes(juce::Graphics& g);
    static const char* drumName(int pitch);

    std::vector<Ghost> ghosts_;
    std::vector<ClipControl> dragControls_;
    juce::Label title_;
    juce::ComboBox grid_, lane_, root_, scale_;
    // Pattern clips: a row with the clip's pattern text (PatternText.h). Each
    // change that can be read becomes the clip's notes at once, so it can be
    // written while the song plays; one that cannot shows why beside it.
    juce::TextEditor pattern_;
    juce::ComboBox cycle_;
    juce::Label patternError_;
    bool patternOpen_ = false;   // shown from the Tools menu, though the clip has no pattern yet
    bool patternRowShown_ = false;
    bool patternEditing_ = false;  // typing: one undo step from focus to blur
    bool patternRow() const { return hasClip_ && (patternOpen_ || !clip_.pattern.empty()); }
    int topHeight() const { return kToolbarHeight + (patternRowShown_ ? kPatternHeight : 0); }
    void applyPattern();
    void togglePatternRow();  // Tools > Write as pattern text
    void syncPatternRow();
    double cycleChoice() const;  // quarters, from the cycle menu
    juce::TextButton loop_{"Loop"}, close_{"Close"}, tools_{"Tools"}, lanesButton_{"Lanes"};
};

}  // namespace signalbox::app
