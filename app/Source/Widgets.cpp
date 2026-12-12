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
    if (c.kind == "meter") {
        // A readout's value is already in its unit (dB is dB, not a gain to convert).
        const double span = std::abs(c.max - c.min);
        juce::String text(v, span >= 100 ? 0 : span >= 10 ? 1 : 2);
        if (!c.unit.empty()) text << (c.unit == "%" ? "" : " ") << juce::String(c.unit);
        return text;
    }
    if (c.gainInDb()) {
        if (v <= 0.00001) return "-inf dB";
        const double db = 20.0 * std::log10(v);
        return (db > 0.05 ? "+" : "") + juce::String(db, 1) + " dB";
    }
    if (c.unit == "dB") return (v > 0.05 ? "+" : "") + juce::String(v, 1) + " dB";
    if (c.target == "pan" && c.unit.empty()) {
        if (std::abs(v) < 0.005) return "C";
        return juce::String(std::round(std::abs(v) * 100.0)) + (v < 0 ? " L" : " R");
    }
    if (c.unit == "Hz" && std::abs(v) >= 1000.0) return juce::String(v / 1000.0, 2) + " kHz";
    const double range = c.skewed() && c.unit != "%" ? std::abs(v) : std::abs(c.max - c.min);
    const int decimals = range >= 100 ? 0 : range >= 10 ? 1 : 2;
    juce::String s(v, decimals);
    if (!c.unit.empty()) s << (c.unit == "%" ? "" : " ") << juce::String(c.unit);
    return s;
}

juce::String formatParameter(const ParameterInfo& p, double v) {
    if (p.unit == "Hz" && std::abs(v) >= 1000.0) return juce::String(v / 1000.0, 2) + " kHz";
    const double size = p.skewed() ? std::abs(v) : std::abs(p.max - p.min);
    juce::String s(v, size >= 100 ? 0 : size >= 10 ? 1 : 2);
    if (p.unit == "dB" && v > 0.05) s = "+" + s;
    if (!p.unit.empty()) s << (p.unit == "%" ? "" : " ") << juce::String(p.unit);
    return s;
}

void askSliderValue(juce::Slider& slider, const juce::String& title, std::function<void(double)> set, const juce::String& start) {
    auto* w = new juce::AlertWindow(title, "", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor("value", start.isNotEmpty() ? start : slider.getTextFromValue(slider.getValue()));
    w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    juce::Component::SafePointer<juce::Slider> safe(&slider);
    w->enterModalState(true, juce::ModalCallbackFunction::create([safe, w, set = std::move(set)](int result) {
        if (!safe || result != 1) return;
        const auto text = w->getTextEditorContents("value").trim();
        if (!text.containsAnyOf("0123456789")) return;
        set(juce::jlimit(safe->getMinimum(), safe->getMaximum(), safe->getValueFromText(text)));
    }), true);
    // Ready to type over, without a click first.
    if (auto* editor = w->getTextEditor("value")) {
        editor->grabKeyboardFocus();
        editor->selectAll();
    }
}

double parseControl(const ControlSpec& c, const juce::String& text) {
    const auto t = text.trim();
    if (c.gainInDb()) {
        if (t.containsIgnoreCase("inf")) return 0.0;
        return std::pow(10.0, t.retainCharacters("-+0123456789.").getDoubleValue() / 20.0);
    }
    if (c.target == "pan" && c.unit.empty()) {
        if (t.equalsIgnoreCase("c")) return 0.0;
        const double v = t.retainCharacters("0123456789.").getDoubleValue() / 100.0;
        return t.containsIgnoreCase("l") ? -v : v;
    }
    const double number = t.retainCharacters("-+0123456789.").getDoubleValue();
    return c.unit == "Hz" && t.containsIgnoreCase("k") ? number * 1000.0 : number;
}

// ------------------------------------------------------------------ ControlSlider

void ControlSlider::configure(const ControlSpec& c, bool vertical) {
    setSliderStyle(vertical ? juce::Slider::LinearVertical : juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    setRange(c.min, c.max);
    if (c.skewed()) setSkewFactorFromMidPoint(c.mid);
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
    if (formatter) return formatter(value_);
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
    auto fill = dragging_ && moved_ ? t.field.brighter(0.08f) : isMouseOver() ? t.field.brighter(0.04f) : t.field;
    if (automated) fill = fill.interpolatedWith(t.accent, 0.18f);
    g.setColour(fill);
    g.fillRoundedRectangle(r, t.radius);
    g.setColour(highlighted || (dragging_ && moved_) ? t.accent : t.border);
    g.drawRoundedRectangle(r, t.radius, highlighted ? 2.0f : t.borderWidth > 0 ? t.borderWidth : 1.0f);
    if (editor_) return;
    const float size = fontSize_ > 0 ? fontSize_ : std::min(t.titleFontSize, static_cast<float>(getHeight()) * 0.6f);
    auto area = getLocalBounds().reduced(std::min(6, getWidth() / 10), 0);
    const auto label = text();
    const auto font = t.mono(size, true);
    if (suffix_.isNotEmpty()) {
        const int w = juce::GlyphArrangement::getStringWidthInt(t.font(t.smallFontSize), suffix_) + 2;
        // Drop the unit before the number when the field is too narrow for both.
        if (juce::GlyphArrangement::getStringWidthInt(font, label) + w <= area.getWidth()) {
            g.setFont(t.font(t.smallFontSize));
            g.setColour(t.textDim);
            g.drawText(suffix_, area.removeFromRight(w), juce::Justification::centredRight);
        }
    }
    g.setColour(isEnabled() ? t.text : t.textDim);
    g.setFont(font);
    g.drawFittedText(label, area, juce::Justification::centredRight, 1, 0.7f);
}

void DragNumber::mouseDown(const juce::MouseEvent& e) {
    menuClick_ = e.mods.isPopupMenu();
    if (menuClick_) {
        if (onMenu) onMenu();
        return;
    }
    if (!isEnabled()) return;
    if (e.mods.isAltDown() && hasReset_) {
        menuClick_ = true;  // a reset, not the start of a drag or a click to type
        if (onDragStart) onDragStart();
        commit(reset_);
        if (onDragEnd) onDragEnd();
        return;
    }
    dragging_ = true;
    moved_ = false;
    raw_ = value_;
    lastY_ = e.position.y;
    if (onDragStart) onDragStart();
    repaint();
}

void DragNumber::mouseDrag(const juce::MouseEvent& e) {
    if (!dragging_ || menuClick_) return;
    // A click that wobbles a pixel is still a click.
    if (!moved_ && e.getDistanceFromDragStartY() == 0) return;
    if (!moved_ && std::abs(e.getDistanceFromDragStartY()) < 2 && clickToType_) return;
    moved_ = true;
    const bool fineMode = e.mods.isCommandDown() || e.mods.isShiftDown();
    // Up is more. Coarse: one step every pixelsPerStep_ pixels; fine: one fine step per pixel.
    const float dy = lastY_ - e.position.y;
    lastY_ = e.position.y;
    raw_ += fineMode ? dy * fine_ : dy * coarse_ / pixelsPerStep_;
    raw_ = juce::jlimit(min_, max_, raw_);
    // The ends are always reachable, whatever the step.
    const double v = raw_ <= min_ ? min_ : raw_ >= max_ ? max_ : snap(raw_, fineMode, coarse_, fine_);
    commit(v);
}

void DragNumber::mouseUp(const juce::MouseEvent&) {
    if (menuClick_) {
        menuClick_ = false;
        return;
    }
    if (!dragging_) return;
    dragging_ = false;
    if (onDragEnd) onDragEnd();
    repaint();
    if (clickToType_ && !moved_) showEditor();
}

void DragNumber::mouseDoubleClick(const juce::MouseEvent& e) {
    if (!clickToType_ && !e.mods.isAltDown() && !e.mods.isPopupMenu()) showEditor();
}

void DragNumber::showEditor() {
    if (!isEnabled() || editor_) return;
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
    const auto typed = editor_->getText();
    // Defer the delete: this is called from the editor's own callbacks.
    juce::MessageManager::callAsync([safe = juce::Component::SafePointer<DragNumber>(this)] {
        if (safe) {
            safe->editor_.reset();
            safe->repaint();
        }
    });
    if (!apply) return;
    if (parser) {
        if (typed.trim().isEmpty()) return;
        const double v = parser(typed);
        if (onDragStart) onDragStart();
        commit(v <= min_ ? min_ : snap(v, true, coarse_, fine_));
        if (onDragEnd) onDragEnd();
        return;
    }
    const auto digits = typed.retainCharacters("0123456789.-");
    if (digits.isNotEmpty()) commit(snap(digits.getDoubleValue(), true, coarse_, fine_));
}

void DragNumber::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    if (!isEnabled() || std::abs(w.deltaY) < 1e-4f) return;
    const bool fine = e.mods.isCommandDown() || e.mods.isShiftDown();
    const double step = fine ? fine_ * 10.0 : coarse_;
    commit(snap(value_ + (w.deltaY > 0 ? step : -step), fine, coarse_, fine_));
}

void DragNumber::resized() {
    if (editor_) editor_->setBounds(getLocalBounds().reduced(2));
}

// ------------------------------------------------------------------ control number

ControlNumber::ControlNumber() {
    setClickToType(true);
    DragNumber::onChange = [this](double d) {
        if (onControlChange) onControlChange(fromDisplay(d));
    };
}

double ControlNumber::toDisplay(double v) const {
    if (!db_) return v;
    if (v <= 0.0) return kFloorDb;
    return std::max(kFloorDb, 20.0 * std::log10(v));
}

double ControlNumber::fromDisplay(double d) const {
    if (!db_) return d;
    if (d <= kFloorDb + 1e-9) return 0.0;
    return std::pow(10.0, d / 20.0);
}

void ControlNumber::configure(const ControlSpec& c) {
    spec_ = c;
    db_ = c.gainInDb();
    if (db_) {
        const double top = c.max > 0 ? 20.0 * std::log10(static_cast<double>(c.max)) : 0.0;
        setRange(kFloorDb, std::max(0.0, top), 0.5, 0.1);
        setPixelsPerStep(2.0);  // a quarter dB per pixel; Cmd/Shift: a tenth
        setSuffix("dB");
        // Unity is the home for a gain; a range that can't reach it uses its default.
        setResetValue(c.min <= 1.0f && c.max >= 1.0f ? 0.0 : toDisplay(c.defaultValue));
        formatter = [](double d) {
            if (d <= kFloorDb + 1e-9) return juce::String("-inf");
            if (std::abs(d) < 0.05) return juce::String("0.0");
            return (d > 0 ? "+" : "") + juce::String(d, 1);
        };
        parser = [this](const juce::String& t) { return toDisplay(parseControl(spec_, t)); };
    } else {
        const double range = std::max(1e-6, static_cast<double>(c.max - c.min));
        setRange(c.min, c.max, range / 100.0, range / 1000.0);
        setPixelsPerStep(1.5);
        setSuffix({});
        setResetValue(c.defaultValue);
        formatter = [c](double v) { return formatControl(c, v); };
        parser = [c](const juce::String& t) { return parseControl(c, t); };
    }
    setTooltip(juce::String(c.label) + ": drag up or down (Cmd or Shift for fine), click to type, Alt-click for "
               + (db_ ? juce::String("0 dB") : juce::String("the default")) + ". Right-click: MIDI learn and more.");
}

void ControlNumber::setControlValue(double v) {
    if (isDragging()) return;
    setValue(toDisplay(v), false);
}

}  // namespace signalbox::app
