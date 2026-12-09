// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Widgets.h"

#include <cmath>

#include "Theme.h"

namespace signalbox::app {

namespace {
const Theme& T() { return Theme::current(); }
}  // namespace

juce::String formatControl(const ControlSpec& c, double v) {
    if (c.kind == "toggle") return v >= (c.min + c.max) * 0.5 ? "on" : "off";
    if (c.unit == "dB") {
        if (v <= 0.00001) return "-inf dB";
        const double db = 20.0 * std::log10(v);
        return (db > 0.05 ? "+" : "") + juce::String(db, 1) + " dB";
    }
    if (c.target == "pan" && c.unit.empty()) {
        if (std::abs(v) < 0.005) return "C";
        return juce::String(std::round(std::abs(v) * 100.0)) + (v < 0 ? " L" : " R");
    }
    const double range = std::abs(c.max - c.min);
    const int decimals = range >= 100 ? 0 : range >= 10 ? 1 : 2;
    juce::String s(v, decimals);
    if (!c.unit.empty()) s << (c.unit == "%" ? "" : " ") << juce::String(c.unit);
    return s;
}

double parseControl(const ControlSpec& c, const juce::String& text) {
    const auto t = text.trim();
    if (c.unit == "dB") {
        if (t.containsIgnoreCase("inf")) return 0.0;
        return std::pow(10.0, t.retainCharacters("-+0123456789.").getDoubleValue() / 20.0);
    }
    if (c.target == "pan" && c.unit.empty()) {
        if (t.equalsIgnoreCase("c")) return 0.0;
        const double v = t.retainCharacters("0123456789.").getDoubleValue() / 100.0;
        return t.containsIgnoreCase("l") ? -v : v;
    }
    return t.retainCharacters("-+0123456789.").getDoubleValue();
}

// ------------------------------------------------------------------ ControlSlider

void ControlSlider::configure(const ControlSpec& c, bool vertical) {
    setSliderStyle(vertical ? juce::Slider::LinearVertical : juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    setRange(c.min, c.max);
    if (c.mid > c.min && c.mid < c.max) setSkewFactorFromMidPoint(c.mid);
    setDoubleClickReturnValue(true, c.defaultValue);
    textFromValueFunction = [c](double v) { return formatControl(c, v); };
    valueFromTextFunction = [c](const juce::String& t) { return parseControl(c, t); };
    setPopupDisplayEnabled(true, true, nullptr);
    setTooltip(juce::String(c.label) + " (" + juce::String(c.target) + "). Double-click: default. Right-click: MIDI learn and more.");
}

void ControlSlider::mouseDown(const juce::MouseEvent& e) {
    menuClick_ = e.mods.isPopupMenu();
    if (menuClick_) {
        if (onMenu) onMenu();
        return;
    }
    juce::Slider::mouseDown(e);
}

void ControlSlider::mouseDrag(const juce::MouseEvent& e) {
    if (!menuClick_) juce::Slider::mouseDrag(e);
}

void ControlSlider::mouseUp(const juce::MouseEvent& e) {
    if (!menuClick_) juce::Slider::mouseUp(e);
    menuClick_ = false;
}

void ControlSlider::paintOverChildren(juce::Graphics& g) {
    if (!highlighted) return;
    g.setColour(T().accent);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), T().radius, 2.0f);
}

// ------------------------------------------------------------------ ControlButton

void ControlButton::mouseDown(const juce::MouseEvent& e) {
    menuClick_ = e.mods.isPopupMenu();
    if (menuClick_) {
        if (onMenu) onMenu();
        return;
    }
    juce::TextButton::mouseDown(e);
}

void ControlButton::mouseUp(const juce::MouseEvent& e) {
    if (!menuClick_) juce::TextButton::mouseUp(e);
    menuClick_ = false;
}

void ControlButton::paintOverChildren(juce::Graphics& g) {
    if (!highlighted) return;
    g.setColour(T().accent);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), T().radius, 2.0f);
}

// ------------------------------------------------------------------ LevelMeter

float LevelMeter::position(float db) { return juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 66.0f); }

void LevelMeter::setLevels(const float peak[2], const float rms[2], bool clipped) {
    bool changed = clipped != clipped_;
    for (int c = 0; c < 2; ++c) {
        changed = changed || std::abs(peak[c] - peak_[c]) > 0.0005f || std::abs(rms[c] - rms_[c]) > 0.0005f;
        peak_[c] = peak[c];
        rms_[c] = rms[c];
    }
    clipped_ = clipped;
    if (changed) repaint();
}

void LevelMeter::paint(juce::Graphics& g) {
    const auto& t = T();
    auto r = getLocalBounds().toFloat();
    auto scale = showScale_ ? r.removeFromRight(static_cast<float>(kScaleWidth)) : juce::Rectangle<float>();
    const auto light = r.removeFromTop(5.0f);
    r.removeFromTop(2.0f);
    g.setColour(clipped_ ? t.meterHigh : t.meterBack);
    g.fillRoundedRectangle(light, 1.5f);

    const float gap = 1.0f;
    const float w = (r.getWidth() - gap) / 2.0f;
    auto toDb = [](float v) { return v > 0.000001f ? 20.0f * std::log10(v) : -120.0f; };
    for (int c = 0; c < 2; ++c) {
        const auto bar = juce::Rectangle<float>(r.getX() + static_cast<float>(c) * (w + gap), r.getY(), w, r.getHeight());
        g.setColour(t.meterBack);
        g.fillRect(bar);
        // The peak bar in three colour zones, so a quiet signal stays green.
        const float pk = position(toDb(peak_[c]));
        const float top = bar.getBottom() - bar.getHeight() * pk;
        const float y18 = bar.getBottom() - bar.getHeight() * position(-18.0f);
        const float y6 = bar.getBottom() - bar.getHeight() * position(-6.0f);
        auto zone = [&](float from, float to, juce::Colour col) {
            const float a = std::max(top, to), b = from;
            if (b > a) {
                g.setColour(col);
                g.fillRect(bar.getX(), a, bar.getWidth(), b - a);
            }
        };
        zone(bar.getBottom(), y18, t.meterLow);
        zone(y18, y6, t.meterMid);
        zone(y6, bar.getY(), t.meterHigh);
        // RMS: a brighter line across the bar.
        const float rm = position(toDb(rms_[c]));
        if (rm > 0.0f) {
            g.setColour(t.meterRms);
            const float y = bar.getBottom() - bar.getHeight() * rm;
            g.fillRect(bar.getX(), y, bar.getWidth(), 2.0f);
            g.fillRect(bar.getX(), y, bar.getWidth() * 0.35f, bar.getBottom() - y);
        }
    }
    if (showScale_) {
        g.setFont(t.font(std::max(8.0f, t.smallFontSize - 2.0f)));
        for (float db : {6.0f, 0.0f, -6.0f, -12.0f, -18.0f, -30.0f, -48.0f}) {
            const float y = r.getBottom() - r.getHeight() * position(db);
            g.setColour(std::abs(db) < 0.5f ? t.text : t.textDim);
            g.drawHorizontalLine(static_cast<int>(y), scale.getX(), scale.getX() + 3.0f);
            g.drawText(juce::String(static_cast<int>(std::abs(db))), scale.withY(y - 5.0f).withHeight(10.0f).withTrimmedLeft(3.0f),
                       juce::Justification::centredLeft, false);
        }
    }
}

void LevelMeter::mouseDown(const juce::MouseEvent&) {
    if (onClipClicked) onClipClicked();
}

}  // namespace signalbox::app
