// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <nlohmann/json_fwd.hpp>

#include "signalbox/api/ThemeTokens.h"

namespace signalbox::app {

// The theme in use, as plain JUCE values. Every view draws with these and
// nothing else, so a theme file can restyle the whole app:
//
//   const auto& t = Theme::current();
//   g.setColour(t.panel);
//   g.setFont(t.font(t.smallFontSize));
//
// The fields are the tokens in ThemeTokens.h. When the theme changes, every
// window gets a lookAndFeelChanged() and a repaint; components that cache
// colours (setColour on child widgets) refresh them there.
struct Theme {
#define SB_FIELD(name, def, desc) juce::Colour name;
    SIGNALBOX_THEME_COLOURS(SB_FIELD)
#undef SB_FIELD
#define SB_FIELD(name, def, desc) juce::String name;
    SIGNALBOX_THEME_FONTS(SB_FIELD)
#undef SB_FIELD
#define SB_FIELD(name, def, desc) float name = static_cast<float>(def);
    SIGNALBOX_THEME_METRICS(SB_FIELD)
#undef SB_FIELD

    juce::String id = "dark", name = "Dark";
    bool dark = true;

    juce::Font font(float size = 0.0f, bool bold = false) const;
    juce::Font mono(float size = 0.0f, bool bold = false) const;
    // The colour of the n-th clock (0-based), from clock1..clock6.
    juce::Colour clockColour(int index) const;
    // A meter colour for a level in dB.
    juce::Colour meterColour(float db) const;

    static const Theme& current();
    // Switches to a resolved theme (theme.get's answer) and redraws every window.
    static void apply(const nlohmann::json& resolved);
    // The built-in dark theme, used until the theme store answers.
    static Theme defaults();
};

// The LookAndFeel that maps theme tokens onto JUCE's widgets and draws
// faders, knobs and buttons in the theme's shapes. One instance is the
// app's default look and feel.
class ThemeLookAndFeel final : public juce::LookAndFeel_V4 {
public:
    ThemeLookAndFeel();
    void refresh();  // copy the current theme's colours into the colour ids

    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour& background, bool highlighted,
                              bool down) override;
    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
    juce::Font getLabelFont(juce::Label&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    // Linear faders have a 12 px cap, so their travel stops half a cap from each end.
    int getSliderThumbRadius(juce::Slider& s) override;
    void drawLinearSlider(juce::Graphics&, int x, int y, int width, int height, float pos, float minPos, float maxPos,
                          juce::Slider::SliderStyle, juce::Slider&) override;
    void drawRotarySlider(juce::Graphics&, int x, int y, int width, int height, float pos, float startAngle,
                          float endAngle, juce::Slider&) override;
    void drawComboBox(juce::Graphics&, int width, int height, bool down, int bx, int by, int bw, int bh,
                      juce::ComboBox&) override;

    static ThemeLookAndFeel& instance();
};

// Gives a toggle button a role, which picks its "on" colour from the theme:
// "mute", "solo", "record", "automation", "play" or "accent".
void setRole(juce::Button& b, const char* role);

// Marks a slider as moved by automation, so it is drawn in the automation colour.
void setAutomated(juce::Slider& s, bool automated);

}  // namespace signalbox::app
