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
    auto toDb = [](float v) { return v > 0.000001f ? 20.0f * std::log10(v) : -120.0f; };
    if (getWidth() > getHeight() * 2) {
        // Lying down (a mixer row in a side rail): bars grow left to right,
        // the clip light on the right end.
        const auto light = r.removeFromRight(5.0f);
        r.removeFromRight(2.0f);
        g.setColour(clipped_ ? t.meterHigh : t.meterBack);
        g.fillRoundedRectangle(light, 1.5f);
        const float gap = 1.0f;
        const float h = (r.getHeight() - gap) / 2.0f;
        for (int c = 0; c < 2; ++c) {
            const auto bar = juce::Rectangle<float>(r.getX(), r.getY() + static_cast<float>(c) * (h + gap), r.getWidth(), h);
            g.setColour(t.meterBack);
            g.fillRect(bar);
            const float right = bar.getX() + bar.getWidth() * position(toDb(peak_[c]));
            const float x18 = bar.getX() + bar.getWidth() * position(-18.0f);
            const float x6 = bar.getX() + bar.getWidth() * position(-6.0f);
            auto zone = [&](float from, float to, juce::Colour col) {
                const float b = std::min(right, to);
                if (b > from) {
                    g.setColour(col);
                    g.fillRect(from, bar.getY(), b - from, bar.getHeight());
                }
            };
            zone(bar.getX(), x18, t.meterLow);
            zone(x18, x6, t.meterMid);
            zone(x6, bar.getRight(), t.meterHigh);
            const float rm = position(toDb(rms_[c]));
            if (rm > 0.0f) {
                g.setColour(t.meterRms);
                g.fillRect(bar.getX() + bar.getWidth() * rm - 1.0f, bar.getY(), 2.0f, bar.getHeight());
            }
        }
        return;
    }
    auto scale = showScale_ ? r.removeFromRight(static_cast<float>(kScaleWidth)) : juce::Rectangle<float>();
    const auto light = r.removeFromTop(5.0f);
    r.removeFromTop(2.0f);
    g.setColour(clipped_ ? t.meterHigh : t.meterBack);
    g.fillRoundedRectangle(light, 1.5f);

    const float gap = 1.0f;
    const float w = (r.getWidth() - gap) / 2.0f;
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

// ------------------------------------------------------------------ drag number

DragNumber::DragNumber() {
    setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    setWantsKeyboardFocus(false);
    setRepaintsOnMouseActivity(true);
}

void DragNumber::setRange(double min, double max, double coarse, double fine) {
    min_ = min;
    max_ = max;
    coarse_ = coarse;
    fine_ = fine;
    value_ = juce::jlimit(min_, max_, value_);
    repaint();
}

void DragNumber::setValue(double v, bool notify) {
    v = juce::jlimit(min_, max_, v);
    if (juce::exactlyEqual(v, value_)) return;
    value_ = v;
    repaint();
    if (notify && onChange) onChange(value_);
}

double DragNumber::snap(double raw, bool fineMode, double coarse, double fine) {
    const double step = fineMode ? fine : coarse;
    return step > 0 ? std::round(raw / step) * step : raw;
}

juce::String DragNumber::text() const {
    // Whole numbers read as "120"; fine values keep their decimals ("120.25").
    const bool whole = std::abs(value_ - std::round(value_)) < 1e-6;
    const int decimals = fine_ >= 1.0 ? 0 : static_cast<int>(std::ceil(-std::log10(fine_) - 1e-9));
    auto s = whole ? juce::String(static_cast<int>(std::round(value_))) : juce::String(value_, decimals);
    if (!whole) s = s.trimCharactersAtEnd("0").trimCharactersAtEnd(".");
    return s;
}

void DragNumber::commit(double v) {
    v = juce::jlimit(min_, max_, v);
    if (juce::exactlyEqual(v, value_)) return;
    value_ = v;
    repaint();
    if (onChange) onChange(value_);
}

void DragNumber::paint(juce::Graphics& g) {
    const auto& t = Theme::current();
    auto r = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(dragging_ ? t.field.brighter(0.08f) : isMouseOver() ? t.field.brighter(0.04f) : t.field);
    g.fillRoundedRectangle(r, t.radius);
    g.setColour(dragging_ ? t.accent : t.border);
    g.drawRoundedRectangle(r, t.radius, t.borderWidth > 0 ? t.borderWidth : 1.0f);
    if (editor_) return;
    const float size = fontSize_ > 0 ? fontSize_ : std::min(t.titleFontSize, static_cast<float>(getHeight()) * 0.6f);
    auto area = getLocalBounds().reduced(6, 0);
    if (suffix_.isNotEmpty()) {
        g.setFont(t.font(t.smallFontSize));
        g.setColour(t.textDim);
        const int w = juce::GlyphArrangement::getStringWidthInt(t.font(t.smallFontSize), suffix_) + 2;
        g.drawText(suffix_, area.removeFromRight(w), juce::Justification::centredRight);
    }
    g.setColour(isEnabled() ? t.text : t.textDim);
    g.setFont(t.mono(size, true));
    g.drawText(text(), area, juce::Justification::centredRight);
}

void DragNumber::mouseDown(const juce::MouseEvent& e) {
    if (!isEnabled()) return;
    dragging_ = true;
    raw_ = value_;
    lastY_ = e.position.y;
    repaint();
}

void DragNumber::mouseDrag(const juce::MouseEvent& e) {
    if (!dragging_) return;
    const bool fineMode = e.mods.isCommandDown();
    // Up is more. Coarse: one step every 3 pixels; fine: one fine step per pixel.
    const float dy = lastY_ - e.position.y;
    lastY_ = e.position.y;
    raw_ += fineMode ? dy * fine_ : dy * coarse_ / 3.0;
    raw_ = juce::jlimit(min_, max_, raw_);
    commit(snap(raw_, fineMode, coarse_, fine_));
}

void DragNumber::mouseUp(const juce::MouseEvent&) {
    dragging_ = false;
    repaint();
}

void DragNumber::mouseDoubleClick(const juce::MouseEvent&) {
    if (!isEnabled()) return;
    editor_ = std::make_unique<juce::TextEditor>();
    editor_->setJustification(juce::Justification::centredRight);
    editor_->setFont(Theme::current().mono(std::min(Theme::current().titleFontSize, static_cast<float>(getHeight()) * 0.6f), true));
    editor_->setText(text(), false);
    editor_->selectAll();
    editor_->onReturnKey = [this] { closeEditor(true); };
    editor_->onEscapeKey = [this] { closeEditor(false); };
    editor_->onFocusLost = [this] { closeEditor(true); };
    addAndMakeVisible(*editor_);
    resized();
    editor_->grabKeyboardFocus();
}

void DragNumber::closeEditor(bool apply) {
    if (!editor_) return;
    const auto typed = editor_->getText().retainCharacters("0123456789.-");
    // Defer the delete: this is called from the editor's own callbacks.
    juce::MessageManager::callAsync([safe = juce::Component::SafePointer<DragNumber>(this)] {
        if (safe) {
            safe->editor_.reset();
            safe->repaint();
        }
    });
    if (apply && typed.isNotEmpty()) commit(snap(typed.getDoubleValue(), true, coarse_, fine_));
}

void DragNumber::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    if (!isEnabled() || std::abs(w.deltaY) < 1e-4f) return;
    const double step = e.mods.isCommandDown() ? fine_ * 10.0 : coarse_;
    commit(snap(value_ + (w.deltaY > 0 ? step : -step), e.mods.isCommandDown(), coarse_, fine_));
}

void DragNumber::resized() {
    if (editor_) editor_->setBounds(getLocalBounds().reduced(2));
}

}  // namespace signalbox::app
