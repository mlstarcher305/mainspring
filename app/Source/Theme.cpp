// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Theme.h"

#include <cmath>
#include <nlohmann/json.hpp>

#include "signalbox/api/Themes.h"

namespace signalbox::app {

namespace {

juce::Colour colourFrom(const std::string& text, juce::Colour fallback) {
    uint32_t argb = 0;
    if (!api::ThemeStore::parseColour(text, argb)) return fallback;
    return juce::Colour(argb);
}

// A font family the theme names, if this computer has it; else "" (the
// system font), so a theme made on a Mac still shows text elsewhere.
juce::String installed(const juce::String& family) {
    if (family.isEmpty()) return {};
    static const juce::StringArray names = juce::Font::findAllTypefaceNames();
    for (const auto& n : names)
        if (n.equalsIgnoreCase(family)) return n;
    return {};
}

Theme& mutableCurrent() {
    static Theme t = Theme::defaults();
    return t;
}

}  // namespace

Theme Theme::defaults() {
    Theme t;
#define SB_FIELD(name, def, desc) t.name = colourFrom(def, juce::Colours::magenta);
    SIGNALBOX_THEME_COLOURS(SB_FIELD)
#undef SB_FIELD
#define SB_FIELD(name, def, desc) t.name = def;
    SIGNALBOX_THEME_FONTS(SB_FIELD)
#undef SB_FIELD
    return t;
}

const Theme& Theme::current() { return mutableCurrent(); }

void Theme::apply(const nlohmann::json& j) {
    Theme t = defaults();
    try {
        t.id = j.value("id", std::string("dark"));
        t.name = j.value("name", std::string("Dark"));
        t.dark = j.value("dark", true);
        const auto& c = j.at("colors");
        const auto& f = j.at("fonts");
        const auto& m = j.at("metrics");
#define SB_FIELD(name, def, desc) \
    if (c.contains(#name) && c[#name].is_string()) t.name = colourFrom(c[#name].get<std::string>(), t.name);
        SIGNALBOX_THEME_COLOURS(SB_FIELD)
#undef SB_FIELD
#define SB_FIELD(name, def, desc) \
    if (f.contains(#name) && f[#name].is_string()) t.name = juce::String(f[#name].get<std::string>());
        SIGNALBOX_THEME_FONTS(SB_FIELD)
#undef SB_FIELD
#define SB_FIELD(name, def, desc) \
    if (m.contains(#name) && m[#name].is_number()) t.name = m[#name].get<float>();
        SIGNALBOX_THEME_METRICS(SB_FIELD)
#undef SB_FIELD
    } catch (const std::exception&) {
        // A partial theme still applies what it has.
    }
    t.family = installed(t.family);
    t.monoFamily = installed(t.monoFamily);
    mutableCurrent() = t;
    ThemeLookAndFeel::instance().refresh();
    auto& desktop = juce::Desktop::getInstance();
    for (int i = 0; i < desktop.getNumComponents(); ++i)
        if (auto* c = desktop.getComponent(i)) {
            if (auto* w = dynamic_cast<juce::ResizableWindow*>(c)) w->setBackgroundColour(t.window);
            c->sendLookAndFeelChange();
            c->repaint();
        }
}

juce::Font Theme::font(float size, bool bold) const {
    juce::FontOptions o = family.isEmpty() ? juce::FontOptions() : juce::FontOptions().withName(family);
    o = o.withHeight(size > 0 ? size : fontSize).withStyle(bold ? "Bold" : "Regular");
    return juce::Font(o);
}

juce::Font Theme::mono(float size, bool bold) const {
    const auto fam = monoFamily.isEmpty() ? juce::Font::getDefaultMonospacedFontName() : monoFamily;
    return juce::Font(juce::FontOptions(fam, size > 0 ? size : fontSize, bold ? juce::Font::bold : juce::Font::plain));
}

juce::Colour Theme::clockColour(int index) const {
    const juce::Colour list[] = {clock1, clock2, clock3, clock4, clock5, clock6};
    return list[((index % 6) + 6) % 6];
}

juce::Colour Theme::meterColour(float db) const {
    if (db > -6.0f) return meterHigh;
    if (db > -18.0f) return meterMid;
    return meterLow;
}

// ------------------------------------------------------------------ look and feel

ThemeLookAndFeel& ThemeLookAndFeel::instance() {
    static ThemeLookAndFeel lf;
    return lf;
}

ThemeLookAndFeel::ThemeLookAndFeel() { refresh(); }

void ThemeLookAndFeel::refresh() {
    const auto& t = Theme::current();
    auto scheme = t.dark ? getDarkColourScheme() : getLightColourScheme();
    using CS = ColourScheme;
    scheme.setUIColour(CS::windowBackground, t.window);
    scheme.setUIColour(CS::widgetBackground, t.button);
    scheme.setUIColour(CS::menuBackground, t.panel);
    scheme.setUIColour(CS::outline, t.border);
    scheme.setUIColour(CS::defaultText, t.text);
    scheme.setUIColour(CS::defaultFill, t.controlFill);
    scheme.setUIColour(CS::highlightedText, t.textOnAccent);
    scheme.setUIColour(CS::highlightedFill, t.accent);
    scheme.setUIColour(CS::menuText, t.text);
    setColourScheme(scheme);

    setColour(juce::ResizableWindow::backgroundColourId, t.window);
    setColour(juce::DocumentWindow::textColourId, t.text);
    setColour(juce::TextButton::buttonColourId, t.button);
    setColour(juce::TextButton::buttonOnColourId, t.buttonOn);
    setColour(juce::TextButton::textColourOffId, t.text);
    setColour(juce::TextButton::textColourOnId, t.textOnAccent);
    setColour(juce::ToggleButton::textColourId, t.text);
    setColour(juce::ToggleButton::tickColourId, t.accent);
    setColour(juce::ToggleButton::tickDisabledColourId, t.textDim);
    setColour(juce::Label::textColourId, t.text);
    setColour(juce::ComboBox::backgroundColourId, t.field);
    setColour(juce::ComboBox::textColourId, t.text);
    setColour(juce::ComboBox::outlineColourId, t.border);
    setColour(juce::ComboBox::arrowColourId, t.textDim);
    setColour(juce::PopupMenu::backgroundColourId, t.panel);
    setColour(juce::PopupMenu::textColourId, t.text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, t.accent);
    setColour(juce::PopupMenu::highlightedTextColourId, t.textOnAccent);
    setColour(juce::TextEditor::backgroundColourId, t.field);
    setColour(juce::TextEditor::textColourId, t.text);
    setColour(juce::TextEditor::outlineColourId, t.border);
    setColour(juce::TextEditor::focusedOutlineColourId, t.accent);
    setColour(juce::TextEditor::highlightColourId, t.accent.withAlpha(0.4f));
    setColour(juce::Slider::backgroundColourId, t.control);
    setColour(juce::Slider::trackColourId, t.controlFill);
    setColour(juce::Slider::thumbColourId, t.thumb);
    setColour(juce::Slider::rotarySliderFillColourId, t.controlFill);
    setColour(juce::Slider::rotarySliderOutlineColourId, t.control);
    setColour(juce::Slider::textBoxTextColourId, t.text);
    setColour(juce::Slider::textBoxBackgroundColourId, t.field);
    setColour(juce::Slider::textBoxOutlineColourId, t.border.withAlpha(0.0f));
    setColour(juce::ScrollBar::thumbColourId, t.textDim.withAlpha(0.5f));
    setColour(juce::TooltipWindow::backgroundColourId, t.header);
    setColour(juce::TooltipWindow::textColourId, t.text);
    setColour(juce::TooltipWindow::outlineColourId, t.border);
    setColour(juce::ListBox::backgroundColourId, t.panel);
    setColour(juce::ListBox::textColourId, t.text);
    setColour(juce::TableHeaderComponent::backgroundColourId, t.header);
    setColour(juce::TableHeaderComponent::textColourId, t.text);
    setColour(juce::CaretComponent::caretColourId, t.accent);
    setColour(juce::TabbedButtonBar::tabOutlineColourId, t.border);
    setColour(juce::TabbedButtonBar::frontOutlineColourId, t.accent);
    setColour(juce::AlertWindow::backgroundColourId, t.panel);
    setColour(juce::AlertWindow::textColourId, t.text);
    setColour(juce::AlertWindow::outlineColourId, t.border);
    setDefaultSansSerifTypefaceName(t.family);
}

void ThemeLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& background,
                                            bool highlighted, bool down) {
    const auto& t = Theme::current();
    auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    auto c = background;
    const auto role = b.getProperties()["role"].toString();
    if (role.isNotEmpty() && b.getToggleState()) {
        c = role == "mute" ? t.mute : role == "solo" ? t.solo : role == "record" ? t.record
          : role == "show" ? t.show
          : role == "automation" || role == "play" ? t.automation : t.accent;
    }
    c = c.withMultipliedAlpha(b.isEnabled() ? 1.0f : 0.5f);
    if (down) c = c.contrasting(0.15f);
    else if (highlighted) c = c.contrasting(0.07f);
    g.setColour(c);
    g.fillRoundedRectangle(r, t.radius);
    if (t.borderWidth > 0) {
        g.setColour(t.border);
        g.drawRoundedRectangle(r, t.radius, t.borderWidth);
    }
}

juce::Font ThemeLookAndFeel::getTextButtonFont(juce::TextButton&, int h) {
    const auto& t = Theme::current();
    return t.font(std::min(t.fontSize, static_cast<float>(h) * 0.6f));
}

juce::Font ThemeLookAndFeel::getLabelFont(juce::Label& l) {
    // Labels keep their own size and style; the family comes from the theme.
    const auto f = l.getFont();
    return Theme::current().font(f.getHeight(), f.isBold());
}

juce::Font ThemeLookAndFeel::getComboBoxFont(juce::ComboBox& b) {
    const auto& t = Theme::current();
    return t.font(std::min(t.fontSize, static_cast<float>(b.getHeight()) * 0.75f));
}

juce::Font ThemeLookAndFeel::getPopupMenuFont() { return Theme::current().font(); }

void ThemeLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool, int, int, int, int,
                                    juce::ComboBox& box) {
    const auto& t = Theme::current();
    const auto r = juce::Rectangle<float>(0, 0, static_cast<float>(width), static_cast<float>(height)).reduced(0.5f);
    g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle(r, t.radius);
    g.setColour(box.hasKeyboardFocus(true) ? t.accent : t.border);
    g.drawRoundedRectangle(r, t.radius, std::max(1.0f, t.borderWidth));
    const float ax = static_cast<float>(width) - 12.0f, ay = static_cast<float>(height) * 0.5f;
    juce::Path p;
    p.addTriangle(ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour(t.textDim.withMultipliedAlpha(box.isEnabled() ? 1.0f : 0.4f));
    g.fillPath(p);
}

int ThemeLookAndFeel::getSliderThumbRadius(juce::Slider& s) {
    const auto style = s.getSliderStyle();
    if (style == juce::Slider::LinearVertical || style == juce::Slider::LinearHorizontal) return 6;
    return LookAndFeel_V4::getSliderThumbRadius(s);
}

void ThemeLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float pos, float minPos,
                                        float maxPos, juce::Slider::SliderStyle style, juce::Slider& s) {
    if (style != juce::Slider::LinearVertical && style != juce::Slider::LinearHorizontal) {
        LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, pos, minPos, maxPos, style, s);
        return;
    }
    const auto& t = Theme::current();
    const bool vertical = style == juce::Slider::LinearVertical;
    const auto area = juce::Rectangle<int>(x, y, width, height).toFloat();
    const bool automated = s.getProperties()["automated"];
    const auto fill = automated ? t.automation : s.findColour(juce::Slider::trackColourId);
    // Track: a thin groove, filled from the bottom (or left) to the value;
    // a "bipolar" slider (pan) fills from its centre and marks the centre.
    const float groove = 4.0f;
    const bool bipolar = s.getProperties()["bipolar"];
    juce::Rectangle<float> track, filled;
    if (vertical) {
        track = {area.getCentreX() - groove / 2, area.getY(), groove, area.getHeight()};
        filled = track.withTop(pos);
    } else {
        track = {area.getX(), area.getCentreY() - groove / 2, area.getWidth(), groove};
        if (bipolar) {
            const float mid = static_cast<float>(s.getPositionOfValue((s.getMinimum() + s.getMaximum()) / 2.0));
            filled = track.withLeft(std::min(mid, pos)).withRight(std::max(mid, pos));
        } else {
            filled = track.withRight(pos);
        }
    }
    g.setColour(s.findColour(juce::Slider::backgroundColourId));
    g.fillRoundedRectangle(track, groove / 2);
    g.setColour(fill.withMultipliedAlpha(s.isEnabled() ? 1.0f : 0.4f));
    g.fillRoundedRectangle(filled, groove / 2);
    if (bipolar && !vertical) {
        const float mid = static_cast<float>(s.getPositionOfValue((s.getMinimum() + s.getMaximum()) / 2.0));
        g.setColour(t.textDim);
        g.drawVerticalLine(static_cast<int>(mid), track.getY() - 3.0f, track.getBottom() + 3.0f);
    }
    // Cap: a fader cap with a line across it.
    const float capW = vertical ? std::min(area.getWidth(), 34.0f) : 12.0f;
    const float capH = vertical ? 12.0f : std::min(area.getHeight(), 22.0f);
    const auto cap = vertical ? juce::Rectangle<float>(capW, capH).withCentre({area.getCentreX(), pos})
                              : juce::Rectangle<float>(capW, capH).withCentre({pos, area.getCentreY()});
    g.setColour(automated ? t.automation : s.findColour(juce::Slider::thumbColourId));
    g.fillRoundedRectangle(cap, std::min(t.radius, 3.0f));
    g.setColour(t.panel);
    if (vertical) g.drawHorizontalLine(static_cast<int>(cap.getCentreY()), cap.getX() + 3, cap.getRight() - 3);
    else g.drawVerticalLine(static_cast<int>(cap.getCentreX()), cap.getY() + 3, cap.getBottom() - 3);
}

void ThemeLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float pos,
                                        float startAngle, float endAngle, juce::Slider& s) {
    const auto& t = Theme::current();
    const bool automated = s.getProperties()["automated"];
    const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(2.0f);
    const float radius = std::min(bounds.getWidth(), bounds.getHeight()) / 2.0f;
    const auto centre = bounds.getCentre();
    const float line = std::max(2.0f, radius * 0.18f);
    const float arcR = radius - line / 2;
    const float angle = startAngle + pos * (endAngle - startAngle);
    juce::Path back;
    back.addCentredArc(centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour(s.findColour(juce::Slider::rotarySliderOutlineColourId));
    g.strokePath(back, juce::PathStrokeType(line, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // Bipolar ranges (pan) fill from the middle.
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float from = bipolar ? startAngle + static_cast<float>((0 - s.getMinimum()) / (s.getMaximum() - s.getMinimum())) *
                                                  (endAngle - startAngle)
                               : startAngle;
    if (std::abs(angle - from) > 0.001f) {
        juce::Path arc;
        arc.addCentredArc(centre.x, centre.y, arcR, arcR, 0.0f, std::min(from, angle), std::max(from, angle), true);
        g.setColour((automated ? t.automation : s.findColour(juce::Slider::rotarySliderFillColourId))
                        .withMultipliedAlpha(s.isEnabled() ? 1.0f : 0.4f));
        g.strokePath(arc, juce::PathStrokeType(line, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    const auto tip = centre.getPointOnCircumference(arcR - line, angle);
    g.setColour(s.findColour(juce::Slider::thumbColourId));
    g.drawLine({centre.getPointOnCircumference(arcR * 0.25f, angle), tip}, std::max(1.5f, line * 0.6f));
}

void setRole(juce::Button& b, const char* role) {
    b.getProperties().set("role", juce::String(role));
    // Dark text on the bright role colours.
    b.setColour(juce::TextButton::textColourOnId, juce::Colour(0xff101114));
    b.repaint();
}

void setAutomated(juce::Slider& s, bool automated) {
    if (static_cast<bool>(s.getProperties()["automated"]) == automated) return;
    s.getProperties().set("automated", automated);
    s.repaint();
}

}  // namespace signalbox::app
