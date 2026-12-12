// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Automation lanes in the arrange view (ArrangeView's own, not a public
// component): one row under a track or a group for each target shown.
#pragma once

#include "ArrangeView.h"

namespace signalbox::app {

// One automation lane: a header (what it moves, the strip's automation mode,
// its value at the playhead, re-enable after a hand override) beside the
// lane with its breakpoints on the strip's clock.
//
// Mouse: click to add a point (on the line it takes the line's value), drag
// points (the selection moves together; Alt for free time, Shift-drag for
// fine values), double-click a point to delete it, Shift-drag on empty space
// to select, Alt-drag a segment to bend it, Cmd-drag (or the pencil) to draw.
// Keys: Delete, Cmd-A, Cmd-C, Cmd-V (at the playhead), Cmd-D.
class ArrangeView::AutoLane final : public juce::Component, public juce::SettableTooltipClient {
public:
    AutoLane(ArrangeView& owner, std::string strip, std::string target);
    ~AutoLane() override;

    const std::string& strip() const { return strip_; }
    const std::string& target() const { return target_; }
    void setPlace(int depth, std::vector<int> guides);
    // A fresh look at the strip; `clock` is the clock the strip follows.
    void update(const StripInfo& info, const std::string& clock);

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    bool keyPressed(const juce::KeyPress& key) override;

    // Everything a strip can automate, for the target menus: id and label.
    static std::vector<std::pair<std::string, juce::String>> targetsOf(Session& s, const std::string& strip);
    static juce::String labelOf(Session& s, const std::string& strip, const std::string& target);

private:
    struct Range {
        float lo = 0.0f, hi = 1.0f;
        float centre = kNoMid;  // a value drawn halfway up (0 dB for gain), or none
        bool toggle = false;
        juce::String unit;
        bool direct = false;  // a parameter: the value already is in its unit (dB is dB, not a gain)
    };
    Session& session();
    void readRange();
    float toNorm(float v) const;
    float fromNorm(float n) const;
    juce::String format(float v) const;
    juce::Rectangle<int> headerRect() const;
    juce::Rectangle<int> laneRect() const;
    float xOfQuarter(double q) const;  // in this component
    double quarterOfX(float x) const;
    float yOfValue(float v) const;
    float valueOfY(float y) const;
    double snap(double q, bool free) const;
    int pointAt(juce::Point<float> p) const;  // -1 for none
    int segmentAt(juce::Point<float> p) const;  // index of the point starting the segment near p, -1 for none
    bool editable() const;
    void commit(std::vector<AutomationPoint> pts, std::vector<bool> sel);
    void deleteSelected();
    void copySelected();
    void pasteAt(double q);
    void showMenu(const juce::MouseEvent& e);
    void showTargetMenu();
    void showModeMenu();

    ArrangeView& owner_;
    std::string strip_, target_, clock_;
    int depth_ = 0;
    std::vector<int> guides_;
    std::vector<AutomationPoint> pts_;
    std::vector<bool> sel_;
    Range range_;
    AutomationMode mode_ = AutomationMode::Read;
    bool overridden_ = false, recording_ = false, automationOn_ = true;
    juce::String label_;

    juce::TextButton targetButton_, modeButton_, remove_{"x"}, reenable_{"Re-enable"}, pencil_;
    juce::Label value_;

    enum class Drag { None, Points, Bend, Select, Draw };
    Drag drag_ = Drag::None;
    std::vector<AutomationPoint> dragStart_;
    std::vector<bool> dragSel_;
    int grabbed_ = -1;
    double grabQuarter_ = 0.0;
    float grabNorm_ = 0.0f;
    juce::Rectangle<float> band_;
    std::vector<AutomationPoint> drawn_;  // points the pencil put down this drag
    bool inEdit_ = false;
};

}  // namespace signalbox::app
