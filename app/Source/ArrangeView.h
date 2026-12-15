// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include <nlohmann/json.hpp>

#include "LibraryItem.h"
#include <optional>
#include <set>
#include <vector>
#include <string>

#include "signalbox/Session.h"

namespace signalbox::app {

// What the arrange view needs from the window around it.
class ArrangeHost {
public:
    virtual ~ArrangeHost() = default;
    virtual Session& session() = 0;
    virtual int numAudioInputs() const = 0;
    virtual void showInstrumentMenu(const std::string& trackId, juce::Component& target) = 0;
    virtual void showEffectsMenu(const std::string& trackId, juce::Component& target) = 0;
    // Shows the track's device chain (its slots, bypass, mix and knobs).
    virtual void showDevices(const std::string& trackId) = 0;
    // Shows the full loudness meter of a sum group ("mix" for the mix outputs).
    virtual void showLoudness(const std::string& strip) { (void)strip; }
    virtual void openEditors(const std::string& trackId) = 0;
    virtual void openPianoRoll(const std::string& trackId, const std::string& clipId) = 0;
    virtual void openAudioEditor(const std::string& trackId, const std::string& clipId) = 0;
    virtual void log(const juce::String& line) = 0;
    // Asks for a file and renders the mix between two times to it; `name`
    // is added to the suggested file name.
    virtual void exportStretch(double fromSeconds, double toSeconds, const juce::String& name) { (void)fromSeconds, (void)toSeconds, (void)name; }
    // The finishing touches a sketched song still lacks, in one undo step (the API's project.finish); logs what was done.
    virtual void finishSong() {}
    // An instrument for every track that still plays the default one, by the track's name.
    virtual void instrumentsByName() {}
    // A first effect chain for every track without one, by the track's name.
    virtual void effectsByName() {}
    // A whole song from a chord chart on the empty tracks, in one undo step (the API's project.fromChart); logs what was made.
    virtual void songFromChart(const juce::String& chart, const juce::String& style) { (void)chart, (void)style; }
    // Brings files (audio, Faust) into the project: onto `trackId` at
    // `seconds`, or onto new tracks when `trackId` is empty.
    virtual void importFiles(const juce::Array<juce::File>& files, const std::string& trackId, double seconds) = 0;
    // A plugin, sound module or built-in instrument from the library: into
    // the track's instrument or first free effect slot, or a new track.
    virtual void importItem(const LibraryItem& item, const std::string& trackId, double seconds) = 0;
};

// The arrange view: a ruler, then one row per track: a header with the
// track's controls and a lane with its clips on a timeline. Every group,
// Main included, is a row like a track above what it holds, with the group's
// strip in the header and an overview of its clips in the lane; folding one
// hides what is inside (kept in the project, "ui".foldedGroups). Headers drag
// to move tracks and groups into, out of and between groups.
//
// The row's structure is fixed (a header beside a lane), and the layout's
// "tracks" part (api/Layouts.h) decides the rest: which side the header is
// on, how wide it is, the default row height, and which controls show, in
// which row of the header and aligned to which side. Rows too short for a
// header row hide it, so small tracks keep only their first row. Each
// track's own height is dragged at the bottom of its header and kept in the
// project (Session::uiJson, "trackHeights").
//
// The horizontal axis is seconds from the start of the timeline. Every track
// draws the bar lines of its own clock, so tracks on different clocks show
// different grids side by side. Clips are placed in quarters of their track's
// clock and drawn where that clock puts them at its current tempo.
class ArrangeView final : public juce::Component,
                          public juce::DragAndDropTarget,
                          public juce::FileDragAndDropTarget,
                          private juce::ScrollBar::Listener {
public:
    explicit ArrangeView(ArrangeHost& host);
    ~ArrangeView() override;

    // Called by the window's timer with a fresh snapshot.
    void update(const SessionState& state);

    void resized() override;
    void paint(juce::Graphics& g) override;
    void paintOverChildren(juce::Graphics& g) override;
    bool keyPressed(const juce::KeyPress& key) override;
    // The wheel or a pinch over empty space below the tracks.
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;
    void mouseMagnify(const juce::MouseEvent& e, float scale) override;

    // Files dragged from the browser or the desktop: onto a track's lane to
    // put them there, below the tracks for new ones.
    bool isInterestedInDragSource(const SourceDetails& d) override;
    void itemDragMove(const SourceDetails& d) override;
    void itemDragExit(const SourceDetails& d) override;
    void itemDropped(const SourceDetails& d) override;
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragMove(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;
    // The selected row: a track or a group (its id), "" when none. More
    // rows join it with Cmd- or Shift-click on their headers.
    std::string selectedTrack() const { return selectedTrack_; }
    void selectTrack(const std::string& id) {
        selectedTrack_ = id;
        moreRows_.clear();
        repaint();
    }
    // Cmd-G: the selected tracks and groups go into a new group, which sits
    // where they were. Not when show-safe is on or nothing is selected.
    bool canGroupSelection() const;
    void groupSelection();
    // Delete/Backspace: when a track or group header was clicked last (not a
    // clip), the key deletes the selected rows, groups with what is inside
    // them, as one undo step. Not when show-safe is on.
    bool rowsHaveFocus() const { return rowsFocused_ && !selectedRows().empty(); }
    bool canDeleteSelectedRows() const { return !locked_ && rowsHaveFocus(); }
    bool deleteSelectedRows();

    // Show-safe: clips can be selected but not moved, trimmed, deleted or
    // edited, and track structure (clock, input, arm, instrument, removal,
    // name) is locked. Mute, solo, level and monitoring stay live.
    void setLocked(bool locked);
    bool locked() const { return locked_; }

    // What Cmd-L loops: the time range dragged across the lanes, else the
    // selected clip's range (seconds). Nothing when neither is there.
    std::optional<std::pair<double, double>> loopCandidate() const;
    void clearTimeSelection();
    bool hasTimeSelection() const { return selEnd_ - selStart_ > 1e-3; }

    // Commands on the selected clips (the window's Edit menu and shortcuts).
    // Shift-click adds clips, on any track, to the selection. With a time
    // selection, Split cuts every clip on the tracks it spans at both of its
    // edges, and Join joins what lies inside it on each track; otherwise
    // Split cuts the selected clips at the playhead and Join joins the
    // selected clips on each track. Duplicate works on the clicked clip.
    enum class ClipEdit { Split, Duplicate, Delete, Join };
    bool hasSelectedClip() const;
    bool canJoin() const;
    bool editSelectedClip(ClipEdit edit);  // false when nothing was selected or show-safe is on
    // Bounce in place: the time selection on the tracks it spans, else the
    // selected clips, rendered to audio on a new track after each source
    // track, or on the same track; the source is muted.
    bool canBounce() const;
    bool bounceSelection(bool sameTrack);
    // Quantize the selected MIDI clips to the snap grid (sixteenths when the
    // grid is Adaptive). One undo step.
    // Crossfade each selected own-speed audio clip into the clip that follows it.
    // The grid Quantize uses, in quarters: the snap grid, sixteenths when it is Adaptive.
    double quantizeGrid(const std::string& clockId, double atQuarter) const;
    // Warp markers from a clip's menu: 0 marker at the playhead, 1 markers on
    // the hits, 2 quantize the hits, 3 remove marker `marker`, 4 remove all.
    void warpAction(const std::string& track, const std::string& clipId, int action, int marker, double playQuarter);
    bool canCrossfade() const;
    bool crossfadeSelection(double seconds = 0.02);
    bool canQuantize() const;
    bool quantizeSelection(double strength = 1.0);
    // The split tool: clicking a clip cuts it there (snapped; Alt for free),
    // and every other selected clip at the same moment.
    void setSplitTool(bool on);
    bool splitTool() const { return splitTool_; }
    // Copy and paste: copy keeps the selected clip; paste puts it at the
    // playhead on the selected track (or its own track) and moves the playhead
    // to the pasted clip's end, so pressing paste again lays copies end to end.
    // `atSeconds` >= 0 pastes there instead of at the playhead (a lane's menu).
    bool copySelectedClip();
    bool pasteClip(double atSeconds = -1.0);
    bool canPaste() const { return clipboard_.has_value(); }
    // Zoom (the View menu): by a factor around the playhead, or the whole song.
    void zoomBy(float factor);
    void zoomToFit();
    // Where the last clip ends, in seconds.
    double contentEndSeconds() const;
    // Folds or unfolds every group's folder row.
    void foldAll(bool fold);

    static constexpr int kRulerHeight = 34;
    static constexpr int kMarkerHeight = 20;
    static constexpr int kChordHeight = 20;

    // Markers (the Transport menu and shortcuts).
    void addMarkerAtPlayhead();
    // The marker after (+1) or before (-1) the playhead; false when there is none.
    bool jumpToMarker(int direction);
    static constexpr int kMinRowHeight = 28, kMaxRowHeight = 480;

    // The layout's "tracks" object. Missing keys keep their defaults.
    void setTrackLayout(const nlohmann::json& tracks);
    const nlohmann::json& trackLayout() const { return trackLayout_; }
    // Called after the user changes the header (side, controls) from its menu.
    std::function<void(const nlohmann::json&)> onTrackLayoutChanged;
    int rowHeightOf(const std::string& trackId) const;
    // Sets heights and keeps them in the project. Empty id: every track.
    void setRowHeight(const std::string& trackId, int height);

    // Automation lanes under a track or a group: show or hide them, add one
    // for a target (gain, pan, param:SLOT:ID, ...) or take one away.
    void toggleAutomation(const std::string& strip);
    bool automationShown(const std::string& strip) const { return autoOpen_.count(strip) > 0; }
    void addAutomationLane(const std::string& strip, const std::string& target);
    void removeAutomationLane(const std::string& strip, const std::string& target);
    static constexpr int kAutoLaneHeight = 64;

private:
    bool locked_ = false;
    class Ruler;
    class TrackRow;
    class Rows;
    class GroupRow;
    class MarkerLane;
    class ChordLane;
    friend class ChordLane;
    class AutoLane;
    friend class AutoLane;
    friend class MarkerLane;
    friend class Ruler;
    friend class TrackRow;
    friend class GroupRow;

    // One row of the arrangement: a track, a group shown as a folder, or an
    // automation lane under either.
    struct Entry {
        bool group = false;
        std::string id;
        int depth = 0;                    // groups (shown as folders) it sits in
        std::vector<int> guides;          // their colours, outermost first
        std::vector<std::string> tracks;  // a folder: every track inside, at any depth
        std::string target;               // an automation lane of strip `id` when not empty
        std::string parent;               // the group it sits in ("" at the top level)
    };
    // Selection of rows (tracks and groups).
    std::set<std::string> moreRows_;  // selected besides selectedTrack_
    bool rowsFocused_ = false;  // a row header was clicked after the last clip click
    bool isRowSelected(const std::string& id) const { return id == selectedTrack_ || moreRows_.count(id) > 0; }
    void selectRow(const std::string& id, const juce::ModifierKeys& mods);
    // The selected rows, top to bottom, leaving out any inside another selected group.
    std::vector<std::string> selectedRows() const;
    // Dragging a track or group header up and down: into a group, out of
    // one, or to another place among the tracks.
    struct RowDrop {
        bool valid = false;
        bool into = false;           // into the group framed by `box`
        std::string parent;          // the group it would go into ("" : no group)
        int lineY = 0, depth = 0;    // the line between rows, and how far it is indented
        juce::Rectangle<int> box;
        size_t before = 0;           // the entry it would go in front of (entries_.size(): the end)
    };
    std::optional<std::string> rowDrag_;
    bool rowDragGroup_ = false;
    RowDrop rowDrop_;
    RowDrop rowDropAt(int y) const;
    bool rowDragging() const { return rowDrag_.has_value(); }
    void rowDragMove(const std::string& id, bool group, int y);
    void rowDragEnd(int y);
    int rowsY(const juce::MouseEvent& e) const;  // a mouse event's height in the rows
    void toggleFolded(const std::string& group);
    // Where a drop at (x, y) lands: a track id ("" below the tracks) and seconds.
    std::pair<std::string, double> dropTarget(juce::Point<int> p) const;
    void showDropAt(juce::Point<int> p);
    void dropFiles(const juce::Array<juce::File>& files, juce::Point<int> p);
    std::optional<juce::Point<int>> dropAt_;
    void saveFolded();

    void scrollBarMoved(juce::ScrollBar*, double newRangeStart) override;
    // Where the lanes start in a row and how wide they are.
    int laneLeft() const { return headerRight_ ? 0 : headerWidth_; }
    int laneWidth() const;
    void readHeights();
    void saveHeights();
    void changeTrackLayout(const std::function<void(nlohmann::json&)>& change);
    juce::PopupMenu headerMenu(const std::string& trackId);
    void rebuildRows();
    void updateScrollRange();

    double xToSeconds(float x) const { return viewStart_ + x / pixelsPerSecond_; }
    float secondsToX(double s) const { return static_cast<float>((s - viewStart_) * pixelsPerSecond_); }
    void zoom(float factor, float anchorX);
    // The scroll wheel and trackpad over the timeline (docs/ZOOM.md):
    // Cmd/Ctrl or Alt + wheel zooms around the pointer, Shift + wheel or a
    // sideways swipe scrolls in time. With `plainZooms` (ruler, marker and
    // chord lanes) the bare wheel zooms too. `laneX` is the pointer's x from
    // the lanes' left edge. Returns false for a plain vertical wheel, which
    // the caller passes on so the track list scrolls.
    bool timelineWheel(const juce::MouseEvent& e, const juce::MouseWheelDetails& w, float laneX, bool plainZooms);
    // The clock whose bars the ruler shows and loops snap to: the selected
    // track's, else the first one.
    std::string referenceClock() const;
    // Snaps a time to the reference clock's beats (finer when zoomed in).
    // `free` (Alt held) leaves it where it is.
    double snapSeconds(double seconds, bool free) const;
    // A quarter on `clock`, on the toolbar's grid (unchanged when snap is off or `free`).
    double snapQuarter(const std::string& clock, double q, bool free) const;
    // `tracks`: the tracks the selection spans (empty: all of them).
    void setTimeSelection(double a, double b, std::vector<std::string> tracks = {});
    // The tracks whose rows lie between two heights in the rows' coordinates.
    std::vector<std::string> tracksBetween(int y0, int y1) const;
    // The tracks a time selection acts on.
    std::vector<std::string> rangeTracks() const;
    bool inRange(const std::string& trackId) const {
        return selTracks_.empty() || std::find(selTracks_.begin(), selTracks_.end(), trackId) != selTracks_.end();
    }
    bool isSelected(const std::string& clipId) const;
    void toggleSelected(const std::string& clipId);
    void selectOnly(const std::string& clipId);
    // Selected clips, the clicked one first.
    std::vector<Session::ClipRef> selectedClipRefs() const;
    // Joins clips on one track, grouped by type; returns the new ids.
    std::vector<std::string> joinOnTrack(const std::string& trackId, const std::vector<std::string>& clipIds);
    const std::vector<float>& peaksFor(const AudioData& audio);
    // Takes being recorded now (Session::liveTakes), drawn growing in their lanes.
    std::vector<LiveTake> liveTakes_;
    const LiveTake* liveTakeFor(const std::string& trackId) const;
    // Where the earliest take being recorded starts (seconds), if recording.
    std::optional<double> recordingFrom() const;
    // The playhead, red and heavier while recording.
    void paintPlayhead(juce::Graphics& g, float height) const;
    // The right-click menu for a moment on the timeline: the ruler, an empty
    // spot in the markers lane, or an empty spot on a track's lane (`trackId`).
    // `seconds` is where the pointer was; `free` (Alt) skips snapping.
    void timelineMenu(double seconds, bool free, const std::string& trackId = {});
    void typeSongForm(double seconds, const std::string& now = {});
    // Asks for a form of the user's own ("Intro | Verse | Chorus") and makes a song of the section at this marker.
    void typeSketchForm(const std::string& markerId);

    ArrangeHost& host_;
    SessionState state_;
    std::vector<std::string> rowIds_;  // every track
    std::vector<Entry> entries_;       // the rows showing
    juce::String rowKey_;              // what entries_ was built from
    std::set<std::string> folded_;     // groups folded away (project "ui".foldedGroups)
    std::set<std::string> takesShown_; // tracks showing takes on lanes (project "ui".takeLanes)
    juce::String lanesKey_;
    static constexpr int kTakeLaneHeight = 30;

    // Automation lanes (project "ui".automationLanes: strip -> targets shown,
    // and "ui".automationOpen: strips whose lanes show).
    std::map<std::string, std::vector<std::string>> autoLanes_;
    std::set<std::string> autoOpen_;
    bool autoDraw_ = false;  // the pencil: dragging across a lane draws
    struct AutoClip {
        std::string target;
        std::vector<AutomationPoint> points;  // quarters from the first point
    };
    std::optional<AutoClip> autoClipboard_;
    std::unique_ptr<juce::TextButton> reenable_;
    void saveAutomationLanes();
    std::vector<std::string> lanesOf(const std::string& strip) const;
    int takeLanesOf(const std::string& trackId) const;
    void toggleTakeLanes(const std::string& trackId);
    double pixelsPerSecond_ = 60.0;
    double viewStart_ = 0.0;
    std::string selectedTrack_, selectedClip_;
    std::string rhythmTrack_, rhythmClip_;  // the clip "Copy its rhythm" named, for "Play in the copied rhythm"
    int melodyVariation_ = 0;             // the last tune "Another melody sketch" wrote (1 to 7)
    std::set<std::string> moreClips_;     // selected with Shift-click, besides selectedClip_
    std::vector<std::string> selTracks_;  // the tracks the time selection spans (empty: all)
    bool splitTool_ = false;
    struct Copied {
        std::string track;  // where it was copied from
        Clip clip;
    };
    std::optional<Copied> clipboard_;
    double selStart_ = 0.0, selEnd_ = 0.0;  // time selection in seconds; empty when equal

    std::unique_ptr<Ruler> ruler_;
    std::unique_ptr<MarkerLane> markerLane_;
    std::unique_ptr<ChordLane> chordLane_;
    bool chordsWanted_ = false, chordsHidden_ = false;
    void showChordLane();
    std::unique_ptr<Rows> rows_;
    juce::Viewport viewport_;
    juce::ScrollBar hScroll_{false};
    std::map<const AudioData*, std::vector<float>> peaks_;

    nlohmann::json trackLayout_;
    int headerWidth_ = 380, defaultHeight_ = 72;
    bool headerRight_ = false;
    std::map<std::string, int> heights_;  // per track, from the project
    std::string heightsSeen_;             // the project's ui JSON they were read from
};

}  // namespace signalbox::app
