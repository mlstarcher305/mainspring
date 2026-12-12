// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Small reusable pieces for the mixer and editors: a slider that knows its
// control's unit and offers a right-click menu, and a level meter. They draw
// only with theme tokens, so they restyle with the theme.
#pragma once

#include <algorithm>
#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>

#include "signalbox/MixerTypes.h"

namespace signalbox::app {

// "-6.0 dB", "75 %", "440 Hz", "C" (centred pan), "on".
juce::String formatControl(const ControlSpec& c, double value);
// "Type a value...": a small box holding a knob's value as the knob shows it,
// ready to type over. `set` gets what was typed, kept inside the knob's range.
// `start` replaces the knob's own text in the box, for a knob whose text
// cannot be read back as a number (a plugin's own words).
void askSliderValue(juce::Slider& slider, const juce::String& title, std::function<void(double)> set,
                    const juce::String& start = {});
// A parameter's value with its unit: "-18.0 dB", "632 Hz", "1.20 kHz", "35 ms".
juce::String formatParameter(const ParameterInfo& p, double value);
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
// light on top (click to clear), and optionally a dB scale beside it. When
// it is much wider than tall it lies down: bars grow left to right.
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

// A number you drag up and down, like a tempo field in Ableton or Logic.
// Dragging moves in whole steps (`coarse`, 1 for BPM); holding Cmd or Shift
// while dragging moves in fine steps (`fine`, 0.01). Double-click (or, with
// setClickToType, a plain click) to type a value; Alt-click goes back to the
// reset value; the mouse wheel nudges it. onChange fires as it moves.
class DragNumber : public juce::Component, public juce::SettableTooltipClient {
public:
    DragNumber();
    void setRange(double min, double max, double coarse = 1.0, double fine = 0.01);
    void setValue(double v, bool notify = false);
    double getValue() const { return value_; }
    void setSuffix(const juce::String& s) { suffix_ = s; repaint(); }
    void setFontSize(float size) { fontSize_ = size; repaint(); }
    // Pixels of mouse travel per coarse step (default 3).
    void setPixelsPerStep(double px) { pixelsPerStep_ = std::max(0.1, px); }
    // Alt-click sets this value (default: none).
    void setResetValue(double v) { reset_ = v; hasReset_ = true; }
    // A click that doesn't drag opens the text box (default: double-click).
    void setClickToType(bool on) { clickToType_ = on; }
    bool isDragging() const { return dragging_ || editor_ != nullptr; }
    std::function<void(double)> onChange;
    std::function<void()> onDragStart, onDragEnd;
    std::function<void()> onMenu;  // right-click; without it right-click does nothing
    // How the value reads, and what typed text means (both in this field's
    // units). Default: the number as is, and the digits typed.
    std::function<juce::String(double)> formatter;
    std::function<double(const juce::String&)> parser;
    bool highlighted = false;  // MIDI learn is waiting for this control
    bool automated = false;    // automation is moving it

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;
    void resized() override;

    // The value a drag lands on: whole coarse steps, or fine steps with Cmd.
    static double snap(double raw, bool fineMode, double coarse, double fine);
    juce::String text() const;
    void showEditor();

protected:
    void commit(double v);

private:
    void closeEditor(bool apply);

    double value_ = 120.0, min_ = 30.0, max_ = 300.0, coarse_ = 1.0, fine_ = 0.01;
    double raw_ = 120.0;  // the unrounded value under the mouse while dragging
    double pixelsPerStep_ = 3.0, reset_ = 0.0;
    float lastY_ = 0.0f, fontSize_ = 0.0f;
    bool dragging_ = false, moved_ = false, menuClick_ = false, hasReset_ = false, clickToType_ = false;
    juce::String suffix_;
    std::unique_ptr<juce::TextEditor> editor_;
};

// A control's value as a DragNumber: a gain in dB (the value is still the
// linear gain; the bottom of the range reads -inf), or any other control in
// its own unit. Drag up/down, Cmd or Shift for fine, click to type, Alt-click
// for 0 dB (or the control's default). Replaces the old gain faders.
class ControlNumber final : public DragNumber {
public:
    ControlNumber();
    void configure(const ControlSpec& c);
    // In the control's own units (linear gain for dB).
    void setControlValue(double v);
    double controlValue() const { return fromDisplay(getValue()); }
    std::function<void(double)> onControlChange;

    static constexpr double kFloorDb = -70.0;  // at or below reads -inf (gain 0)
    double toDisplay(double v) const;
    double fromDisplay(double d) const;

private:
    ControlSpec spec_;
    bool db_ = false;
};

}  // namespace signalbox::app
