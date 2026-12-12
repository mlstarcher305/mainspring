// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Icons.h"

#include <tuple>

#include "Theme.h"

namespace signalbox::app {

namespace {

using juce::Path;

Path stroked(const Path& p, float width) {
    Path out;
    juce::PathStrokeType(width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath(out, p);
    return out;
}

Path triangle(float x1, float y1, float x2, float y2, float x3, float y3) {
    Path p;
    p.addTriangle(x1, y1, x2, y2, x3, y3);
    return p;
}

// Each icon is a few parts filled one after another, so overlapping parts
// never cancel each other out. Coordinates are in a 24 x 24 box.
std::vector<Path> parts(const juce::String& name) {
    std::vector<Path> out;
    auto add = [&](Path p) { out.push_back(std::move(p)); };
    if (name == "play") {
        add(triangle(7.5f, 4.5f, 19.5f, 12.0f, 7.5f, 19.5f));
    } else if (name == "stop") {
        Path p;
        p.addRoundedRectangle(6.0f, 6.0f, 12.0f, 12.0f, 1.5f);
        add(p);
    } else if (name == "record") {
        Path p;
        p.addEllipse(5.5f, 5.5f, 13.0f, 13.0f);
        add(p);
    } else if (name == "loop") {
        Path p;
        p.startNewSubPath(15.0f, 6.5f);
        p.lineTo(8.0f, 6.5f);
        p.quadraticTo(3.5f, 6.5f, 3.5f, 11.0f);
        p.lineTo(3.5f, 12.0f);
        p.startNewSubPath(9.0f, 17.5f);
        p.lineTo(16.0f, 17.5f);
        p.quadraticTo(20.5f, 17.5f, 20.5f, 13.0f);
        p.lineTo(20.5f, 12.0f);
        add(stroked(p, 2.0f));
        add(triangle(14.0f, 2.5f, 19.0f, 6.5f, 14.0f, 10.5f));
        add(triangle(10.0f, 13.5f, 5.0f, 17.5f, 10.0f, 21.5f));
    } else if (name == "undo" || name == "redo") {
        Path p;
        p.startNewSubPath(19.0f, 18.5f);
        p.cubicTo(19.5f, 12.0f, 15.0f, 9.0f, 9.0f, 9.0f);
        Path head = triangle(3.5f, 9.0f, 9.5f, 4.0f, 9.5f, 14.0f);
        Path line = stroked(p, 2.0f);
        if (name == "redo") {
            const auto flip = juce::AffineTransform::scale(-1.0f, 1.0f).translated(24.0f, 0.0f);
            line.applyTransform(flip);
            head.applyTransform(flip);
        }
        add(line);
        add(head);
    } else if (name == "snap") {
        // A magnet: a U with two pole tips.
        Path u;
        u.startNewSubPath(6.0f, 4.0f);
        u.lineTo(6.0f, 12.0f);
        u.cubicTo(6.0f, 20.5f, 18.0f, 20.5f, 18.0f, 12.0f);
        u.lineTo(18.0f, 4.0f);
        add(stroked(u, 3.2f));
        Path tips;
        tips.addRectangle(3.8f, 3.0f, 4.4f, 3.0f);
        tips.addRectangle(15.8f, 3.0f, 4.4f, 3.0f);
        add(tips);
    } else if (name == "add") {
        Path p;
        p.addRoundedRectangle(11.0f, 4.5f, 2.0f, 15.0f, 1.0f);
        add(p);
        Path q;
        q.addRoundedRectangle(4.5f, 11.0f, 15.0f, 2.0f, 1.0f);
        add(q);
    } else if (name == "mixer") {
        const float knob[] = {14.0f, 7.0f, 11.0f};
        for (int i = 0; i < 3; ++i) {
            const float x = 5.5f + static_cast<float>(i) * 6.0f;
            Path rail;
            rail.addRoundedRectangle(x, 4.0f, 1.6f, 16.0f, 0.8f);
            add(rail);
            Path cap;
            cap.addRoundedRectangle(x - 2.2f, knob[i], 6.0f, 3.5f, 1.0f);
            add(cap);
        }
    } else if (name == "devices") {
        for (int i = 0; i < 3; ++i) {
            Path box;
            box.addRoundedRectangle(2.5f + static_cast<float>(i) * 7.0f, 7.0f, 5.0f, 10.0f, 1.2f);
            add(box);
        }
        Path link;
        link.addRectangle(7.0f, 11.3f, 3.0f, 1.4f);
        link.addRectangle(14.0f, 11.3f, 3.0f, 1.4f);
        add(link);
    } else if (name == "pads") {
        // A 3 by 3 grid of drum pads.
        for (int i = 0; i < 9; ++i) {
            Path pad;
            pad.addRoundedRectangle(3.0f + static_cast<float>(i % 3) * 6.2f, 3.0f + static_cast<float>(i / 3) * 6.2f, 5.0f, 5.0f, 1.2f);
            add(pad);
        }
    } else if (name == "library") {
        // Three books on a shelf, the last one leaning.
        for (int i = 0; i < 2; ++i) {
            Path book;
            book.addRoundedRectangle(4.0f + static_cast<float>(i) * 5.0f, 5.0f, 3.6f, 14.0f, 0.8f);
            add(book);
        }
        Path leaning;
        leaning.addRoundedRectangle(0.0f, 0.0f, 3.6f, 14.0f, 0.8f);
        leaning.applyTransform(juce::AffineTransform::rotation(-0.35f).translated(14.0f, 6.2f));
        add(leaning);
        Path shelf;
        shelf.addRoundedRectangle(3.0f, 19.5f, 18.0f, 1.6f, 0.8f);
        add(shelf);
    } else if (name == "editor") {
        // A piano roll: a keyboard edge and a few notes.
        Path frame;
        frame.addRoundedRectangle(3.5f, 4.5f, 17.0f, 15.0f, 2.0f);
        add(stroked(frame, 1.5f));
        Path keys;
        keys.addRectangle(7.0f, 5.0f, 1.4f, 14.0f);
        add(keys);
        for (auto [x, y, w] : {std::tuple{9.5f, 7.5f, 5.0f}, std::tuple{12.0f, 11.3f, 6.0f}, std::tuple{10.5f, 15.0f, 4.0f}}) {
            Path note;
            note.addRoundedRectangle(x, y, w, 2.0f, 0.8f);
            add(note);
        }
    } else if (name == "log") {
        Path page;
        page.addRoundedRectangle(5.0f, 3.5f, 14.0f, 17.0f, 2.0f);
        add(stroked(page, 1.6f));
        for (int i = 0; i < 4; ++i) {
            Path line;
            line.addRoundedRectangle(8.0f, 7.5f + static_cast<float>(i) * 3.2f, i == 3 ? 5.0f : 8.0f, 1.4f, 0.7f);
            add(line);
        }
    } else if (name == "cues") {
        // A cue list: numbered rows with a play mark on the first.
        Path mark;
        mark.addTriangle(4.0f, 5.0f, 4.0f, 10.0f, 8.5f, 7.5f);
        add(mark);
        for (int i = 0; i < 4; ++i) {
            const float y = 6.8f + static_cast<float>(i) * 3.8f;
            Path line;
            line.addRoundedRectangle(i == 0 ? 10.5f : 6.0f, y, i == 0 ? 9.5f : 14.0f, 1.5f, 0.75f);
            add(line);
        }
    } else if (name == "settings") {
        // A gear: one polygon for the teeth, with the hole cut out.
        Path gear;
        const float cx = 12.0f, cy = 12.0f;
        const int teeth = 8;
        for (int i = 0; i < teeth; ++i) {
            const float base = juce::MathConstants<float>::twoPi * static_cast<float>(i) / teeth;
            const float angles[] = {base - 0.24f, base - 0.13f, base + 0.13f, base + 0.24f};
            const float radii[] = {7.4f, 10.5f, 10.5f, 7.4f};
            for (int k = 0; k < 4; ++k) {
                const float x = cx + radii[k] * std::sin(angles[k]), y = cy - radii[k] * std::cos(angles[k]);
                if (i == 0 && k == 0) gear.startNewSubPath(x, y);
                else gear.lineTo(x, y);
            }
        }
        gear.closeSubPath();
        gear.addEllipse(cx - 3.2f, cy - 3.2f, 6.4f, 6.4f);
        gear.setUsingNonZeroWinding(false);
        add(gear);
    } else if (name == "quantize") {
        // Grid lines with an arrow landing on one: "wait for the next line".
        for (float x : {5.0f, 12.0f, 19.0f}) {
            Path line;
            line.startNewSubPath(x, 4.0f);
            line.lineTo(x, 20.0f);
            add(stroked(line, x == 12.0f ? 2.2f : 1.2f));
        }
        Path arrow;
        arrow.startNewSubPath(3.0f, 12.0f);
        arrow.lineTo(9.0f, 12.0f);
        add(stroked(arrow, 2.0f));
        add(triangle(8.0f, 8.5f, 8.0f, 15.5f, 11.5f, 12.0f));
    } else if (name == "sync") {
        Path a, b;
        a.addCentredArc(12.0f, 12.0f, 7.5f, 7.5f, 0.0f, 0.35f, 2.6f, true);
        b.addCentredArc(12.0f, 12.0f, 7.5f, 7.5f, 0.0f, 3.5f, 5.75f, true);
        add(stroked(a, 2.0f));
        add(stroked(b, 2.0f));
        // Arrow heads at the end of each arc, pointing along it.
        for (float end : {2.6f, 5.75f}) {
            const float x = 12.0f + 7.5f * std::sin(end), y = 12.0f - 7.5f * std::cos(end);
            Path head = triangle(-3.5f, -2.5f, 3.5f, -2.5f, 0.0f, 3.0f);
            head.applyTransform(juce::AffineTransform::rotation(end).translated(x, y));
            add(head);
        }
    } else if (name == "phone") {
        Path body;
        body.addRoundedRectangle(7.0f, 3.0f, 10.0f, 18.0f, 2.2f);
        add(stroked(body, 1.6f));
        Path dot;
        dot.addEllipse(11.0f, 16.5f, 2.0f, 2.0f);
        add(dot);
    } else if (name == "show") {
        // A padlock: show-safe locks the project's structure.
        Path shackle;
        shackle.startNewSubPath(8.0f, 11.0f);
        shackle.lineTo(8.0f, 8.0f);
        shackle.quadraticTo(8.0f, 4.0f, 12.0f, 4.0f);
        shackle.quadraticTo(16.0f, 4.0f, 16.0f, 8.0f);
        shackle.lineTo(16.0f, 11.0f);
        add(stroked(shackle, 2.0f));
        Path body;
        body.addRoundedRectangle(5.5f, 10.5f, 13.0f, 10.0f, 2.0f);
        add(body);
    } else if (name == "menu") {
        for (int i = 0; i < 3; ++i) {
            Path line;
            line.addRoundedRectangle(4.5f, 6.0f + static_cast<float>(i) * 5.5f, 15.0f, 2.0f, 1.0f);
            add(line);
        }
    } else if (name == "power") {
        // The power symbol: an open ring with a bar through the gap.
        Path ring;
        ring.addCentredArc(12.0f, 13.0f, 7.0f, 7.0f, 0.0f, 0.65f, juce::MathConstants<float>::twoPi - 0.65f, true);
        add(stroked(ring, 2.2f));
        Path bar;
        bar.addRoundedRectangle(10.9f, 3.0f, 2.2f, 9.5f, 1.1f);
        add(bar);
    } else if (name == "window") {
        // A small window: opens a plugin's own editor.
        Path frame;
        frame.addRoundedRectangle(3.5f, 5.0f, 17.0f, 14.0f, 2.0f);
        add(stroked(frame, 1.8f));
        Path bar;
        bar.addRectangle(3.5f, 5.0f, 17.0f, 3.5f);
        add(bar);
    } else if (name == "expand" || name == "collapse") {
        // Two chevrons pointing apart (show more) or together (show less).
        Path p;
        const bool out = name == "expand";
        p.startNewSubPath(out ? 9.0f : 4.0f, 6.0f);
        p.lineTo(out ? 4.0f : 9.0f, 12.0f);
        p.lineTo(out ? 9.0f : 4.0f, 18.0f);
        p.startNewSubPath(out ? 15.0f : 20.0f, 6.0f);
        p.lineTo(out ? 20.0f : 15.0f, 12.0f);
        p.lineTo(out ? 15.0f : 20.0f, 18.0f);
        add(stroked(p, 2.0f));
    } else if (name == "fold") {
        // A chevron pointing left: fold to a title strip.
        Path p;
        p.startNewSubPath(15.0f, 5.5f);
        p.lineTo(8.5f, 12.0f);
        p.lineTo(15.0f, 18.5f);
        add(stroked(p, 2.2f));
    } else if (name == "unfold") {
        Path p;
        p.startNewSubPath(9.0f, 5.5f);
        p.lineTo(15.5f, 12.0f);
        p.lineTo(9.0f, 18.5f);
        add(stroked(p, 2.2f));
    } else if (name == "dots") {
        for (int i = 0; i < 3; ++i) {
            Path d;
            d.addEllipse(4.5f + static_cast<float>(i) * 6.0f, 10.5f, 3.0f, 3.0f);
            add(d);
        }
    } else if (name == "loudness") {
        // A gauge: an arc, a needle and its hub.
        Path arc;
        arc.addCentredArc(12.0f, 15.0f, 8.5f, 8.5f, 0.0f, -2.1f, 2.1f, true);
        add(stroked(arc, 2.0f));
        Path needle;
        needle.startNewSubPath(12.0f, 15.0f);
        needle.lineTo(16.5f, 8.5f);
        add(stroked(needle, 2.0f));
        Path hub;
        hub.addEllipse(10.2f, 13.2f, 3.6f, 3.6f);
        add(hub);
    } else if (name == "metronome") {
        // A metronome: a tapered body with its arm swung to one side.
        Path body;
        body.startNewSubPath(9.0f, 4.0f);
        body.lineTo(15.0f, 4.0f);
        body.lineTo(18.5f, 20.0f);
        body.lineTo(5.5f, 20.0f);
        body.closeSubPath();
        add(stroked(body, 1.8f));
        Path arm;
        arm.startNewSubPath(12.0f, 17.0f);
        arm.lineTo(18.5f, 5.5f);
        add(stroked(arm, 2.0f));
    } else if (name == "sidechain") {
        // An arrow coming into a box from the side: the key input.
        Path box;
        box.addRoundedRectangle(12.5f, 5.5f, 8.0f, 13.0f, 2.0f);
        add(stroked(box, 1.8f));
        Path arrow;
        arrow.startNewSubPath(2.5f, 12.0f);
        arrow.lineTo(9.0f, 12.0f);
        add(stroked(arrow, 2.0f));
        add(triangle(7.5f, 8.5f, 12.0f, 12.0f, 7.5f, 15.5f));
    } else if (name == "close") {
        Path p;
        p.startNewSubPath(6.5f, 6.5f);
        p.lineTo(17.5f, 17.5f);
        p.startNewSubPath(17.5f, 6.5f);
        p.lineTo(6.5f, 17.5f);
        add(stroked(p, 2.0f));
    }
    return out;
}

}  // namespace

juce::Path icon(const juce::String& name) {
    juce::Path all;
    for (const auto& p : parts(name)) all.addPath(p);
    return all;
}

IconButton::IconButton(const juce::String& iconName, const juce::String& tooltip) : juce::Button(iconName) {
    setIcon(iconName);
    setTooltip(tooltip);
    setWantsKeyboardFocus(false);
    setMouseClickGrabsKeyboardFocus(false);
}

void IconButton::setIcon(const juce::String& iconName) {
    if (iconName == name_) return;
    name_ = iconName;
    repaint();
}

void IconButton::setLabel(const juce::String& newLabel) {
    if (newLabel == label_) return;
    label_ = newLabel;
    repaint();
}

void IconButton::setBadge(bool on) {
    if (on == badge_) return;
    badge_ = on;
    repaint();
}

int IconButton::idealWidth(int height) const {
    if (label_.isEmpty()) return height;
    const auto& t = Theme::current();
    return height + juce::GlyphArrangement::getStringWidthInt(t.font(t.fontSize), label_) + 6;
}

void IconButton::paintButton(juce::Graphics& g, bool highlighted, bool down) {
    const auto& t = Theme::current();
    getLookAndFeel().drawButtonBackground(g, *this, findColour(juce::TextButton::buttonColourId), highlighted, down);
    const bool lit = getToggleState() && getProperties()["role"].toString().isNotEmpty();
    auto colour = lit ? t.textOnAccent : t.text;
    // An unlit record button still says "record" in its colour.
    if (!lit && getProperties()["role"].toString() == "record") colour = t.record;
    if (!isEnabled()) colour = colour.withMultipliedAlpha(0.4f);
    g.setColour(colour);
    auto r = getLocalBounds();
    const float size = std::min(20.0f, static_cast<float>(std::min(r.getWidth(), r.getHeight())) - 8.0f);
    auto iconBox = (label_.isEmpty() ? r : r.removeFromLeft(r.getHeight())).toFloat().withSizeKeepingCentre(size, size);
    const auto fit = juce::AffineTransform::scale(size / 24.0f).translated(iconBox.getX(), iconBox.getY());
    for (auto p : parts(name_)) {
        p.applyTransform(fit);
        g.fillPath(p);
    }
    if (label_.isNotEmpty()) {
        g.setFont(t.font(std::min(t.fontSize, static_cast<float>(getHeight()) * 0.5f)));
        g.drawText(label_, r.withTrimmedRight(6), juce::Justification::centredLeft, true);
    }
    if (badge_) {
        g.setColour(t.error);
        g.fillEllipse(static_cast<float>(getWidth()) - 9.0f, 3.0f, 6.0f, 6.0f);
    }
}

}  // namespace signalbox::app
