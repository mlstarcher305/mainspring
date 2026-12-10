// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Small reusable pieces for the mixer and editors: a slider that knows its
// control's unit and offers a right-click menu, and a level meter. They draw
// only with theme tokens, so they restyle with the theme.
#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>

#include "signalbox/MixerTypes.h"

namespace signalbox::app {

// "-6.0 dB", "75 %", "440 Hz", "C" (centred pan), "on".
juce::String formatControl(const ControlSpec& c, double value);
// Parses what someone typed into a control's text box, in its unit.
double parseControl(const ControlSpec& c, const juce::String& text);

// A fader or knob for one control: range, skew, default and text from the
// control's spec. Right-click calls onMenu instead of moving it.
class ControlSlider final : public juce::Slider {
public:
    ControlSlider() = default;
    void configure(const ControlSpec& c, bool vertical);
    std::function<void()> onMenu;
    bool highlighted = false;  // MIDI learn is waiting for this control

    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void paintOverChildren(juce::Graphics& g) override;

private:
    bool menuClick_ = false;
};

// A button that offers a right-click menu (for toggle controls).
class ControlButton final : public juce::TextButton {
public:
    std::function<void()> onMenu;
    bool highlighted = false;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void paintOverChildren(juce::Graphics& g) override;

private:
    bool menuClick_ = false;
};

// A stereo level meter: peak bars with the RMS drawn over them, a clip
// light on top (click to clear), and optionally a dB scale beside it.
class LevelMeter final : public juce::Component, public juce::SettableTooltipClient {
public:
    void setLevels(const float peak[2], const float rms[2], bool clipped);
    void setShowScale(bool show) { showScale_ = show; }
    std::function<void()> onClipClicked;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;

    // dB to 0..1 of the meter height: -60 dB at the bottom, +6 at the top.
    static float position(float db);
    static constexpr int kScaleWidth = 18;

private:
    float peak_[2] = {0, 0}, rms_[2] = {0, 0};
    bool clipped_ = false;
    bool showScale_ = false;
};

}  // namespace signalbox::app
