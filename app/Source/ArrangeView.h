// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include <optional>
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
    virtual void openEditors(const std::string& trackId) = 0;
    virtual void openPianoRoll(const std::string& trackId, const std::string& clipId) = 0;
    virtual void openAudioEditor(const std::string& trackId, const std::string& clipId) = 0;
    virtual void log(const juce::String& line) = 0;
};

// The arrange view: a ruler, then one row per track with its controls on the
// left and its clips on a timeline on the right.
//
// The horizontal axis is seconds from the start of the timeline. Every track
// draws the bar lines of its own clock, so tracks on different clocks show
// different grids side by side. Clips are placed in quarters of their track's
// clock and drawn where that clock puts them at its current tempo.
class ArrangeView final : public juce::Component, private juce::ScrollBar::Listener {
public:
    explicit ArrangeView(ArrangeHost& host);
    ~ArrangeView() override;

    // Called by the window's timer with a fresh snapshot.
    void update(const SessionState& state);

    void resized() override;
    void paint(juce::Graphics& g) override;
    bool keyPressed(const juce::KeyPress& key) override;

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

    static constexpr int kHeaderWidth = 380;
    static constexpr int kRowHeight = 72;
    static constexpr int kRulerHeight = 34;

private:
    bool locked_ = false;
    class Ruler;
    class TrackRow;
    class Rows;
    friend class Ruler;
    friend class TrackRow;

    void scrollBarMoved(juce::ScrollBar*, double newRangeStart) override;
    void rebuildRows();
    void updateScrollRange();

    double xToSeconds(float x) const { return viewStart_ + x / pixelsPerSecond_; }
    float secondsToX(double s) const { return static_cast<float>((s - viewStart_) * pixelsPerSecond_); }
    void zoom(float factor, float anchorX);
    // The clock whose bars the ruler shows and loops snap to: the selected
    // track's, else the first one.
    std::string referenceClock() const;
    // Snaps a time to the reference clock's beats (finer when zoomed in).
    // `free` (Alt held) leaves it where it is.
    double snapSeconds(double seconds, bool free) const;
    void setTimeSelection(double a, double b);
    const std::vector<float>& peaksFor(const AudioData& audio);

    ArrangeHost& host_;
    SessionState state_;
    std::vector<std::string> rowIds_;
    double pixelsPerSecond_ = 60.0;
    double viewStart_ = 0.0;
    std::string selectedTrack_, selectedClip_;
    double selStart_ = 0.0, selEnd_ = 0.0;  // time selection in seconds; empty when equal

    std::unique_ptr<Ruler> ruler_;
    std::unique_ptr<Rows> rows_;
    juce::Viewport viewport_;
    juce::ScrollBar hScroll_{false};
    std::map<const AudioData*, std::vector<float>> peaks_;
};

}  // namespace signalbox::app
