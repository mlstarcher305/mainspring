// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "signalbox/Session.h"

namespace signalbox::app {

// The editor for one audio clip, docked under the arrange view.
//
// The horizontal axis is the clip's whole source file in seconds; the part
// the clip plays is bright and the rest is dimmed, so trimmed-off sound stays
// in view. One lane per channel (up to two; more are mixed into the second).
// Over the waveform runs the clip's gain envelope: drag the line to add a
// point there, drag a point to move it, double-click an empty spot to add one,
// double-click or right-click a point to delete it. Gain is linear from 0 at
// the bottom to 2 at the top (1, unchanged, in the middle).
// Hits shows where sounds start (transients) at the chosen sensitivity, and
// Slice cuts the clip there. Tools reverses, normalizes, clears the envelope,
// sets fades and switches tempo following. Click inside the played part to
// move the playhead there. Every change goes through Session, so it is
// undoable and the API sees it like any edit.
// Mouse wheel scrolls; with Cmd or Ctrl it zooms. Keys: + and - zoom, F fits
// the whole file.
class AudioEditor final : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit AudioEditor(Session& session);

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
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;
    bool keyPressed(const juce::KeyPress& key) override;

    static constexpr int kToolbarHeight = 28;
    static constexpr int kRulerHeight = 18;

private:
    juce::Rectangle<int> waveArea() const;
    double sourceSeconds() const;
    float secondsToX(double s) const;
    double xToSeconds(float x) const;
    float gainToY(float gain) const;
    float yToGain(float y) const;
    std::pair<int64_t, int64_t> playedFrames() const;
    int pointAt(juce::Point<float> p) const;
    void commitEnvelope(std::vector<GainPoint> points);
    void zoom(double factor, float anchorX);
    void fit();
    void refreshHits();
    void ensureSummary();
    void showTools(bool atMouse = false);  // atMouse: as a right-click menu
    void say(const juce::String& text, bool isError = false);
    double sourceToTimeline(double sourceSecond) const;  // -1 when outside the clip
    double timelineToSource(double seconds) const;       // -1 when outside the clip
    // A source time moved to the window's snap grid on the track's clock
    // (unchanged when snapping is off, `free` is true or it falls outside the clip).
    double snapSource(double sourceSecond, bool free) const;

    Session& session_;
    std::string trackId_, clipId_, clock_;
    std::shared_ptr<const TimeMap> map_;  // the track clock's bars, for snapping
    double bpm_ = 120.0;
    Clip clip_;
    bool hasClip_ = false;
    double viewStart_ = 0.0, viewSeconds_ = 1.0;
    double playheadSource_ = -1.0;

    std::vector<GainPoint> dragEnvelope_;
    int dragPoint_ = -1;
    bool dragging_ = false;
    bool editOpen_ = false;  // an undo group is open for this drag
    bool inserted_ = false;  // the drag began by adding a point
    juce::uint32 saidAt_ = 0;

    bool showHits_ = false;
    std::vector<int64_t> hits_;
    std::string hitsKey_;

    // Min/max of blocks of kSummaryBlock frames per channel, for drawing long
    // files zoomed out without reading every sample.
    static constexpr int kSummaryBlock = 256;
    const AudioData* summaryOf_ = nullptr;
    std::vector<std::vector<float>> summaryMin_, summaryMax_;

    juce::Label title_, hint_;
    juce::TextButton zoomOut_{"-"}, zoomIn_{"+"}, fit_{"Fit"}, hitsButton_{"Hits"}, slice_{"Slice"},
        tools_{"Tools"}, close_{"Close"};
    juce::Slider sensitivity_;
};

}  // namespace signalbox::app
