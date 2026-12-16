// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ArrangeView.h"

#include "signalbox/StarterBeats.h"
#include "signalbox/Scales.h"
#include "ArrangeAutomation.h"
#include "Snap.h"
#include "TimelineWheel.h"
#include "BrowserView.h"
#include "Importer.h"
#include "TrackMidiOut.h"
#include "LoudnessView.h"
#include "Theme.h"
#include "Widgets.h"
#include "signalbox/api/Layouts.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace signalbox::app {

namespace {

const Theme& T() { return Theme::current(); }

// A track's colour: its own when it has been given one, else its kind's, or
// the theme's for what it holds.
juce::Colour kindColour(const TrackInfo& t) {
    if (t.colourIndex >= 0) return T().clockColour(t.colourIndex);
    if (t.colour.size() == 7 && t.colour[0] == '#')
        return juce::Colour::fromString("ff" + juce::String(t.colour.substr(1)));
    return t.lane == "waveform" ? T().clipAudio : T().clipMidi;
}

const ClockInfo* findClock(const SessionState& s, const std::string& id) {
    for (const auto& c : s.clocks)
        if (c.id == id) return &c;
    return nullptr;
}

double clipEndQuarter(const Session& session, const std::string& clock, const Clip& c) {
    if (c.inQuarters()) return c.start + c.length;
    const double sr = c.audio ? c.audio->sampleRate : 48000.0;
    const double startSeconds = session.secondsAt(clock, c.start);
    return session.quarterAt(clock, startSeconds + static_cast<double>(c.sourceFrames) / sr);
}

}  // namespace

// ------------------------------------------------------------------ ruler

class ArrangeView::Ruler final : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit Ruler(ArrangeView& owner) : owner_(owner) {
        setTooltip("Top half: drag to set the loop, drag its edges or body to change it, click it to switch it on or "
                   "off (Cmd-L). Bottom half: click to move the playhead. Loops snap to the beats of the selected "
                   "track's clock; hold Alt to place them freely.");
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(T().ruler);
        const auto& st = owner_.state_;
        const float h = static_cast<float>(getHeight()), lane = loopLaneHeight();
        g.setColour(T().header.withAlpha(0.5f));
        g.fillRect(0.0f, 0.0f, static_cast<float>(getWidth()), lane);

        // Time selection dragged across the lanes.
        if (owner_.selEnd_ > owner_.selStart_) {
            const float a = owner_.secondsToX(owner_.selStart_), b = owner_.secondsToX(owner_.selEnd_);
            g.setColour(T().selection.withAlpha(0.18f));
            g.fillRect(juce::Rectangle<float>(a, lane, b - a, h - lane));
        }

        // Bar numbers of the reference clock along the loop lane.
        const auto clock = owner_.referenceClock();
        if (const ClockInfo* c = findClock(st, clock); c && c->map) {
            auto& session = owner_.host_.session();
            const TimeMap& map = *c->map;
            const double q0 = session.quarterAt(clock, owner_.viewStart_);
            const double q1 = session.quarterAt(clock, owner_.xToSeconds(static_cast<float>(getWidth())));
            const double barPx = owner_.secondsToX(session.secondsAt(clock, q0 + map.meterAt(q0).quartersPerBar())) -
                                 owner_.secondsToX(session.secondsAt(clock, q0));
            const int every = barPx >= 28 ? 1 : barPx >= 14 ? 2 : barPx >= 6 ? 4 : barPx >= 2 ? 16 : 64;
            g.setFont(T().font(T().smallFontSize));
            for (int bar = std::max(0, map.barAt(q0)); bar < 100000; ++bar) {
                const double q = map.barQuarter(bar);
                if (q > q1) break;
                if (bar % every) continue;
                const float x = owner_.secondsToX(session.secondsAt(clock, q));
                g.setColour(T().textDim.withAlpha(0.6f));
                g.drawVerticalLine(static_cast<int>(x), 0.0f, lane);
                g.setColour(T().textDim);
                g.drawText(juce::String(bar + 1), static_cast<int>(x) + 3, 0, 40, static_cast<int>(lane),
                           juce::Justification::centredLeft);
            }
        }

        // The loop: a bar in the loop lane, and a tint over the time scale.
        if (st.transport.loopEndSeconds > st.transport.loopStartSeconds) {
            const float a = owner_.secondsToX(st.transport.loopStartSeconds);
            const float b = owner_.secondsToX(st.transport.loopEndSeconds);
            const bool on = st.transport.loopEnabled;
            g.setColour(on ? T().loopRegion : T().loopRegion.withAlpha(0.08f));
            g.fillRect(juce::Rectangle<float>(a, lane, b - a, h - lane));
            auto brace = juce::Rectangle<float>(a, 2.0f, b - a, lane - 4.0f);
            g.setColour(on ? T().accent : T().bypass);
            g.fillRoundedRectangle(brace, 3.0f);
            g.setColour(on ? T().textOnAccent : T().text);
            g.setFont(T().font(T().smallFontSize, true));
            if (brace.getWidth() > 50) g.drawText(on ? "LOOP" : "loop off", brace.reduced(6, 0), juce::Justification::centred);
            g.setColour(on ? T().accent.darker(0.4f) : T().border);
            g.fillRect(brace.withWidth(3.0f));
            g.fillRect(brace.withLeft(brace.getRight() - 3.0f));
        }

        // Punch in and out: two flags on the time scale, joined when punch is on.
        if (st.transport.punchOutSeconds > st.transport.punchInSeconds) {
            const float a = owner_.secondsToX(st.transport.punchInSeconds);
            const float b = owner_.secondsToX(st.transport.punchOutSeconds);
            const bool on = st.transport.punchEnabled;
            g.setColour(on ? T().record : T().record.withAlpha(0.35f));
            if (on) g.fillRect(juce::Rectangle<float>(a, h - 3.0f, b - a, 3.0f));
            g.fillRect(juce::Rectangle<float>(a, lane, 2.0f, h - lane));
            g.fillRect(juce::Rectangle<float>(b - 2.0f, lane, 2.0f, h - lane));
            juce::Path in, out;
            in.addTriangle(a, lane, a + 7.0f, lane + 4.5f, a, lane + 9.0f);
            out.addTriangle(b, lane, b - 7.0f, lane + 4.5f, b, lane + 9.0f);
            g.fillPath(in);
            g.fillPath(out);
        }

        // Seconds along the bottom.
        g.setFont(T().font(T().smallFontSize));
        const double step = owner_.pixelsPerSecond_ >= 40 ? 1.0 : owner_.pixelsPerSecond_ >= 8 ? 5.0 : 30.0;
        const double first = std::floor(owner_.viewStart_ / step) * step;
        for (double s = first; owner_.secondsToX(s) < getWidth(); s += step) {
            const float x = owner_.secondsToX(s);
            g.setColour(T().textDim);
            g.drawVerticalLine(static_cast<int>(x), h - 5.0f, h);
            const int sec = static_cast<int>(std::lround(s));
            g.drawText(juce::String::formatted("%d:%02d", sec / 60, sec % 60), static_cast<int>(x) + 3,
                       static_cast<int>(lane), 50, static_cast<int>(h - lane), juce::Justification::centredLeft);
        }
        // Recording: the stretch recorded so far is red along the bottom.
        if (const auto from = owner_.recordingFrom()) {
            const float a = std::max(0.0f, owner_.secondsToX(*from));
            const float b = owner_.secondsToX(st.transport.positionSeconds);
            if (b > a) {
                g.setColour(T().record.withAlpha(0.8f));
                g.fillRect(juce::Rectangle<float>(a, h - 4.0f, b - a, 4.0f));
            }
        }
        owner_.paintPlayhead(g, h);

        // Launch quantize: where a waiting locate will land, and when.
        const auto pend = owner_.host_.session().pendingTransport();
        if (!pend.kind.empty()) {
            const juce::String when = juce::String(std::max(0.0, pend.atSeconds - st.transport.positionSeconds), 1) + " s";
            g.setFont(T().font(T().smallFontSize, true));
            if (pend.kind == "locate" && pend.targetSeconds >= 0) {
                const float tx = owner_.secondsToX(pend.targetSeconds);
                g.setColour(T().warning);
                for (float y = 0; y < h; y += 6.0f) g.fillRect(juce::Rectangle<float>(tx - 1, y, 2, 3));
                juce::Path tri;
                tri.addTriangle(tx - 6, 0, tx + 6, 0, tx, 8);
                g.fillPath(tri);
                const juce::Rectangle<int> label(static_cast<int>(tx) + 4, static_cast<int>(lane), 76, static_cast<int>(h - lane));
                g.setColour(T().ruler);
                g.fillRect(label);
                g.setColour(T().warning);
                g.drawText("jump in " + when, label.withTrimmedLeft(3), juce::Justification::centredLeft);
            }
            const float ax = owner_.secondsToX(pend.atSeconds);
            g.setColour(T().warning.withAlpha(0.8f));
            g.fillRect(juce::Rectangle<float>(ax - 0.5f, 0, 1, h));
            if (pend.kind == "stop") {
                const juce::Rectangle<int> label(static_cast<int>(ax) + 3, static_cast<int>(lane), 72, static_cast<int>(h - lane));
                g.setColour(T().ruler);
                g.fillRect(label);
                g.setColour(T().warning);
                g.drawText("stop in " + when, label.withTrimmedLeft(3), juce::Justification::centredLeft);
            }
        }
    }

    void mouseMove(const juce::MouseEvent& e) override {
        const auto m = hit(e);
        setMouseCursor(m == Mode::ResizeStart || m == Mode::ResizeEnd ? juce::MouseCursor::LeftRightResizeCursor
                       : m == Mode::Move                             ? juce::MouseCursor::DraggingHandCursor
                                                                     : juce::MouseCursor::NormalCursor);
    }

    void mouseDown(const juce::MouseEvent& e) override {
        downSeconds_ = std::max(0.0, owner_.xToSeconds(e.position.x));
        menu_ = e.mods.isPopupMenu();
        if (menu_) {
            owner_.timelineMenu(downSeconds_, e.mods.isAltDown());
            return;
        }
        mode_ = hit(e);
        const auto& t = owner_.state_.transport;
        loopStart_ = t.loopStartSeconds;
        loopEnd_ = t.loopEndSeconds;
        enabled_ = t.loopEnabled;
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (menu_ || e.getDistanceFromDragStart() < 3) return;
        auto& s = owner_.host_.session();
        if (!editing_) {
            editing_ = true;
            s.beginEdit("Loop");  // one undo step for the whole drag
        }
        const bool free = e.mods.isAltDown();
        const double now = std::max(0.0, owner_.xToSeconds(e.position.x));
        const double minLen = 0.01;
        switch (mode_) {
            case Mode::New:
            case Mode::Locate: {
                // A new loop from where the drag started; switched on, as in Logic and Ableton.
                const double a = owner_.snapSeconds(downSeconds_, free), b = owner_.snapSeconds(now, free);
                if (std::abs(b - a) > minLen) s.setLoop(true, std::min(a, b), std::max(a, b));
                break;
            }
            case Mode::ResizeStart:
                s.setLoop(enabled_, std::clamp(owner_.snapSeconds(now, free), 0.0, loopEnd_ - minLen), loopEnd_);
                break;
            case Mode::ResizeEnd:
                s.setLoop(enabled_, loopStart_, std::max(loopStart_ + minLen, owner_.snapSeconds(now, free)));
                break;
            case Mode::Move: {
                const double start = std::max(0.0, owner_.snapSeconds(loopStart_ + (now - downSeconds_), free));
                s.setLoop(enabled_, start, start + (loopEnd_ - loopStart_));
                break;
            }
        }
    }

    void mouseUp(const juce::MouseEvent& e) override {
        auto& s = owner_.host_.session();
        if (editing_) {
            editing_ = false;
            s.endEdit();
        }
        if (std::exchange(menu_, false) || e.getDistanceFromDragStart() >= 3) return;
        if (mode_ == Mode::Move) s.setLoop(!enabled_, loopStart_, loopEnd_);  // click the loop: on or off
        else if (mode_ == Mode::Locate || mode_ == Mode::New) s.locateSeconds(owner_.snapSeconds(downSeconds_, e.mods.isAltDown()));
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
        owner_.timelineWheel(e, w, e.position.x, true);
    }
    void mouseMagnify(const juce::MouseEvent& e, float scale) override { owner_.zoom(scale, e.position.x); }

private:
    enum class Mode { Locate, New, ResizeStart, ResizeEnd, Move };

    float loopLaneHeight() const { return std::floor(static_cast<float>(getHeight()) * 0.5f); }

    Mode hit(const juce::MouseEvent& e) const {
        if (e.position.y >= loopLaneHeight()) return Mode::Locate;
        const auto& t = owner_.state_.transport;
        if (t.loopEndSeconds <= t.loopStartSeconds) return Mode::New;
        const float a = owner_.secondsToX(t.loopStartSeconds), b = owner_.secondsToX(t.loopEndSeconds);
        const float edge = std::min(6.0f, (b - a) / 3.0f);
        if (std::abs(e.position.x - a) <= edge) return Mode::ResizeStart;
        if (std::abs(e.position.x - b) <= edge) return Mode::ResizeEnd;
        if (e.position.x > a && e.position.x < b) return Mode::Move;
        return Mode::New;
    }

    ArrangeView& owner_;
    Mode mode_ = Mode::Locate;
    double downSeconds_ = 0.0, loopStart_ = 0.0, loopEnd_ = 0.0;
    bool enabled_ = false, editing_ = false;
    bool menu_ = false;  // this press opened the right-click menu
};

// ------------------------------------------------------------------ chords lane

// The chords along the reference clock (the selected track's, else the
// first), under the markers. Double-click an empty spot to add one on the
// beat; click a chord to change or delete it. Shown once a clock has chords,
// or when switched on from the markers lane's menu.
class ArrangeView::ChordLane final : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit ChordLane(ArrangeView& owner) : owner_(owner) {
        setTooltip("Chords along the clock. Double-click to add one; click one to change it; drag one to move where it starts. "
                   "Scale effects set to Chord follow them. A key change's line can be dragged too; right-click it to remove it.");
    }

    void paint(juce::Graphics& g) override {
        const auto& t = T();
        g.fillAll(t.ruler.darker(0.3f));
        g.setColour(t.border);
        g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));
        const ClockInfo* clock = findClock(owner_.state_, owner_.referenceClock());
        if (!clock) return;
        auto& s = owner_.host_.session();
        g.setFont(t.font(t.smallFontSize, true));
        // While one is dragged, the lane shows where everything would be.
        const auto chords = dragging_ ? moved(clock->chords) : clock->chords;
        for (size_t i = 0; i < chords.size(); ++i) {
            const auto& c = chords[i];
            const float x = owner_.secondsToX(s.secondsAt(clock->id, c.quarter));
            const float right = i + 1 < chords.size() ? owner_.secondsToX(s.secondsAt(clock->id, chords[i + 1].quarter)) - 1.0f
                                                      : static_cast<float>(getWidth()) + 4.0f;
            if (right < 0 || x > getWidth()) continue;
            const ChordDef* def = findChord(c.type);
            const bool rest = !def || def->mask == 0;
            auto box = juce::Rectangle<float>(x, 2.0f, std::max(4.0f, right - x), static_cast<float>(getHeight()) - 5.0f);
            if (!rest) {
                g.setColour(t.clockColour(c.root).withAlpha(0.3f));
                g.fillRoundedRectangle(box, 3.0f);
            }
            g.setColour(rest ? t.textDim : t.text);
            if (box.getWidth() > 14) g.drawText(juce::String(chordName(c.root, c.type, c.bass, clock->flatsAt(c.quarter))), box.reduced(5, 0), juce::Justification::centredLeft, true);
        }
        // Key changes: a line where each takes over and its name, when no chord's name is in the way.
        g.setFont(t.font(t.smallFontSize - 1.0f, false));
        const auto keyChanges = dragging_ && pressedKey_ >= 0 ? movedKeys(clock->keyChanges) : clock->keyChanges;
        for (const auto& k : keyChanges) {
            const float x = owner_.secondsToX(s.secondsAt(clock->id, k.quarter));
            if (x < -80 || x > getWidth()) continue;
            g.setColour(t.accent);
            g.fillRect(x - 1.0f, 0.0f, 2.0f, static_cast<float>(getHeight()) - 1.0f);
            const ScaleDef* scale = findScale(k.scale);
            const juce::String name = scale ? juce::String(signalbox::keyName(k.root, scale->id)) : juce::String("No key");
            const float width = juce::GlyphArrangement::getStringWidth(g.getCurrentFont(), "Key: " + name) + 8.0f;
            // The name goes after the line, past the name of a chord that starts there, if it fits before the next chord.
            float left = x + 5.0f, nextStart = static_cast<float>(getWidth()) + width;
            for (const auto& c : chords) {
                const float cx = owner_.secondsToX(s.secondsAt(clock->id, c.quarter));
                if (cx > x + 2.0f) {
                    nextStart = std::min(nextStart, cx);
                    continue;
                }
                const float nameEnd = cx + 12.0f + juce::GlyphArrangement::getStringWidth(t.font(t.smallFontSize, true),
                                                                                         juce::String(chordName(c.root, c.type, c.bass, clock->flatsAt(c.quarter))));
                left = std::max(left, nameEnd);
            }
            if (left + width > nextStart) continue;
            g.setColour(t.accent);
            g.drawText("Key: " + name, juce::Rectangle<float>(left, 2.0f, width, static_cast<float>(getHeight()) - 5.0f),
                       juce::Justification::centredLeft, false);
        }
        owner_.paintPlayhead(g, static_cast<float>(getHeight()));
    }

    // A press on a chord is a click (its menu) unless the pointer moves: then the chord's start is dragged.
    // A press on a key change's line drags that key change instead; a right-click on it offers to remove it.
    void mouseDown(const juce::MouseEvent& e) override {
        pressed_ = owner_.locked_ ? -1 : chordAt(e.position.x);
        pressedKey_ = owner_.locked_ ? -1 : keyChangeAt(e.position.x);
        dragging_ = false;
        pressBeat_ = beatAt(e);
        if (pressedKey_ >= 0 && e.mods.isPopupMenu()) {
            const int k = std::exchange(pressedKey_, -1);
            pressed_ = -1;
            juce::PopupMenu m;
            m.addItem(1, "Remove this key change");
            m.showMenuAsync({}, [safe = juce::Component::SafePointer<ChordLane>(this), k, clockId = owner_.referenceClock()](int r) {
                if (r != 1 || !safe) return;
                const ClockInfo* clock = findClock(safe->owner_.state_, clockId);
                if (!clock || k >= static_cast<int>(clock->keyChanges.size())) return;
                auto changes = clock->keyChanges;
                changes.erase(changes.begin() + k);
                std::string error;
                if (!safe->owner_.host_.session().setKeyChanges(clockId, changes, error)) safe->owner_.host_.log("Key changes: " + juce::String(error));
            });
        }
    }

    void mouseMove(const juce::MouseEvent& e) override {
        setMouseCursor(!owner_.locked_ && keyChangeAt(e.position.x) >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (pressed_ < 0 && pressedKey_ < 0) return;
        if (!dragging_ && std::abs(e.getDistanceFromDragStartX()) < 4) return;
        dragging_ = true;
        // The start moves by as many beats as the pointer has, wherever in the chord it was grabbed.
        const ClockInfo* clock = findClock(owner_.state_, owner_.referenceClock());
        if (pressedKey_ >= 0) {
            if (!clock || pressedKey_ >= static_cast<int>(clock->keyChanges.size())) return;
            dragQuarter_ = clock->keyChanges[static_cast<size_t>(pressedKey_)].quarter + beatAt(e) - pressBeat_;
            repaint();
            return;
        }
        if (!clock || pressed_ >= static_cast<int>(clock->chords.size())) return;
        dragQuarter_ = clock->chords[static_cast<size_t>(pressed_)].quarter + beatAt(e) - pressBeat_;
        repaint();
    }

    void mouseUp(const juce::MouseEvent& e) override {
        const int i = std::exchange(pressed_, -1);
        if (pressedKey_ >= 0 && dragging_) {
            dragging_ = false;
            const ClockInfo* clock = findClock(owner_.state_, owner_.referenceClock());
            if (clock && pressedKey_ < static_cast<int>(clock->keyChanges.size())) {
                const auto changes = movedKeys(clock->keyChanges);
                std::string error;
                if (changes != clock->keyChanges && !owner_.host_.session().setKeyChanges(clock->id, changes, error))
                    owner_.host_.log("Key changes: " + juce::String(error));
            }
            pressedKey_ = -1;
            repaint();
            return;
        }
        pressedKey_ = -1;
        if (i < 0) return;
        if (!std::exchange(dragging_, false)) {
            showMenu(i, {}, beatAt(e));
            return;
        }
        const ClockInfo* clock = findClock(owner_.state_, owner_.referenceClock());
        if (!clock || i >= static_cast<int>(clock->chords.size())) return;
        pressed_ = i;  // moved() reads it
        auto chords = moved(clock->chords);
        pressed_ = -1;
        std::string error;
        if (chords != clock->chords && !owner_.host_.session().setChords(clock->id, chords, error))
            owner_.host_.log("Chords: " + juce::String(error));
        repaint();
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override {
        if (owner_.locked_ || chordAt(e.position.x) >= 0) return;
        addAt(beatAt(e));
    }

    // The chords with the pressed one starting at the dragged place. A chord it lands on gives way.
    std::vector<ChordPoint> moved(std::vector<ChordPoint> chords) const {
        if (pressed_ < 0 || pressed_ >= static_cast<int>(chords.size())) return chords;
        ChordPoint mine = chords[static_cast<size_t>(pressed_)];
        chords.erase(chords.begin() + pressed_);
        mine.quarter = std::max(0.0, dragQuarter_);
        std::erase_if(chords, [&](const ChordPoint& c) { return std::fabs(c.quarter - mine.quarter) < 1e-6; });
        chords.push_back(mine);
        std::sort(chords.begin(), chords.end(), [](const ChordPoint& a, const ChordPoint& b) { return a.quarter < b.quarter; });
        return chords;
    }

    // The key changes with the pressed one at the dragged place. One it lands on gives way; the start of the
    // clock stays the clock's own key, so a key change stops one beat after it.
    std::vector<KeyChange> movedKeys(std::vector<KeyChange> changes) const {
        if (pressedKey_ < 0 || pressedKey_ >= static_cast<int>(changes.size())) return changes;
        KeyChange mine = changes[static_cast<size_t>(pressedKey_)];
        changes.erase(changes.begin() + pressedKey_);
        mine.quarter = std::max(1.0, dragQuarter_);
        std::erase_if(changes, [&](const KeyChange& k) { return std::fabs(k.quarter - mine.quarter) < 1e-6; });
        changes.push_back(mine);
        std::sort(changes.begin(), changes.end(), [](const KeyChange& a, const KeyChange& b) { return a.quarter < b.quarter; });
        return changes;
    }

    // The key change whose line is under x, or -1.
    int keyChangeAt(float x) const {
        const ClockInfo* clock = findClock(owner_.state_, owner_.referenceClock());
        if (!clock) return -1;
        auto& s = owner_.host_.session();
        for (size_t i = 0; i < clock->keyChanges.size(); ++i)
            if (std::fabs(owner_.secondsToX(s.secondsAt(clock->id, clock->keyChanges[i].quarter)) - x) <= 4.0f) return static_cast<int>(i);
        return -1;
    }

    // The beat under the pointer (Alt: exactly there).
    double beatAt(const juce::MouseEvent& e) const {
        const double q = owner_.host_.session().quarterAt(owner_.referenceClock(), std::max(0.0, owner_.xToSeconds(e.position.x)));
        return e.mods.isAltDown() ? q : std::floor(q + 1e-6);
    }

    // Asks which chord starts at `quarter`, and adds it.
    void addAt(double quarter) {
        const ClockInfo* clock = findClock(owner_.state_, owner_.referenceClock());
        if (!clock) return;
        auto chords = clock->chords;
        int at = -1;
        for (size_t i = 0; i < chords.size(); ++i)
            if (std::fabs(chords[i].quarter - quarter) < 1e-6) at = static_cast<int>(i);
        if (at >= 0) {
            showMenu(at);
            return;
        }
        chords.push_back({quarter, 0, "maj"});
        std::sort(chords.begin(), chords.end(), [](const ChordPoint& a, const ChordPoint& b) { return a.quarter < b.quarter; });
        for (size_t i = 0; i < chords.size(); ++i)
            if (chords[i].quarter == quarter) at = static_cast<int>(i);
        showMenu(at, chords);
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
        owner_.timelineWheel(e, w, e.position.x, true);
    }
    void mouseMagnify(const juce::MouseEvent& e, float scale) override { owner_.zoom(scale, e.position.x); }

    // Over a chord in a key, the tip says what the chord is in that key ("G7 is V7 in C Major").
    juce::String getTooltip() override {
        const ClockInfo* clock = findClock(owner_.state_, owner_.referenceClock());
        const int index = chordAt(static_cast<float>(getMouseXYRelative().x));
        if (clock && index >= 0 && index < static_cast<int>(clock->chords.size())) {
            const ChordPoint& c = clock->chords[static_cast<size_t>(index)];
            const auto key = clock->keyAt(c.quarter);
            if (const ScaleDef* scale = findScale(key.second)) {
                bool inKey = true;
                const std::string numeral = chordNumeral(c, key.first, scale->mask, &inKey);
                if (!numeral.empty())
                    return juce::String(chordName(c.root, c.type, c.bass, keySpellsFlat(key.first, scale->mask))) + " is " + juce::String::fromUTF8(numeral.c_str()) + " in " +
                           juce::String(signalbox::keyName(key.first, scale->id)) +
                           (inKey ? "" : ", with notes from outside the key");
            }
        }
        return juce::SettableTooltipClient::getTooltip();
    }

private:
    int chordAt(float x) const {
        const ClockInfo* clock = findClock(owner_.state_, owner_.referenceClock());
        if (!clock) return -1;
        auto& s = owner_.host_.session();
        int found = -1;
        for (size_t i = 0; i < clock->chords.size(); ++i)
            if (x >= owner_.secondsToX(s.secondsAt(clock->id, clock->chords[i].quarter)) - 2.0f) found = static_cast<int>(i);
        return found;
    }

    // Asks for chords by name ("C Am | F G7") or by their place in the key ("I vi | IV V") and writes them from `quarter` on.
    void typeChords(const std::string& clockId, double quarter) {
        auto* w = new juce::AlertWindow("Type chords", "Bars between | signs:  C Am | F G7\nIn a key, their places work too:  I vi | IV V7",
                                        juce::MessageBoxIconType::NoIcon);
        w->addTextEditor("chords", {}, "Chords");
        w->addButton("Write", 1, juce::KeyPress(juce::KeyPress::returnKey));
        w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        w->enterModalState(true, juce::ModalCallbackFunction::create([safe = juce::Component::SafePointer<ChordLane>(this), w, clockId,
                                                                      quarter](int ok) {
                               if (!safe || !ok) return;
                               const auto text = w->getTextEditorContents("chords").trim().toStdString();
                               if (text.empty()) return;
                               std::string error;
                               double end = 0.0;
                               if (!safe->owner_.host_.session().writeChords(clockId, text, quarter, end, error))
                                   safe->owner_.host_.log("Chords: " + juce::String(error));
                           }),
                           true);
        if (auto* field = w->getTextEditor("chords")) field->grabKeyboardFocus();
    }

    // Root and type for chord `index` of `chords` (the clock's own when empty).
    // `newAt` >= 0 offers a new chord at that quarter as well.
    void showMenu(int index, std::vector<ChordPoint> chords = {}, double newAt = -1.0) {
        const ClockInfo* clock = findClock(owner_.state_, owner_.referenceClock());
        if (!clock) return;
        const bool adding = !chords.empty();
        if (!adding) chords = clock->chords;
        if (index < 0 || index >= static_cast<int>(chords.size())) return;
        const ChordPoint now = chords[static_cast<size_t>(index)];
        juce::PopupMenu m, more;
        // The chords of the key in force there first (ids 700..713), when the clock has a key.
        std::vector<ChordPoint> inKey;
        std::vector<std::string> progressionTexts;
        {
            const auto key = clock->keyAt(now.quarter);
            if (const ScaleDef* scale = findScale(key.second)) {
                const auto triads = chordsOfKey(key.first, scale->mask, false), sevenths = chordsOfKey(key.first, scale->mask, true);
                if (!triads.empty()) {
                    juce::PopupMenu keyMenu;
                    for (const auto& c : triads) {
                        keyMenu.addItem(700 + static_cast<int>(inKey.size()), chordName(c.root, c.type, -1, keySpellsFlat(key.first, scale->mask)), true,
                                        !adding && now.root == c.root && now.type == c.type);
                        inKey.push_back(c);
                    }
                    keyMenu.addSeparator();
                    for (const auto& c : sevenths) {
                        keyMenu.addItem(700 + static_cast<int>(inKey.size()), chordName(c.root, c.type, -1, keySpellsFlat(key.first, scale->mask)), true,
                                        !adding && now.root == c.root && now.type == c.type);
                        inKey.push_back(c);
                    }
                    m.addSubMenu("In " + juce::String(signalbox::keyName(key.first, scale->id)), keyMenu);
                    // Stock progressions in that key, a bar a chord from this chord on (ids 800 and up).
                    juce::PopupMenu stock;
                    for (const auto& progression : progressions()) {
                        const std::string text = progressionText(progression, key.first, scale->mask);
                        if (text.empty()) continue;
                        const juce::String shown = juce::String(text).replace(" | ", "   ");
                        stock.addItem(800 + static_cast<int>(progressionTexts.size()),
                                      progression.name[0] ? juce::String(progression.name) + ":   " + shown : shown, !owner_.locked_);
                        progressionTexts.push_back(text);
                    }
                    if (!progressionTexts.empty()) m.addSubMenu("Write a progression from here", stock);
                    m.addSeparator();
                }
            }
        }
        // Then every root with every type.
        for (int r = 0; r < 12; ++r) {
            juce::PopupMenu types;
            for (size_t k = 0; k + 1 < kChords.size(); ++k)
                types.addItem(1000 + r * 100 + static_cast<int>(k), juce::String(chordName(r, kChords[k].id, -1, clock->flatsAt(now.quarter))) + "   " + kChords[k].name, true,
                              !adding && now.root == r && now.type == kChords[k].id);
            m.addSubMenu(noteName(r, clock->flatsAt(now.quarter)), types, true, nullptr, !adding && now.root == r && now.type != "none");
        }
        if (!adding && now.type != "none") {
            // A slash chord: another note underneath ("C/E").
            juce::PopupMenu bass;
            bass.addItem(500, "The root", true, now.bass < 0);
            for (int n = 0; n < 12; ++n)
                if (n != now.root) bass.addItem(501 + n, noteName(n, clock->flatsAt(now.quarter)), true, now.bass == n);
            m.addSubMenu("Bass note", bass, true, nullptr, now.bass >= 0);
        }
        std::vector<ChordSwap> swaps;
        if (!adding) {
            // Ids 900 and up: chords that can stand in for this one. Id 860: the seventh that leads into the next chord.
            swaps = chordSwaps(now);
            juce::PopupMenu swap;
            for (size_t k = 0; k < swaps.size(); ++k)
                swap.addItem(900 + static_cast<int>(k), juce::String(chordName(swaps[k].root, swaps[k].type, -1, clock->flatsAt(now.quarter))) + "   " + swaps[k].what);
            m.addSubMenu("Swap for", swap, !swaps.empty() && !owner_.locked_);
            auto tried = chords;
            const int lead = leadIntoNext(tried, static_cast<size_t>(index));
            m.addItem(860, lead < 0 ? juce::String("Lead into the next chord")
                                    : "Lead into the next chord with " + juce::String(chordName(tried[static_cast<size_t>(lead)].root, "7", -1, clock->flatsAt(now.quarter))),
                      lead >= 0 && !owner_.locked_);
        }
        m.addSeparator();
        m.addItem(4, "Type chords...");
        if (!adding) {
            // Ids 850, 851: the chords from this one on at another pace.
            const bool later = std::any_of(chords.begin(), chords.end(), [&](const ChordPoint& c) { return c.quarter > now.quarter + 1e-9; });
            juce::PopupMenu pace;
            pace.addItem(850, "Twice as long each", later);
            pace.addItem(851, "Half as long each", later);
            // Ids 852, 853: thirds and fifths in the bass where the bass line then moves by step, or the roots back.
            auto stepped = chords;
            auto rooted = chords;
            pace.addSeparator();
            pace.addItem(852, "With the bass moving by step", stepBass(stepped, now.quarter, 1e18) > 0);
            pace.addItem(853, "With the roots in the bass", stepBass(rooted, now.quarter, 1e18, true) > 0);
            // Ids 854, 855: each change an eighth early, or back on the beat.
            auto pushed = chords;
            auto straight = chords;
            pace.addSeparator();
            pace.addItem(854, "Pushed: each change an eighth early", pushChords(pushed, now.quarter, 1e18, 0.5) > 0);
            pace.addItem(855, "With every change back on the beat", pushChords(straight, now.quarter, 1e18, 0.0) > 0);
            m.addSubMenu("The chords from here on", pace, !owner_.locked_);
        }
        // Ids 870, 871: the chords of the time selection (without one, every chord up to the end of the bar the
        // last one starts in) again and again, to the end of the song or to the next marker.
        double repeatFrom = 0.0, repeatTo = 0.0, repeatEnd = 0.0, repeatMarker = 0.0;
        if (!adding && !chords.empty()) {
            auto& s = owner_.host_.session();
            if (owner_.hasTimeSelection()) {
                repeatFrom = s.quarterAt(clock->id, owner_.selStart_);
                repeatTo = s.quarterAt(clock->id, owner_.selEnd_);
            } else if (clock->map) {
                repeatFrom = chords.front().quarter;
                repeatTo = clock->map->nextBarAtOrAfter(chords.back().quarter + 1e-6);
            }
            repeatEnd = s.quarterAt(clock->id, owner_.contentEndSeconds());
            const double toSeconds = s.secondsAt(clock->id, repeatTo);
            for (const auto& marker : s.markers())
                if (marker.seconds > toSeconds + 1e-6) {
                    repeatMarker = s.quarterAt(clock->id, marker.seconds);
                    break;
                }
            const auto can = [&](double until) {
                auto tried = chords;
                return repeatChords(tried, repeatFrom, repeatTo, until) > 0;
            };
            juce::PopupMenu again;
            const bool toEnd = can(repeatEnd), toMarker = can(repeatMarker);
            again.addItem(870, "To the end of the song", toEnd);
            again.addItem(871, "To the next marker", toMarker);
            m.addSubMenu(owner_.hasTimeSelection() ? "Repeat the selected chords" : "Repeat the chords", again, (toEnd || toMarker) && !owner_.locked_);
        }
        // Ids 880..882: the selected chords, or the chords from this one on, as triads, sevenths or ninths of the key.
        double colourFrom = now.quarter, colourTo = 1e18;
        int colourRoot = 0;
        uint16_t colourMask = 0;
        if (!adding) {
            if (owner_.hasTimeSelection()) {
                colourFrom = owner_.host_.session().quarterAt(clock->id, owner_.selStart_);
                colourTo = owner_.host_.session().quarterAt(clock->id, owner_.selEnd_);
            }
            const auto key = clock->keyAt(now.quarter);
            if (const ScaleDef* scale = findScale(key.second)) colourRoot = key.first, colourMask = scale->mask;
            juce::PopupMenu colour;
            const char* labels[] = {"Plain triads", "Sevenths", "Ninths"};
            bool any = false;
            for (int level = 0; level < 3; ++level) {
                auto tried = chords;
                const bool can = colourChords(tried, colourFrom, colourTo, level, colourRoot, colourMask) > 0;
                any = any || can;
                colour.addItem(880 + level, labels[level], can);
            }
            m.addSubMenu(owner_.hasTimeSelection() ? "Chord colour of the selected chords" : "Chord colour from here on", colour, any && !owner_.locked_);
        }
        {
            // Ids 630, 631: the whole song's chords as a chart on the clipboard, to paste into a message or print.
            juce::PopupMenu chart;
            chart.addItem(630, "By name");
            chart.addItem(631, "By their place in the key", !clock->keyScale.empty() || !clock->keyChanges.empty());
            m.addSubMenu("Copy the chord chart", chart, !chords.empty());
            // Id 632: a chart from the clipboard (one copied here, or typed anywhere) written from this chord on,
            // with a marker for each section it names.
            m.addItem(632, "Paste a chord chart here", !owner_.locked_ && juce::SystemClipboard::getTextFromClipboard().containsNonWhitespaceChars());
        }
        m.addItem(2, "No chord", true, !adding && now.type == "none");
        if (!adding) m.addItem(1, "Delete");
        if (!adding && newAt >= 0.0 && std::fabs(newAt - now.quarter) > 1e-6) {
            m.addSeparator();
            m.addItem(3, "New chord here");
        }
        const std::string clockId = clock->id;
        if (!adding) {
            // The chords as notes, on the selected track when it holds MIDI and follows this clock.
            const TrackInfo* target = nullptr;
            for (const auto& t : owner_.state_.tracks)
                if (t.id == owner_.selectedTrack_ && t.holdsType("midi") && t.clock == clockId) target = &t;
            juce::PopupMenu write;
            write.addItem(600, "Chords", target != nullptr && !owner_.locked_);
            write.addItem(601, "Bass line", target != nullptr && !owner_.locked_);
            write.addItem(602, "Arpeggio", target != nullptr && !owner_.locked_);
            write.addSeparator();
            write.addItem(603, "Chords on every beat", target != nullptr && !owner_.locked_);
            write.addItem(604, "Chords on the offbeats", target != nullptr && !owner_.locked_);
            write.addItem(622, "Strummed chords", target != nullptr && !owner_.locked_);
            write.addItem(605, "Bass line in eighths", target != nullptr && !owner_.locked_);
            write.addItem(606, "Bass line, root and fifth", target != nullptr && !owner_.locked_);
            write.addItem(621, "Bass line in octaves", target != nullptr && !owner_.locked_);
            write.addItem(607, "Walking bass line", target != nullptr && !owner_.locked_);
            write.addItem(618, "Bass line on the kick drum", target != nullptr && !owner_.locked_);
            write.addItem(619, "A held note under the chords", target != nullptr && !owner_.locked_);
            write.addItem(608, "Melody sketch", target != nullptr && !owner_.locked_);
            write.addItem(609, "Another melody sketch", target != nullptr && !owner_.locked_);
            write.addItem(623, "An answering line where the melody rests", target != nullptr && !owner_.locked_);
            write.addItem(624, "A harmony under the melody", target != nullptr && !owner_.locked_);
            write.addItem(617, "A slow line through the chords", target != nullptr && !owner_.locked_);
            {
                juce::PopupMenu shapes;
                const char* names[] = {"Falling", "Up and down", "Broken", "In sixteenths", "Over two octaves"};
                for (int k = 0; k < 5; ++k) shapes.addItem(612 + k, names[k]);
                write.addSubMenu("Arpeggio, another way", shapes, target != nullptr && !owner_.locked_);
            }
            m.addSeparator();
            m.addSubMenu(target ? "Write to a clip on " + juce::String(target->name) : juce::String("Write to a clip"), write, target != nullptr);
            m.addItem(610, "Write a part on every empty track", !owner_.locked_);
            m.addItem(611, "Fit every part to the chords", !owner_.locked_);
            m.addItem(620, "Read the chords from the parts", !owner_.locked_);
        }
        m.showMenuAsync({}, [safe = juce::Component::SafePointer<ChordLane>(this), chords, index, clockId, newAt, inKey,
                             progressionTexts, swaps, repeatFrom, repeatTo, repeatEnd, repeatMarker, colourFrom, colourTo, colourRoot,
                             colourMask](int r) mutable {
            if (!safe || r <= 0) return;
            if (r >= 800 && r - 800 < static_cast<int>(progressionTexts.size())) {
                std::string error;
                double end = 0.0;
                if (!safe->owner_.host_.session().writeChords(clockId, progressionTexts[static_cast<size_t>(r - 800)],
                                                               chords[static_cast<size_t>(index)].quarter, end, error))
                    safe->owner_.host_.log("Chords: " + juce::String(error));
                return;
            }
            if (r == 620) {
                // The other way round: the chord lane is written from what the parts play.
                std::string error;
                const int written = safe->owner_.host_.session().chordsFromParts(clockId, error);
                safe->owner_.host_.log(written > 0 ? "Read " + juce::String(written) + (written == 1 ? " chord" : " chords") + " from the parts"
                                                  : "Chords from the parts: " + juce::String(error));
                return;
            }
            if (r == 611) {
                // After a chord changed: the notes of every pitched part move onto the chords as they are now.
                auto& owner = safe->owner_;
                double from = 0.0, to = 0.0;
                if (owner.hasTimeSelection()) {
                    from = owner.host_.session().quarterAt(clockId, owner.selStart_);
                    to = owner.host_.session().quarterAt(clockId, owner.selEnd_);
                }
                int clips = 0, notes = 0;
                std::string error;
                if (!owner.host_.session().fitPartsToChords(clockId, from, to, clips, notes, error)) owner.host_.log("Fit to the chords: " + juce::String(error));
                else owner.host_.log(notes == 0 ? juce::String("Every part already fits the chords")
                                                : "Moved " + juce::String(notes) + (notes == 1 ? " note in " : " notes in ") + juce::String(clips) + (clips == 1 ? " clip" : " clips"));
                return;
            }
            if (r == 610) {
                auto& owner = safe->owner_;
                double from = -1.0, to = -1.0;
                if (owner.hasTimeSelection()) {
                    from = owner.host_.session().quarterAt(clockId, owner.selStart_);
                    to = owner.host_.session().quarterAt(clockId, owner.selEnd_);
                }
                std::string error;
                const auto written = owner.host_.session().partsFromChords(clockId, from, to, error);
                if (written.empty()) owner.host_.log("Parts from the chords: " + juce::String(error));
                else owner.host_.log("Wrote a part on " + juce::String(static_cast<int>(written.size())) + (written.size() == 1 ? " track" : " tracks"));
                return;
            }
            if ((r >= 600 && r <= 609) || (r >= 612 && r <= 619) || (r >= 621 && r <= 624)) {
                auto& owner = safe->owner_;
                // A time selection picks the stretch; without one, every chord.
                double from = -1.0, to = -1.0;
                if (owner.hasTimeSelection()) {
                    from = owner.host_.session().quarterAt(clockId, owner.selStart_);
                    to = owner.host_.session().quarterAt(clockId, owner.selEnd_);
                }
                std::string error;
                const ChordPart parts[] = {ChordPart::Chords, ChordPart::Bass,        ChordPart::Arpeggio,  ChordPart::Stabs,
                                           ChordPart::Offbeat, ChordPart::BassEighths, ChordPart::BassFifths, ChordPart::BassWalk,
                                           ChordPart::Melody, ChordPart::Line,        ChordPart::BassKick, ChordPart::Pedal,
                                           ChordPart::BassOctaves, ChordPart::Strum, ChordPart::Answer, ChordPart::Harmony};
                const ChordPart part = parts[r == 624 ? 15 : r == 623 ? 14 : r == 622 ? 13 : r == 621 ? 12 : r == 619 ? 11 : r == 618 ? 10 : r == 617 ? 9 : r >= 612 ? 2 : r == 609 ? 8 : r - 600];
                Session& session = owner.host_.session();
                // Another melody: the next of the eight tunes, in place of the sketch that is there.
                int variation = r >= 612 && r <= 616 ? r - 611 : 0;  // the arpeggio's other shapes
                if (r == 609) {
                    variation = owner.melodyVariation_ = owner.melodyVariation_ % 7 + 1;
                    session.beginEdit("Another melody");
                    std::vector<std::string> old;
                    for (const auto& t : owner.state_.tracks)
                        if (t.id == owner.selectedTrack_)
                            for (const auto& c : t.clips)
                                if (c.name == "Melody") old.push_back(c.id);
                    for (const auto& c : old) session.removeClip(owner.selectedTrack_, c);
                }
                const std::string id = session.clipFromChords(owner.selectedTrack_, part, from, to, error, variation);
                if (r == 609) session.endEdit();
                if (id.empty()) owner.host_.log("Chords to a clip: " + juce::String(error));
                else owner.selectedClip_ = id;
                return;
            }
            if (r == 3) {
                juce::MessageManager::callAsync([safe, newAt] {
                    if (safe) safe->addAt(newAt);
                });
                return;
            }
            if (r == 632) {
                std::string error;
                std::vector<std::string> made;
                double end = 0.0;
                auto& owner = safe->owner_;
                if (!owner.host_.session().writeChordChart(clockId, juce::SystemClipboard::getTextFromClipboard().toStdString(),
                                                           chords[static_cast<size_t>(index)].quarter, made, end, error))
                    owner.host_.log("Chord chart: " + juce::String(error));
                else
                    owner.host_.log(made.empty() ? juce::String("Wrote the chords")
                                                 : "Wrote the chords and " + juce::String(static_cast<int>(made.size())) +
                                                       (made.size() == 1 ? " section" : " sections"));
                owner.repaint();
                return;
            }
            if (r == 630 || r == 631) {
                const std::string chart = safe->owner_.host_.session().chordChart(clockId, r == 631);
                if (!chart.empty()) juce::SystemClipboard::copyTextToClipboard(juce::String::fromUTF8(chart.c_str()));
                safe->owner_.host_.log(chart.empty() ? juce::String("No chords to copy") : juce::String("Copied the chord chart"));
                return;
            }
            if (r == 4) {
                safe->typeChords(clockId, chords[static_cast<size_t>(index)].quarter);
                return;
            }
            const auto i = static_cast<size_t>(index);
            if (r == 870 || r == 871) repeatChords(chords, repeatFrom, repeatTo, r == 870 ? repeatEnd : repeatMarker);
            else if (r == 860) leadIntoNext(chords, i);
            else if (r >= 900 && r - 900 < static_cast<int>(swaps.size())) {
                chords[i].root = swaps[static_cast<size_t>(r - 900)].root;
                chords[i].type = swaps[static_cast<size_t>(r - 900)].type;
                chords[i].bass = -1;
            }
            else if (r >= 880 && r <= 882) colourChords(chords, colourFrom, colourTo, r - 880, colourRoot, colourMask);
            else if (r == 850 || r == 851) scaleChordTimes(chords, chords[i].quarter, r == 850 ? 2.0 : 0.5);
            else if (r == 852 || r == 853) stepBass(chords, chords[i].quarter, 1e18, r == 853);
            else if (r == 854 || r == 855) pushChords(chords, chords[i].quarter, 1e18, r == 854 ? 0.5 : 0.0);
            else if (r == 1) chords.erase(chords.begin() + index);
            else if (r == 2) chords[i].type = "none";
            else if (r >= 700 && r - 700 < static_cast<int>(inKey.size())) {
                chords[i].root = inKey[static_cast<size_t>(r - 700)].root;
                chords[i].type = inKey[static_cast<size_t>(r - 700)].type;
                chords[i].bass = -1;
            }
            else if (r >= 500 && r <= 512) chords[i].bass = r - 501;
            else if (r >= 1000) {
                chords[i].root = (r - 1000) / 100;
                chords[i].type = kChords[static_cast<size_t>((r - 1000) % 100)].id;
            }
            std::string error;
            if (!safe->owner_.host_.session().setChords(clockId, chords, error)) safe->owner_.host_.log("Chords: " + juce::String(error));
        });
    }

    ArrangeView& owner_;
    int pressed_ = -1;         // the chord under a press, until the button is up
    int pressedKey_ = -1;      // the key change whose line is under a press
    bool dragging_ = false;
    double dragQuarter_ = 0.0, pressBeat_ = 0.0;
};

// ------------------------------------------------------------------ markers lane

// Named places on the timeline, above the ruler. Double-click an empty spot
// to add one; click a marker to jump there; drag it to move it (snaps to the
// reference clock's beats, Alt for free); double-click it to rename;
// right-click for colour, delete and loop-to-next. In show-safe only jumping works.
class ArrangeView::MarkerLane final : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit MarkerLane(ArrangeView& owner) : owner_(owner) {
        setTooltip("Markers, which are also the cues in the Cue list. Double-click to add one; click one to jump there; "
                   "drag to move; drag the right edge of one to set where it ends; double-click to rename; right-click for more.");
    }

    void paint(juce::Graphics& g) override {
        const auto& t = T();
        g.fillAll(t.ruler.darker(0.15f));
        g.setColour(t.border);
        g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));
        const auto& markers = owner_.host_.session().markers();
        g.setFont(t.font(t.smallFontSize, true));
        for (size_t i = 0; i < markers.size(); ++i) {
            const auto& m = markers[i];
            const double at = m.id == dragId_ ? dragSeconds_ : m.seconds;
            const float x = owner_.secondsToX(at);
            // Its end marker, when it has one (moving with the marker while it is dragged).
            double end = m.end > m.seconds ? m.end + (at - m.seconds) : -1.0;
            if (m.id == dragEndId_) end = dragEndSeconds_;
            const auto colour = m.colour >= 0 ? t.clockColour(m.colour) : t.accent;
            if (end > at) {
                // A band from the marker to its end, and the end's own handle.
                const float ex = owner_.secondsToX(end);
                if (ex >= 0 && x <= getWidth()) {
                    g.setColour(colour.withAlpha(0.12f));
                    g.fillRect(juce::Rectangle<float>(x, static_cast<float>(getHeight()) - 6.0f, ex - x, 3.0f));
                    g.setColour(colour);
                    g.fillRect(ex - 2.0f, 0.0f, 2.0f, static_cast<float>(getHeight()));
                    juce::Path tab;
                    tab.addTriangle(ex - 2.0f, 2.0f, ex - 9.0f, 2.0f, ex - 2.0f, 9.0f);
                    g.fillPath(tab);
                }
            }
            // Its label runs until its end or the next marker (or 160 px).
            // With an end, the flag reaches it (so its edge is the end handle).
            float right = end > at ? owner_.secondsToX(end) - 2.0f : x + 160.0f;
            if (i + 1 < markers.size()) right = std::min(right, owner_.secondsToX(markers[i + 1].seconds) - 2.0f);
            if (right < 0 || x > getWidth()) continue;
            auto flag = juce::Rectangle<float>(x, 2.0f, std::max(6.0f, right - x), static_cast<float>(getHeight()) - 5.0f);
            g.setColour(colour.withAlpha(m.id == selected_ ? 0.55f : 0.28f));
            g.fillRoundedRectangle(flag, 3.0f);
            g.setColour(colour);
            g.fillRect(x, 0.0f, 2.0f, static_cast<float>(getHeight()));
            // A skipped cue's marker is dimmed; follow actions show only in the Cue list.
            bool skipped = false;
            for (const auto& q : owner_.host_.session().cues())
                if (q.marker == m.id) {
                    skipped = q.skip;
                    break;
                }
            auto label = flag.reduced(6, 0);
            g.setColour(skipped ? t.textDim : t.text);
            if (flag.getWidth() > 14) g.drawText(juce::String(m.name), label, juce::Justification::centredLeft, true);
        }
        owner_.paintPlayhead(g, static_cast<float>(getHeight()));
    }

    void mouseDown(const juce::MouseEvent& e) override {
        dragId_.clear();
        dragEndId_.clear();
        grabbedEnd_ = {};
        double edge = -1.0;
        if (const MarkerInfo* em = endAt(e.position.x, &edge); em && (em->end > em->seconds || !e.mods.isPopupMenu())) {
            grabbedEnd_ = *em;
            grabbedEdgeOnly_ = !(em->end > em->seconds);  // no end yet: dragging the flag's edge makes one
            grabbedEnd_.end = edge;
            selected_ = em->id;
            if (e.mods.isPopupMenu()) showEndMenu(*em);
            repaint();
            return;
        }
        const MarkerInfo* m = markerAt(e.position.x);
        if (!m) {
            selected_.clear();
            repaint();
            if (e.mods.isPopupMenu()) owner_.timelineMenu(std::max(0.0, owner_.xToSeconds(e.position.x)), e.mods.isAltDown());
            return;
        }
        selected_ = m->id;
        grabbed_ = *m;
        if (e.mods.isPopupMenu()) {
            showMenu(*m);
            return;
        }
        repaint();
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (!grabbedEnd_.id.empty()) {
            if (owner_.locked_ || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 3) return;
            dragEndId_ = grabbedEnd_.id;
            const double delta = owner_.xToSeconds(e.position.x) - owner_.xToSeconds(static_cast<float>(e.getMouseDownX()));
            const double minEnd = grabbedEnd_.seconds + 0.05;
            dragEndSeconds_ = std::max(minEnd, owner_.snapSeconds(grabbedEnd_.end + delta, e.mods.isAltDown()));
            repaint();
            return;
        }
        if (grabbed_.id.empty() || owner_.locked_ || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 3) return;
        dragId_ = grabbed_.id;
        const double delta = owner_.xToSeconds(e.position.x) - owner_.xToSeconds(static_cast<float>(e.getMouseDownX()));
        dragSeconds_ = std::max(0.0, owner_.snapSeconds(grabbed_.seconds + delta, e.mods.isAltDown()));
        repaint();
    }

    void mouseUp(const juce::MouseEvent& e) override {
        auto& s = owner_.host_.session();
        if (!dragEndId_.empty()) {
            MarkerInfo m = grabbedEnd_;
            m.end = dragEndSeconds_;
            dragEndId_.clear();
            grabbedEnd_ = {};
            std::string error;
            if (!s.updateMarker(m, error, true)) owner_.host_.log("Marker: " + juce::String(error));
            repaint();
            return;
        }
        if (!grabbedEnd_.id.empty()) {  // a click on an end (or a flag's edge): the playhead goes there (or to the marker)
            if (!e.mods.isPopupMenu() && e.getNumberOfClicks() == 1)
                s.locateSeconds(grabbedEdgeOnly_ ? grabbedEnd_.seconds : grabbedEnd_.end);
            grabbedEnd_ = {};
            repaint();
            return;
        }
        if (!dragId_.empty()) {
            MarkerInfo m = grabbed_;
            m.seconds = dragSeconds_;
            dragId_.clear();
            std::string error;
            if (!s.updateMarker(m, error)) owner_.host_.log("Marker: " + juce::String(error));
        } else if (!grabbed_.id.empty() && !e.mods.isPopupMenu() && e.getNumberOfClicks() == 1) {
            s.locateSeconds(grabbed_.seconds);
        }
        grabbed_ = {};
        repaint();
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override {
        if (owner_.locked_) return;
        if (const MarkerInfo* m = markerAt(e.position.x)) {
            rename(*m);
            return;
        }
        auto& s = owner_.host_.session();
        selected_ = s.addMarker(owner_.snapSeconds(std::max(0.0, owner_.xToSeconds(e.position.x)), e.mods.isAltDown()));
        repaint();
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
        owner_.timelineWheel(e, w, e.position.x, true);
    }
    void mouseMagnify(const juce::MouseEvent& e, float scale) override { owner_.zoom(scale, e.position.x); }

    // Starts renaming a marker in place.
    void rename(const MarkerInfo& m) {
        editor_ = std::make_unique<juce::TextEditor>();
        editor_->setText(m.name, false);
        editor_->selectAll();
        editor_->setFont(T().font(T().smallFontSize, true));
        const float x = owner_.secondsToX(m.seconds);
        editor_->setBounds(juce::roundToInt(x) + 2, 1, 160, getHeight() - 2);
        addAndMakeVisible(*editor_);
        editor_->grabKeyboardFocus();
        const std::string id = m.id;
        auto finish = [this, id](bool apply) {
            if (!editor_) return;
            const auto text = editor_->getText().trim();
            juce::MessageManager::callAsync([safe = juce::Component::SafePointer<MarkerLane>(this)] {
                if (safe) safe->editor_.reset();
            });
            if (!apply || text.isEmpty()) return;
            for (auto m2 : owner_.host_.session().markers())
                if (m2.id == id) {
                    m2.name = text.toStdString();
                    std::string error;
                    owner_.host_.session().updateMarker(m2, error);
                }
        };
        editor_->onReturnKey = [finish] { finish(true); };
        editor_->onFocusLost = [finish] { finish(true); };
        editor_->onEscapeKey = [finish] { finish(false); };
    }

private:
    // A marker whose end handle is under x.
    // A marker whose end handle is under x, or, for a marker with no end, the
    // right edge of its flag (dragging that edge gives it an end). `edgeAt`
    // gets the time of that edge.
    const MarkerInfo* endAt(float x, double* edgeAt = nullptr) const {
        const auto& markers = owner_.host_.session().markers();
        for (const auto& m : markers)
            if (m.end > m.seconds && std::abs(owner_.secondsToX(m.end) - 1.0f - x) <= 5.0f) {
                if (edgeAt) *edgeAt = m.end;
                return &m;
            }
        for (size_t i = 0; i < markers.size(); ++i) {
            const auto& m = markers[i];
            if (m.end > m.seconds) continue;
            const float mx = owner_.secondsToX(m.seconds);
            float right = mx + 160.0f;
            if (i + 1 < markers.size()) right = std::min(right, owner_.secondsToX(markers[i + 1].seconds) - 2.0f);
            if (right - mx < 24.0f) continue;  // too narrow to tell the edge from the marker
            if (std::abs(right - x) <= 5.0f) {
                if (edgeAt) *edgeAt = owner_.xToSeconds(right);
                return &m;
            }
        }
        return nullptr;
    }

    void mouseMove(const juce::MouseEvent& e) override {
        setMouseCursor(!owner_.locked_ && endAt(e.position.x) ? juce::MouseCursor::LeftRightResizeCursor
                                                               : juce::MouseCursor::NormalCursor);
    }
    void mouseExit(const juce::MouseEvent&) override { setMouseCursor(juce::MouseCursor::NormalCursor); }

    void showEndMenu(const MarkerInfo& m) {
        juce::PopupMenu menu;
        menu.addSectionHeader("End of " + juce::String(m.name));
        auto safe = juce::Component::SafePointer<MarkerLane>(this);
        const MarkerInfo marker = m;
        menu.addItem("Move the playhead here", [safe, marker] {
            if (safe) safe->owner_.host_.session().locateSeconds(marker.end);
        });
        menu.addItem("Remove the end marker", !owner_.locked_, false, [safe, marker] {
            if (!safe) return;
            auto m2 = marker;
            m2.end = -1.0;
            std::string error;
            safe->owner_.host_.session().updateMarker(m2, error, true);
        });
        menu.showMenuAsync(juce::PopupMenu::Options());
    }

    const MarkerInfo* markerAt(float x) const {
        const auto& markers = owner_.host_.session().markers();
        // The flag of the last marker starting left of x (within its label), or one close to x.
        const MarkerInfo* best = nullptr;
        for (size_t i = 0; i < markers.size(); ++i) {
            const float mx = owner_.secondsToX(markers[i].seconds);
            float right = mx + 160.0f;
            if (i + 1 < markers.size()) right = std::min(right, owner_.secondsToX(markers[i + 1].seconds) - 2.0f);
            if (x >= mx - 4.0f && x <= std::max(mx + 8.0f, right)) best = &markers[i];
        }
        return best;
    }

    void showMenu(const MarkerInfo& m) {
        juce::PopupMenu menu;
        menu.addSectionHeader(juce::String(m.name));
        const bool open = !owner_.locked_;
        auto safe = juce::Component::SafePointer<MarkerLane>(this);
        const MarkerInfo marker = m;
        menu.addItem("Jump here", [safe, marker] {
            if (safe) safe->owner_.host_.session().locateSeconds(marker.seconds);
        });
        menu.addItem("Rename", open, false, [safe, marker] {
            if (safe) safe->rename(marker);
        });
        if (marker.end > marker.seconds) {
            menu.addItem("Remove the end marker", open, false, [safe, marker] {
                if (!safe) return;
                auto m2 = marker;
                m2.end = -1.0;
                std::string error;
                safe->owner_.host_.session().updateMarker(m2, error, true);
            });
        } else {
            // Where its section would end anyway (the next marker), or four bars on; drag it from there.
            double at = -1.0;
            for (const auto& x : owner_.host_.session().markers())
                if (x.seconds > marker.seconds + 1e-6) {
                    at = x.seconds;
                    break;
                }
            if (at < 0) {
                const auto st = owner_.host_.session().state();
                if (!st.clocks.empty()) {
                    const auto& c = st.clocks.front();
                    const double q = owner_.host_.session().quarterAt(c.id, marker.seconds);
                    at = owner_.host_.session().secondsAt(c.id, q + 4.0 * Meter{c.numerator, c.denominator}.quartersPerBar());
                } else {
                    at = marker.seconds + 8.0;
                }
            }
            menu.addItem("Add an end marker", open, false, [safe, marker, at] {
                if (!safe) return;
                auto m2 = marker;
                m2.end = at;
                std::string error;
                if (!safe->owner_.host_.session().updateMarker(m2, error, true)) safe->owner_.host_.log("Marker: " + juce::String(error));
            });
        }
        {
            // The marker is a cue too: what happens when its section ends in the Cue list.
            CueInfo cue;
            for (const auto& q : owner_.host_.session().cues())
                if (q.marker == marker.id) {
                    cue = q;
                    break;
                }
            juce::PopupMenu ends;
            auto setCue = [safe](CueInfo q) {
                std::string error;
                if (safe && !safe->owner_.host_.session().updateCue(q, error)) safe->owner_.host_.log("Cue: " + juce::String(error));
            };
            const std::pair<const char*, CueFollow> follows[] = {
                {"Play the next cue", CueFollow::Next}, {"Stop (Go plays on)", CueFollow::Stop}, {"Loop until Go", CueFollow::Loop}};
            for (const auto& [label, f] : follows)
                ends.addItem(label, open, cue.follow == f, [setCue, cue, f] {
                    auto q = cue;
                    q.follow = f;
                    setCue(q);
                });
            ends.addSeparator();
            ends.addItem("Skip it in the Cue list", open, cue.skip, [setCue, cue] {
                auto q = cue;
                q.skip = !q.skip;
                setCue(q);
            });
            menu.addSubMenu("When this cue ends", ends, open && !cue.id.empty());
        }
        juce::PopupMenu colours;
        const auto& t = T();
        colours.addItem("Default", open, marker.colour < 0, [safe, marker] {
            if (!safe) return;
            auto m2 = marker;
            m2.colour = -1;
            std::string error;
            safe->owner_.host_.session().updateMarker(m2, error);
        });
        for (int c = 0; c < 8; ++c)
            colours.addColouredItem(100 + c, "Colour " + juce::String(c + 1), t.clockColour(c), open, marker.colour == c);
        menu.addSubMenu("Colour", colours);
        // Loop from this marker to the next one (or 8 bars on when it is the last).
        const auto& all = owner_.host_.session().markers();
        double end = -1.0;
        for (const auto& x : all)
            if (x.seconds > marker.seconds + 1e-6) {
                end = x.seconds;
                break;
            }
        menu.addItem("Loop to the next marker", end > 0, false, [safe, marker, end] {
            if (safe) safe->owner_.host_.session().setLoop(true, marker.seconds, end);
        });
        // The section from this marker to the next (or to the end of the last clip): twice, or gone.
        double sectionFrom = 0.0, sectionTo = 0.0;
        const bool section = owner_.host_.session().sectionRange(marker.id, sectionFrom, sectionTo);
        menu.addSeparator();
        menu.addItem("Select this section", section, false, [safe, sectionFrom, sectionTo] {
            if (safe) safe->owner_.setTimeSelection(sectionFrom, sectionTo);
        });
        menu.addItem("Duplicate this section", open && section, false, [safe, marker] {
            std::string error;
            if (safe && safe->owner_.host_.session().duplicateSection(marker.id, error).empty()) safe->owner_.host_.log(juce::String(error));
        });
        {
            // One section with every part playing becomes the outline of a song: copies, named, with parts sitting out.
            juce::PopupMenu forms;
            const std::pair<const char*, const char*> layouts[] = {{"A short song (six sections)", "song"},
                                                                   {"A longer song (eight sections)", "long"},
                                                                   {"A dance track (build, drop, break)", "dance"}};
            for (const auto& [label, form] : layouts)
                forms.addItem(label, [safe, marker, form = std::string(form)] {
                    std::string error;
                    if (safe && safe->owner_.host_.session().sketchSong(marker.id, error, form).empty()) safe->owner_.host_.log(juce::String(error));
                });
            forms.addSeparator();
            forms.addItem("A form of your own...", [safe, marker] {
                if (safe) safe->owner_.typeSketchForm(marker.id);
            });
            menu.addSubMenu("Sketch a song from this section", forms, open && section);
        }
        {
            // Only when another section carries this one's name.
            bool twin = false;
            for (const auto& x : all) {
                double f = 0.0, t2 = 0.0;
                if (x.id != marker.id && !marker.name.empty() && x.name == marker.name && owner_.host_.session().sectionRange(x.id, f, t2)) twin = true;
            }
            menu.addItem("Copy this section to the others of its name", open && section && twin, false, [safe, marker] {
                std::string error;
                if (safe && safe->owner_.host_.session().fillSameSections(marker.id, error) < 0) safe->owner_.host_.log(juce::String(error));
            });
        }
        for (const bool later : {false, true}) {
            // Only when there is a section on that side to swap with.
            bool neighbour = false;
            for (const auto& x : all) {
                double f = 0.0, t2 = 0.0;
                if (later ? x.seconds > marker.seconds + 1e-6 && owner_.host_.session().sectionRange(x.id, f, t2) : x.seconds < marker.seconds - 1e-6) neighbour = true;
            }
            menu.addItem(later ? "Move this section later" : "Move this section earlier", open && section && neighbour, false, [safe, marker, later] {
                std::string error;
                if (safe && !safe->owner_.host_.session().moveSection(marker.id, later, error)) safe->owner_.host_.log(juce::String(error));
            });
        }
        {
            // Room for a bridge: everything from here on moves later.
            juce::PopupMenu room;
            for (const int bars : {1, 2, 4, 8, 16})
                room.addItem(bars == 1 ? juce::String("1 bar") : juce::String(bars) + " bars", [safe, marker, bars] {
                    std::string error;
                    if (safe && safe->owner_.host_.session().insertSection(marker.id, bars, {}, error).empty()) safe->owner_.host_.log(juce::String(error));
                });
            menu.addSubMenu("Insert a section before this one", room, open);
        }
        {
            // Twice round the verse, or only half of it.
            juce::PopupMenu length;
            for (const bool longer : {true, false})
                length.addItem(longer ? "Twice as long" : "Half as long", [safe, marker, longer] {
                    std::string error;
                    if (safe && !safe->owner_.host_.session().resizeSection(marker.id, longer, error)) safe->owner_.host_.log(juce::String(error));
                });
            menu.addSubMenu("Make this section", length, open && section);
        }
        {
            // The section's notes and chords in another key: the last chorus a tone up.
            juce::PopupMenu transpose;
            const std::pair<const char*, int> steps[] = {{"Up a semitone", 1},   {"Up a whole tone", 2},   {"Up an octave", 12},
                                                         {"Down a semitone", -1}, {"Down a whole tone", -2}, {"Down an octave", -12}};
            for (const auto& [label, by] : steps) {
                if (by == -1) transpose.addSeparator();
                transpose.addItem(label, [safe, marker, by] {
                    std::string error;
                    if (safe && safe->owner_.host_.session().transposeSection(marker.id, by, error, true) < 0) safe->owner_.host_.log(juce::String(error));
                });
            }
            // The lift that stays: everything from here on, key and all.
            transpose.addSeparator();
            for (const auto& [label, by] : {std::pair<const char*, int>{"From here to the end, up a semitone", 1}, {"From here to the end, up a whole tone", 2}})
                transpose.addItem(label, [safe, marker, by] {
                    std::string error;
                    if (safe && safe->owner_.host_.session().transposeSection(marker.id, by, error, true, true) < 0)
                        safe->owner_.host_.log(juce::String(error));
                });
            // One player's lift: a single part an octave away over the section, chords and key untouched.
            transpose.addSeparator();
            for (const int by : {12, -12}) {
                juce::PopupMenu parts;
                for (const auto& t : owner_.state_.tracks) {
                    if (t.kind != "midi" || !owner_.host_.session().transposesWithSong(t.id)) continue;
                    bool sounding = false;
                    for (const auto& r : owner_.host_.session().clipsBetween({t.id}, sectionFrom, sectionTo))
                        for (const auto& c : t.clips)
                            if (c.id == r.clip && !c.muted) sounding = true;
                    if (!sounding) continue;
                    parts.addItem(juce::String(t.name.empty() ? t.id : t.name), [safe, marker, by, id = t.id] {
                        std::string error;
                        if (safe && safe->owner_.host_.session().transposeSection(marker.id, by, error, false, false, {id}) < 0)
                            safe->owner_.host_.log(juce::String(error));
                    });
                }
                transpose.addSubMenu(by > 0 ? "One part an octave up" : "One part an octave down", parts, parts.getNumItems() > 0);
            }
            menu.addSubMenu("Transpose this section", transpose, open && section);
        }
        {
            // Which tracks play in this section: a tick on each that has a clip sounding here. Unticking mutes
            // the track's clips inside the section (cut at its edges); ticking brings them back.
            juce::PopupMenu playing;
            bool any = false;
            for (const auto& t : owner_.state_.tracks) {
                const auto here = owner_.host_.session().clipsBetween({t.id}, sectionFrom, sectionTo);
                bool sounding = false;
                for (const auto& r : here)
                    for (const auto& c : t.clips)
                        if (c.id == r.clip && !c.muted) sounding = true;
                any = any || !here.empty();
                playing.addItem(juce::String(t.name.empty() ? t.id : t.name), section && !here.empty(), sounding, [safe, marker, id = t.id, sounding] {
                    std::string error;
                    if (safe && safe->owner_.host_.session().muteSectionTrack(marker.id, id, sounding, error) < 0)
                        safe->owner_.host_.log(juce::String(error));
                });
            }
            // The usual ways to thin a section, each in one step.
            playing.addSeparator();
            const std::pair<const char*, const char*> thin[] = {{"Only the drums", "drums"},
                                                                {"Drums and bass", "rhythm"},
                                                                {"Everything but the drums", "noDrums"},
                                                                {"Every track", "all"}};
            for (const auto& [label, keep] : thin)
                playing.addItem(label, [safe, marker, keep = std::string(keep)] {
                    std::string error;
                    if (safe && safe->owner_.host_.session().breakDownSection(marker.id, keep, error) < 0)
                        safe->owner_.host_.log(juce::String(error));
                });
            // An intro or an outro in one step: the parts enter, or leave, a few bars apart.
            for (const bool out : {false, true})
                playing.addItem(out ? "Take the tracks out one by one" : "Bring the tracks in one by one", [safe, marker, out] {
                    std::string error;
                    if (safe && safe->owner_.host_.session().staggerSection(marker.id, out, error) < 0)
                        safe->owner_.host_.log(juce::String(error));
                });
            // Two players swap for this section: each pair of tracks that play notes, where at least one plays here.
            {
                juce::PopupMenu trades;
                const auto& tracks = owner_.state_.tracks;
                const auto here = [&](const TrackInfo& t) { return !owner_.host_.session().clipsBetween({t.id}, sectionFrom, sectionTo).empty(); };
                for (size_t i = 0; i < tracks.size(); ++i)
                    for (size_t j = i + 1; j < tracks.size(); ++j) {
                        const auto& one = tracks[i];
                        const auto& two = tracks[j];
                        if (one.kind != "midi" || two.kind != "midi" || one.clock != two.clock) continue;
                        if (!owner_.host_.session().transposesWithSong(one.id) || !owner_.host_.session().transposesWithSong(two.id)) continue;
                        if (!here(one) && !here(two)) continue;
                        trades.addItem(juce::String(one.name.empty() ? one.id : one.name) + " and " + juce::String(two.name.empty() ? two.id : two.name),
                                       [safe, marker, a = one.id, b = two.id] {
                                           std::string error;
                                           if (safe && safe->owner_.host_.session().swapSectionParts(marker.id, a, b, error) < 0)
                                               safe->owner_.host_.log("Trade parts: " + juce::String(error));
                                       });
                    }
                playing.addSubMenu("Trade parts here", trades, section && trades.getNumItems() > 0);
            }
            // The tracks with nothing here get a part from the chords under the section.
            if (!owner_.state_.clocks.empty()) {
                const std::string clockId = owner_.state_.clocks.front().id;
                playing.addSeparator();
                playing.addItem("Write a part on every empty track", !owner_.state_.clocks.front().chords.empty(), false,
                                [safe, marker, clockId, sectionFrom, sectionTo] {
                                    if (!safe) return;
                                    auto& session = safe->owner_.host_.session();
                                    std::string error;
                                    const auto written = session.partsFromChords(clockId, session.quarterAt(clockId, sectionFrom),
                                                                                 session.quarterAt(clockId, sectionTo), error);
                                    if (written.empty()) safe->owner_.host_.log("Parts from the chords: " + juce::String(error));
                                    else safe->owner_.host_.log("Wrote a part on " + juce::String(static_cast<int>(written.size())) + (written.size() == 1 ? " track" : " tracks"));
                                });
            }
            juce::ignoreUnused(any);
            menu.addSubMenu("Tracks in this section", playing, open && section);
            // The balance by ear, heard in this section alone.
            menu.addItem("Set levels by listening to this section", open && section, false, [safe, marker] {
                if (!safe) return;
                std::string error;
                if (safe->owner_.host_.session().levelByListening({}, error, marker.id)) safe->owner_.host_.log("Listening to the section: the faders move when it has been heard");
                else safe->owner_.host_.log("Levels: " + juce::String(error));
            });
        }
        {
            // A fade over the section, written as volume automation on what reaches the mix outputs.
            juce::PopupMenu fade;
            for (const bool out : {true, false})
                fade.addItem(out ? "Out" : "In", [safe, marker, out] {
                    std::string error;
                    if (safe && safe->owner_.host_.session().fadeSection(marker.id, out, error) < 0) safe->owner_.host_.log(juce::String(error));
                });
            menu.addSubMenu("Fade this section", fade, open && section);
        }
        {
            // A drum fill in the bar before this marker, on the selected drum track or the first one
            // (the tracks that do not transpose with the song). What was in that bar of the track goes.
            std::string drums;
            for (const auto& t : owner_.state_.tracks)
                if (!owner_.host_.session().transposesWithSong(t.id) && t.holdsType("midi") &&
                    (drums.empty() || t.id == owner_.selectedTrack_))
                    drums = t.id;
            juce::PopupMenu fills;
            int fillCount = 0;
            for (const auto& beat : kStarterBeats) {
                if (!beat.fill) continue;
                fills.addItem(beat.name, [safe, marker, drums, index = fillCount] {
                    if (!safe) return;
                    std::vector<signalbox::Session::ClipRef> written;
                    std::string error;
                    if (safe->owner_.host_.session().fillBeforeSections(marker.id, drums, index, written, error) < 0)
                        safe->owner_.host_.log("Fill: " + juce::String(error));
                    else if (!written.empty()) safe->owner_.selectedClip_ = written.front().clip;
                    safe->owner_.repaint();
                });
                ++fillCount;
            }
            // One click for the whole song: the fills take turns, so no two sections in a row start alike.
            fills.addSeparator();
            fills.addItem("A fill before every section", fillCount > 0, false, [safe, drums] {
                if (!safe) return;
                std::vector<signalbox::Session::ClipRef> written;
                std::string error;
                if (safe->owner_.host_.session().fillBeforeSections({}, drums, -1, written, error) < 0)
                    safe->owner_.host_.log("Fill: " + juce::String(error));
                safe->owner_.repaint();
            });
            menu.addSubMenu("Add a drum fill before this section", fills, open && !drums.empty() && marker.seconds > 1e-3);
            // A crash cymbal where a section starts: this one, or every one the drums come in on.
            juce::PopupMenu crashes;
            for (const bool every : {false, true})
                crashes.addItem(every ? "Every section's first beat" : "This section's first beat", [safe, marker, drums, every] {
                    if (!safe) return;
                    std::vector<signalbox::Session::ClipRef> written;
                    std::string error;
                    const int made = safe->owner_.host_.session().crashOnSections(every ? std::string() : marker.id, drums, written, error);
                    if (made < 0) safe->owner_.host_.log("Crash: " + juce::String(error));
                    else if (made == 0) safe->owner_.host_.log("Every section the drums start already has a crash");
                    safe->owner_.repaint();
                });
            menu.addSubMenu("A crash cymbal on", crashes, open && !drums.empty());
        {
            // The other way to set a section up: everything, or only the drums, stops just before it.
            juce::PopupMenu breaks;
            const struct {
                const char* label;
                bool bar;
                int who;
                bool stop;
            } kinds[] = {{"Everything stops for a beat", false, 0, false},
                         {"Everything stops for a bar", true, 0, false},
                         {"Everyone hits beat one, then silence", true, 0, true},
                         {"The drums stop for a bar", true, 1, false},
                         {"Only the drums play the bar", true, 2, false}};
            for (const auto& kind : kinds)
                breaks.addItem(kind.label, [safe, marker, bar = kind.bar, who = kind.who, stop = kind.stop] {
                    if (!safe) return;
                    std::string error;
                    const int removed = safe->owner_.host_.session().breakBeforeSection(marker.id, bar, who, error, stop);
                    if (removed < 0) safe->owner_.host_.log(juce::String(error));
                    else if (removed == 0) safe->owner_.host_.log("Nothing plays there to stop");
                    safe->owner_.repaint();
                });
            menu.addSubMenu("A break before this section", breaks, open && marker.seconds > 1e-3);
            // The harmony's way in: the bar before the section turns to the dominant of the section's first chord.
            menu.addItem("A turnaround before this section", open && marker.seconds > 1e-3, false, [safe, marker] {
                if (!safe) return;
                std::string error;
                signalbox::ChordPoint chord;
                if (safe->owner_.host_.session().turnaroundBeforeSection(marker.id, true, chord, error) < 0) safe->owner_.host_.log(juce::String(error));
                else {
                    const auto clocks = safe->owner_.host_.session().state().clocks;
                    const bool flats = !clocks.empty() && clocks.front().flatsAt(chord.quarter);
                    safe->owner_.host_.log("Wrote " + juce::String(signalbox::chordName(chord.root, chord.type, -1, flats)) + " in the bar before");
                }
                safe->owner_.repaint();
            });
            // Another progression under this section alone: common ones of the key, repeated to fill it, the parts moved onto them.
            {
                juce::PopupMenu chords;
                bool keyed = false, minor = false;
                if (!owner_.state_.clocks.empty()) {
                    const auto& clock = owner_.state_.clocks.front();
                    const auto key = clock.keyAt(owner_.host_.session().quarterAt(clock.id, marker.seconds) + 1e-6);
                    if (const signalbox::ScaleDef* scale = key.second.empty() ? nullptr : signalbox::findScale(key.second)) {
                        keyed = true;
                        minor = (scale->mask & (1u << 3)) != 0 && (scale->mask & (1u << 4)) == 0;
                    }
                }
                const char* const kMajor[] = {"I | V | vi | IV", "vi | IV | I | V", "I | vi | IV | V", "I | IV | V | IV", "ii | V | I | I", "I | iii | IV | V"};
                const char* const kMinor[] = {"i | VI | III | VII", "i | iv | VII | III", "i | VII | VI | VII", "i | iv | v | i", "VI | VII | i | i"};
                const auto add = [&](const char* progression) {
                    chords.addItem(juce::String(progression).replace(" | ", "  "), [safe, marker, text = std::string(progression)] {
                        if (!safe) return;
                        std::string error, written;
                        const int notes = safe->owner_.host_.session().setSectionChords(marker.id, text, true, written, error);
                        if (notes < 0) safe->owner_.host_.log("Chords: " + juce::String(error));
                        else safe->owner_.host_.log("Wrote " + juce::String(text).replace(" | ", " ") + " and moved " + juce::String(notes) + (notes == 1 ? " note" : " notes"));
                        safe->owner_.repaint();
                    });
                };
                if (minor) for (const char* p : kMinor) add(p);
                else for (const char* p : kMajor) add(p);
                menu.addSubMenu("Other chords for this section", chords, open && keyed);
            }
            // The lead takes a solo here: what it played in the section makes way for another tune over the chords.
            // Which track takes it: the one the engine would pick (the lead by name, else the highest part), or any that plays notes.
            {
                juce::PopupMenu solos;
                const auto take = [safe, marker](const std::string& track) {
                    if (!safe) return;
                    static int turn = 5;  // asked again, another tune
                    std::string on, error;
                    if (safe->owner_.host_.session().soloInSection(marker.id, track, on, error, turn).empty()) safe->owner_.host_.log("Solo: " + juce::String(error));
                    else turn = (turn + 1) % 8;
                    safe->owner_.repaint();
                };
                solos.addItem("On the lead", [take] { take({}); });
                solos.addSeparator();
                for (const auto& t : owner_.state_.tracks) {
                    if (t.kind != "midi" || !owner_.host_.session().transposesWithSong(t.id)) continue;
                    solos.addItem("On " + juce::String(t.name), [take, id = t.id] { take(id); });
                }
                menu.addSubMenu("A solo in this section", solos, open && section);
            }
            // And one player's: three notes that walk up into the first note a track plays here.
            juce::PopupMenu pickups;
            for (const auto& t : owner_.state_.tracks) {
                if (t.kind != "midi" || !owner_.host_.session().transposesWithSong(t.id)) continue;
                bool sounding = false;
                for (const auto& r : owner_.host_.session().clipsBetween({t.id}, sectionFrom, sectionTo))
                    for (const auto& c : t.clips)
                        if (c.id == r.clip && !c.muted) sounding = true;
                if (!sounding) continue;
                pickups.addItem(juce::String(t.name.empty() ? t.id : t.name), [safe, marker, id = t.id] {
                    if (!safe) return;
                    std::string error, clip;
                    if (safe->owner_.host_.session().pickupIntoSection(marker.id, id, clip, error) < 0) safe->owner_.host_.log(juce::String(error));
                    safe->owner_.repaint();
                });
            }
            menu.addSubMenu("A pickup into this section on", pickups, open && section && marker.seconds > 1e-3 && pickups.getNumItems() > 0);
        }
        {
            // And the third: the bars before it grow louder.
            juce::PopupMenu builds;
            for (const int bars : {1, 2, 4})
                builds.addItem(bars == 1 ? juce::String("Over the bar before") : "Over the " + juce::String(bars) + " bars before",
                               [safe, marker, bars] {
                                   if (!safe) return;
                                   std::string error;
                                   const int notes = safe->owner_.host_.session().buildIntoSection(marker.id, bars, error);
                                   if (notes < 0) safe->owner_.host_.log(juce::String(error));
                                   else if (notes == 0) safe->owner_.host_.log("No notes play there to build with");
                                   else safe->owner_.host_.log("Build: " + juce::String(notes) + " notes grow louder");
                                   safe->owner_.repaint();
                               });
            menu.addSubMenu("A build into this section", builds, open && marker.seconds > 1e-3);
        }
        {
            // A whole section softer or louder, so a verse can sit under its chorus.
            juce::PopupMenu levels;
            const struct {
                const char* label;
                double factor;
            } kinds[] = {{"Softer", 0.8}, {"Much softer", 0.6}, {"Louder", 1.25}};
            for (const auto& kind : kinds)
                levels.addItem(kind.label, [safe, marker, factor = kind.factor] {
                    if (!safe) return;
                    std::string error;
                    const int notes = safe->owner_.host_.session().sectionDynamics(marker.id, factor, error);
                    if (notes < 0) safe->owner_.host_.log(juce::String(error));
                    else if (notes == 0) safe->owner_.host_.log("No notes play in this section");
                    else safe->owner_.host_.log(juce::String(notes) + (factor < 1.0 ? " notes play softer" : " notes play louder"));
                    safe->owner_.repaint();
                });
            levels.addItem("With the parts doubled an octave up", [safe, marker] {
                if (!safe) return;
                std::string error;
                const int notes = safe->owner_.host_.session().doubleSectionOctave(marker.id, {}, error);
                if (notes < 0) safe->owner_.host_.log(juce::String(error));
                else if (notes == 0) safe->owner_.host_.log("Nothing here is left to double");
                else safe->owner_.host_.log(juce::String(notes) + " notes doubled an octave up");
                safe->owner_.repaint();
            });
            {
                const struct {
                    const char* label;
                    signalbox::ChordTurn turn;
                } turns[] = {{"With the chords an inversion higher", signalbox::ChordTurn::Up},
                             {"With the chords an inversion lower", signalbox::ChordTurn::Down},
                             {"With the chords opened out", signalbox::ChordTurn::Open}};
                for (const auto& t : turns)
                    levels.addItem(t.label, [safe, marker, turn = t.turn] {
                        if (!safe) return;
                        std::string error;
                        const int notes = safe->owner_.host_.session().turnSectionChords(marker.id, turn, {}, error);
                        if (notes < 0) safe->owner_.host_.log(juce::String(error));
                        else if (notes == 0) safe->owner_.host_.log("No chords play in this section");
                        safe->owner_.repaint();
                    });
            }
            // The drums at half or twice their pace while the tempo and the other parts stay.
            levels.addSeparator();
            for (const bool half : {true, false})
                levels.addItem(half ? "With the drums in half time" : "With the drums in double time", [safe, marker, half] {
                    if (!safe) return;
                    std::string error;
                    if (safe->owner_.host_.session().sectionDrumFeel(marker.id, half, error) < 0) safe->owner_.host_.log(juce::String(error));
                    safe->owner_.repaint();
                });
            levels.addItem("With the hats on the ride cymbal", [safe, marker] {
                if (!safe) return;
                std::string error;
                const int clips = safe->owner_.host_.session().simplerSectionDrums(marker.id, error, true, true);
                if (clips < 0) safe->owner_.host_.log(juce::String(error));
                else if (clips == 0) safe->owner_.host_.log("No hi-hats play in this section");
                safe->owner_.repaint();
            });
            levels.addItem("With only the kick and snare", [safe, marker] {
                if (!safe) return;
                std::string error;
                const int clips = safe->owner_.host_.session().simplerSectionDrums(marker.id, error);
                if (clips < 0) safe->owner_.host_.log(juce::String(error));
                else if (clips == 0) safe->owner_.host_.log("The drums here are already down to the kick and snare");
                safe->owner_.repaint();
            });
            menu.addSubMenu("Play this section", levels, open && section);
        }
        }
        menu.addItem("Export this section...", open && section, false, [safe, marker, sectionFrom, sectionTo] {
            if (safe) safe->owner_.host_.exportStretch(sectionFrom, sectionTo, juce::String(marker.name));
        });
        menu.addItem("Delete this section", open && section, false, [safe, marker] {
            std::string error;
            if (safe && !safe->owner_.host_.session().deleteSection(marker.id, error)) safe->owner_.host_.log(juce::String(error));
        });
        menu.addSeparator();
        menu.addItem("Delete", open, false, [safe, marker] {
            if (safe) safe->owner_.host_.session().removeMarker(marker.id);
        });
        menu.showMenuAsync(juce::PopupMenu::Options().withMousePosition(), [safe, marker](int r) {
            if (!safe || r < 100 || r >= 108) return;
            auto m2 = marker;
            m2.colour = r - 100;
            std::string error;
            safe->owner_.host_.session().updateMarker(m2, error);
        });
    }

    ArrangeView& owner_;
    std::string selected_, dragId_, dragEndId_;
    MarkerInfo grabbed_, grabbedEnd_;  // grabbedEnd_: the marker whose end handle was pressed
    bool grabbedEdgeOnly_ = false;     // it had no end: the press was on its flag's right edge
    double dragSeconds_ = 0.0, dragEndSeconds_ = 0.0;
    std::unique_ptr<juce::TextEditor> editor_;
};

// ------------------------------------------------------------------ a track row

// Places the header controls the layout's "tracks" part lists, for track and
// group rows alike: each in its row, left-aligned ones from the left,
// right-aligned ones from the right, "fill" ones sharing what is left. A row
// that doesn't fit the row's height, or a control that doesn't fit its row,
// is left out. `element` maps an id to the row's control (nullptr: this row
// has none, or doesn't want it); `lead` is taken from the start of the first
// row first (a group's fold arrow). Returns the controls it placed.
std::set<juce::Component*> placeHeader(juce::Rectangle<int> area, int rowHeight, const nlohmann::json& els,
                                       const std::function<juce::Component*(const std::string&)>& element,
                                       const std::function<bool(juce::Component*)>& small, int lead = 0,
                                       juce::Rectangle<int>* leadOut = nullptr) {
    std::set<juce::Component*> placed, shown;
    constexpr int kRowH = 28, kRowGap = 2;
    for (int row = 1; row <= 6; ++row) {
        const int y = area.getY() + (row - 1) * (kRowH + kRowGap);
        if (y + kRowH - 2 > rowHeight - 3) break;  // this row doesn't fit
        auto band = juce::Rectangle<int>(area.getX(), y, area.getWidth(), kRowH);
        if (row == 1 && lead > 0) {
            auto l = band.removeFromLeft(lead);
            if (leadOut) *leadOut = l;
        }
        std::vector<std::pair<juce::Component*, int>> lefts, rights, fills;
        for (const auto& e : els) {
            if (e.value("row", 1) != row) continue;
            const auto id = e.value("id", std::string());
            auto* c = element(id);
            if (!c || placed.count(c)) continue;
            int w = 0;
            for (const auto& [eid, dw] : api::LayoutStore::trackElements())
                if (eid == id) w = dw;
            w = e.value("width", w);
            const auto align = e.value("align", std::string("left"));
            if (align == "fill" || w == 0) fills.push_back({c, w});
            else if (align == "right") rights.push_back({c, w});
            else lefts.push_back({c, w});
            placed.insert(c);
        }
        auto put = [&](juce::Component* c, juce::Rectangle<int> b) {
            // A number field reads best at its own width, not stretched across the row.
            if (dynamic_cast<DragNumber*>(c) != nullptr) b = b.withWidth(std::min(b.getWidth(), 78));
            c->setBounds(b.reduced(1, small(c) ? 2 : 1));
            c->setVisible(true);
            shown.insert(c);
        };
        for (auto& [c, w] : lefts)
            if (w <= band.getWidth()) put(c, band.removeFromLeft(w));
        for (auto& [c, w] : rights)
            if (w <= band.getWidth()) put(c, band.removeFromRight(w));
        if (!fills.empty()) {
            const int each = band.getWidth() / static_cast<int>(fills.size());
            for (auto& [c, w] : fills)
                if (each >= 36) put(c, band.removeFromLeft(each));
        }
    }
    return shown;
}

class ArrangeView::TrackRow final : public juce::Component {
public:
    TrackRow(ArrangeView& owner, std::string id) : owner_(owner), id_(std::move(id)) {
        name_.setEditable(false, true);
        name_.setFont(juce::FontOptions(14.0f, juce::Font::bold));
        name_.onTextChange = [this] { session().renameTrack(id_, name_.getText().toStdString()); };
        name_.setTooltip("Double-click to rename");
        name_.addMouseListener(this, false);  // the name is a handle for dragging the track
        addAndMakeVisible(name_);
        kind_.setTooltip("The track's kind");
        kind_.setInterceptsMouseClicks(false, false);
        addChildComponent(kind_);

        clock_.setTooltip("The clock this track follows");
        clock_.onChange = [this] {
            if (clock_.getSelectedId() > 0) session().setTrackClock(id_, clock_.getText().toStdString());
        };
        addAndMakeVisible(clock_);

        for (auto* b : {&arm_, &mute_, &solo_}) {
            b->setClickingTogglesState(true);
            addAndMakeVisible(*b);
        }
        arm_.setTooltip("Arm for recording");
        mute_.setTooltip("Mute");
        solo_.setTooltip("Solo");
        setRole(arm_, "record");
        setRole(mute_, "mute");
        setRole(solo_, "solo");
        arm_.onClick = [this] { session().setArmed(id_, arm_.getToggleState()); };
        mute_.onClick = [this] { session().setMuted(id_, mute_.getToggleState()); };
        solo_.onClick = [this] { session().setSolo(id_, solo_.getToggleState()); };

        {
            // The same volume control the mixer shows: a linear gain read in dB.
            ControlSpec vol;
            vol.id = vol.target = "gain";
            vol.label = "Volume";
            vol.kind = "fader";
            vol.unit = "dB";
            vol.min = 0.0f;
            vol.max = 4.0f;
            vol.defaultValue = 0.8f;
            gain_.configure(vol);
        }
        gain_.setFontSize(12.0f);
        gain_.onControlChange = [this](double v) { session().setGain(id_, static_cast<float>(v)); };
        // Held for touch and latch automation recording.
        gain_.onDragStart = [this] { session().touchControl(id_, "gain", true); };
        gain_.onDragEnd = [this] { session().touchControl(id_, "gain", false); };
        addAndMakeVisible(gain_);

        input_.setTooltip("What this track records and hears");
        input_.onChange = [this] { applyInput(); };
        addAndMakeVisible(input_);
        monitor_.addItem("Hear: off", 1);
        monitor_.addItem("Hear: auto", 2);
        monitor_.addItem("Hear: on", 3);
        monitor_.setTooltip("Monitoring. Auto: hear the input while the track is armed");
        monitor_.onChange = [this] {
            session().setMonitor(id_, static_cast<MonitorMode>(monitor_.getSelectedId() - 1));
        };
        addAndMakeVisible(monitor_);

        instrument_.onClick = [this] { owner_.host_.showInstrumentMenu(id_, instrument_); };
        effects_.onClick = [this] { owner_.host_.showDevices(id_); };
        effects_.setTooltip("Show this track's devices: its effects, their knobs, bypass and mix");
        edit_.onClick = [this] { owner_.host_.openEditors(id_); };
        remove_.onClick = [this] {
            const std::string trackId = id_;
            auto* s = &session();
            // Removing deletes this row: do it after the click returns.
            juce::MessageManager::callAsync([s, trackId] { s->removeTrack(trackId); });
        };
        instrument_.setTooltip("Choose the instrument plugin: Signalbox's own, AU, VST3 or CLAP, or a Faust file");
        effects_.setTooltip("Effect plugins on this track: Signalbox's own, AU, VST3 or CLAP, or live-coded Faust files");
        edit_.setTooltip("Open the plugin windows on this track");
        remove_.setTooltip("Remove this track");
        for (auto* b : {&instrument_, &effects_, &edit_, &remove_}) addAndMakeVisible(*b);
    }

    Session& session() { return owner_.host_.session(); }
    const std::string& trackId() const { return id_; }

    void update(const TrackInfo& t, const SessionState& st) {
        info_ = t;
        if (!name_.isBeingEdited()) name_.setText(t.name, juce::dontSendNotification);
        kind_.setText(t.kindName, juce::dontSendNotification);
        kind_.setColour(juce::Label::textColourId, kindColour(t));
        std::vector<std::string> clockIds;
        for (const auto& c : st.clocks) clockIds.push_back(c.id);
        if (clockIds != clocksShown_) {
            clocksShown_ = clockIds;
            clock_.clear(juce::dontSendNotification);
            for (size_t i = 0; i < clockIds.size(); ++i) clock_.addItem(clockIds[i], static_cast<int>(i) + 1);
        }
        for (size_t i = 0; i < clockIds.size(); ++i)
            if (clockIds[i] == t.clock) clock_.setSelectedId(static_cast<int>(i) + 1, juce::dontSendNotification);
        arm_.setToggleState(t.armed, juce::dontSendNotification);
        const bool open = !owner_.locked_;
        for (juce::Component* c : {static_cast<juce::Component*>(&clock_), static_cast<juce::Component*>(&input_),
                                   static_cast<juce::Component*>(&instrument_), static_cast<juce::Component*>(&remove_)})
            c->setEnabled(open);
        name_.setEditable(false, open);
        mute_.setToggleState(t.muted, juce::dontSendNotification);
        solo_.setToggleState(t.solo, juce::dontSendNotification);
        gain_.setControlValue(t.gain);
        monitor_.setSelectedId(static_cast<int>(t.monitor) + 1, juce::dontSendNotification);

        // Input choices depend on the device; rebuild only when they change.
        const int n = owner_.host_.numAudioInputs();
        if (n != inputsShown_ || t.holdsType("midi") != midiShown_) {
            inputsShown_ = n;
            midiShown_ = t.holdsType("midi");
            input_.clear(juce::dontSendNotification);
            input_.addItem("No input", 1);
            if (t.holdsType("midi")) input_.addItem("MIDI: all devices", 2);
            for (int i = 0; i < n; ++i) input_.addItem("In " + juce::String(i + 1), 100 + i);
            for (int i = 0; i + 1 < n; i += 2)
                input_.addItem("In " + juce::String(i + 1) + "+" + juce::String(i + 2), 200 + i);
        }
        int sel = 1;
        if (t.inputLeft >= 0) sel = t.inputRight >= 0 ? 200 + t.inputLeft : 100 + t.inputLeft;
        else if (t.midiInput) sel = 2;
        if (input_.indexOfItemId(sel) < 0) {
            // The device has fewer inputs than this track was set up with.
            input_.addItem("In " + juce::String(t.inputLeft + 1) + " (not on this device)", sel);
            inputsShown_ = -1;  // rebuild next time
        }
        input_.setSelectedId(sel, juce::dontSendNotification);

        if (instrument_.isVisible() != (t.holdsType("midi") && instrumentListed())) resized();
        const auto& inst = t.slots[0];
        instrument_.setButtonText(inst.loading ? "loading..." : inst.loadedName.empty() ? "Instrument" : juce::String(inst.loadedName));
        int fx = 0;
        for (size_t i = 1; i < t.slots.size(); ++i) fx += t.slots[i].spec.empty() ? 0 : 1;
        effects_.setButtonText(fx ? "FX " + juce::String(fx) : "FX");
        bool plugin = false;
        for (const auto& s : t.slots) plugin = plugin || s.spec.kind == "plugin";
        edit_.setEnabled(plugin);
        repaint();
    }

    // The header's area in this row.
    juce::Rectangle<int> headerRect() const {
        return owner_.headerRight_ ? getLocalBounds().removeFromRight(owner_.headerWidth_)
                                   : getLocalBounds().removeFromLeft(owner_.headerWidth_);
    }
    bool inHeader(float x) const { return headerRect().contains(static_cast<int>(x), headerRect().getY()); }
    bool inHeader(int x) const { return inHeader(static_cast<float>(x)); }
    float laneLeftF() const { return static_cast<float>(owner_.laneLeft()); }
    bool onHeightGrip(juce::Point<int> p) const { return inHeader(p.x) && p.y >= getHeight() - 5; }

    juce::Component* element(const std::string& id) {
        if (id == "name") return &name_;
        if (id == "clock") return &clock_;
        if (id == "arm") return &arm_;
        if (id == "mute") return &mute_;
        if (id == "solo") return &solo_;
        if (id == "volume") return &gain_;
        if (id == "input") return &input_;
        if (id == "monitor") return &monitor_;
        if (id == "instrument") return &instrument_;
        if (id == "fx") return &effects_;
        if (id == "edit") return &edit_;
        if (id == "remove") return &remove_;
        if (id == "kind") return &kind_;
        return nullptr;  // "meter" is drawn; unknown ids are left for newer versions
    }

    // Places the controls the layout lists: each in its row, left-aligned
    // ones from the left, right-aligned ones from the right, "fill" ones
    // sharing what is left. A row that doesn't fit the track's height, or a
    // control that doesn't fit its row, is hidden.
    void resized() override {
        static const char* kAll[] = {"name", "clock", "arm", "mute", "solo", "volume", "input",
                                     "monitor", "instrument", "fx", "edit", "remove", "kind"};
        auto area = headerRect();
        // The kind's colour bar on the outer edge (inside the guides of the
        // groups the track sits in), the meter where the layout puts it.
        const int indent = 4 + depth_ * kGuide;
        if (owner_.headerRight_) area.removeFromRight(indent);
        else area.removeFromLeft(indent);
        const auto& els = owner_.trackLayout_.contains("elements") ? owner_.trackLayout_["elements"] : nlohmann::json::array();
        meterLeft_ = false;
        meterShown_ = false;
        for (const auto& e : els)
            if (e.value("id", std::string()) == "meter") {
                meterShown_ = true;
                meterLeft_ = e.value("align", std::string("right")) == "left";
            }
        if (meterShown_) {
            if (meterLeft_) area.removeFromLeft(5);
            else area.removeFromRight(5);
        }
        area = area.reduced(4, 5);
        const auto shown = placeHeader(
            area, getHeight(), els,
            [this](const std::string& id) {
                auto* c = element(id);
                return c && wanted(c) ? c : nullptr;
            },
            [this](juce::Component* c) { return c == &arm_ || c == &mute_ || c == &solo_ || c == &clock_; });
        // Everything else (not listed, not fitting, or in a row the track is too short for) hides.
        for (const char* id : kAll)
            if (auto* c = element(id); c && !shown.count(c)) c->setVisible(false);
    }

    bool instrumentListed() const {
        if (!owner_.trackLayout_.contains("elements")) return false;
        for (const auto& e : owner_.trackLayout_["elements"])
            if (e.value("id", std::string()) == "instrument") return true;
        return false;
    }

    // Controls that only make sense for some tracks.
    bool wanted(juce::Component* c) const {
        if (c == &instrument_) return info_.holdsType("midi");
        return true;
    }

    // Freeze state, over the lane: a progress bar while rendering, then a
    // badge saying the track plays its render (and when that render is stale).
    void paintOverChildren(juce::Graphics& g) override {
        if (!info_.frozen && info_.freezing < 0.0) return;
        const auto lane = getLocalBounds().withTrimmedLeft(owner_.laneLeft()).withWidth(owner_.laneWidth());
        if (info_.frozen) {
            // Frozen: the lane is dimmed a little, like a locked thing.
            g.setColour(T().window.withAlpha(0.25f));
            g.fillRect(lane);
        }
        juce::String text = info_.freezing >= 0.0 ? "Rendering " + juce::String(juce::roundToInt(info_.freezing * 100.0)) + "%"
                            : info_.frozenStale     ? juce::String("Frozen, out of date: freeze again")
                                                    : juce::String("Frozen");
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        const int tw = juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(), text) + 16;
        auto r = juce::Rectangle<int>(lane.getRight() - tw - 8, 4, tw, 16);
        g.setColour(info_.frozenStale ? T().mute : T().accent);
        g.fillRoundedRectangle(r.toFloat(), 8.0f);
        g.setColour(T().textOnAccent);
        g.drawText(text, r, juce::Justification::centred);
        if (info_.freezing >= 0.0) {
            g.setColour(T().accent.withAlpha(0.8f));
            g.fillRect(lane.getX(), getHeight() - 3, juce::roundToInt(lane.getWidth() * info_.freezing), 3);
        }
    }

    void paint(juce::Graphics& g) override {
        const auto& st = owner_.state_;
        const bool selected = owner_.isRowSelected(id_);
        const auto head = headerRect();
        auto headColour = selected ? T().header.brighter(0.08f) : T().header;
        // Armed: the header blushes red, more while recording.
        if (info_.armed) headColour = headColour.interpolatedWith(T().record, st.transport.recording ? 0.22f : 0.12f);
        g.setColour(headColour);
        g.fillRect(head);
        for (size_t i = 0; i < guides_.size(); ++i) {
            g.setColour(T().clockColour(guides_[i]).withAlpha(0.8f));
            const int x = owner_.headerRight_ ? head.getRight() - 3 - static_cast<int>(i) * kGuide
                                              : head.getX() + static_cast<int>(i) * kGuide;
            g.fillRect(x, 0, 3, getHeight());
        }
        const int indent = depth_ * kGuide;
        g.setColour(kindColour(info_));
        g.fillRect(owner_.headerRight_ ? head.getRight() - indent - 4 : head.getX() + indent, 0, 4, getHeight());
        if (info_.armed && info_.inputLeft >= 0) {
            // Armed with an audio input: the meter shows what comes in, coloured by
            // level, so you can set the level before recording.
            const float x = meterLeft_ ? static_cast<float>(head.getX()) + (owner_.headerRight_ ? 2.0f : 6.0f)
                                       : static_cast<float>(head.getRight()) - (owner_.headerRight_ ? 10.0f : 6.0f);
            const float full = static_cast<float>(getHeight() - 8);
            g.setColour(T().meterBack);
            g.fillRect(juce::Rectangle<float>(x, 4.0f, 4.0f, full));
            const float p = info_.inputPeak;
            if (p > 0.0005f) {
                const float db = juce::Decibels::gainToDecibels(p);
                g.setColour(db > -6.0f ? T().meterHigh : db > -18.0f ? T().meterMid : T().meterLow);
                const float hgt = std::min(1.0f, std::sqrt(p)) * full;
                g.fillRect(juce::Rectangle<float>(x, getHeight() - 4.0f - hgt, 4.0f, hgt));
            }
        } else if (meterShown_ && info_.peak > 0.001f) {
            g.setColour(T().meterLow);
            const float h = std::min(1.0f, std::sqrt(info_.peak)) * static_cast<float>(getHeight() - 8);
            const float x = meterLeft_ ? static_cast<float>(head.getX()) + (owner_.headerRight_ ? 2.0f : 6.0f)
                                       : static_cast<float>(head.getRight()) - (owner_.headerRight_ ? 9.0f : 5.0f);
            g.fillRect(juce::Rectangle<float>(x, getHeight() - 4.0f - h, 3.0f, h));
        }
        // The height grip: a faint line along the header's bottom edge.
        g.setColour(T().border.withAlpha(0.6f));
        g.drawHorizontalLine(getHeight() - 2, static_cast<float>(head.getX() + 6), static_cast<float>(head.getRight() - 6));
        // Between the header and the lane.
        g.setColour(T().border);
        g.drawVerticalLine(owner_.headerRight_ ? head.getX() : head.getRight() - 1, 0.0f, static_cast<float>(getHeight()));

        // Lane.
        auto lane = getLocalBounds().withTrimmedLeft(owner_.laneLeft()).withWidth(owner_.laneWidth());
        g.saveState();
        g.reduceClipRegion(lane);
        g.setOrigin(owner_.laneLeft(), 0);
        const int w = lane.getWidth(), h = getHeight();
        g.setColour(rowIndex_ % 2 ? T().panel : T().panelAlt);
        g.fillRect(0, 0, w, h);
        if (info_.armed) {
            g.setColour(T().record.withAlpha(st.transport.recording ? 0.10f : 0.05f));
            g.fillRect(0, 0, w, h);
        }

        // This track's own grid, following its clock's tempo and meter changes.
        if (const ClockInfo* c = findClock(st, info_.clock); c && c->map) {
            const TimeMap& map = *c->map;
            const double q0 = session().quarterAt(info_.clock, owner_.viewStart_);
            const double q1 = session().quarterAt(info_.clock, owner_.xToSeconds(static_cast<float>(w)));
            auto xAt = [&](double q) { return owner_.secondsToX(session().secondsAt(info_.clock, q)); };
            // Beats, when they are far enough apart to see.
            const double beatPx = xAt(q0 + map.meterAt(q0).quartersPerMeterBeat()) - xAt(q0);
            if (beatPx > 10) {
                g.setColour(T().gridBeat);
                bool barLine = false;
                for (double q = map.nextBeat(q0, barLine); q <= q1; q = map.nextBeat(q + 1e-6, barLine))
                    g.drawVerticalLine(static_cast<int>(xAt(q)), 0.0f, static_cast<float>(h));
            }
            const double barPx = xAt(q0 + map.meterAt(q0).quartersPerBar()) - xAt(q0);
            const int barStep = barPx > 30 ? 1 : barPx > 8 ? 4 : 16;
            g.setFont(juce::FontOptions(10.0f));
            for (int bar = std::max(0, map.barAt(q0)); map.barQuarter(bar) <= q1; ++bar) {
                if (bar % barStep) continue;
                const float x = xAt(map.barQuarter(bar));
                g.setColour(T().gridBar);
                g.drawVerticalLine(static_cast<int>(x), 0.0f, static_cast<float>(h));
                g.setColour(T().textDim);
                g.drawText(juce::String(bar + 1), static_cast<int>(x) + 2, h - 13, 40, 12, juce::Justification::left);
            }
            // Where the meter or (free clocks) the tempo changes.
            g.setFont(juce::FontOptions(9.5f));
            for (size_t i = 1; i < map.meters().size(); ++i) {
                const auto& m = map.meters()[i];
                const float x = xAt(map.barQuarter(m.bar));
                if (x < -40 || x > w) continue;
                g.setColour(T().clock4);
                g.drawText(juce::String(m.meter.numerator) + "/" + juce::String(m.meter.denominator), static_cast<int>(x) + 2,
                           h - 26, 40, 12, juce::Justification::left);
            }
            if (c->linkedTo.empty())
                for (size_t i = 1; i < map.tempos().size(); ++i) {
                    const auto& t = map.tempos()[i];
                    const float x = xAt(t.quarter);
                    if (x < -60 || x > w) continue;
                    g.setColour(T().warning);
                    juce::Path tri;
                    tri.addTriangle(x - 4.0f, 0.0f, x + 4.0f, 0.0f, x, 6.0f);
                    g.fillPath(tri);
                    g.drawText((map.tempos()[i - 1].ramp ? "ramp to " : "") + juce::String(t.bpm, 0) + " BPM",
                               static_cast<int>(x) + 6, 1, 100, 12, juce::Justification::left);
                }
        }

        // Signal lanes: each curve drawn across the lane, cues as ticks.
        if (info_.holdsSignal) {
            const auto& lanes = info_.signal.lanes;
            const juce::Colour colours[] = {juce::Colour(0xffffa040), juce::Colour(0xff60d0ff), juce::Colour(0xffa0ff80),
                                            juce::Colour(0xffff70c0)};
            const float top = 16.0f, bottom = static_cast<float>(h) - 4.0f;
            for (size_t li = 0; li < lanes.size(); ++li) {
                const SignalLane& lane = lanes[li];
                g.setColour(colours[li % 4].withAlpha(0.9f));
                if (lane.kind == SignalLaneKind::Curve) {
                    const double range = lane.max - lane.min;
                    juce::Path path;
                    for (int x = 0; x <= w; x += 3) {
                        const double q = session().quarterAt(info_.clock, owner_.xToSeconds(static_cast<float>(x)));
                        const double v = range > 0 ? (lane.valueAt(info_.signal.fold(q)) - lane.min) / range : 0.0;
                        const float y = bottom - static_cast<float>(v) * (bottom - top);
                        if (x == 0) path.startNewSubPath(0.0f, y);
                        else path.lineTo(static_cast<float>(x), y);
                    }
                    g.strokePath(path, juce::PathStrokeType(1.5f));
                } else if (!lane.cues.empty()) {
                    const double q0 = session().quarterAt(info_.clock, owner_.viewStart_);
                    const double q1 = session().quarterAt(info_.clock, owner_.xToSeconds(static_cast<float>(w)));
                    const double loop = info_.signal.loop;
                    const double k0 = loop > 0 ? std::floor(q0 / loop) : 0.0, k1 = loop > 0 ? std::floor(q1 / loop) : 0.0;
                    for (double k = k0; k <= k1 && k - k0 < 2000; k += 1.0)
                        for (const auto& c : lane.cues) {
                            const double q = k * loop + c.quarter;
                            if (q < q0 || q > q1) continue;
                            const float x = owner_.secondsToX(session().secondsAt(info_.clock, q));
                            g.drawVerticalLine(static_cast<int>(x), top, bottom);
                        }
                }
            }
            g.setColour(juce::Colours::white.withAlpha(0.7f));
            g.setFont(juce::FontOptions(11.0f));
            juce::String label = info_.signal.port.empty() ? juce::String("no output port") : "to " + juce::String(info_.signal.port);
            if (!info_.signal.lanes.empty()) label << "  (" << static_cast<int>(info_.signal.lanes.size()) << " lanes)";
            g.drawText(label, 4, 2, w - 8, 12, juce::Justification::right);
        }

        // Clips.
        const int takeLanes = owner_.takeLanesOf(id_);
        if (takeLanes > 1) {
            // Faint lines between take lanes.
            const float lh = static_cast<float>(getHeight() - 18) / static_cast<float>(takeLanes);
            g.setColour(T().gridBeat);
            for (int i = 1; i < takeLanes; ++i) g.drawHorizontalLine(static_cast<int>(3.0f + lh * i) - 1, 0.0f, static_cast<float>(w));
        }
        for (const Clip* cp : drawOrder()) {
            const Clip& c = *cp;
            const auto r = clipBounds(c);
            if (r.getRight() < 0 || r.getX() > w) continue;
            const bool sel = owner_.isSelected(c.id);
            // A muted take stays visible, faded, so it can be chosen in comping.
            const float fade = c.muted ? 0.35f : 1.0f;
            struct Layer {
                juce::Graphics& g;
                bool on;
                ~Layer() {
                    if (on) g.endTransparencyLayer();
                }
            } faded{g, c.muted};
            if (c.muted) g.beginTransparencyLayer(fade);
            // The clip's own colour, then the track's when it has one, else the theme's for what the clip holds.
            g.setColour((c.colour >= 0 ? T().clockColour(c.colour)
                         : info_.colourIndex >= 0 ? T().clockColour(info_.colourIndex)
                                                : c.type == Clip::Type::Midi ? T().clipMidi : T().clipAudio)
                            .withAlpha(0.85f));
            g.fillRoundedRectangle(r, 3.0f);
            g.setColour(sel ? T().selection : juce::Colours::black.withAlpha(0.5f));
            g.drawRoundedRectangle(r, 3.0f, sel ? 2.0f : 1.0f);
            g.setColour(T().clipText.withAlpha(0.9f));
            g.setFont(juce::FontOptions(11.0f));
            // (A linked clip's name starts with a link mark.)
            g.drawText((c.link.empty() ? juce::String() : juce::String::fromUTF8("\xe2\x88\x9e ")) + (c.muted ? c.name + "  (muted)" : juce::String(c.name)) + (c.pattern.empty() ? juce::String() : "  " + juce::String(c.pattern)), r.reduced(4, 1).removeFromTop(13).toNearestInt(),
                       juce::Justification::left, true);
            const auto body = r.reduced(2, 1).withTrimmedTop(14);
            if (c.type == Clip::Type::Midi) {
                int lo = 127, hi = 0;
                for (const auto& n : c.notes) {
                    lo = std::min(lo, n.pitch);
                    hi = std::max(hi, n.pitch);
                }
                const int span = std::max(12, hi - lo + 1);
                std::vector<ClipSet::Event> ev;
                ClipSet::midiEvents(c, ev);
                std::stable_sort(ev.begin(), ev.end(),
                                 [](const ClipSet::Event& a, const ClipSet::Event& b) { return a.quarter < b.quarter; });
                g.setColour(T().clipText.withAlpha(0.8f));
                // Pair each note-on with the next note-off of the same pitch.
                for (size_t i = 0; i < ev.size(); ++i) {
                    if (ev[i].status != 0x90) continue;
                    double off = c.length;
                    for (size_t k = i + 1; k < ev.size(); ++k)
                        if (ev[k].status == 0x80 && ev[k].pitch == ev[i].pitch) {
                            off = ev[k].quarter;
                            break;
                        }
                    const float x0 = owner_.secondsToX(session().secondsAt(info_.clock, c.start + ev[i].quarter));
                    const float x1 = owner_.secondsToX(session().secondsAt(info_.clock, c.start + off));
                    const float y = body.getBottom() - (static_cast<float>(ev[i].pitch - lo) + 1.0f) / span * body.getHeight();
                    g.fillRect(juce::Rectangle<float>(x0, y, std::max(2.0f, x1 - x0), std::max(2.0f, body.getHeight() / span)));
                }
                if (c.loopLength > 0) {
                    // A notch at each loop restart.
                    g.setColour(juce::Colours::black.withAlpha(0.45f));
                    double phase = std::fmod(c.offset, c.loopLength);
                    if (phase < 0) phase += c.loopLength;
                    for (double q = c.loopLength - phase; q < c.length - 1e-9; q += c.loopLength) {
                        const float x = owner_.secondsToX(session().secondsAt(info_.clock, c.start + q));
                        g.drawVerticalLine(static_cast<int>(x), r.getY() + 1, r.getY() + 8);
                        g.drawVerticalLine(static_cast<int>(x), r.getBottom() - 8, r.getBottom() - 1);
                    }
                }
            } else if (c.audio) {
                const auto& pk = owner_.peaksFor(*c.audio);
                const double framesPerPeak = 256.0;
                const double sr = c.audio->sampleRate;
                g.setColour(T().clipText.withAlpha(0.7f));
                const float mid = body.getCentreY();
                size_t envCursor = 0;
                juce::Path envLine;  // the gain envelope, 0 at the bottom, 2 at the top
                for (float x = std::max(0.0f, r.getX()); x < std::min(static_cast<float>(w), r.getRight()); x += 1.0f) {
                    double frame;
                    if (c.stretch) {
                        // Where in the source this moment is, through the clip's offset and loop.
                        double cq = c.offset + session().quarterAt(info_.clock, owner_.xToSeconds(x)) - c.start;
                        if (c.loopLength > 0) cq -= std::floor(cq / c.loopLength) * c.loopLength;
                        frame = c.sourceFrameAt(cq);
                    } else {
                        frame = (owner_.xToSeconds(x) - session().secondsAt(info_.clock, c.start)) * sr +
                                static_cast<double>(c.sourceOffset);
                    }
                    const auto i = static_cast<int64_t>(frame / framesPerPeak);
                    if (i < 0 || i >= static_cast<int64_t>(pk.size())) continue;
                    float env = 1.0f;
                    if (!c.envelope.empty()) {
                        env = envelopeGain(c.envelope, frame / sr, envCursor);
                        const float ey = body.getBottom() - std::min(env, 2.0f) * 0.5f * body.getHeight();
                        if (envLine.isEmpty()) envLine.startNewSubPath(x, ey);
                        else envLine.lineTo(x, ey);
                    }
                    const float a = std::min(1.0f, pk[static_cast<size_t>(i)] * c.gain * env) * body.getHeight() * 0.5f;
                    g.drawVerticalLine(static_cast<int>(x), mid - a, mid + a);
                }
                if (!envLine.isEmpty()) {
                    g.setColour(T().envelope.withAlpha(0.85f));
                    g.strokePath(envLine, juce::PathStrokeType(1.2f));
                }
                // Fades: a line from the corner to where full level starts.
                const double s0 = session().secondsAt(info_.clock, c.start);
                const double len = c.stretch ? session().secondsAt(info_.clock, c.start + c.length) - s0
                                             : static_cast<double>(c.sourceFrames) / sr;
                if (c.stretch) {
                    g.setColour(T().clipText.withAlpha(0.8f));
                    g.setFont(juce::FontOptions(10.0f));
                    g.drawText(juce::String(c.sourceBpm, 1) + " BPM", r.reduced(4, 1).removeFromTop(13).toNearestInt(),
                               juce::Justification::right, true);
                    if (c.loopLength > 0) {
                        g.setColour(juce::Colours::black.withAlpha(0.45f));
                        double phase = std::fmod(c.offset, c.loopLength);
                        if (phase < 0) phase += c.loopLength;
                        for (double q = c.loopLength - phase; q < c.length - 1e-9; q += c.loopLength) {
                            const float lx = owner_.secondsToX(session().secondsAt(info_.clock, c.start + q));
                            g.drawVerticalLine(static_cast<int>(lx), r.getY() + 1, r.getY() + 8);
                            g.drawVerticalLine(static_cast<int>(lx), r.getBottom() - 8, r.getBottom() - 1);
                        }
                    }
                }
                g.setColour(juce::Colours::black.withAlpha(0.6f));
                if (c.fadeIn > 0)
                    g.drawLine(r.getX(), r.getBottom(), owner_.secondsToX(s0 + c.fadeIn), r.getY(), 1.5f);
                if (c.fadeOut > 0)
                    g.drawLine(owner_.secondsToX(s0 + len - c.fadeOut), r.getY(), r.getRight(), r.getBottom(), 1.5f);
                if (c.stretch && !c.warp.empty()) {
                    // Warp markers: a line and a handle at the bottom edge (drag it to move that moment).
                    for (const auto& wp : c.warp) {
                        const double at = wp.quarter - c.offset;
                        if (at < -1e-6 || at > c.length + 1e-6) continue;
                        const float wx = owner_.secondsToX(session().secondsAt(info_.clock, c.start + at));
                        g.setColour(T().envelope.withAlpha(0.45f));
                        g.drawVerticalLine(static_cast<int>(wx), r.getY() + 1.0f, r.getBottom() - 1.0f);
                        juce::Path handle;
                        handle.addTriangle(wx - 4.5f, r.getBottom() - 1.0f, wx + 4.5f, r.getBottom() - 1.0f, wx, r.getBottom() - 9.0f);
                        g.setColour(T().envelope);
                        g.fillPath(handle);
                    }
                    g.setColour(juce::Colours::black.withAlpha(0.6f));
                }
                if (c.crossfade > 0) {
                    // The tail under the next clip: with that clip's fade-in line it draws the X.
                    g.setColour(juce::Colours::white.withAlpha(0.75f));
                    g.drawLine(r.getRight(), r.getY(), owner_.secondsToX(s0 + len + c.crossfade), r.getBottom(), 1.5f);
                    g.setColour(juce::Colours::black.withAlpha(0.6f));
                }
                if (sel) {
                    g.setColour(T().selection);
                    g.fillEllipse(owner_.secondsToX(s0 + c.fadeIn) - 3.0f, r.getY() - 1.0f, 6.0f, 6.0f);
                    g.fillEllipse(owner_.secondsToX(s0 + len - c.fadeOut) - 3.0f, r.getY() - 1.0f, 6.0f, 6.0f);
                }
            }
            if (sel) {
                // Trim handles at both ends.
                g.setColour(T().selection.withAlpha(0.7f));
                g.fillRect(juce::Rectangle<float>(r.getX(), r.getY() + r.getHeight() * 0.3f, 3.0f, r.getHeight() * 0.4f));
                g.fillRect(juce::Rectangle<float>(r.getRight() - 3.0f, r.getY() + r.getHeight() * 0.3f, 3.0f, r.getHeight() * 0.4f));
            }
        }

        // A take being recorded grows here, red, with what it has heard so far.
        if (const LiveTake* lt = owner_.liveTakeFor(id_)) paintLiveTake(g, *lt, w);

        // Slot problems, written where they cannot be missed.
        juce::StringArray notes;
        for (const auto& s : info_.slots) {
            if (!s.error.empty()) notes.add("slot " + juce::String(s.index) + ": " + juce::String(s.error).upToFirstOccurrenceOf("\n", false, false));
            if (s.bypassedForCpu) notes.add(juce::String(s.loadedName) + " BYPASSED: too slow for real time");
        }
        if (!notes.isEmpty()) {
            g.setColour(T().error);
            g.setFont(juce::FontOptions(12.0f));
            g.drawText(notes.joinIntoString("   "), 6, 2, w - 12, 14, juce::Justification::right);
        }

        // Markers, faintly, so sections line up across tracks.
        for (const auto& m : session().markers()) {
            const float x = owner_.secondsToX(m.seconds);
            if (x < 0 || x > w) continue;
            g.setColour((m.colour >= 0 ? T().clockColour(m.colour) : T().accent).withAlpha(0.35f));
            g.drawVerticalLine(static_cast<int>(x), 0.0f, static_cast<float>(h));
        }
        if (owner_.selEnd_ > owner_.selStart_ && owner_.inRange(id_)) {
            const float a = owner_.secondsToX(owner_.selStart_), b = owner_.secondsToX(owner_.selEnd_);
            g.setColour(T().selection.withAlpha(0.14f));
            g.fillRect(juce::Rectangle<float>(a, 0, b - a, static_cast<float>(h)));
        }
        owner_.paintPlayhead(g, static_cast<float>(h));
        g.restoreState();
        g.setColour(juce::Colours::black.withAlpha(0.4f));
        g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));
    }

    void mouseDown(const juce::MouseEvent& e) override {
        dragClip_.clear();
        resizing_ = false;
        headerDown_ = false;
        handled_ = false;
        if (e.eventComponent == &name_) {
            if (!e.mods.isPopupMenu()) {
                owner_.selectRow(id_, e.mods);
                headerDown_ = true;
            }
            return;
        }
        if (inHeader(e.x)) {
            // Cmd- or Shift-click adds the track to the selection (Cmd-G groups it).
            if (e.mods.isPopupMenu() && owner_.isRowSelected(id_)) owner_.selectedTrack_ = id_;
            else owner_.selectRow(id_, e.mods.isPopupMenu() ? juce::ModifierKeys() : e.mods);
            if (e.mods.isPopupMenu() && e.eventComponent == this) {
                owner_.headerMenu(id_).showMenuAsync(juce::PopupMenu::Options().withMousePosition());
            } else if (onHeightGrip(e.getPosition()) && !owner_.locked_) {
                resizing_ = true;
                startHeight_ = getHeight();
            } else {
                headerDown_ = e.eventComponent == this;  // dragging the header moves the track
            }
            owner_.repaint();
            return;
        }
        owner_.selectRow(id_, {});
        const auto p = e.position.translated(-laneLeftF(), 0);
        const auto order = drawOrder();
        for (auto it = order.rbegin(); it != order.rend(); ++it) {
            const Clip& clip = **it;
            const auto r = clipBounds(clip);
            if (!r.expanded(3.0f, 0.0f).contains(p)) continue;
            if (owner_.splitTool_ && !owner_.locked_ && !e.mods.isPopupMenu()) {
                // The split tool: cut here, and every other selected clip with it.
                const double at = owner_.snapSeconds(owner_.xToSeconds(p.x), e.mods.isAltDown());
                std::vector<Session::ClipRef> cut{{id_, clip.id}};
                if (owner_.isSelected(clip.id)) cut = owner_.selectedClipRefs();
                session().splitClipsAt(cut, {at});
                handled_ = true;
                owner_.repaint();
                return;
            }
            if (e.mods.isShiftDown() && !e.mods.isPopupMenu()) {
                owner_.toggleSelected(clip.id);
                handled_ = true;
                owner_.repaint();
                return;
            }
            if (!owner_.isSelected(clip.id)) owner_.selectOnly(clip.id);
            else owner_.selectedClip_ = clip.id;  // the clicked one leads; the rest stay selected
            // A click chooses the clip over the time selection (Cmd-L now loops this clip); a right-click
            // keeps it, for the menu's items that use it (crop, comp a range).
            if (!e.mods.isPopupMenu()) owner_.clearTimeSelection();
            if (owner_.locked_) {  // show-safe: select only
                owner_.repaint();
                return;
            }
            if (e.mods.isPopupMenu()) {
                clipMenu(clip, warpAt(clip, r, p), owner_.snapQuarter(info_.clock, session().quarterAt(info_.clock, owner_.xToSeconds(p.x)), e.mods.isAltDown()));
                return;
            }
            dragClip_ = clip.id;
            dragStartQuarter_ = clip.start;
            dragEndQuarter_ = clipEndQuarter(session(), info_.clock, clip);
            dragGrabQuarter_ = session().quarterAt(info_.clock, owner_.xToSeconds(p.x));
            dragFadeIn_ = clip.fadeIn;
            dragFadeOut_ = clip.fadeOut;
            dragMode_ = hitMode(clip, r, p);
            dragWarp_ = dragMode_ == DragMode::Warp ? warpAt(clip, r, p) : -1;
            dragging_ = false;
            owner_.repaint();
            return;
        }
        owner_.selectOnly({});
        if (e.mods.isPopupMenu()) {
            // An empty spot: what can happen at this moment on this track. A time selection stays.
            owner_.repaint();
            owner_.timelineMenu(std::max(0.0, owner_.xToSeconds(p.x)), e.mods.isAltDown(), id_);
            return;
        }
        selDown_ = owner_.xToSeconds(p.x);
        owner_.repaint();
    }

    void mouseMove(const juce::MouseEvent& e) override {
        if (e.eventComponent != this) return;
        auto cur = juce::MouseCursor::NormalCursor;
        if (onHeightGrip(e.getPosition()) && !owner_.locked_) cur = juce::MouseCursor::UpDownResizeCursor;
        if (!inHeader(e.x) && !owner_.locked_) {
            const auto p = e.position.translated(-laneLeftF(), 0);
            const auto order = drawOrder();
            for (auto it = order.rbegin(); it != order.rend(); ++it) {
                const auto r = clipBounds(**it);
                if (!r.expanded(3.0f, 0.0f).contains(p)) continue;
                const auto m = hitMode(**it, r, p);
                if (owner_.splitTool_) {
                    cur = juce::MouseCursor::IBeamCursor;
                    break;
                }
                cur = m == DragMode::TrimStart || m == DragMode::TrimEnd || m == DragMode::Warp ? juce::MouseCursor::LeftRightResizeCursor
                         : m == DragMode::FadeIn || m == DragMode::FadeOut  ? juce::MouseCursor::PointingHandCursor
                                                                             : juce::MouseCursor::DraggingHandCursor;
                break;
            }
        }
        setMouseCursor(cur);
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (resizing_) {
            // Live while dragging; kept in the project when the drag ends.
            owner_.heights_[id_] = juce::jlimit(kMinRowHeight, kMaxRowHeight, startHeight_ + e.getDistanceFromDragStartY());
            owner_.resized();
            return;
        }
        if (e.getDistanceFromDragStart() < 3) return;
        if (headerDown_) {
            if (!owner_.locked_ && e.getDistanceFromDragStart() > 4)
                owner_.rowDragMove(id_, false, owner_.rowsY(e));
            return;
        }
        if (dragClip_.empty()) {
            // Dragging over empty lane: a time selection (Cmd-L loops it).
            if (inHeader(e.mouseDownPosition.x) || e.mods.isPopupMenu()) return;
            const bool free = e.mods.isAltDown();
            const int top = getY() + static_cast<int>(e.mouseDownPosition.y), bottom = getY() + static_cast<int>(e.position.y);
            owner_.setTimeSelection(owner_.snapSeconds(std::max(0.0, selDown_), free),
                                    owner_.snapSeconds(std::max(0.0, owner_.xToSeconds(e.position.x - laneLeftF())), free),
                                    owner_.tracksBetween(top, bottom));
            return;
        }
        if (!dragging_) {
            dragging_ = true;
            // One undo step for the whole drag, however long it takes.
            session().beginEdit(dragMode_ == DragMode::Warp ? "Warp" : dragMode_ == DragMode::Move ? "Move clip" : dragMode_ == DragMode::TrimStart || dragMode_ == DragMode::TrimEnd ? "Trim clip" : "Clip fades");
        }
        const float x = e.position.x - laneLeftF();
        const double q = session().quarterAt(info_.clock, owner_.xToSeconds(x));
        const double delta = q - dragGrabQuarter_;
        // Hold Alt to move freely; the toolbar's snap button turns it off.
        auto snap = [&](double v) { return owner_.snapQuarter(info_.clock, v, e.mods.isAltDown()); };
        switch (dragMode_) {
            case DragMode::Move:
                session().moveClip(id_, dragClip_, std::max(0.0, snap(dragStartQuarter_ + delta)), false);
                break;
            case DragMode::TrimStart:
                session().trimClip(id_, dragClip_, std::clamp(snap(dragStartQuarter_ + delta), 0.0, dragEndQuarter_ - 1.0 / 16.0),
                                   dragEndQuarter_);
                break;
            case DragMode::TrimEnd:
                session().trimClip(id_, dragClip_, dragStartQuarter_,
                                   std::max(dragStartQuarter_ + 1.0 / 16.0, snap(dragEndQuarter_ + delta)));
                break;
            case DragMode::Warp: {
                // The marker's moment goes where the pointer is; it cannot pass its neighbours.
                for (const auto& c : info_.clips) {
                    if (c.id != dragClip_ || dragWarp_ < 0 || dragWarp_ >= static_cast<int>(c.warp.size())) continue;
                    auto points = c.warp;
                    const auto i = static_cast<size_t>(dragWarp_);
                    double cq = snap(q) - c.start + c.offset;
                    if (i > 0) cq = std::max(cq, points[i - 1].quarter + 0.02);
                    if (i + 1 < points.size()) cq = std::min(cq, points[i + 1].quarter - 0.02);
                    points[i].quarter = cq;
                    std::string error;
                    session().setClipWarp(id_, dragClip_, std::move(points), error);  // refused when the stretch would be extreme
                }
                break;
            }
            case DragMode::FadeIn:
            case DragMode::FadeOut: {
                const double ds = owner_.xToSeconds(x) - owner_.xToSeconds(e.mouseDownPosition.x - laneLeftF());
                if (dragMode_ == DragMode::FadeIn) session().setClipFades(id_, dragClip_, std::max(0.0, dragFadeIn_ + ds), dragFadeOut_);
                else session().setClipFades(id_, dragClip_, dragFadeIn_, std::max(0.0, dragFadeOut_ - ds));
                break;
            }
        }
    }

    void mouseUp(const juce::MouseEvent& e) override {
        if (resizing_) {
            resizing_ = false;
            owner_.saveHeights();
            return;
        }
        if (owner_.rowDragging()) {
            headerDown_ = false;
            owner_.rowDragEnd(owner_.rowsY(e));
            return;
        }
        if (e.eventComponent == &name_) return;
        if (!inHeader(e.x) && dragClip_.empty() && !handled_ && !e.mods.isPopupMenu() && e.getDistanceFromDragStart() < 3 &&
            e.getNumberOfClicks() == 1) {
            owner_.clearTimeSelection();
            session().locateSeconds(owner_.snapSeconds(std::max(0.0, owner_.xToSeconds(e.position.x - laneLeftF())), e.mods.isAltDown()));
        }
        if (dragging_ && dragMode_ == DragMode::Move && session().automationFollowsClips()) {
            // The automation under the clip goes along once, where it was dropped.
            for (const auto& t : session().state().tracks)
                for (const auto& c : t.id == id_ ? t.clips : std::vector<Clip>{})
                    if (c.id == dragClip_ && std::abs(c.start - dragStartQuarter_) > 1e-9)
                    session().shiftAutomation(id_, dragStartQuarter_, dragEndQuarter_, c.start - dragStartQuarter_, false);
        }
        if (dragging_) session().endEdit();
        dragging_ = false;
        dragClip_.clear();
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override {
        // The header: the track's detail view (its device chain) opens below.
        if (inHeader(e.x)) {
            if (!onHeightGrip(e.getPosition())) owner_.host_.showDevices(id_);
            return;
        }
        if (owner_.locked_) return;
        if (!owner_.selectedClip_.empty()) {
            for (const auto& c : info_.clips)
                if (c.id == owner_.selectedClip_) {
                    if (c.type == Clip::Type::Midi) owner_.host_.openPianoRoll(id_, c.id);
                    else owner_.host_.openAudioEditor(id_, c.id);
                }
            return;
        }
        if (!info_.holdsType("midi")) {
            owner_.host_.showDevices(id_);  // an empty spot on an audio lane: the detail view
            return;
        }
        // Double-click an empty spot on a MIDI track: a one-bar clip there.
        const ClockInfo* c = findClock(owner_.state_, info_.clock);
        if (!c || !c->map) return;
        const double q = session().quarterAt(info_.clock, owner_.xToSeconds(e.position.x - laneLeftF()));
        const double start = c->map->barStartAtOrBefore(q);
        owner_.selectedClip_ = session().addMidiClip(id_, std::max(0.0, start), c->map->nextBarAtOrAfter(start + 1e-6) - start);
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
        if (!owner_.timelineWheel(e, w, e.position.x - laneLeftF(), false))
            Component::mouseWheelMove(e, w);  // vertical: let the viewport scroll
    }
    void mouseMagnify(const juce::MouseEvent& e, float scale) override { owner_.zoom(scale, e.position.x - laneLeftF()); }

    int rowIndex_ = 0;
    // How deep in groups the track sits, and those groups' colours, outermost first.
    void setPlace(int depth, std::vector<int> guides) {
        if (depth == depth_ && guides == guides_) return;
        depth_ = depth;
        guides_ = std::move(guides);
        resized();
        repaint();
    }
    static constexpr int kGuide = 6;

private:
    int depth_ = 0;
    std::vector<int> guides_;
    double selDown_ = 0.0;
    bool handled_ = false;  // the click split or (de)selected a clip: it doesn't move the playhead
    // A take being recorded: a red clip from where recording started to the
    // playhead, with the waveform or notes heard so far, like other DAWs.
    void paintLiveTake(juce::Graphics& g, const LiveTake& lt, int w) {
        const auto& t = T();
        const float x0 = owner_.secondsToX(lt.startSeconds);
        const float x1 = owner_.secondsToX(std::max(lt.endSeconds, lt.startSeconds));
        float top = 3.0f, height = static_cast<float>(getHeight() - 18);
        if (const int lanes = owner_.takeLanesOf(id_); lanes > 1) {
            // Takes on lanes: the new one shows on the last lane.
            const float lh = height / static_cast<float>(lanes);
            top = 3.0f + lh * static_cast<float>(lanes - 1);
            height = std::max(6.0f, lh - 2.0f);
        }
        const juce::Rectangle<float> r(x0, top, std::max(3.0f, x1 - x0), height);
        if (r.getRight() < 0 || r.getX() > static_cast<float>(w)) return;
        g.setColour(t.record.withAlpha(0.3f));
        g.fillRoundedRectangle(r, 3.0f);
        auto title = r.withHeight(std::min(14.0f, height));
        g.setColour(t.record.withAlpha(0.9f));
        g.fillRoundedRectangle(title, 3.0f);
        g.setColour(t.record);
        g.drawRoundedRectangle(r, 3.0f, 1.5f);
        if (r.getWidth() > 24) {
            juce::String label = "REC";
            if (lt.pass > 1) label << "  pass " << lt.pass;
            g.setColour(juce::Colours::white);
            g.setFont(t.font(t.smallFontSize, true));
            g.drawText(label, title.reduced(4, 0).toNearestInt(), juce::Justification::left, true);
        }
        const auto body = r.reduced(2, 1).withTrimmedTop(14);
        if (body.getHeight() < 4) return;
        g.setColour(juce::Colours::white.withAlpha(0.85f));
        if (lt.audio && !lt.peaks.empty() && lt.peakSeconds > 0) {
            const float mid = body.getCentreY();
            const auto n = static_cast<int64_t>(lt.peaks.size());
            for (float x = std::max(0.0f, r.getX()); x < std::min(static_cast<float>(w), r.getRight()); x += 1.0f) {
                // Every peak under this pixel, so nothing is skipped when zoomed out.
                const auto i0 = static_cast<int64_t>((owner_.xToSeconds(x) - lt.startSeconds) / lt.peakSeconds);
                const auto i1 = static_cast<int64_t>((owner_.xToSeconds(x + 1.0f) - lt.startSeconds) / lt.peakSeconds);
                float v = 0.0f;
                for (int64_t i = std::max<int64_t>(0, i0); i <= std::min(i1, n - 1); ++i) v = std::max(v, lt.peaks[static_cast<size_t>(i)]);
                const float a = std::min(1.0f, v) * body.getHeight() * 0.5f;
                if (a > 0.25f) g.drawVerticalLine(static_cast<int>(x), mid - a, mid + a);
            }
        }
        if (!lt.notes.empty()) {
            int lo = 127, hi = 0;
            for (const auto& n : lt.notes) {
                lo = std::min(lo, n.pitch);
                hi = std::max(hi, n.pitch);
            }
            const int span = std::max(12, hi - lo + 1);
            const float nh = std::max(2.0f, body.getHeight() / static_cast<float>(span));
            for (const auto& n : lt.notes) {
                const float a = owner_.secondsToX(n.start);
                const float b = owner_.secondsToX(n.end < 0 ? lt.endSeconds : n.end);
                const float y = body.getBottom() - (static_cast<float>(n.pitch - lo) + 1.0f) / static_cast<float>(span) * body.getHeight();
                g.fillRect(juce::Rectangle<float>(a, y, std::max(2.0f, b - a), nh));
            }
        }
    }

    juce::Rectangle<float> clipBounds(const Clip& c) {
        const float x0 = owner_.secondsToX(session().secondsAt(info_.clock, c.start));
        const float x1 = owner_.secondsToX(session().secondsAt(info_.clock, clipEndQuarter(session(), info_.clock, c)));
        const float h = static_cast<float>(getHeight() - 18);
        const int lanes = owner_.takeLanesOf(id_);
        if (lanes > 1) {
            // Takes on lanes: lane 0 at the top, newer takes below.
            const float lh = h / static_cast<float>(lanes);
            return {x0, 3.0f + lh * static_cast<float>(std::min(c.lane, lanes - 1)), std::max(4.0f, x1 - x0),
                    std::max(6.0f, lh - 2.0f)};
        }
        return {x0, 3.0f, std::max(4.0f, x1 - x0), h};
    }

    // Clips in the order they are drawn: muted takes first, so what plays
    // sits on top when the takes share one lane. Hit tests walk it backwards.
    std::vector<const Clip*> drawOrder() const {
        std::vector<const Clip*> v;
        for (const auto& c : info_.clips) v.push_back(&c);
        std::stable_sort(v.begin(), v.end(), [](const Clip* a, const Clip* b) { return a->muted && !b->muted; });
        return v;
    }

    enum class DragMode { Move, TrimStart, TrimEnd, FadeIn, FadeOut, Warp };

    // The warp marker whose handle (at the clip's bottom edge) is under `p`, or -1.
    int warpAt(const Clip& c, const juce::Rectangle<float>& r, juce::Point<float> p) const {
        if (!c.stretch || c.warp.empty() || p.y < r.getBottom() - 11.0f) return -1;
        for (size_t i = 0; i < c.warp.size(); ++i) {
            const double T = c.warp[i].quarter - c.offset;
            if (T < -1e-6 || T > c.length + 1e-6) continue;
            const float x = owner_.secondsToX(owner_.host_.session().secondsAt(info_.clock, c.start + T));
            if (std::abs(p.x - x) < 6.0f) return static_cast<int>(i);
        }
        return -1;
    }


    DragMode hitMode(const Clip& c, const juce::Rectangle<float>& r, juce::Point<float> p) const {
        const float edge = std::min(8.0f, r.getWidth() / 4.0f);
        if (warpAt(c, r, p) >= 0) return DragMode::Warp;
        if (c.type == Clip::Type::Audio && c.audio && p.y < r.getY() + 10.0f) {
            // Top corners and the fade handles set fades.
            const double s0 = owner_.host_.session().secondsAt(info_.clock, c.start);
            const double len = c.stretch ? owner_.host_.session().secondsAt(info_.clock, c.start + c.length) - s0
                                         : static_cast<double>(c.sourceFrames) / c.audio->sampleRate;
            const float fi = owner_.secondsToX(s0 + c.fadeIn), fo = owner_.secondsToX(s0 + len - c.fadeOut);
            if (std::abs(p.x - fi) < 6.0f || p.x < r.getX() + edge * 1.5f) return DragMode::FadeIn;
            if (std::abs(p.x - fo) < 6.0f || p.x > r.getRight() - edge * 1.5f) return DragMode::FadeOut;
        }
        if (p.x < r.getX() + edge) return DragMode::TrimStart;
        if (p.x > r.getRight() - edge) return DragMode::TrimEnd;
        return DragMode::Move;
    }

    // Asks what tempo the audio was played at, so it follows the track's.
    void askSourceTempo(const Clip& clip) {
        auto* w = new juce::AlertWindow("Source tempo",
                                        "The tempo this audio was played at. It then plays in time with the track's clock.",
                                        juce::MessageBoxIconType::NoIcon);
        w->addTextEditor("bpm", juce::String(clip.sourceBpm, 2), "BPM");
        w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
        w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        juce::Component::SafePointer<TrackRow> safe(this);
        const std::string clipId = clip.id;
        w->enterModalState(true, juce::ModalCallbackFunction::create([safe, w, clipId](int result) {
            const double bpm = w->getTextEditorContents("bpm").getDoubleValue();
            if (safe && result == 1 && bpm > 10 && bpm < 999) safe->session().setClipStretch(safe->id_, clipId, true, bpm);
        }), true);
    }


    // Asks for a clip's name.
    void askClipName(const Clip& clip) {
        auto* w = new juce::AlertWindow("Rename clip", {}, juce::MessageBoxIconType::NoIcon);
        w->addTextEditor("name", juce::String(clip.name));
        w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
        w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        juce::Component::SafePointer<TrackRow> safe(this);
        const std::string clipId = clip.id;
        w->enterModalState(true, juce::ModalCallbackFunction::create([safe, w, clipId](int result) {
            const juce::String name = w->getTextEditorContents("name").trim();
            if (safe && result == 1) safe->session().renameClip(safe->id_, clipId, name.toStdString());
        }), true);
        if (auto* editor = w->getTextEditor("name")) {
            editor->grabKeyboardFocus();
            editor->selectAll();
        }
    }

    // `clickQuarter` is where it was right-clicked (snapped), for "Split here".
    // The first marker later than a place, in seconds, or 0 when there is none.
    double nextMarkerAfter(double seconds) {
        double found = 0.0;
        for (const auto& m : session().markers())
            if (m.seconds > seconds + 1e-6 && (found <= 0.0 || m.seconds < found)) found = m.seconds;
        return found;
    }

    void clipMenu(const Clip& c, int warpMarker = -1, double clickQuarter = -1.0) {
        juce::PopupMenu m;
        const double playQ = session().quarterAt(info_.clock, owner_.state_.transport.positionSeconds);
        const double end = clipEndQuarter(session(), info_.clock, c);
        m.addItem(12, "Copy");
        m.addItem(13, "Split here", clickQuarter > c.start + 1e-6 && clickQuarter < end - 1e-6);
        m.addItem(3, "Split at playhead", playQ > c.start && playQ < end);
        {
            // Into pieces on the grid (ids 17 bars, 18 quarters, 19 eighths).
            juce::PopupMenu slice;
            slice.addItem(17, "At every bar");
            slice.addItem(18, "At every quarter note");
            slice.addItem(19, "At every eighth note");
            // Id 35: at the song's markers that fall inside the clip.
            bool markerInside = false;
            for (const auto& mk : session().markers()) {
                const double q = session().quarterAt(info_.clock, mk.seconds);
                if (q > c.start + 1.0 / 64.0 && q < end - 1.0 / 64.0) markerInside = true;
            }
            slice.addSeparator();
            slice.addItem(35, "At the markers", markerInside);
            m.addSubMenu("Slice", slice);
        }
        m.addItem(30, "Join selected clips", owner_.canJoin());
        {
            // The selected clips of this track in another order, over the stretch they occupy (ids 33, 34).
            int onThisTrack = 0;
            for (const auto& r : owner_.selectedClipRefs()) onThisTrack += r.track == id_ ? 1 : 0;
            juce::PopupMenu order;
            order.addItem(33, "Reverse their order");
            order.addItem(34, "Shuffle");
            m.addSubMenu("Rearrange selected clips", order, onThisTrack >= 2 && owner_.isSelected(c.id));
        }

        m.addItem(4, "Duplicate after");
        {
            // Ids 90..94: that many copies, one after another.
            juce::PopupMenu repeat;
            const int counts[] = {2, 3, 4, 8, 16};
            for (int i = 0; i < 5; ++i) repeat.addItem(90 + i, juce::String(counts[i]) + " more times");
            // Ids 95, 96: as many as it takes to reach a place.
            repeat.addSeparator();
            const double selEndQ = session().quarterAt(info_.clock, owner_.selEnd_);
            repeat.addItem(95, "To fill the time selection", owner_.hasTimeSelection() && selEndQ > end + 1.0 / 64.0);
            repeat.addItem(96, "To the end of the song");
            // Id 97: up to the first marker after the clip, which fills the rest of a section.
            repeat.addItem(97, "To the next marker", nextMarkerAfter(session().secondsAt(info_.clock, end)) > 0.0);
            m.addSubMenu("Repeat", repeat);
        }
        m.addItem(14, "Rename...");
        {
            // Only with a time selection that cuts into this clip.
            const double a = session().quarterAt(info_.clock, owner_.selStart_), b = session().quarterAt(info_.clock, owner_.selEnd_);
            const bool crops = owner_.selEnd_ > owner_.selStart_ && std::min(end, b) - std::max(c.start, a) > 1.0 / 64.0 && (a > c.start + 1e-9 || b < end - 1e-9);
            if (crops) m.addItem(15, "Crop to the time selection");
        }
        if (c.type == Clip::Type::Midi) {
            m.addItem(5, c.loopLength > 0 ? "Stop looping" : "Loop its first bar");
            m.addItem(6, "Edit notes...");
            m.addItem(23, "Write its chords to the chord lane");
            m.addItem(24, "Set the key from its notes");
            m.addItem(36, "Put each pitch on a track of its own");
            {
                // The part split over this track and a copy of it, trading phrases (ids 1380..1382).
                juce::PopupMenu trade;
                trade.addItem(1380, "Trading bar for bar");
                trade.addItem(1381, "Trading two bars each");
                trade.addItem(1382, "Trading four bars each");
                m.addSubMenu("Split into a call and an answer", trade);
            }
            m.addItem(37, "Copy its rhythm");
            m.addItem(38, "Play in the copied rhythm",
                      !owner_.rhythmClip_.empty() && !(owner_.rhythmTrack_ == info_.id && owner_.rhythmClip_ == c.id));
            // On a drum track: another stock beat in this clip's place (ids 1400 and up, in kStarterBeats order).
            if (!owner_.host_.session().transposesWithSong(info_.id)) {
                juce::PopupMenu beats;
                bool fills = false;
                int id = 1400;
                // A beat counted another way than the clip's bar (one in four under 6/8) is greyed out.
                Meter beatMeter;
                if (const ClockInfo* ci = findClock(owner_.state_, info_.clock); ci && ci->map) beatMeter = ci->map->meterAt(c.start);
                for (const auto& beat : kStarterBeats) {
                    if (beat.fill && !fills) beats.addSeparator();
                    fills = fills || beat.fill;
                    beats.addItem(id++, beat.name, beatFitsMeter(beat, beatMeter.numerator, beatMeter.denominator),
                                  beatWithoutFill(c.pattern) == beat.pattern);
                }
                m.addSubMenu("Change the beat to", beats, !owner_.locked_);
                // A fill in every 2nd, 4th or 8th bar of a clip written as a pattern (ids 1500 + 10 per length + the fill; 1499 takes it out).
                if (!c.pattern.empty()) {
                    const std::string plain = beatWithoutFill(c.pattern);
                    // The fill written for the clip's meter: a waltz gets one of three beats.
                    Meter fillMeter;
                    if (const ClockInfo* ci = findClock(owner_.state_, info_.clock); ci && ci->map) fillMeter = ci->map->meterAt(c.start);
                    juce::PopupMenu every;
                    const int lengths[] = {2, 4, 8};
                    for (int e = 0; e < 3; ++e) {
                        juce::PopupMenu which;
                        int f = 0;
                        for (const auto& beat : kStarterBeats) {
                            if (!beat.fill) continue;
                            const juce::String name = juce::String(beat.name).fromFirstOccurrenceOf("Fill: ", false, false);
                            which.addItem(1500 + e * 10 + f, name.substring(0, 1).toUpperCase() + name.substring(1), true,
                                          c.pattern == beatWithFill(plain, fillForMeter(f, fillMeter.numerator, fillMeter.denominator), lengths[e]));
                            ++f;
                        }
                        every.addSubMenu(juce::String(lengths[e]) + " bars", which);
                    }
                    every.addSeparator();
                    every.addItem(1499, "No fills", plain != c.pattern);
                    m.addSubMenu("A fill every", every, !owner_.locked_);
                }
            }
        }
        {
            // Linked clips share their content: notes for MIDI clips, gain and gain envelope for audio clips of one file.
            int selectedAlike = 0;
            for (const auto& r : owner_.selectedClipRefs())
                for (const auto& t : owner_.state_.tracks)
                    if (t.id == r.track)
                        for (const auto& o : t.clips)
                            selectedAlike += o.id == r.clip && o.type == c.type && (c.type == Clip::Type::Midi || o.file == c.file) ? 1 : 0;
            m.addItem(60, "Duplicate after, linked");
            m.addItem(61, "Link selected clips", selectedAlike >= 2);
            m.addItem(62, "Unlink", !c.link.empty());
            m.addItem(63, "Select every linked clip", !c.link.empty());
        }
        if (c.type != Clip::Type::Midi) {
            m.addItem(11, "Edit audio...");
            {
                // Ids 200..203: one gain so the clip peaks at that level.
                juce::PopupMenu norm;
                const char* levels[] = {"0 dBFS", "-1 dBFS", "-3 dBFS", "-6 dBFS"};
                for (int i = 0; i < 4; ++i) norm.addItem(200 + i, levels[i]);
                m.addSubMenu("Normalize to", norm);
            }
            {
                // Ids 25..29: the song's tempo from this clip's length.
                juce::PopupMenu tempo;
                const int counts[] = {1, 2, 4, 8, 16};
                for (int i = 0; i < 5; ++i) tempo.addItem(25 + i, juce::String(counts[i]) + (counts[i] == 1 ? " bar" : " bars"));
                m.addSubMenu("Set the tempo so this clip is", tempo);
            }
            m.addItem(9, "Follow the track's tempo", true, c.stretch);
            m.addItem(10, "Source tempo...", c.stretch);
            if (c.stretch) m.addItem(5, c.loopLength > 0 ? "Stop looping" : "Loop its first bar");
            m.addItem(7, "Remove fades", c.fadeIn > 0 || c.fadeOut > 0);
            m.addItem(8, "Short fades (10 ms)");
            juce::PopupMenu cross;
            const double lengths[] = {0.005, 0.02, 0.05, 0.1, 0.25, 0.5};
            for (int i = 0; i < 6; ++i)
                cross.addItem(40 + i, juce::String(juce::roundToInt(lengths[i] * 1000.0)) + " ms", true,
                              std::fabs(c.crossfade - lengths[i]) < 1e-4);
            cross.addSeparator();
            cross.addItem(39, "None", c.crossfade > 0);
            m.addSubMenu("Crossfade into the next clip", cross, !c.stretch);
            juce::PopupMenu warp;
            warp.addItem(50, "Marker at the playhead", playQ > c.start && playQ < end);
            warp.addItem(51, "Markers on the hits", c.loopLength <= 0);
            warp.addItem(52, "Quantize the hits to the grid", c.loopLength <= 0);
            warp.addSeparator();
            warp.addItem(53, "Remove this marker", warpMarker >= 0);
            warp.addItem(54, "Remove all markers", !c.warp.empty());
            m.addSubMenu("Warp", warp);
        }
        // Takes: mute, lanes and comping.
        m.addSeparator();
        m.addItem(20, c.muted ? "Unmute clip" : "Mute clip");
        const bool sel = owner_.selEnd_ > owner_.selStart_;
        double compA = 0.0, compB = 0.0;
        if (sel) {
            compA = std::max(c.start, session().quarterAt(info_.clock, owner_.selStart_));
            compB = std::min(end, session().quarterAt(info_.clock, owner_.selEnd_));
        }
        const bool compRange = sel && compB > compA;
        m.addItem(21, compRange ? "Use this take for the selected range" : "Use this whole take");
        int maxLane = 0;
        for (const auto& o : info_.clips) maxLane = std::max(maxLane, o.lane);
        juce::PopupMenu lanes;
        for (int l = 0; l <= std::min(maxLane + 1, Session::kMaxLanes - 1) && l < 16; ++l)
            lanes.addItem(100 + l, "Lane " + juce::String(l + 1), l != c.lane, l == c.lane);
        m.addSubMenu("Move to lane", lanes);
        m.addItem(22, "Show takes on lanes", true, owner_.takesShown_.count(id_) > 0);
        {
            // The clip's own colour (ids 80 the track's, 81..86 the theme's six); goes to every selected clip when this one is selected.
            juce::PopupMenu colours;
            colours.addItem(80, "The track's", true, c.colour < 0);
            for (int k = 0; k < 6; ++k)
                colours.addItem(juce::PopupMenu::Item("Colour " + juce::String(k + 1)).setID(81 + k).setColour(T().clockColour(k)).setTicked(c.colour == k));
            colours.addSeparator();
            colours.addItem(87, "Select every clip of this colour");
            m.addSubMenu("Colour", colours);
        }
        m.addItem(16, "Loop playback over this clip");
        m.addSeparator();
        m.addItem(31, "Bounce to a new track");
        m.addItem(32, "Bounce in place on this track");
        if (c.type == Clip::Type::Audio) {
            juce::PopupMenu toMidi;
            // Ids 70..75: even is melody, odd is drums; each pair a sensitivity (normal, high, low). 76: melody with bends.
            toMidi.addItem(70, "Melody (one note at a time)");
            toMidi.addItem(72, "Melody, quiet notes too");
            toMidi.addItem(74, "Melody, clear notes only");
            toMidi.addItem(76, "Melody with pitch bends (vibrato, scoops)");
            toMidi.addSeparator();
            toMidi.addItem(71, "Drums");
            toMidi.addItem(73, "Drums, soft hits too");
            toMidi.addItem(75, "Drums, loud hits only");
            m.addSubMenu("Convert to MIDI on a new track", toMidi);
        }
        m.addSeparator();
        m.addItem(1, "Delete clip");
        if (c.type == Clip::Type::Audio) m.addItem(2, "File: " + juce::String(c.file), false);
        juce::Component::SafePointer<TrackRow> safe(this);
        const Clip clip = c;
        m.showMenuAsync({}, [safe, clip, playQ, end, compRange, compA, compB, warpMarker, clickQuarter](int r) {
            if (!safe) return;
            Session& s = safe->session();
            const std::string t = safe->id_;
            if (r == 12) safe->owner_.copySelectedClip();
            if (r == 13) {
                // Every selected clip is cut at the same moment, as with the split tool.
                std::vector<Session::ClipRef> cut{{t, clip.id}};
                if (safe->owner_.isSelected(clip.id)) cut = safe->owner_.selectedClipRefs();
                s.splitClipsAt(cut, {s.secondsAt(safe->info_.clock, clickQuarter)});
            }
            if (r >= 50 && r <= 54) safe->owner_.warpAction(t, clip.id, r - 50, warpMarker, playQ);
            if (r == 20) s.setClipMuted(t, clip.id, !clip.muted);
            if (r >= 80 && r <= 86) {
                const auto refs = safe->owner_.selectedClipRefs();
                if (safe->owner_.isSelected(clip.id) && refs.size() > 1) {
                    s.beginEdit("Colour clips");
                    for (const auto& ref : refs) s.setClipColour(ref.track, ref.clip, r - 81);
                    s.endEdit();
                } else
                    s.setClipColour(t, clip.id, r - 81);
            }
            if (r == 21) {
                std::string error;
                const auto heard = compRange ? s.compClip(t, clip.id, compA, compB, error) : s.compClip(t, clip.id, 0, 0, error);
                if (heard.empty()) safe->owner_.host_.log("Couldn't comp: " + juce::String(error));
                else safe->owner_.selectedClip_ = heard;
            }
            if (r == 22) safe->owner_.toggleTakeLanes(t);
            if (r >= 100 && r < 116) s.setClipLane(t, clip.id, r - 100);
            if (r == 1) s.removeClip(t, clip.id);
            if (r == 3) s.splitClip(t, clip.id, playQ);
            if (r == 30) safe->owner_.editSelectedClip(ArrangeView::ClipEdit::Join);
            if (r == 31 || r == 32) safe->owner_.bounceSelection(r == 32);
            if (r >= 70 && r <= 76) {
                Session::ClipToMidi made;
                std::string error;
                const double sensitivity = r == 76 ? 0.5 : r >= 74 ? 0.25 : r >= 72 ? 0.8 : 0.5;
                if (s.clipToMidi(t, clip.id, r == 76 ? "expressive" : r % 2 == 1 ? "drums" : "melody", "", sensitivity, made, error)) {
                    safe->owner_.selectedClip_ = made.clip;
                    safe->owner_.host_.log("Converted to MIDI: " + juce::String(made.notes) + (made.notes == 1 ? " note" : " notes"));
                } else {
                    safe->owner_.host_.log("Couldn't convert: " + juce::String(error));
                }
            }
            if (r == 4) safe->owner_.selectedClip_ = s.duplicateClip(t, clip.id, end);
            if (r >= 25 && r <= 29) {
                const int counts[] = {1, 2, 4, 8, 16};
                std::string error;
                const double bpm = s.tempoFromClip(t, clip.id, counts[r - 25], error);
                safe->owner_.host_.log(bpm > 0.0 ? "Tempo " + juce::String(bpm, 2) + " BPM" : "Couldn't set the tempo: " + juce::String(error));
            }
            if (r >= 1400 && r < 1400 + static_cast<int>(std::size(kStarterBeats))) {
                // One cycle is the clip's own, or a bar of the clock where the clip starts.
                double cycle = clip.patternCycle;
                if (!(cycle > 0.0)) {
                    const ClockInfo* clock = findClock(safe->owner_.state_, safe->info_.clock);
                    cycle = clock && clock->map ? clock->map->nextBarAtOrAfter(clip.start + 1e-6) - clock->map->barStartAtOrBefore(clip.start + 1e-6) : 4.0;
                }
                std::string error;
                s.beginEdit("Change the beat");
                // A clip that plays a fill every few bars keeps it under the new beat (a fill itself is written alone).
                const BeatAndFill now = beatAndFill(clip.pattern);
                const StarterBeat& chosen = kStarterBeats[r - 1400];
                std::string text = now.every > 0 && !chosen.fill ? beatWithFill(chosen.pattern, now.fill, now.every) : std::string(chosen.pattern);
                if (chosen.fill) {
                    // A fill picked as the beat: the one written for the clip's meter.
                    int index = 0;
                    for (int b = 0; b < r - 1400; ++b) index += kStarterBeats[b].fill ? 1 : 0;
                    Meter fillMeter;
                    if (const ClockInfo* ci = findClock(safe->owner_.state_, safe->info_.clock); ci && ci->map) fillMeter = ci->map->meterAt(clip.start);
                    text = fillForMeter(index, fillMeter.numerator, fillMeter.denominator);
                }
                if (!s.setClipPattern(t, clip.id, text, cycle, error)) safe->owner_.host_.log("Beat: " + juce::String(error));
                else s.renameClip(t, clip.id, kStarterBeats[r - 1400].name);
                s.endEdit();
            }
            if (r >= 1499 && r < 1530 && !clip.pattern.empty()) {
                const std::string plain = beatWithoutFill(clip.pattern);
                std::string text = plain;
                if (r >= 1500) {
                    const int lengths[] = {2, 4, 8};
                    Meter fillMeter;
                    if (const ClockInfo* ci = findClock(safe->owner_.state_, safe->info_.clock); ci && ci->map) fillMeter = ci->map->meterAt(clip.start);
                    const std::string fill = fillForMeter((r - 1500) % 10, fillMeter.numerator, fillMeter.denominator);
                    if (!fill.empty()) text = beatWithFill(plain, fill, lengths[(r - 1500) / 10]);
                }
                std::string error;
                s.beginEdit(r >= 1500 ? "A fill every few bars" : "No fills");
                if (!s.setClipPattern(t, clip.id, text, clip.patternCycle, error)) safe->owner_.host_.log("Fill: " + juce::String(error));
                s.endEdit();
            }
            if (r == 37) {
                safe->owner_.rhythmTrack_ = t;
                safe->owner_.rhythmClip_ = clip.id;
            }
            if (r == 38) {
                std::string error;
                if (s.clipInRhythm(t, clip.id, safe->owner_.rhythmTrack_, safe->owner_.rhythmClip_, error) < 0)
                    safe->owner_.host_.log("Couldn't play it in that rhythm: " + juce::String(error));
            }
            if (r >= 1380 && r <= 1382) {
                std::string error, answer;
                if (s.callAndAnswer(t, clip.id, r == 1380 ? 1 : r == 1381 ? 2 : 4, answer, error).empty())
                    safe->owner_.host_.log("Couldn't split it: " + juce::String(error));
            }
            if (r == 36) {
                std::string error;
                const size_t made = s.clipToTracksByPitch(t, clip.id, error).size();
                safe->owner_.host_.log(made > 0 ? "Made " + juce::String(static_cast<int>(made)) + " tracks" : "Couldn't split by pitch: " + juce::String(error));
            }
            if (r == 24) {
                std::string error;
                if (!s.keyFromClip(t, clip.id, error)) safe->owner_.host_.log("Couldn't tell the key: " + juce::String(error));
            }
            if (r == 23) {
                std::string error;
                const int written = s.chordsFromClip(t, clip.id, error);
                safe->owner_.host_.log(written > 0 ? "Wrote " + juce::String(written) + (written == 1 ? " chord" : " chords")
                                                   : "Couldn't read chords: " + juce::String(error));
            }
            if (r >= 90 && r <= 94) {
                const int counts[] = {2, 3, 4, 8, 16};
                s.repeatClip(t, clip.id, counts[r - 90]);
            }
            if (r >= 95 && r <= 97) {
                std::string error;
                const double until = r == 95   ? safe->owner_.selEnd_
                                     : r == 97 ? safe->nextMarkerAfter(s.secondsAt(safe->info_.clock, end))
                                               : -1.0;
                if (r == 97 && until <= 0.0) return;
                if (s.repeatClipUntil(t, clip.id, until, error).empty())
                    safe->owner_.host_.log("Couldn't repeat: " + juce::String(error));
            }
            if (r >= 17 && r <= 19) {
                std::string error;
                const auto cuts = s.gridCuts(t, clip.id, r == 17 ? 0.0 : r == 18 ? 1.0 : 0.5);
                if (!cuts.empty()) s.sliceClip(t, clip.id, cuts, error);
            }
            if (r == 35) {
                std::string error;
                std::vector<double> cuts;
                for (const auto& mk : s.markers()) cuts.push_back(s.quarterAt(safe->info_.clock, mk.seconds));
                s.sliceClip(t, clip.id, cuts, error);
            }
            if (r == 33 || r == 34) {
                std::vector<std::pair<double, std::string>> mine;
                for (const auto& ref : safe->owner_.selectedClipRefs())
                    if (ref.track == t)
                        for (const auto& track : safe->owner_.state_.tracks)
                            if (track.id == t)
                                for (const auto& o : track.clips)
                                    if (o.id == ref.clip) mine.emplace_back(o.start, o.id);
                std::sort(mine.begin(), mine.end());
                std::vector<std::string> order;
                for (const auto& [start, cid] : mine) order.push_back(cid);
                if (r == 33) {
                    std::reverse(order.begin(), order.end());
                } else {
                    // A shuffle that always changes something.
                    const auto was = order;
                    juce::Random random;
                    for (int tries = 0; tries < 8 && order == was; ++tries)
                        for (size_t i = order.size(); i > 1; --i) std::swap(order[i - 1], order[static_cast<size_t>(random.nextInt(static_cast<int>(i)))]);
                }
                std::string error;
                if (!s.arrangeClips(t, order, error)) safe->owner_.host_.log("Couldn't rearrange: " + juce::String(error));
            }
            if (r == 14) safe->askClipName(clip);
            if (r == 15) {
                // Every selected clip is cropped with it.
                std::vector<Session::ClipRef> crop{{t, clip.id}};
                if (safe->owner_.isSelected(clip.id)) crop = safe->owner_.selectedClipRefs();
                s.cropClips(crop, safe->owner_.selStart_, safe->owner_.selEnd_);
            }
            if (r == 60) {
                s.beginEdit("Duplicate linked");
                const std::string copy = s.duplicateClip(t, clip.id, end);
                std::string error;
                if (!copy.empty() && !s.linkClips({{t, clip.id}, {t, copy}}, error)) safe->owner_.host_.log("Couldn't link: " + juce::String(error));
                s.endEdit();
                if (!copy.empty()) safe->owner_.selectedClip_ = copy;
            }
            if (r == 61) {
                // The clicked clip goes first: its notes become everyone's.
                std::vector<Session::ClipRef> refs{{t, clip.id}};
                for (const auto& ref : safe->owner_.selectedClipRefs())
                    if (ref.clip != clip.id) refs.push_back(ref);
                std::string error;
                if (!s.linkClips(refs, error)) safe->owner_.host_.log("Couldn't link: " + juce::String(error));
            }
            if (r == 62) s.unlinkClips({{t, clip.id}});
            if (r == 87) {
                // Every clip painted like this one; with the track's colour, the unpainted clips of this track.
                safe->owner_.selectOnly(clip.id);
                for (const auto& track : safe->owner_.state_.tracks)
                    for (const auto& o : track.clips)
                        if (o.colour == clip.colour && o.id != clip.id && (clip.colour >= 0 || track.id == t)) safe->owner_.moreClips_.insert(o.id);
                safe->owner_.repaint();
            }
            if (r == 16) s.setLoop(true, s.secondsAt(safe->info_.clock, clip.start), s.secondsAt(safe->info_.clock, end));
            if (r == 63) {
                // Every clip that shares this one's notes, on any track; the clicked one leads.
                safe->owner_.selectOnly(clip.id);
                for (const auto& track : safe->owner_.state_.tracks)
                    for (const auto& o : track.clips)
                        if (o.link == clip.link && o.id != clip.id) safe->owner_.moreClips_.insert(o.id);
                safe->owner_.repaint();
            }
            if (r == 5) {
                double bar = 4.0;
                if (const ClockInfo* ci = findClock(safe->owner_.state_, safe->info_.clock); ci && ci->map)
                    bar = ci->map->meterAt(clip.start).quartersPerBar();
                s.setClipLoop(t, clip.id, clip.loopLength > 0 ? 0.0 : std::min(bar, clip.length));
            }
            if (r == 6) safe->owner_.host_.openPianoRoll(t, clip.id);
            if (r == 11) safe->owner_.host_.openAudioEditor(t, clip.id);
            if (r == 7) s.setClipFades(t, clip.id, 0.0, 0.0);
            if (r == 9) s.setClipStretch(t, clip.id, !clip.stretch);
            if (r == 10) safe->askSourceTempo(clip);
            if (r == 8) s.setClipFades(t, clip.id, 0.01, 0.01);
            if (r >= 200 && r <= 203) {
                std::string error;
                const double peak[] = {0.0, -1.0, -3.0, -6.0};
                if (!s.normalizeClip(t, clip.id, peak[r - 200], error)) safe->owner_.host_.log("Couldn't normalize: " + juce::String(error));
            }
            if (r >= 39 && r < 46) {
                const double lengths[] = {0.0, 0.005, 0.02, 0.05, 0.1, 0.25, 0.5};
                std::string error;
                if (!s.crossfadeClip(t, clip.id, lengths[r - 39], error)) safe->owner_.host_.log("Couldn't crossfade: " + juce::String(error));
            }
        });
    }

    void applyInput() {
        const int id = input_.getSelectedId();
        if (id == 1) session().setInput(id_, -1, -1, false);
        else if (id == 2) session().setInput(id_, -1, -1, true);
        else if (id >= 200) session().setInput(id_, id - 200, id - 199, false);
        else if (id >= 100) session().setInput(id_, id - 100, -1, false);
    }

    ArrangeView& owner_;
    std::string id_;
    TrackInfo info_;
    int inputsShown_ = -1;
    std::vector<std::string> clocksShown_;
    bool midiShown_ = true;
    juce::Label name_;
    juce::ComboBox clock_, input_, monitor_;
    juce::TextButton arm_{"R"}, mute_{"M"}, solo_{"S"}, instrument_{"Instrument"}, effects_{"FX"}, edit_{"Edit"},
        remove_{juce::String::fromUTF8("\xc3\x97")};
    ControlNumber gain_;
    juce::Label kind_;
    bool meterShown_ = true, meterLeft_ = false;
    bool resizing_ = false;
    bool headerDown_ = false;  // pressed on the header itself: a drag moves the track
    int startHeight_ = 0;
    std::string dragClip_;
    double dragStartQuarter_ = 0.0, dragEndQuarter_ = 0.0, dragGrabQuarter_ = 0.0;
    double dragFadeIn_ = 0.0, dragFadeOut_ = 0.0;
    DragMode dragMode_ = DragMode::Move;
    int dragWarp_ = -1;  // the warp marker being dragged
    bool dragging_ = false;
};

// ------------------------------------------------------------------ a group's row

// A group in the arrangement, shown like a track: a header laid out from the
// same layout "tracks" part as track headers (name, mute, solo, volume, FX
// and meter, the controls coming from Session::controls so a group shows
// what the mixer shows), a height of its own, selection, automation lanes,
// and dragging into and out of other groups. Its lane is an overview of the
// clips of every track inside it. The arrow (or a double-click on the lane)
// folds the tracks inside away. Main is a group like any other.
class ArrangeView::GroupRow final : public juce::Component {
public:
    GroupRow(ArrangeView& owner, std::string id) : owner_(owner), id_(std::move(id)) {
        name_.setFont(juce::FontOptions(14.0f, juce::Font::bold));
        name_.setEditable(false, true);
        name_.setTooltip("Double-click to rename");
        name_.addMouseListener(this, false);  // the name is a handle for dragging the group
        name_.onTextChange = [this] {
            GroupInfo g;
            std::string error;
            if (!session().group(id_, g)) return;
            g.name = name_.getText().toStdString();
            if (!session().updateGroup(g, error)) owner_.host_.log("Group: " + juce::String(error));
        };
        addAndMakeVisible(name_);
        meter_.setTooltip("The group's level");
        meter_.onClipClicked = [this] { session().resetMeters(); };
        addChildComponent(meter_);
        loudness_.onClick = [this] { owner_.host_.showLoudness(id_); };
        addChildComponent(loudness_);
        // Groups have no solo of their own in the mixer: here it solos every track inside.
        solo_.setButtonText("S");
        solo_.setTooltip("Solo every track inside");
        setRole(solo_, "solo");
        solo_.onClick = [this] {
            const bool on = !allSoloed();
            session().beginEdit("Solo group");
            for (const auto& t : tracks_) session().setSolo(t, on);
            session().endEdit();
        };
        addChildComponent(solo_);
        fx_.setTooltip("Show this group's devices: its effects, their knobs, bypass and mix");
        fx_.onClick = [this] { owner_.host_.showDevices(id_); };
        addChildComponent(fx_);
    }

    Session& session() { return owner_.host_.session(); }
    const std::string& groupId() const { return id_; }

    void setPlace(int depth, std::vector<int> guides, std::vector<std::string> tracks) {
        depth_ = depth;
        guides_ = std::move(guides);
        tracks_ = std::move(tracks);
        resized();
        repaint();
    }

    void update(const GroupInfo& g, const std::map<std::string, StripMeter>& meters, int fx) {
        const bool kindChanged = info_.kind != g.kind;
        info_ = g;
        if (kindChanged) resized();
        LoudnessInfo l;
        if (loudness_.isVisible() && session().loudness(id_, l)) loudness_.setReading(l);
        if (!name_.isBeingEdited()) name_.setText(g.name, juce::dontSendNotification);
        name_.setEditable(false, !owner_.locked_);
        // Controls: rebuild when the list changes, else just move them.
        const auto list = session().controls(id_);
        juce::String sig;
        for (const auto& c : list) sig << c.spec.id << '|' << c.spec.kind << '|' << (c.spec.main ? 1 : 0) << ';';
        if (sig != signature_) {
            signature_ = sig;
            build(list);
        }
        updating_ = true;
        for (size_t i = 0; i < list.size() && i < controls_.size(); ++i) {
            auto& c = controls_[i];
            if (c.slider && !c.slider->isMouseButtonDown()) c.slider->setValue(list[i].value, juce::dontSendNotification);
            if (c.number) {
                c.number->setControlValue(list[i].value);
                if (c.number->automated != list[i].automated) {
                    c.number->automated = list[i].automated;
                    c.number->repaint();
                }
            }
            if (c.button)
                c.button->setToggleState(list[i].value >= (list[i].spec.min + list[i].spec.max) * 0.5f, juce::dontSendNotification);
        }
        updating_ = false;
        fx_.setButtonText(fx ? "FX " + juce::String(fx) : "FX");
        solo_.setToggleState(allSoloed(), juce::dontSendNotification);
        auto it = meters.find(id_);
        if (it != meters.end()) meter_.setLevels(it->second.peak, it->second.rms, it->second.clipped);
        repaint();
    }

    juce::Rectangle<int> headerRect() const {
        return owner_.headerRight_ ? getLocalBounds().removeFromRight(owner_.headerWidth_)
                                   : getLocalBounds().removeFromLeft(owner_.headerWidth_);
    }
    bool inHeader(juce::Point<int> p) const { return headerRect().contains(p.x, headerRect().getY()); }
    bool onHeightGrip(juce::Point<int> p) const { return inHeader(p) && p.y >= getHeight() - 5; }

    // The layout's element ids this row has: what a track has that a group
    // doesn't (arm, input, instrument, ...) leaves its place empty.
    bool allSoloed() const {
        int soloed = 0, inside = 0;
        for (const auto& t : owner_.state_.tracks)
            if (std::find(tracks_.begin(), tracks_.end(), t.id) != tracks_.end()) {
                ++inside;
                soloed += t.solo ? 1 : 0;
            }
        return inside > 0 && soloed == inside;
    }

    juce::Component* element(const std::string& id) {
        if (id == "name") return &name_;
        if (id == "fx") return &fx_;
        if (id == "solo") {
            for (auto& c : controls_)
                if (c.button && c.spec.target == "solo") return c.button.get();
            return tracks_.empty() ? nullptr : &solo_;
        }
        // What only tracks have keeps its place, so group and track controls line up.
        static const std::set<std::string> kTrackOnly = {"clock", "arm", "input", "monitor", "edit", "remove", "kind"};
        if (kTrackOnly.count(id)) {
            auto& sp = spacers_[id];
            if (!sp) {
                sp = std::make_unique<juce::Component>();
                sp->setInterceptsMouseClicks(false, false);
                addChildComponent(*sp);
            }
            return sp.get();
        }
        for (auto& c : controls_) {
            if (id == "mute" && c.button && c.spec.target == "mute") return c.button.get();
            if (id == "volume" && c.number && c.spec.main) return c.number.get();
        }
        return nullptr;
    }

    void resized() override {
        auto area = headerRect();
        const int indent = depth_ * kGuide + 4;
        if (owner_.headerRight_) area.removeFromRight(indent);
        else area.removeFromLeft(indent);
        // The meter where the layout puts it, as on a track.
        const auto& els = owner_.trackLayout_.contains("elements") ? owner_.trackLayout_["elements"] : nlohmann::json::array();
        bool meterShown = false, meterLeft = false;
        for (const auto& e : els)
            if (e.value("id", std::string()) == "meter") {
                meterShown = true;
                meterLeft = e.value("align", std::string("right")) == "left";
            }
        meter_.setVisible(meterShown);
        if (meterShown) meter_.setBounds((meterLeft ? area.removeFromLeft(7) : area.removeFromRight(7)).reduced(1, 4));
        // Sum groups: short-term loudness beside the meter, where the header has room.
        const bool loud = meterShown && info_.kind != "vca" && area.getWidth() > 190;
        loudness_.setVisible(loud);
        if (loud) {
            auto col = meterLeft ? area.removeFromLeft(46) : area.removeFromRight(46);
            loudness_.setBounds(col.reduced(3, 0).withY(col.getY() + 6).withHeight(16));
        }
        area = area.reduced(4, 5);
        juce::Rectangle<int> twist;
        const auto shown = placeHeader(
            area, getHeight(), els, [this](const std::string& id) { return element(id); },
            [this](juce::Component* c) { return c != &fx_ && dynamic_cast<juce::Button*>(c) != nullptr; },
            kTwistWidth, &twist);
        twist_ = twist.isEmpty() ? area.withWidth(kTwistWidth).withHeight(std::min(28, area.getHeight())) : twist;
        for (auto* c : std::initializer_list<juce::Component*>{&name_, &fx_, &solo_})
            if (!shown.count(c)) c->setVisible(false);
        for (auto& [id, sp] : spacers_)
            if (!shown.count(sp.get())) sp->setVisible(false);
        for (auto& c : controls_) {
            juce::Component* comp = c.number   ? static_cast<juce::Component*>(c.number.get())
                                    : c.slider ? static_cast<juce::Component*>(c.slider.get())
                                               : c.button.get();
            if (!shown.count(comp)) comp->setVisible(false);  // pan and the rest live in the mixer
        }
    }

    void paint(juce::Graphics& g) override {
        const auto& t = T();
        const auto head = headerRect();
        const auto colour = t.clockColour(info_.colour);
        const bool selected = owner_.isRowSelected(id_);
        g.setColour((selected ? t.header.brighter(0.08f) : t.header).interpolatedWith(colour, 0.12f));
        g.fillRect(head);
        // Guides: one thin line per group this one sits in, then its own colour.
        for (size_t i = 0; i < guides_.size(); ++i) {
            g.setColour(t.clockColour(guides_[i]).withAlpha(0.8f));
            const int x = owner_.headerRight_ ? head.getRight() - 3 - static_cast<int>(i) * kGuide
                                              : head.getX() + static_cast<int>(i) * kGuide;
            g.fillRect(x, 0, 3, getHeight());
        }
        g.setColour(colour);
        const int indent = depth_ * kGuide;
        g.fillRect(owner_.headerRight_ ? head.getRight() - indent - 4 : head.getX() + indent, 0, 4, getHeight());
        // The folder arrow: down when open, right when folded.
        const bool folded = owner_.folded_.count(id_) > 0;
        auto a = twist_.toFloat().withSizeKeepingCentre(9.0f, 9.0f);
        juce::Path p;
        if (folded) p.addTriangle(a.getX(), a.getY(), a.getRight(), a.getCentreY(), a.getX(), a.getBottom());
        else p.addTriangle(a.getX(), a.getY(), a.getRight(), a.getY(), a.getCentreX(), a.getBottom());
        g.setColour(info_.members.empty() ? t.textDim : t.text);
        g.fillPath(p);
        // The height grip: a faint line along the header's bottom edge.
        g.setColour(t.border.withAlpha(0.6f));
        g.drawHorizontalLine(getHeight() - 2, static_cast<float>(head.getX() + 6), static_cast<float>(head.getRight() - 6));
        g.setColour(t.border);
        g.drawVerticalLine(owner_.headerRight_ ? head.getX() : head.getRight() - 1, 0.0f, static_cast<float>(getHeight()));

        // Lane: a tint of the group's colour and every clip inside it.
        auto lane = getLocalBounds().withTrimmedLeft(owner_.laneLeft()).withWidth(owner_.laneWidth());
        g.saveState();
        g.reduceClipRegion(lane);
        g.setOrigin(owner_.laneLeft(), 0);
        g.setColour(t.panelAlt.interpolatedWith(colour, 0.08f));
        g.fillRect(0, 0, lane.getWidth(), getHeight());
        const auto& st = owner_.state_;
        const float top = 5.0f, height = std::min(40.0f, static_cast<float>(getHeight()) - 10.0f);
        for (const auto& tr : st.tracks) {
            if (std::find(tracks_.begin(), tracks_.end(), tr.id) == tracks_.end()) continue;
            g.setColour(kindColour(tr).withAlpha(folded ? 0.55f : 0.35f));
            for (const auto& c : tr.clips) {
                const float x0 = owner_.secondsToX(session().secondsAt(tr.clock, c.start));
                const float x1 = owner_.secondsToX(session().secondsAt(tr.clock, clipEndQuarter(session(), tr.clock, c)));
                if (x1 < 0 || x0 > lane.getWidth()) continue;
                g.fillRoundedRectangle(juce::Rectangle<float>(x0, top, std::max(2.0f, x1 - x0), height), 3.0f);
            }
        }
        owner_.paintPlayhead(g, static_cast<float>(getHeight()));
        g.restoreState();
        g.setColour(juce::Colours::black.withAlpha(0.4f));
        g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));
    }

    void mouseDown(const juce::MouseEvent& e) override {
        resizing_ = false;
        headerDown_ = false;
        if (e.eventComponent == &name_) {
            if (!e.mods.isPopupMenu()) {
                owner_.selectRow(id_, e.mods);
                headerDown_ = true;
            }
            return;
        }
        if (twist_.expanded(4).contains(e.getPosition())) {
            owner_.toggleFolded(id_);
            return;
        }
        if (e.mods.isPopupMenu()) {
            if (!owner_.isRowSelected(id_)) owner_.selectRow(id_, {});
            showMenu();
            return;
        }
        if (onHeightGrip(e.getPosition()) && !owner_.locked_) {
            resizing_ = true;
            startHeight_ = getHeight();
            return;
        }
        owner_.selectRow(id_, inHeader(e.getPosition()) ? e.mods : juce::ModifierKeys());
        headerDown_ = inHeader(e.getPosition());
    }

    void mouseMove(const juce::MouseEvent& e) override {
        if (e.eventComponent != this) return;
        setMouseCursor(onHeightGrip(e.getPosition()) && !owner_.locked_ ? juce::MouseCursor::UpDownResizeCursor
                                                                         : juce::MouseCursor::NormalCursor);
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (resizing_) {
            owner_.heights_[id_] = juce::jlimit(kMinRowHeight, kMaxRowHeight, startHeight_ + e.getDistanceFromDragStartY());
            owner_.resized();
            return;
        }
        if (headerDown_ && !owner_.locked_ && e.getDistanceFromDragStart() > 4)
            owner_.rowDragMove(id_, true, owner_.rowsY(e));
    }

    void mouseUp(const juce::MouseEvent& e) override {
        if (resizing_) {
            resizing_ = false;
            owner_.saveHeights();
            return;
        }
        if (owner_.rowDragging()) {
            owner_.rowDragEnd(owner_.rowsY(e));
            return;
        }
        if (e.eventComponent != this) return;
        if (!inHeader(e.getPosition()) && e.getDistanceFromDragStart() < 3 && e.getNumberOfClicks() == 1 && !e.mods.isPopupMenu())
            session().locateSeconds(owner_.snapSeconds(std::max(0.0, owner_.xToSeconds(e.position.x - static_cast<float>(owner_.laneLeft()))), e.mods.isAltDown()));
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override {
        if (e.eventComponent == this && !inHeader(e.getPosition())) owner_.toggleFolded(id_);
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
        if (!owner_.timelineWheel(e, w, e.position.x - static_cast<float>(owner_.laneLeft()), false))
            Component::mouseWheelMove(e, w);
    }
    void mouseMagnify(const juce::MouseEvent& e, float scale) override {
        owner_.zoom(scale, e.position.x - static_cast<float>(owner_.laneLeft()));
    }

    static constexpr int kGuide = 6;
    static constexpr int kTwistWidth = 18;

private:
    struct Control {
        ControlSpec spec;
        std::unique_ptr<ControlSlider> slider;
        std::unique_ptr<ControlNumber> number;  // the volume (any fader): a dB field
        std::unique_ptr<ControlButton> button;
    };

    void build(const std::vector<ControlInfo>& list) {
        controls_.clear();
        for (const auto& ci : list) {
            Control c;
            c.spec = ci.spec;
            const std::string cid = ci.spec.id;
            if (ci.spec.kind == "toggle") {
                c.button = std::make_unique<ControlButton>();
                const auto& tgt = ci.spec.target;
                c.button->setButtonText(tgt == "mute" ? "M" : tgt == "solo" ? "S" : juce::String(ci.spec.label).substring(0, 2));
                c.button->setClickingTogglesState(true);
                setRole(*c.button, tgt == "mute" ? "mute" : tgt == "solo" ? "solo" : "accent");
                c.button->setTooltip(juce::String(ci.spec.label));
                auto* b = c.button.get();
                const float on = ci.spec.max, off = ci.spec.min;
                c.button->onClick = [this, cid, b, on, off] {
                    if (!updating_) set(cid, b->getToggleState() ? on : off);
                };
                addChildComponent(*c.button);
            } else if (ci.spec.main || ci.spec.kind == "fader") {
                c.number = std::make_unique<ControlNumber>();
                c.number->configure(ci.spec);
                c.number->setFontSize(12.0f);
                c.number->onControlChange = [this, cid](double v) {
                    if (!updating_) set(cid, static_cast<float>(v));
                };
                const std::string target = ci.spec.target;
                c.number->onDragStart = [this, target] { session().touchControl(id_, target, true); };
                c.number->onDragEnd = [this, target] { session().touchControl(id_, target, false); };
                addChildComponent(*c.number);
            } else {
                c.slider = std::make_unique<ControlSlider>();
                c.slider->configure(ci.spec, false);
                c.slider->setSliderStyle(juce::Slider::LinearHorizontal);
                auto* s = c.slider.get();
                c.slider->onValueChange = [this, cid, s] {
                    if (!updating_) set(cid, static_cast<float>(s->getValue()));
                };
                addChildComponent(*c.slider);
            }
            controls_.push_back(std::move(c));
        }
        // The first fader stands in when nothing is marked main.
        bool hasMain = false;
        for (const auto& c : controls_) hasMain = hasMain || (c.spec.main && c.number);
        if (!hasMain)
            for (auto& c : controls_)
                if (c.number && c.spec.kind == "fader") {
                    c.spec.main = true;
                    break;
                }
        resized();
    }

    void set(const std::string& control, float value) {
        std::string error;
        if (!session().setControl(id_, control, value, error)) owner_.host_.log("Group: " + juce::String(error));
    }

    void showMenu() {
        juce::PopupMenu m;
        m.addSectionHeader(juce::String(info_.name));
        const bool open = !owner_.locked_;
        const bool folded = owner_.folded_.count(id_) > 0;
        auto safe = juce::Component::SafePointer<GroupRow>(this);
        m.addItem(folded ? "Unfold" : "Fold", [safe] {
            if (safe) safe->owner_.toggleFolded(safe->id_);
        });
        m.addItem("Fold every group", [safe] {
            if (safe) safe->owner_.foldAll(true);
        });
        m.addItem("Unfold every group", [safe] {
            if (safe) safe->owner_.foldAll(false);
        });
        m.addSeparator();
        static const std::pair<const char*, int> kSizes[] = {{"Small", 36}, {"Medium", 72}, {"Large", 120}, {"Extra large", 200}};
        juce::PopupMenu sizes;
        for (const auto& [label, px] : kSizes)
            sizes.addItem(label, open, getHeight() == px, [safe, px = px] {
                if (safe) safe->owner_.setRowHeight(safe->id_, px);
            });
        m.addSubMenu("Height", sizes, open);
        m.addItem("Rename", open, false, [safe] {
            if (safe) safe->name_.showEditor();
        });
        m.addItem("Show its devices", [safe] {
            if (safe) safe->owner_.host_.showDevices(safe->id_);
        });
        m.addItem("Show automation lanes", true, owner_.automationShown(id_), [safe] {
            if (safe) safe->owner_.toggleAutomation(safe->id_);
        });
        m.addItem("Group with the selection", open && owner_.canGroupSelection(), false, [safe] {
            if (safe) safe->owner_.groupSelection();
        });
        for (const bool clips : {true, false})
            m.addItem(clips ? "Duplicate group" : "Duplicate group without clips", open, false, [safe, clips] {
                if (!safe) return;
                auto* s = &safe->session();
                auto* host = &safe->owner_.host_;
                const std::string id = safe->id_;
                // Later, because the rows are rebuilt while this menu's row is still in use.
                juce::MessageManager::callAsync([s, host, id, clips] {
                    std::string error;
                    if (s->duplicateGroup(id, clips, error).empty()) host->log("Couldn't duplicate the group: " + juce::String(error));
                });
            });
        m.addItem("Ungroup (the tracks inside stay)", open, false, [safe] {
            if (!safe) return;
            auto* s = &safe->session();
            const std::string id = safe->id_;
            juce::MessageManager::callAsync([s, id] { s->removeGroup(id); });
        });
        m.showMenuAsync(juce::PopupMenu::Options().withMousePosition());
    }

    ArrangeView& owner_;
    std::string id_;
    GroupInfo info_;
    int depth_ = 0;
    std::vector<int> guides_;
    std::vector<std::string> tracks_;  // every track inside, at any depth
    juce::Label name_;
    LevelMeter meter_;
    LoudnessBadge loudness_;
    juce::TextButton fx_{"FX"};
    ControlButton solo_;
    std::map<std::string, std::unique_ptr<juce::Component>> spacers_;
    std::vector<Control> controls_;
    juce::String signature_;
    juce::Rectangle<int> twist_;
    bool updating_ = false;
    bool resizing_ = false, headerDown_ = false;
    int startHeight_ = 0;
};

class ArrangeView::Rows final : public juce::Component {
public:
    explicit Rows(ArrangeView& owner) : owner_(owner) {}
    juce::OwnedArray<TrackRow> rows;     // the tracks showing (not folded away)
    juce::OwnedArray<GroupRow> groups;   // folder rows
    juce::OwnedArray<AutoLane> lanes;    // automation lanes under either
    std::vector<juce::Component*> order;  // all of them, top to bottom
    int heightOf(juce::Component* c) const {
        if (auto* t = dynamic_cast<TrackRow*>(c)) return owner_.rowHeightOf(t->trackId());
        if (auto* g = dynamic_cast<GroupRow*>(c)) return owner_.rowHeightOf(g->groupId());
        return kAutoLaneHeight;
    }
    int totalHeight() const {
        int h = 0;
        for (auto* c : order) h += heightOf(c);
        return h;
    }
    void resized() override {
        int y = 0;
        for (auto* c : order) {
            const int h = heightOf(c);
            c->setBounds(0, y, getWidth(), h);
            y += h;
        }
    }
    // Where a dragged track or group would land: a line between rows, or a
    // frame around the group it would go into.
    void paintOverChildren(juce::Graphics& g) override {
        if (!owner_.rowDrag_) return;
        const auto& d = owner_.rowDrop_;
        if (!d.valid) return;
        g.setColour(T().accent);
        if (d.into) {
            g.drawRect(d.box, 2);
            return;
        }
        const int indent = 4 + d.depth * GroupRow::kGuide;
        const int x0 = owner_.headerRight_ ? owner_.laneLeft() : indent;
        const int x1 = owner_.headerRight_ ? getWidth() - indent : getWidth();
        g.fillRect(x0, d.lineY - 1, x1 - x0, 3);
        g.fillEllipse(static_cast<float>(owner_.headerRight_ ? x1 - 7 : x0), static_cast<float>(d.lineY - 3), 7.0f, 7.0f);
    }

private:
    ArrangeView& owner_;
};

// ------------------------------------------------------------------ view

ArrangeView::ArrangeView(ArrangeHost& host) : host_(host) {
    ruler_ = std::make_unique<Ruler>(*this);
    markerLane_ = std::make_unique<MarkerLane>(*this);
    chordLane_ = std::make_unique<ChordLane>(*this);
    addChildComponent(*chordLane_);
    rows_ = std::make_unique<Rows>(*this);
    setTrackLayout(nlohmann::json::object());
    addAndMakeVisible(*ruler_);
    addAndMakeVisible(*markerLane_);
    viewport_.setViewedComponent(rows_.get(), false);
    viewport_.setScrollBarsShown(true, false);
    addAndMakeVisible(viewport_);
    hScroll_.addListener(this);
    hScroll_.setAutoHide(false);
    addAndMakeVisible(hScroll_);
    reenable_ = std::make_unique<juce::TextButton>("Re-enable automation");
    reenable_->setTooltip("Some automated controls were moved by hand and hold that value. Click to play every lane again");
    setRole(*reenable_, "automation");
    reenable_->onClick = [this] { host_.session().reenableAutomation(); };
    addChildComponent(*reenable_);
    setWantsKeyboardFocus(true);
}

ArrangeView::~ArrangeView() { hScroll_.removeListener(this); }

const LiveTake* ArrangeView::liveTakeFor(const std::string& trackId) const {
    for (const auto& t : liveTakes_)
        if (t.trackId == trackId) return &t;
    return nullptr;
}

std::optional<double> ArrangeView::recordingFrom() const {
    if (!state_.transport.recording || liveTakes_.empty()) return std::nullopt;
    double from = liveTakes_.front().startSeconds;
    for (const auto& t : liveTakes_) from = std::min(from, t.startSeconds);
    return from;
}

void ArrangeView::paintPlayhead(juce::Graphics& g, float height) const {
    const float px = secondsToX(state_.transport.positionSeconds);
    if (state_.transport.recording) {
        g.setColour(T().record.withAlpha(0.25f));
        g.fillRect(juce::Rectangle<float>(px - 3.0f, 0, 6.0f, height));
        g.setColour(T().record);
        g.fillRect(juce::Rectangle<float>(px - 1.0f, 0, 2.0f, height));
    } else {
        g.setColour(T().playhead);
        g.fillRect(juce::Rectangle<float>(px - 0.5f, 0, 1.5f, height));
    }
}

const std::vector<float>& ArrangeView::peaksFor(const AudioData& audio) {
    auto it = peaks_.find(&audio);
    if (it != peaks_.end()) return it->second;
    std::vector<float> pk((audio.numFrames() + 255) / 256, 0.0f);
    for (const auto& ch : audio.channels)
        for (size_t i = 0; i < ch.size(); ++i) pk[i / 256] = std::max(pk[i / 256], std::abs(ch[i]));
    return peaks_[&audio] = std::move(pk);
}

void ArrangeView::update(const SessionState& state) {
    state_ = state;
    liveTakes_ = host_.session().liveTakes();
    std::vector<std::string> ids;
    for (const auto& t : state_.tracks) ids.push_back(t.id);
    rowIds_ = ids;
    readHeights();

    // Rows, top to bottom: the group tree, every group a row like a track
    // with what it holds under it. Siblings follow the track order: a group
    // sits where its first track is (empty groups last), so Main, holding
    // every track by default, comes first.
    auto& session = host_.session();
    const auto groups = session.groups();
    for (const auto& g : groups) rowIds_.push_back(g.id);
    std::map<std::string, const GroupInfo*> byId;
    for (const auto& g : groups) byId[g.id] = &g;
    std::vector<Entry> entries;
    std::set<std::string> placed;
    // Every track inside a group, at any depth.
    std::function<void(const GroupInfo&, std::vector<std::string>&)> tracksIn = [&](const GroupInfo& g, std::vector<std::string>& out) {
        for (const auto& m : g.members) {
            auto it = byId.find(m);
            if (it != byId.end()) tracksIn(*it->second, out);
            else out.push_back(m);
        }
    };
    std::map<std::string, int> place;  // where each track or group sorts among its siblings
    for (size_t i = 0; i < state_.tracks.size(); ++i) place[state_.tracks[i].id] = static_cast<int>(i);
    for (size_t i = 0; i < groups.size(); ++i) {
        std::vector<std::string> inside;
        tracksIn(groups[i], inside);
        int first = 1 << 20;
        for (const auto& t : inside)
            if (place.count(t)) first = std::min(first, place[t]);
        place[groups[i].id] = inside.empty() ? (1 << 21) + static_cast<int>(i) : first;
    }
    auto sorted = [&](std::vector<std::string> ids) {
        std::stable_sort(ids.begin(), ids.end(), [&](const std::string& a, const std::string& b) {
            return (place.count(a) ? place[a] : 1 << 22) < (place.count(b) ? place[b] : 1 << 22);
        });
        return ids;
    };
    std::function<void(const std::string&, const std::string&, int, std::vector<int>, bool)> walk =
        [&](const std::string& id, const std::string& parent, int depth, std::vector<int> guides, bool hidden) {
            auto it = byId.find(id);
            if (it == byId.end()) {
                Entry e{false, id, depth, guides, {}};
                e.parent = parent;
                if (placed.insert(id).second && !hidden) entries.push_back(e);
                return;
            }
            const GroupInfo& g = *it->second;
            Entry e{true, g.id, depth, guides, {}};
            e.parent = parent;
            tracksIn(g, e.tracks);
            if (!hidden) entries.push_back(e);
            guides.push_back(g.colour);
            const bool inner = hidden || folded_.count(g.id) > 0;
            for (const auto& m : sorted(g.members)) walk(m, g.id, depth + 1, guides, inner);
        };
    std::set<std::string> inAny;
    for (const auto& g : groups)
        for (const auto& m : g.members) inAny.insert(m);
    std::vector<std::string> top;
    for (const auto& g : groups)
        if (!byId.count(g.output)) top.push_back(g.id);
    for (const auto& t : state_.tracks)
        if (!inAny.count(t.id)) top.push_back(t.id);
    for (const auto& id : sorted(top)) walk(id, {}, 0, {}, false);
    // Tracks the tree missed (shouldn't happen) still show.
    for (const auto& t : state_.tracks)
        if (!placed.count(t.id)) entries.push_back({false, t.id, 0, {}, {}});
    // Selection: forget rows that went away.
    for (auto it = moreRows_.begin(); it != moreRows_.end();)
        it = std::find(rowIds_.begin(), rowIds_.end(), *it) == rowIds_.end() ? moreRows_.erase(it) : std::next(it);

    // Take lanes grow a row when a new take lands on a new lane.
    juce::String lanesKey;
    for (const auto& id : takesShown_) lanesKey << id << "=" << takeLanesOf(id) << ";";
    if (lanesKey != lanesKey_) {
        lanesKey_ = lanesKey;
        resized();
    }

    // Automation lanes under the tracks and groups that show them.
    std::map<std::string, std::string> stripClock;  // strip -> the clock its automation follows
    for (const auto& t : state_.tracks) stripClock[t.id] = t.clock;
    for (const auto& g : groups)
        stripClock[g.id] = g.clock.empty() && !state_.clocks.empty() ? state_.clocks.front().id : g.clock;
    if (!autoOpen_.empty()) {
        std::vector<Entry> withLanes;
        for (const auto& e : entries) {
            withLanes.push_back(e);
            if (!autoOpen_.count(e.id)) continue;
            for (const auto& target : lanesOf(e.id)) {
                Entry lane{e.group, e.id, e.depth, e.guides, {}};
                lane.parent = e.parent;
                lane.target = target;
                withLanes.push_back(lane);
            }
        }
        entries = std::move(withLanes);
    }

    juce::String key;
    for (const auto& e : entries) key << (e.group ? "g:" : "t:") << e.id << (e.target.empty() ? "" : "/" + e.target) << ";";
    if (key != rowKey_) {
        rowKey_ = key;
        entries_ = entries;
        rebuildRows();
    } else {
        entries_ = entries;
    }
    std::map<std::string, StripMeter> meters;
    for (auto& m : session.meters()) meters[m.id] = m;
    std::map<std::string, int> groupFx;
    for (const auto& b : session.buses())
        for (const auto& sl : b.slots) groupFx[b.id] += sl.kind.empty() ? 0 : 1;
    std::map<std::string, const TrackInfo*> trackById;
    for (const auto& t : state_.tracks) trackById[t.id] = &t;
    size_t ti = 0, gi = 0, li = 0;
    std::map<std::string, StripInfo> strips;
    for (const auto& e : entries_) {
        if (!e.target.empty()) {
            auto* lane = rows_->lanes[static_cast<int>(li++)];
            lane->setPlace(e.depth, e.guides);
            auto it = strips.find(e.id);
            if (it == strips.end()) {
                StripInfo info;
                session.stripInfo(e.id, info);
                it = strips.emplace(e.id, std::move(info)).first;
            }
            lane->update(it->second, stripClock[e.id]);
            continue;
        }
        if (e.group) {
            auto* row = rows_->groups[static_cast<int>(gi++)];
            row->setPlace(e.depth, e.guides, e.tracks);
            if (auto it = byId.find(e.id); it != byId.end()) row->update(*it->second, meters, groupFx[e.id]);
        } else {
            auto* row = rows_->rows[static_cast<int>(ti++)];
            row->setPlace(e.depth, e.guides);
            if (auto it = trackById.find(e.id); it != trackById.end()) row->update(*it->second, state_);
        }
    }
    // Forget waveform caches for audio no longer in the project.
    std::set<const AudioData*> live;
    for (const auto& t : state_.tracks)
        for (const auto& c : t.clips)
            if (c.audio) live.insert(c.audio.get());
    for (auto it = peaks_.begin(); it != peaks_.end();)
        it = live.count(it->first) ? std::next(it) : peaks_.erase(it);


    // Keep the playhead in view while playing.
    const double visible = std::max(1, laneWidth()) / pixelsPerSecond_;
    const double pos = state_.transport.positionSeconds;
    if (state_.transport.playing && (pos > viewStart_ + visible * 0.95 || pos < viewStart_))
        hScroll_.setCurrentRangeStart(std::max(0.0, pos - visible * 0.05));
    if (reenable_->isVisible() != session.automationOverridden()) {
        reenable_->setVisible(session.automationOverridden());
        repaint();
    }
    updateScrollRange();
    ruler_->repaint();
    markerLane_->repaint();
    showChordLane();
}

// The chord lane shows once any clock has chords, or when asked for; hiding it by hand wins until chords are added again.
void ArrangeView::showChordLane() {
    bool any = false;
    for (const auto& c : state_.clocks) any = any || !c.chords.empty() || !c.keyChanges.empty();
    if (!any) chordsHidden_ = false;
    const bool show = chordsWanted_ || (any && !chordsHidden_);
    if (show != chordLane_->isVisible()) {
        chordLane_->setVisible(show);
        resized();
        repaint();
    }
    chordLane_->repaint();
}

void ArrangeView::rebuildRows() {
    rows_->order.clear();
    rows_->rows.clear();
    rows_->groups.clear();
    rows_->lanes.clear();
    int i = 0;
    for (const auto& e : entries_) {
        juce::Component* c = nullptr;
        if (!e.target.empty()) {
            c = rows_->lanes.add(new AutoLane(*this, e.id, e.target));
        } else if (e.group) {
            c = rows_->groups.add(new GroupRow(*this, e.id));
        } else {
            auto* r = rows_->rows.add(new TrackRow(*this, e.id));
            r->rowIndex_ = i++;
            c = r;
        }
        rows_->addAndMakeVisible(c);
        rows_->order.push_back(c);
    }
    resized();
}

int ArrangeView::rowsY(const juce::MouseEvent& e) const { return e.getEventRelativeTo(rows_.get()).getPosition().y; }

void ArrangeView::selectRow(const std::string& id, const juce::ModifierKeys& mods) {
    if ((mods.isCommandDown() || mods.isShiftDown()) && !selectedTrack_.empty() && selectedTrack_ != id) {
        if (!moreRows_.erase(id)) moreRows_.insert(id);
    } else if (!(mods.isCommandDown() || mods.isShiftDown()) || selectedTrack_.empty()) {
        selectedTrack_ = id;
        moreRows_.clear();
    }
    rowsFocused_ = true;
    grabKeyboardFocus();
    for (auto* r : rows_->order) r->repaint();
}

std::vector<std::string> ArrangeView::selectedRows() const {
    std::map<std::string, std::string> parentOf;
    for (const auto& e : entries_)
        if (e.target.empty()) parentOf[e.id] = e.parent;
    std::vector<std::string> out;
    for (const auto& e : entries_) {
        if (!e.target.empty() || !isRowSelected(e.id)) continue;
        bool insideSelected = false;
        for (std::string p = e.parent; !p.empty() && !insideSelected; p = parentOf.count(p) ? parentOf[p] : std::string())
            insideSelected = isRowSelected(p);
        if (!insideSelected) out.push_back(e.id);
    }
    return out;
}

bool ArrangeView::deleteSelectedRows() {
    if (!canDeleteSelectedRows()) return false;
    const auto rows = selectedRows();
    selectedTrack_.clear();
    moreRows_.clear();
    rowsFocused_ = false;
    selectOnly({});
    // Removing rebuilds the rows: do it after the key press returns.
    auto* s = &host_.session();
    juce::MessageManager::callAsync([s, rows] { s->removeTracksAndGroups(rows); });
    return true;
}

bool ArrangeView::canGroupSelection() const { return !locked_ && !selectedRows().empty(); }

void ArrangeView::groupSelection() {
    if (locked_) return;
    const auto rows = selectedRows();
    if (rows.empty()) return;
    std::string error;
    const auto id = host_.session().addGroup({}, "sum", rows, error);
    if (id.empty()) {
        host_.log("Group: " + juce::String(error));
        return;
    }
    folded_.erase(id);
    selectTrack(id);
}

ArrangeView::RowDrop ArrangeView::rowDropAt(int y) const {
    RowDrop d;
    if (entries_.size() != rows_->order.size()) return d;
    d.valid = true;
    for (size_t i = 0; i < entries_.size(); ++i) {
        const auto b = rows_->order[i]->getBounds();
        if (y >= b.getBottom()) continue;
        const auto& e = entries_[i];
        const int quarter = std::max(4, b.getHeight() / 4);
        if (e.group && e.target.empty() && y >= b.getY() + quarter && y < b.getBottom() - quarter) {
            d.into = true;
            d.parent = e.id;
            d.box = b.reduced(1);
            d.depth = e.depth + 1;
            d.before = i + 1;  // its first row inside, when open
            return d;
        }
        if (y < b.getCentreY()) {
            // In front of this row, in the group it sits in.
            d.parent = e.parent;
            d.depth = e.depth;
            d.lineY = b.getY();
            d.before = i;
            return d;
        }
        // Behind this row: in front of the next. An open group's next row
        // is inside it; the end of a group is in what holds it.
        d.lineY = b.getBottom();
        d.before = i + 1;
        if (i + 1 < entries_.size()) {
            const auto& n = entries_[i + 1];
            const bool nextInside = e.group && e.target.empty() && n.parent == e.id;
            d.parent = nextInside ? e.id : n.parent;
            d.depth = nextInside ? e.depth + 1 : n.depth;
        } else {
            d.parent = e.parent;
            d.depth = e.depth;
        }
        return d;
    }
    // Below every row: out of every group.
    d.parent.clear();
    d.depth = 0;
    d.lineY = rows_->totalHeight();
    d.before = entries_.size();
    return d;
}

void ArrangeView::rowDragMove(const std::string& id, bool group, int y) {
    rowDrag_ = id;
    rowDragGroup_ = group;
    rowDrop_ = rowDropAt(y);
    // A group can't go into itself or anything inside it.
    if (group)
        for (std::string p = rowDrop_.parent; !p.empty();) {
            if (p == id) {
                rowDrop_.valid = false;
                break;
            }
            GroupInfo g;
            p = host_.session().group(p, g) ? g.output : std::string();
        }
    rows_->repaint();
}

void ArrangeView::rowDragEnd(int y) {
    if (!rowDrag_) return;
    const std::string id = *rowDrag_;
    const bool group = rowDragGroup_;
    rowDragMove(id, group, y);
    const RowDrop d = rowDrop_;
    rowDrag_.reset();
    rows_->repaint();
    if (!d.valid || locked_) return;
    auto& s = host_.session();
    const std::string output = d.parent.empty() ? s.mixTarget() : d.parent;
    s.beginEdit(group ? "Move group" : "Move track");
    std::string error;
    StripInfo now;
    s.stripInfo(id, now);
    const bool same = now.output == output;
    bool ok = same || s.setOutput(id, output, error);
    std::vector<std::string> moving{id};  // the tracks that move: this one, or every track in the group
    if (group) {
        moving.clear();
        for (const auto& e : entries_)
            if (e.group && e.id == id) moving = e.tracks;
        std::vector<std::string> sortedMoving;
        for (const auto& t : state_.tracks)
            if (std::find(moving.begin(), moving.end(), t.id) != moving.end()) sortedMoving.push_back(t.id);
        moving = sortedMoving;
    }
    if (ok && !moving.empty()) {
        // Their place among the tracks: in front of the first other track at
        // or after where they were dropped, else behind the last one.
        auto isMoving = [&](const std::string& t) { return std::find(moving.begin(), moving.end(), t) != moving.end(); };
        std::vector<std::string> order;
        for (const auto& t : state_.tracks)
            if (!isMoving(t.id)) order.push_back(t.id);
        auto at = [&](const std::string& t) { return static_cast<int>(std::find(order.begin(), order.end(), t) - order.begin()); };
        int index = static_cast<int>(order.size());
        for (size_t i = d.before; i < entries_.size(); ++i) {
            const auto& e = entries_[i];
            if (e.group || !e.target.empty() || isMoving(e.id)) continue;
            index = at(e.id);
            break;
        }
        if (d.into) {
            // Into a group: behind the last track already in it.
            for (const auto& e : entries_)
                if (e.group && e.id == d.parent) {
                    int last = -1;
                    for (const auto& t : e.tracks)
                        if (!isMoving(t) && at(t) < static_cast<int>(order.size())) last = std::max(last, at(t));
                    if (last >= 0) index = last + 1;
                }
        }
        order.insert(order.begin() + index, moving.begin(), moving.end());
        std::vector<std::string> now;
        for (const auto& t : state_.tracks) now.push_back(t.id);
        for (size_t i = 0; i < order.size() && ok; ++i) {
            if (now[i] == order[i]) continue;
            ok = s.moveTrack(order[i], static_cast<int>(i));
            now.erase(std::find(now.begin(), now.end(), order[i]));
            now.insert(now.begin() + static_cast<long>(i), order[i]);
        }
    }
    s.endEdit();
    if (!ok && !error.empty()) host_.log((group ? "Move group: " : "Move track: ") + juce::String(error));
}

void ArrangeView::toggleFolded(const std::string& group) {
    if (!folded_.erase(group)) folded_.insert(group);
    saveFolded();
}

void ArrangeView::foldAll(bool fold) {
    folded_.clear();
    if (fold)
        for (const auto& g : host_.session().groups()) folded_.insert(g.id);
    saveFolded();
}

void ArrangeView::saveFolded() {
    // Kept in the project beside the track heights, so a folded group stays folded.
    auto j = nlohmann::json::parse(host_.session().uiJson(), nullptr, false);
    if (!j.is_object()) j = nlohmann::json::object();
    if (folded_.empty()) j.erase("foldedGroups");
    else j["foldedGroups"] = std::vector<std::string>(folded_.begin(), folded_.end());
    host_.session().setUiJson(j.dump());
    rowKey_.clear();  // rebuild on the next update
    update(state_);
}

void ArrangeView::updateScrollRange() {
    double end = 60.0;
    for (const auto& t : state_.tracks)
        for (const auto& c : t.clips)
            end = std::max(end, host_.session().secondsAt(t.clock, clipEndQuarter(host_.session(), t.clock, c)) + 30.0);
    end = std::max(end, state_.transport.positionSeconds + 30.0);
    const double visible = std::max(1, laneWidth()) / pixelsPerSecond_;
    hScroll_.setRangeLimits(0.0, std::max(end, viewStart_ + visible), juce::dontSendNotification);
    hScroll_.setCurrentRange(viewStart_, visible, juce::dontSendNotification);
}

void ArrangeView::scrollBarMoved(juce::ScrollBar*, double newRangeStart) {
    viewStart_ = std::max(0.0, newRangeStart);
    repaint();
    ruler_->repaint();
    markerLane_->repaint();
    chordLane_->repaint();
    for (auto* r : rows_->order) r->repaint();
}

void ArrangeView::zoom(float factor, float anchorX) {
    if (!(factor > 0.0f) || !std::isfinite(factor)) return;
    // A pointer over the track headers zooms around the lanes' nearest edge.
    anchorX = juce::jlimit(0.0f, static_cast<float>(std::max(0, laneWidth())), anchorX);
    const double anchor = xToSeconds(anchorX);
    pixelsPerSecond_ = juce::jlimit(2.0, 800.0, pixelsPerSecond_ * factor);
    viewStart_ = std::max(0.0, anchor - anchorX / pixelsPerSecond_);
    updateScrollRange();
    scrollBarMoved(&hScroll_, viewStart_);
}

bool ArrangeView::timelineWheel(const juce::MouseEvent& e, const juce::MouseWheelDetails& w, float laneX, bool plainZooms) {
    wheel::Input in;
    in.deltaX = w.deltaX;
    in.deltaY = w.deltaY;
    in.smooth = w.isSmooth;
    in.inertial = w.isInertial;
    in.command = e.mods.isCommandDown() || e.mods.isCtrlDown();
    in.alt = e.mods.isAltDown();
    in.shift = e.mods.isShiftDown();
    in.plainZooms = plainZooms;
    const auto act = wheel::decide(in);
    switch (act.kind) {
        case wheel::Action::Kind::Zoom: zoom(static_cast<float>(act.zoomFactor), laneX); return true;
        case wheel::Action::Kind::Scroll:
            hScroll_.setCurrentRangeStart(viewStart_ + act.scroll * 400.0 / pixelsPerSecond_);
            return true;
        case wheel::Action::Kind::None: return true;
        case wheel::Action::Kind::Pass: break;
    }
    return false;
}

void ArrangeView::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    const auto p = e.getEventRelativeTo(this);
    timelineWheel(p, w, p.position.x - static_cast<float>(laneLeft()), false);
}

void ArrangeView::mouseMagnify(const juce::MouseEvent& e, float scale) {
    zoom(scale, e.getEventRelativeTo(this).position.x - static_cast<float>(laneLeft()));
}

void ArrangeView::resized() {
    auto r = getLocalBounds();
    auto markers = r.removeFromTop(kMarkerHeight);
    auto chords = r.removeFromTop(chordLane_->isVisible() ? kChordHeight : 0);
    auto top = r.removeFromTop(kRulerHeight);
    auto bottom = r.removeFromBottom(12);
    viewport_.setBounds(r);
    const int total = rows_->totalHeight();
    rows_->setSize(r.getWidth() - (total > r.getHeight() ? viewport_.getScrollBarThickness() : 0), std::max(1, total));
    // The ruler and the scroll bar line up with the lanes.
    ruler_->setBounds(top.getX() + laneLeft(), top.getY(), laneWidth(), top.getHeight());
    markerLane_->setBounds(markers.getX() + laneLeft(), markers.getY(), laneWidth(), markers.getHeight());
    chordLane_->setBounds(chords.getX() + laneLeft(), chords.getY(), laneWidth(), chords.getHeight());
    hScroll_.setBounds(bottom.getX() + laneLeft(), bottom.getY(), laneWidth(), bottom.getHeight());
    if (reenable_) {
        const int hx = headerRight_ ? laneLeft() + laneWidth() : 0;
        reenable_->setBounds(hx + headerWidth_ - 176, (kMarkerHeight + kRulerHeight) / 2 - 12, 168, 24);
    }
    rows_->resized();
    updateScrollRange();
}

void ArrangeView::paint(juce::Graphics& g) {
    g.fillAll(T().panel);
    g.setColour(T().textDim);
    g.setFont(juce::FontOptions(12.0f));
    const int hx = headerRight_ ? laneLeft() + laneWidth() : 0;
    const bool reenable = reenable_ && reenable_->isVisible();
    g.drawText("Tracks",
               hx + 8, 0,
               headerWidth_ - 8 - (reenable ? 180 : 0), kRulerHeight + kMarkerHeight, juce::Justification::left, true);
}

// ------------------------------------------------------------------ track layout

int ArrangeView::laneWidth() const {
    const int rowsWidth = rows_ && rows_->getWidth() > 0 ? rows_->getWidth() : getWidth();
    return std::max(1, rowsWidth - headerWidth_);
}

void ArrangeView::setTrackLayout(const nlohmann::json& tracks) {
    trackLayout_ = api::LayoutStore::defaultTracks();
    if (tracks.is_object())
        for (const auto& [k, v] : tracks.items()) trackLayout_[k] = v;
    headerRight_ = trackLayout_.value("header", std::string("left")) == "right";
    headerWidth_ = juce::jlimit(120, 900, trackLayout_.value("width", 380));
    defaultHeight_ = juce::jlimit(kMinRowHeight, kMaxRowHeight, trackLayout_.value("height", 72));
    resized();
    for (auto* r : rows_->order) {
        r->resized();
        r->repaint();
    }
    repaint();
}

void ArrangeView::changeTrackLayout(const std::function<void(nlohmann::json&)>& change) {
    auto t = trackLayout_;
    change(t);
    setTrackLayout(t);
    if (onTrackLayoutChanged) onTrackLayoutChanged(trackLayout_);
}

int ArrangeView::rowHeightOf(const std::string& trackId) const {
    auto it = heights_.find(trackId);
    const int h = it == heights_.end() ? defaultHeight_ : it->second;
    // Takes on lanes: tall enough for every lane.
    const int lanes = takeLanesOf(trackId);
    return lanes > 1 ? std::max(h, std::min(kMaxRowHeight, lanes * kTakeLaneHeight + 18)) : h;
}

int ArrangeView::takeLanesOf(const std::string& trackId) const {
    if (!takesShown_.count(trackId)) return 1;
    for (const auto& t : state_.tracks)
        if (t.id == trackId) {
            int top = 0;
            for (const auto& c : t.clips) top = std::max(top, c.lane);
            return top + 1;
        }
    return 1;
}

void ArrangeView::toggleTakeLanes(const std::string& trackId) {
    if (!takesShown_.erase(trackId)) takesShown_.insert(trackId);
    auto j = nlohmann::json::parse(host_.session().uiJson(), nullptr, false);
    if (!j.is_object()) j = nlohmann::json::object();
    if (takesShown_.empty()) j.erase("takeLanes");
    else j["takeLanes"] = takesShown_;
    host_.session().setUiJson(j.dump());
    heightsSeen_ = host_.session().uiJson();
    resized();
    repaint();
}

void ArrangeView::readHeights() {
    const auto& ui = host_.session().uiJson();
    if (ui == heightsSeen_) return;
    heightsSeen_ = ui;
    heights_.clear();
    const auto j = nlohmann::json::parse(ui, nullptr, false);
    if (j.is_object() && j.contains("trackHeights") && j["trackHeights"].is_object())
        for (const auto& [id, h] : j["trackHeights"].items())
            if (h.is_number()) heights_[id] = juce::jlimit(kMinRowHeight, kMaxRowHeight, h.get<int>());
    folded_.clear();
    if (j.is_object() && j.contains("foldedGroups") && j["foldedGroups"].is_array())
        for (const auto& id : j["foldedGroups"])
            if (id.is_string()) folded_.insert(id.get<std::string>());
    takesShown_.clear();
    if (j.is_object() && j.contains("takeLanes") && j["takeLanes"].is_array())
        for (const auto& id : j["takeLanes"])
            if (id.is_string()) takesShown_.insert(id.get<std::string>());
    autoOpen_.clear();
    autoLanes_.clear();
    if (j.is_object() && j.contains("automationOpen") && j["automationOpen"].is_array())
        for (const auto& id : j["automationOpen"])
            if (id.is_string()) autoOpen_.insert(id.get<std::string>());
    if (j.is_object() && j.contains("automationLanes") && j["automationLanes"].is_object())
        for (const auto& [id, list] : j["automationLanes"].items())
            if (list.is_array())
                for (const auto& t : list)
                    if (t.is_string()) autoLanes_[id].push_back(t.get<std::string>());
    resized();
}

void ArrangeView::saveHeights() {
    auto j = nlohmann::json::parse(host_.session().uiJson(), nullptr, false);
    if (!j.is_object()) j = nlohmann::json::object();
    nlohmann::json h = nlohmann::json::object();
    for (const auto& [id, px] : heights_)
        if (std::find(rowIds_.begin(), rowIds_.end(), id) != rowIds_.end()) h[id] = px;
    if (h.empty()) j.erase("trackHeights");
    else j["trackHeights"] = h;
    host_.session().setUiJson(j.dump());
    heightsSeen_ = host_.session().uiJson();
    resized();
}

void ArrangeView::setRowHeight(const std::string& trackId, int height) {
    height = juce::jlimit(kMinRowHeight, kMaxRowHeight, height);
    if (trackId.empty()) {
        for (const auto& id : rowIds_) heights_[id] = height;
    } else {
        heights_[trackId] = height;
    }
    saveHeights();
}

juce::PopupMenu ArrangeView::headerMenu(const std::string& trackId) {
    using nlohmann::json;
    juce::PopupMenu m;
    const bool open = !locked_;
    auto safe = juce::Component::SafePointer<ArrangeView>(this);
    // A copy right below: the sounds, their settings, the mix strip and (unless asked not to) the clips.
    if (std::any_of(state_.tracks.begin(), state_.tracks.end(), [&](const TrackInfo& t) { return t.id == trackId; })) {
        auto duplicate = [safe, trackId](bool clips) {
            if (!safe) return;
            Session* s = &safe->host_.session();
            // Later: the menu that asked is still on the stack, and the rows are rebuilt by this.
            juce::MessageManager::callAsync([safe, s, trackId, clips] {
                if (safe) s->duplicateTrack(trackId, clips);
            });
        };
        m.addItem("Duplicate track", open, false, [duplicate] { duplicate(true); });
        m.addItem("Duplicate without clips", open, false, [duplicate] { duplicate(false); });
        // A double of a part that plays notes: the same clips an octave (or a fifth) away.
        if (host_.session().transposesWithSong(trackId)) {
            juce::PopupMenu doubles;
            const std::pair<const char*, int> places[] = {{"An octave up", 12}, {"An octave down", -12}, {"A fifth up", 7}, {"Two octaves up", 24}};
            for (const auto& [label, semitones] : places)
                doubles.addItem(label, [safe, trackId, semitones = semitones] {
                    if (!safe) return;
                    Session* s = &safe->host_.session();
                    juce::MessageManager::callAsync([safe, s, trackId, semitones] {
                        std::string error;
                        if (safe && s->doubleTrack(trackId, semitones, error).empty()) safe->host_.log("Double: " + juce::String(error));
                    });
                });
            m.addSubMenu("Double this track", doubles, open);
            // The part itself in another register: every note on the track, the chords and the other tracks left alone.
            juce::PopupMenu moves;
            const std::pair<const char*, int> steps[] = {{"Up an octave", 12}, {"Down an octave", -12}, {"Up a semitone", 1}, {"Down a semitone", -1}};
            for (const auto& [label, semitones] : steps)
                moves.addItem(label, [safe, trackId, semitones = semitones] {
                    if (!safe) return;
                    std::string error;
                    if (safe->host_.session().transposeTrack(trackId, semitones, error) < 0) safe->host_.log("Transpose: " + juce::String(error));
                });
            m.addSubMenu("Move this track's notes", moves, open);
            // This track's part on another instrument and that one's here: the pitched tracks of the same clock.
            juce::PopupMenu trades;
            for (const auto& other : state_.tracks) {
                if (other.id == trackId || !other.holdsType("midi") || !host_.session().transposesWithSong(other.id)) continue;
                bool sameClock = false;
                for (const auto& mine : state_.tracks) sameClock = sameClock || (mine.id == trackId && mine.clock == other.clock);
                if (!sameClock) continue;
                trades.addItem(juce::String(other.name.empty() ? other.id : other.name), [safe, trackId, with = other.id] {
                    if (!safe) return;
                    std::string error;
                    if (safe->host_.session().swapTrackClips(trackId, with, error) < 0) safe->host_.log("Trade parts: " + juce::String(error));
                });
            }
            m.addSubMenu("Trade parts with", trades, open && trades.getNumItems() > 0);
        }
        // Tidying up: the tracks nothing was written on (not offered while the whole project is empty).
        {
            int empty = 0;
            for (const auto& t : state_.tracks) empty += t.clips.empty() ? 1 : 0;
            if (empty > 0 && empty < static_cast<int>(state_.tracks.size()))
                m.addItem(empty == 1 ? juce::String("Remove the track without clips") : "Remove the " + juce::String(empty) + " tracks without clips", open, false, [safe] {
                    if (!safe) return;
                    Session* s = &safe->host_.session();
                    juce::MessageManager::callAsync([safe, s] {
                        std::string error;
                        if (safe && s->removeEmptyTracks(error).empty()) safe->host_.log("Tidy up: " + juce::String(error));
                    });
                });
        }
        // Sounds first: a track named Bass or Strings that still plays the default instrument gets one that fits.
        m.addItem("Choose instruments by the tracks' names", open, false, [safe] {
            if (safe) safe->host_.instrumentsByName();
        });
        // Then a first effect chain: glue on the drums, space on the lead, width on a pad.
        m.addItem("Choose effects by the tracks' names", open, false, [safe] {
            if (safe) safe->host_.effectsByName();
        });
        // A first stereo picture for the whole song: drums, bass and lead in the middle, the rest either side.
        m.addItem("Pan the tracks apart", open, false, [safe] {
            if (!safe) return;
            std::string error;
            const auto moved = safe->host_.session().spreadPans({}, 0.6, error);
            if (!error.empty()) safe->host_.log("Pan: " + juce::String(error));
            else safe->host_.log(moved.empty() ? juce::String("The tracks are already panned apart") : "Panned " + juce::String(static_cast<int>(moved.size())) + " tracks");
        });
        // And a first balance: drums and the tune in front, the bass just under, the accompaniment further back.
        m.addItem("Set rough levels by part", open, false, [safe] {
            if (!safe) return;
            std::string error;
            const auto moved = safe->host_.session().roughLevels({}, error);
            if (!error.empty()) safe->host_.log("Levels: " + juce::String(error));
            else safe->host_.log(moved.empty() ? juce::String("The tracks already sit at these levels") : "Set the level of " + juce::String(static_cast<int>(moved.size())) + (moved.size() == 1 ? " track" : " tracks"));
        });
        // The same by ear: a silent render in the background, then the faders move in one undo step.
        m.addItem("Set levels by listening", open, false, [safe] {
            if (!safe) return;
            std::string error;
            if (safe->host_.session().levelByListening({}, error)) safe->host_.log("Listening to the song: the faders move when it has been heard");
            else safe->host_.log("Levels: " + juce::String(error));
        });
        // The track's own colour: one of the theme's six, or its kind's.
        int colour = -1;
        for (const auto& t : state_.tracks)
            if (t.id == trackId) colour = t.colourIndex;
        juce::PopupMenu colours;
        colours.addItem("Default", open, colour < 0, [safe, trackId] {
            if (safe) safe->host_.session().setTrackColour(trackId, -1);
        });
        for (int c = 0; c < 6; ++c)
            colours.addItem(juce::PopupMenu::Item("Colour " + juce::String(c + 1))
                                .setColour(T().clockColour(c))
                                .setEnabled(open)
                                .setTicked(colour == c)
                                .setAction([safe, trackId, c] {
                                    if (safe) safe->host_.session().setTrackColour(trackId, c);
                                }));
        m.addSubMenu("Colour", colours);
        m.addSeparator();
    }
    // Heights, Pro Tools style: a few sizes, for this track or all of them.
    static const std::pair<const char*, int> kSizes[] = {{"Small", 36}, {"Medium", 72}, {"Large", 120}, {"Extra large", 200}};
    const int now = rowHeightOf(trackId);
    m.addSectionHeader("Height");
    for (const auto& [label, px] : kSizes)
        m.addItem(label, open, now == px, [safe, trackId, px = px] {
            if (safe) safe->setRowHeight(trackId, px);
        });
    m.addItem("Every track this height", open, false, [safe, now] {
        if (safe) safe->setRowHeight({}, now);
    });
    m.addSeparator();

    // Takes and how audio follows tempo.
    const TrackInfo* track = nullptr;
    for (const auto& t : state_.tracks)
        if (t.id == trackId) track = &t;
    m.addItem("Show takes on lanes", true, takesShown_.count(trackId) > 0, [safe, trackId] {
        if (safe) safe->toggleTakeLanes(trackId);
    });
    if (track && track->holdsType("midi")) {
        // Where the track's MIDI also goes: an output device and channel.
        juce::PopupMenu out;
        const auto devices = TrackMidiOut::deviceNames();
        const int channel = track->midiOutputChannel;
        out.addItem("None", open, track->midiOutput.empty(), [safe, trackId] {
            if (safe) safe->host_.session().setMidiOutput(trackId, "", 0);
        });
        for (const auto& name : devices)
            out.addItem(name, open, track->midiOutput == name.toStdString(), [safe, trackId, name, channel] {
                if (safe) safe->host_.session().setMidiOutput(trackId, name.toStdString(), channel);
            });
        if (!track->midiOutput.empty() && !devices.contains(juce::String(track->midiOutput)))
            out.addItem(juce::String(track->midiOutput) + " (not connected)", false, true, nullptr);
        if (devices.isEmpty()) out.addItem("No MIDI outputs found", false, false, nullptr);
        if (!track->midiOutput.empty()) {
            juce::PopupMenu ch;
            const std::string dev = track->midiOutput;
            ch.addItem("Keep each note's channel", open, channel == 0, [safe, trackId, dev] {
                if (safe) safe->host_.session().setMidiOutput(trackId, dev, 0);
            });
            for (int c = 1; c <= 16; ++c)
                ch.addItem("Channel " + juce::String(c), open, channel == c, [safe, trackId, dev, c] {
                    if (safe) safe->host_.session().setMidiOutput(trackId, dev, c);
                });
            out.addSeparator();
            out.addSubMenu(channel == 0 ? juce::String("Channel: as played") : "Channel: " + juce::String(channel), ch);
        }
        // Swing: a few amounts on an eighth or sixteenth grid.
        juce::PopupMenu swing;
        const auto gv = track->groove;
        static const std::pair<const char*, double> kAmounts[] = {
            {"Straight", 0.0}, {"Light (15%)", 0.15}, {"Medium (30%)", 0.3}, {"Heavy (45%)", 0.45}, {"Shuffle (60%)", 0.6}};
        for (const auto& [label, amount] : kAmounts)
            swing.addItem(label, open, std::abs(gv.swing - amount) < 1e-6, [safe, trackId, amount = amount, grid = gv.grid] {
                if (safe) safe->host_.session().setSwing(trackId, amount, grid);
            });
        swing.addSeparator();
        swing.addItem("On eighths", open, gv.grid == 0.5, [safe, trackId, amount = gv.swing] {
            if (safe) safe->host_.session().setSwing(trackId, amount, 0.5);
        });
        swing.addItem("On sixteenths", open, gv.grid == 0.25, [safe, trackId, amount = gv.swing] {
            if (safe) safe->host_.session().setSwing(trackId, amount, 0.25);
        });
        m.addSubMenu(gv.active() ? "Swing: " + juce::String(juce::roundToInt(gv.swing * 100)) + "% on " +
                                       (gv.grid == 0.25 ? "16ths" : "8ths")
                                 : juce::String("Swing: straight"),
                     swing);
        m.addSubMenu(track->midiOutput.empty() ? juce::String("MIDI output: none")
                                               : "MIDI output: " + juce::String(track->midiOutput),
                     out);
        // MPE: how far a full bend goes on the channels of notes with their own expression.
        juce::PopupMenu bend;
        for (const int semitones : {2, 12, 24, 48, 96})
            bend.addItem(juce::String(semitones) + (semitones == 48 ? " semitones (MPE default)" : " semitones"), open,
                         track->mpeBendRange == semitones, [safe, trackId, semitones] {
                             if (safe) safe->host_.session().setMpeBendRange(trackId, semitones);
                         });
        m.addSubMenu("MPE bend range: " + juce::String(track->mpeBendRange), bend);
    }
    m.addItem("Show automation lanes (A)", true, automationShown(trackId), [safe, trackId] {
        if (safe) safe->toggleAutomation(trackId);
    });
    if (track && !track->holdsSignal) {
        // Freeze: play a render of the track and rest its instrument and inserts.
        auto report = [safe](const char* what, bool ok, const std::string& error) {
            if (safe && !ok) safe->host_.log(juce::String("Couldn't ") + what + ": " + juce::String(error));
        };
        if (track->freezing >= 0.0) {
            m.addItem("Cancel rendering", true, false, [safe, trackId] {
                if (safe) safe->host_.session().cancelFreeze(trackId);
            });
        } else if (track->frozen) {
            if (track->frozenStale)
                m.addItem("Freeze again (out of date)", open, false, [safe, trackId, report] {
                    std::string error;
                    if (safe) report("freeze", safe->host_.session().freezeTrack(trackId, 2.0, 0.0, error), error);
                });
            m.addItem("Unfreeze", open, false, [safe, trackId, report] {
                std::string error;
                if (safe) report("unfreeze", safe->host_.session().unfreezeTrack(trackId, error), error);
            });
        } else {
            m.addItem("Freeze", open && !track->clips.empty(), false, [safe, trackId, report] {
                std::string error;
                if (safe) report("freeze", safe->host_.session().freezeTrack(trackId, 2.0, 0.0, error), error);
            });
        }
        m.addItem("Bounce in place (new audio track)", open && track->freezing < 0.0 && !track->clips.empty(), false,
                  [safe, trackId, report] {
                      std::string error;
                      if (safe) report("bounce", safe->host_.session().bounceTrack(trackId, 2.0, 0.0, error), error);
                  });
    }
    if (track && std::find(track->holds.begin(), track->holds.end(), "audio") != track->holds.end()) {
        juce::PopupMenu player;
        const bool vari = track->player == ClipPlayer::Varispeed;
        player.addItem("Stretch: keep pitch when the tempo changes", open, !vari, [safe, trackId] {
            if (safe) safe->host_.session().setPlayer(trackId, ClipPlayer::Stretch);
        });
        player.addItem("Varispeed: pitch follows speed, like tape", open, vari, [safe, trackId] {
            if (safe) safe->host_.session().setPlayer(trackId, ClipPlayer::Varispeed);
        });
        m.addSubMenu(vari ? "Clip player: varispeed" : "Clip player: stretch", player);
    }
    m.addSeparator();

    // The header: its side, and each control's place.
    juce::PopupMenu header;
    header.addItem("Header on the left", open, !headerRight_, [safe] {
        if (safe) safe->changeTrackLayout([](json& t) { t["header"] = "left"; });
    });
    header.addItem("Header on the right", open, headerRight_, [safe] {
        if (safe) safe->changeTrackLayout([](json& t) { t["header"] = "right"; });
    });
    header.addSeparator();
    header.addSectionHeader("Controls");
    static const std::map<std::string, const char*> kLabels = {
        {"name", "Name"},       {"clock", "Clock"},        {"arm", "Record arm"}, {"mute", "Mute"},
        {"solo", "Solo"},       {"volume", "Volume"},      {"input", "Input"},    {"monitor", "Monitoring"},
        {"instrument", "Instrument"}, {"fx", "Devices (FX)"}, {"edit", "Plugin windows"}, {"remove", "Remove"},
        {"meter", "Meter"},     {"kind", "Kind"}};
    const auto& els = trackLayout_["elements"];
    for (const auto& [id, defaultWidth] : api::LayoutStore::trackElements()) {
        json cur;
        for (const auto& e : els)
            if (e.value("id", std::string()) == id) cur = e;
        const bool shown = !cur.is_null();
        const auto label = kLabels.count(id) ? juce::String(kLabels.at(id)) : juce::String(id);
        juce::PopupMenu sub;
        sub.addItem(shown ? "Hide" : "Show", open, false, [safe, id = id] {
            if (!safe) return;
            safe->changeTrackLayout([&](json& t) {
                auto& list = t["elements"];
                for (auto it = list.begin(); it != list.end(); ++it)
                    if (it->value("id", std::string()) == id) {
                        list.erase(it);
                        return;
                    }
                list.push_back({{"id", id}, {"row", 1}, {"align", "left"}});
            });
        });
        if (shown) {
            sub.addSeparator();
            const auto align = cur.value("align", std::string("left"));
            for (const char* a : {"left", "right", "fill"}) {
                const juce::String alabel = juce::String("Align ") + a;
                sub.addItem(alabel, open, align == a, [safe, id = id, a = std::string(a)] {
                    if (!safe) return;
                    safe->changeTrackLayout([&](json& t) {
                        for (auto& e : t["elements"])
                            if (e.value("id", std::string()) == id) e["align"] = a;
                    });
                });
            }
            sub.addSeparator();
            const int row = cur.value("row", 1);
            for (int r = 1; r <= 3; ++r)
                sub.addItem("Row " + juce::String(r), open, row == r, [safe, id = id, r] {
                    if (!safe) return;
                    safe->changeTrackLayout([&](json& t) {
                        for (auto& e : t["elements"])
                            if (e.value("id", std::string()) == id) e["row"] = r;
                    });
                });
        }
        header.addSubMenu(label, sub, true, nullptr, shown);
    }
    m.addSubMenu("Track header", header);
    if (locked_) m.addSectionHeader("Show-safe: the layout is locked");
    return m;
}

std::string ArrangeView::referenceClock() const {
    for (const auto& t : state_.tracks)
        if (t.id == selectedTrack_) return t.clock;
    return state_.clocks.empty() ? std::string() : state_.clocks.front().id;
}

double ArrangeView::snapQuarter(const std::string& clock, double q, bool free) const {
    if (free || !snap::on()) return q;
    const ClockInfo* c = findClock(state_, clock);
    if (!c || !c->map) return q;
    const Meter m = c->map->meterAt(q);
    const double beatSeconds = 60.0 / std::max(1.0, c->bpm) * m.quartersPerMeterBeat();
    return snap::toGrid(q, c->map->barStartAtOrBefore(q), m.quartersPerBar(), m.quartersPerMeterBeat(),
                        beatSeconds * pixelsPerSecond_);
}

double ArrangeView::snapSeconds(double seconds, bool free) const {
    if (free || !snap::on()) return seconds;
    const auto clock = referenceClock();
    if (!findClock(state_, clock)) return seconds;
    auto& session = host_.session();
    return std::max(0.0, session.secondsAt(clock, snapQuarter(clock, session.quarterAt(clock, seconds), false)));
}

void ArrangeView::setTimeSelection(double a, double b, std::vector<std::string> tracks) {
    selStart_ = std::min(a, b);
    selEnd_ = std::max(a, b);
    selTracks_ = std::move(tracks);
    repaint();
    ruler_->repaint();
    markerLane_->repaint();
    chordLane_->repaint();
    for (auto* r : rows_->order) r->repaint();
}

void ArrangeView::clearTimeSelection() {
    if (selEnd_ <= selStart_) return;
    setTimeSelection(0.0, 0.0);
}

std::optional<std::pair<double, double>> ArrangeView::loopCandidate() const {
    if (selEnd_ - selStart_ > 1e-3) return std::make_pair(selStart_, selEnd_);
    for (const auto& t : state_.tracks)
        for (const auto& c : t.clips)
            if (c.id == selectedClip_) {
                auto& s = host_.session();
                return std::make_pair(s.secondsAt(t.clock, c.start), s.secondsAt(t.clock, clipEndQuarter(s, t.clock, c)));
            }
    return std::nullopt;
}

void ArrangeView::setLocked(bool locked) {
    if (locked_ == locked) return;
    locked_ = locked;
    update(state_);
    repaint();
}

bool ArrangeView::keyPressed(const juce::KeyPress& key) {
    if (key == juce::KeyPress::escapeKey && selEnd_ > selStart_) {
        clearTimeSelection();
        return true;
    }
    // A: the selected track's automation lanes.
    if (key == juce::KeyPress('a') && !selectedTrack_.empty()) {
        toggleAutomation(selectedTrack_);
        return true;
    }
    // Split, duplicate and delete are window commands (editable in
    // Settings > Shortcuts); they call the functions below.
    return false;
}

bool ArrangeView::hasSelectedClip() const {
    for (const auto& t : state_.tracks)
        for (const auto& c : t.clips)
            if (c.id == selectedClip_) return true;
    return false;
}

bool ArrangeView::isSelected(const std::string& clipId) const {
    if (clipId.empty() || selectedClip_.empty()) return false;
    return clipId == selectedClip_ || moreClips_.count(clipId) > 0;
}

void ArrangeView::selectOnly(const std::string& clipId) {
    selectedClip_ = clipId;
    moreClips_.clear();
    rowsFocused_ = false;
}

void ArrangeView::toggleSelected(const std::string& clipId) {
    rowsFocused_ = false;
    if (selectedClip_.empty()) {
        selectOnly(clipId);
    } else if (clipId == selectedClip_) {
        selectedClip_.clear();
        if (!moreClips_.empty()) {
            selectedClip_ = *moreClips_.begin();
            moreClips_.erase(moreClips_.begin());
        }
    } else if (!moreClips_.erase(clipId)) {
        moreClips_.insert(clipId);
    }
}

std::vector<Session::ClipRef> ArrangeView::selectedClipRefs() const {
    std::vector<Session::ClipRef> out;
    if (selectedClip_.empty()) return out;
    for (const auto& t : state_.tracks)
        for (const auto& c : t.clips)
            if (c.id == selectedClip_) out.insert(out.begin(), {t.id, c.id});
            else if (moreClips_.count(c.id)) out.push_back({t.id, c.id});
    return out;
}

std::vector<std::string> ArrangeView::tracksBetween(int y0, int y1) const {
    if (y0 > y1) std::swap(y0, y1);
    std::vector<std::string> out;
    for (auto* r : rows_->rows)
        if (r->getBottom() > y0 && r->getY() <= y1) out.push_back(r->trackId());
    return out;
}

std::vector<std::string> ArrangeView::rangeTracks() const {
    if (!selTracks_.empty()) return selTracks_;
    std::vector<std::string> out;
    for (const auto& t : state_.tracks)
        if (!t.holdsSignal) out.push_back(t.id);
    return out;
}

bool ArrangeView::canJoin() const {
    if (locked_) return false;
    if (hasTimeSelection()) return true;
    const auto refs = selectedClipRefs();
    for (size_t i = 0; i < refs.size(); ++i)
        for (size_t j = i + 1; j < refs.size(); ++j)
            if (refs[i].track == refs[j].track) return true;
    return false;
}

std::vector<std::string> ArrangeView::joinOnTrack(const std::string& trackId, const std::vector<std::string>& clipIds) {
    Session& s = host_.session();
    std::vector<std::string> midi, audio, made;
    for (const auto& t : state_.tracks)
        if (t.id == trackId)
            for (const auto& c : t.clips)
                if (std::find(clipIds.begin(), clipIds.end(), c.id) != clipIds.end() && !c.muted)
                    (c.type == Clip::Type::Midi ? midi : audio).push_back(c.id);
    for (const auto* ids : {&midi, &audio}) {
        if (ids->size() < 2) continue;
        std::string error;
        const std::string id = s.joinClips(trackId, *ids, error);
        if (id.empty()) host_.log("Couldn't join clips: " + juce::String(error));
        else made.push_back(id);
    }
    return made;
}

bool ArrangeView::editSelectedClip(ClipEdit edit) {
    if (locked_) return false;
    Session& s = host_.session();
    if (edit == ClipEdit::Split && hasTimeSelection()) {
        const auto cut = s.splitClipsAt(s.clipsBetween(rangeTracks(), selStart_, selEnd_), {selStart_, selEnd_});
        repaint();
        return !cut.empty();
    }
    if (edit == ClipEdit::Join) {
        std::vector<std::string> made;
        s.beginEdit("Join clips");
        if (hasTimeSelection()) {
            // Cut at the selection's edges, then join what is inside, track by track.
            const auto tracks = rangeTracks();
            s.splitClipsAt(s.clipsBetween(tracks, selStart_, selEnd_), {selStart_, selEnd_});
            state_ = s.state();
            for (const auto& t : tracks) {
                std::vector<std::string> inside;
                for (const auto& r : s.clipsBetween({t}, selStart_, selEnd_)) inside.push_back(r.clip);
                for (const auto& id : joinOnTrack(t, inside)) made.push_back(id);
            }
        } else {
            std::map<std::string, std::vector<std::string>> byTrack;
            for (const auto& r : selectedClipRefs()) byTrack[r.track].push_back(r.clip);
            for (const auto& [t, ids] : byTrack)
                for (const auto& id : joinOnTrack(t, ids)) made.push_back(id);
        }
        s.endEdit();
        if (!made.empty()) {
            selectOnly(made.front());
            for (size_t i = 1; i < made.size(); ++i) moreClips_.insert(made[i]);
        }
        repaint();
        return !made.empty();
    }
    if (selectedClip_.empty()) return false;
    if (edit == ClipEdit::Split) {
        const auto cut = s.splitClipsAt(selectedClipRefs(), {state_.transport.positionSeconds});
        repaint();
        return !cut.empty();
    }
    if (edit == ClipEdit::Delete) {
        const auto refs = selectedClipRefs();
        if (refs.empty()) return false;
        s.beginEdit("Delete clips");
        for (const auto& r : refs) s.removeClip(r.track, r.clip);
        s.endEdit();
        selectOnly({});
        repaint();
        return true;
    }
    for (const auto& t : state_.tracks)
        for (const auto& c : t.clips) {
            if (c.id != selectedClip_) continue;
            selectOnly(s.duplicateClip(t.id, c.id, clipEndQuarter(s, t.clock, c)));
            repaint();
            return true;
        }
    return false;
}

double ArrangeView::quantizeGrid(const std::string& clockId, double atQuarter) const {
    const ClockInfo* clock = findClock(state_, clockId);
    if (snap::grid() == snap::Grid::Adaptive || !clock || !clock->map) return 0.25;
    const Meter m = clock->map->meterAt(atQuarter);
    return snap::step(snap::grid(), m.quartersPerBar(), m.quartersPerMeterBeat(), 0.0);
}

void ArrangeView::warpAction(const std::string& track, const std::string& clipId, int action, int marker, double playQuarter) {
    Session& s = host_.session();
    auto find = [&]() -> std::optional<Clip> {
        for (const auto& t : s.state().tracks)
            if (t.id == track)
                for (const auto& c : t.clips)
                    if (c.id == clipId) return c;
        return std::nullopt;
    };
    std::string clock;
    for (const auto& t : state_.tracks)
        if (t.id == track) clock = t.clock;
    std::string error;
    bool ok = true;
    s.beginEdit(action == 2 ? "Quantize audio" : "Warp");
    if (action == 0) {
        // A marker where the playhead is: it pins that moment, ready to be dragged.
        s.setClipStretch(track, clipId, true);  // no change when it follows the tempo already
        if (const auto c = find(); c && c->audio) {
            auto points = c->warp;
            double cq = c->offset + playQuarter - c->start;
            if (c->loopLength > 0) cq -= std::floor(cq / c->loopLength) * c->loopLength;
            if (points.empty()) {
                // Pin the two ends too, so moving the marker leaves them where they are.
                const double sr = c->audio->sampleRate, total = static_cast<double>(c->audio->numFrames());
                const double a = c->loopLength > 0 ? 0.0 : c->offset, b = c->loopLength > 0 ? c->loopLength : c->offset + c->length;
                for (double q : {a, b}) {
                    const double f = std::clamp(c->sourceFrameAt(q), 0.0, total);
                    points.push_back({c->contentQuarterAt(f), f / sr});
                }
            }
            points.push_back({cq, c->sourceFrameAt(cq) / c->audio->sampleRate});
            std::sort(points.begin(), points.end(), [](const WarpPoint& x, const WarpPoint& y) { return x.quarter < y.quarter; });
            points.erase(std::unique(points.begin(), points.end(),
                                     [](const WarpPoint& x, const WarpPoint& y) { return std::fabs(x.quarter - y.quarter) < 0.02; }),
                         points.end());
            ok = s.setClipWarp(track, clipId, std::move(points), error);
        }
    } else if (action == 1 || action == 2) {
        const auto c = find();
        ok = c && s.warpClipToGrid(track, clipId, quantizeGrid(clock, c->start), action == 2 ? 1.0 : 0.0, 0.5, error) >= 0;
    } else if (action == 3) {
        if (const auto c = find(); c && marker >= 0 && marker < static_cast<int>(c->warp.size())) {
            auto points = c->warp;
            points.erase(points.begin() + marker);
            ok = s.setClipWarp(track, clipId, std::move(points), error);
        }
    } else if (action == 4) {
        ok = s.setClipWarp(track, clipId, {}, error);
    }
    s.endEdit();
    if (!ok && !error.empty()) host_.log("Couldn't warp: " + juce::String(error));
    repaint();
}

bool ArrangeView::canCrossfade() const {
    if (locked_) return false;
    for (const auto& ref : selectedClipRefs())
        for (const auto& t : state_.tracks)
            if (t.id == ref.track)
                for (const auto& c : t.clips)
                    if (c.id == ref.clip && c.type == Clip::Type::Audio && !c.stretch) return true;
    return false;
}

bool ArrangeView::crossfadeSelection(double seconds) {
    if (!canCrossfade()) return false;
    Session& s = host_.session();
    int made = 0;
    std::string error, lastError;
    s.beginEdit("Crossfade");
    for (const auto& ref : selectedClipRefs()) {
        if (s.crossfadeClip(ref.track, ref.clip, seconds, error)) ++made;
        else lastError = error;
    }
    s.endEdit();
    // With several clips selected the last one usually has nothing after it: only a total miss is worth a line.
    if (made == 0 && !lastError.empty()) host_.log("Couldn't crossfade: " + juce::String(lastError));
    return made > 0;
}

bool ArrangeView::canQuantize() const {
    if (locked_) return false;
    for (const auto& ref : selectedClipRefs())
        for (const auto& t : state_.tracks)
            if (t.id == ref.track)
                for (const auto& c : t.clips)
                    if (c.id == ref.clip && c.type == Clip::Type::Midi) return true;
    return false;
}

bool ArrangeView::quantizeSelection(double strength) {
    if (!canQuantize()) return false;
    Session& s = host_.session();
    int changed = 0;
    s.beginEdit("Quantize");
    for (const auto& ref : selectedClipRefs())
        for (const auto& t : state_.tracks) {
            if (t.id != ref.track) continue;
            for (const auto& c : t.clips) {
                if (c.id != ref.clip || c.type != Clip::Type::Midi) continue;
                QuantizeOptions o;
                o.strength = strength;
                o.grid = quantizeGrid(t.clock, c.start);
                changed += std::max(0, s.quantizeClip(ref.track, ref.clip, o));
            }
        }
    s.endEdit();
    return changed > 0;
}

bool ArrangeView::canBounce() const {
    if (locked_) return false;
    if (hasTimeSelection()) return true;
    return !selectedClipRefs().empty();
}

bool ArrangeView::bounceSelection(bool sameTrack) {
    if (locked_) return false;
    Session& s = host_.session();
    std::map<std::string, Session::BounceRange> jobs;
    if (hasTimeSelection()) {
        for (const auto& r : s.clipsBetween(rangeTracks(), selStart_, selEnd_)) {
            auto& b = jobs[r.track];
            b.from = selStart_;
            b.to = selEnd_;
        }
    } else {
        for (const auto& r : selectedClipRefs()) {
            auto& b = jobs[r.track];
            b.clips.push_back(r.clip);
            b.tail = 1.0;  // the instrument's release and the inserts' tails
        }
    }
    bool any = false;
    for (auto& [track, range] : jobs) {
        range.sameTrack = sameTrack;
        std::string error;
        if (s.bounceRange(track, range, error)) any = true;
        else host_.log("Couldn't bounce: " + juce::String(error));
    }
    return any;
}

void ArrangeView::setSplitTool(bool on) {
    splitTool_ = on;
    for (auto* r : rows_->rows) r->setMouseCursor(juce::MouseCursor::NormalCursor);
    repaint();
}

bool ArrangeView::copySelectedClip() {
    for (const auto& t : state_.tracks)
        for (const auto& c : t.clips)
            if (c.id == selectedClip_) {
                clipboard_ = Copied{t.id, c};
                return true;
            }
    return false;
}

bool ArrangeView::pasteClip(double atSeconds) {
    if (locked_ || !clipboard_) return false;
    Session& s = host_.session();
    const Clip& c = clipboard_->clip;
    const bool midi = c.type == Clip::Type::Midi;
    // The target: the selected track when it holds this kind of clip, else
    // the track the clip came from.
    const TrackInfo* target = nullptr;
    const TrackInfo* source = nullptr;
    for (const auto& t : state_.tracks) {
        if (t.id == clipboard_->track) source = &t;
        if (t.id == selectedTrack_ && t.holdsType(midi ? "midi" : "audio")) target = &t;
    }
    if (!target) target = source;
    if (!target) return false;
    const double at = s.quarterAt(target->clock, atSeconds >= 0.0 ? atSeconds : snapSeconds(state_.transport.positionSeconds, false));
    std::string id;
    if (midi) {
        id = s.addMidiClip(target->id, at, c.length, c.notes);
        if (!id.empty() && !c.controls.empty()) s.setClipControls(target->id, id, c.controls);
        if (!id.empty() && c.loopLength > 0.0) s.setClipLoop(target->id, id, c.loopLength);
    } else {
        bool sourceHasIt = false;
        if (source)
            for (const auto& x : source->clips) sourceHasIt = sourceHasIt || x.id == c.id;
        if (target == source && sourceHasIt) {
            id = s.duplicateClip(target->id, c.id, at);
        } else {
            std::string error;
            id = s.addAudioClip(target->id, c.file, at, error);
        }
    }
    if (id.empty()) return false;
    selectedClip_ = id;
    selectedTrack_ = target->id;
    // Move on to the end of the new clip, so the next paste follows it.
    const auto after = s.state();
    for (const auto& t : after.tracks)
        if (t.id == target->id)
            for (const auto& x : t.clips)
                if (x.id == id) s.locateSeconds(s.secondsAt(t.clock, clipEndQuarter(s, t.clock, x)));
    repaint();
    return true;
}

double ArrangeView::contentEndSeconds() const {
    double end = 0.0;
    for (const auto& t : state_.tracks)
        for (const auto& c : t.clips)
            end = std::max(end, host_.session().secondsAt(t.clock, clipEndQuarter(host_.session(), t.clock, c)));
    return end;
}

void ArrangeView::zoomBy(float factor) {
    // Around the playhead when it is in view, else the left edge.
    const float px = secondsToX(state_.transport.positionSeconds);
    zoom(factor, px >= 0.0f && px <= static_cast<float>(laneWidth()) ? px : 0.0f);
}

void ArrangeView::addMarkerAtPlayhead() {
    if (locked_) return;
    host_.session().addMarker(state_.transport.positionSeconds);
    markerLane_->repaint();
}

// Asks for the song's form ("Intro 4 | Verse 8 | Chorus 8") and lays it out as markers from the bar at `seconds`.
void ArrangeView::typeSongForm(double seconds, const std::string& now) {
    auto* w = new juce::AlertWindow("Type the song's sections", "A name and a number of bars each:  Intro 4 | Verse 8 | Chorus 8",
                                    juce::MessageBoxIconType::NoIcon);
    w->addTextEditor("form", juce::String(now), "Sections");
    w->addButton("Write", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    w->enterModalState(true, juce::ModalCallbackFunction::create([safe = juce::Component::SafePointer<ArrangeView>(this), w, seconds, edit = !now.empty()](int ok) {
                           if (!safe || !ok) return;
                           const auto text = w->getTextEditorContents("form").trim().toStdString();
                           if (text.empty()) return;
                           std::string error;
                           if (safe->host_.session().writeSongForm(safe->referenceClock(), text, seconds, error, edit).empty())
                               safe->host_.log("Sections: " + juce::String(error));
                           safe->markerLane_->repaint();
                       }),
                       true);
    if (auto* field = w->getTextEditor("form")) field->grabKeyboardFocus();
}

void ArrangeView::typeSketchForm(const std::string& markerId) {
    auto* w = new juce::AlertWindow("Sketch a song", "The sections in order, with | between them",
                                    juce::MessageBoxIconType::NoIcon);
    w->addTextEditor("form", "Intro | Verse | Chorus | Verse | Chorus | Bridge | Chorus | Outro", "Sections");
    w->addButton("Sketch", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    w->enterModalState(true, juce::ModalCallbackFunction::create([safe = juce::Component::SafePointer<ArrangeView>(this), w, markerId](int ok) {
                           if (!safe || !ok) return;
                           std::vector<std::string> names;
                           juce::StringArray parts;
                           parts.addTokens(w->getTextEditorContents("form"), "|,\n", "");
                           for (const auto& part : parts)
                               if (part.trim().isNotEmpty()) names.push_back(part.trim().toStdString());
                           if (names.empty()) return;
                           std::string error;
                           if (safe->host_.session().sketchSong(markerId, error, "song", names).empty()) safe->host_.log("Sketch: " + juce::String(error));
                           safe->markerLane_->repaint();
                           safe->repaint();
                       }),
                       true);
    if (auto* field = w->getTextEditor("form")) field->grabKeyboardFocus();
}

void ArrangeView::timelineMenu(double seconds, bool free, const std::string& trackId) {
    const double at = snapSeconds(std::max(0.0, seconds), free);
    const bool open = !locked_;
    const TrackInfo* track = nullptr;
    for (const auto& t : state_.tracks)
        if (t.id == trackId) track = &t;
    // One bar of the reference clock from `from`, for a loop that has no other end yet.
    auto barFrom = [this](double from, int direction) {
        auto& s = host_.session();
        const auto clock = referenceClock();
        const ClockInfo* c = findClock(state_, clock);
        if (!c || !c->map) return std::max(0.0, from + direction * 2.0);
        const double q = s.quarterAt(clock, from);
        return std::max(0.0, s.secondsAt(clock, q + direction * c->map->meterAt(q).quartersPerBar()));
    };
    const auto& tr = state_.transport;
    const bool hasLoop = tr.loopEndSeconds > tr.loopStartSeconds;
    auto safe = juce::Component::SafePointer<ArrangeView>(this);

    juce::PopupMenu m;
    m.addItem("Add marker here", open, false, [safe, at] {
        if (!safe) return;
        safe->host_.session().addMarker(at);
        safe->markerLane_->repaint();
    });
    m.addItem("Type the song's sections...", open, false, [safe, at] {
        if (safe) safe->typeSongForm(at);
    });
    // A song arranged without markers: one where the set of playing tracks changes.
    if (host_.session().markers().empty())
        m.addItem("Mark the sections where the tracks change", open, false, [safe] {
            if (!safe) return;
            std::string error;
            if (safe->host_.session().markSectionsFromClips(safe->referenceClock(), error).empty())
                safe->host_.log("Mark sections: " + juce::String(error));
            safe->markerLane_->repaint();
        });
    // Sections that only have letters: names from how full each one is.
    if (host_.session().markers().size() >= 2)
        m.addItem("Name the sections by how full they are", open, false, [safe] {
            if (!safe) return;
            std::string error;
            const auto renamed = safe->host_.session().nameSectionsByParts(safe->referenceClock(), error);
            if (renamed.empty()) safe->host_.log("Name sections: " + juce::String(error));
            else safe->host_.log("Named " + juce::String(static_cast<int>(renamed.size())) + (renamed.size() == 1 ? " section" : " sections"));
            safe->markerLane_->repaint();
        });
    // A song whose parts all play throughout: the sections' names say who sits out where.
    if (!host_.session().markers().empty())
        m.addItem("Let parts sit out by section name", open, false, [safe] {
            if (!safe) return;
            std::vector<signalbox::Session::SectionSitOut> rows;
            std::string error;
            const int clips = safe->host_.session().arrangeBySectionNames(rows, error);
            if (clips < 0) safe->host_.log("Arrange: " + juce::String(error));
            else if (clips == 0) {
                bool known = false;
                for (const auto& marker : safe->host_.session().markers()) known = known || signalbox::Session::sectionNameSitsOut(marker.name);
                safe->host_.log(known ? "The sections are already arranged by their names" : "No section is called Intro, Verse, Bridge or Outro to go by");
            }
            else safe->host_.log("Parts now sit out in " + juce::String(static_cast<int>(rows.size())) + (rows.size() == 1 ? " section" : " sections"));
            safe->repaint();
        });
        // The same idea for how hard the sections play: verses under the choruses, the intro and bridge lower still.
    if (!host_.session().markers().empty())
        m.addItem("Play the sections softer or louder by their names", open, false, [safe] {
            if (!safe) return;
            std::vector<signalbox::Session::SectionLevel> rows;
            std::string error;
            const int notes = safe->host_.session().dynamicsBySectionNames(rows, error);
            if (notes < 0) safe->host_.log("Dynamics: " + juce::String(error));
            else if (notes == 0) safe->host_.log("The sections already sit at their levels");
            else safe->host_.log("Set the level of " + juce::String(static_cast<int>(rows.size())) + (rows.size() == 1 ? " section" : " sections") + " by name");
            safe->repaint();
        });
    // And for what the sections play: thinner drums in the verses, a second verse that is not the first again, a
    // stop before the last chorus and that chorus doubled an octave up.
    if (!host_.session().markers().empty())
        m.addItem("Set the verses and the last chorus apart", open, false, [safe] {
            if (!safe) return;
            std::vector<signalbox::Session::SectionVariation> rows;
            std::string error;
            const int changes = safe->host_.session().varySectionsByName(rows, error);
            if (changes < 0) safe->host_.log("Sections: " + juce::String(error));
            else if (changes == 0) safe->host_.log("The sections are already set apart");
            else safe->host_.log("Made " + juce::String(changes) + (changes == 1 ? " change" : " changes") + " to the verses and the last chorus");
            safe->repaint();
        });
    // Before anything is written: the chord chart on the clipboard becomes a whole song on the tracks that are there.
    {
        bool blank = !state_.tracks.empty();
        for (const auto& t : state_.tracks) blank = blank && t.clips.empty();
        if (blank) {
            // The same chart in eighteen feels: the beat, what the chord player does and how the bass moves.
            juce::PopupMenu styles;
            const std::pair<const char*, const char*> kStyles[] = {{"As a rock song", "rock"},   {"As a ballad", "ballad"}, {"As a disco track", "disco"},
                                                                   {"As a reggae tune", "reggae"}, {"As a bossa nova", "bossa"}, {"As a swing tune", "swing"},
                                                                   {"As a house track", "house"}, {"As a hip-hop beat", "hiphop"}, {"As a shuffle", "shuffle"},
                                                                   {"As a Motown song", "motown"}, {"As a funk tune", "funk"}, {"As a reggaeton track", "reggaeton"}, {"As a trap beat", "trap"},
                                                                   {"As a waltz", "waltz"}, {"As a 6/8 ballad", "sixeight"}, {"As a slow blues in 12/8", "twelveeight"}, {"As a tune in 5/4", "fivefour"}, {"As a tune in 7/8", "seveneight"}};
            // A chart whose first line names its meter is offered only the feels that play in it.
            int chartRoot = -1, chartNum = 0, chartDen = 0;
            std::string chartScale;
            double chartBpm = 0.0;
            Session::chartHeader(juce::SystemClipboard::getTextFromClipboard().toStdString(), chartRoot, chartScale, chartBpm, chartNum, chartDen);
            for (const auto& [label, id] : kStyles)
                styles.addItem(label, chartNum == 0 || Session::songStyleFitsMeter(id, chartNum, chartDen), false, [safe, style = juce::String(id)] {
                    if (!safe) return;
                    safe->host_.songFromChart(juce::SystemClipboard::getTextFromClipboard(), style);
                    safe->repaint();
                });
            m.addSubMenu("Sketch a song from the chord chart on the clipboard", styles,
                         open && juce::SystemClipboard::getTextFromClipboard().containsNonWhitespaceChars());
            // No chart to hand: each style brings a progression it is known for, in the clock's key when it has one.
            if (!state_.clocks.empty()) {
                juce::PopupMenu scratch;
                const auto key = state_.clocks.front().keyAt(0.0);
                const int root = key.second.empty() ? -1 : ((key.first % 12) + 12) % 12;
                for (const auto& [label, id] : kStyles)
                    scratch.addItem(juce::String(label).fromFirstOccurrenceOf("As ", false, false).replaceSection(0, 1, "A"),
                                    [safe, root, style = std::string(id)] {
                                        if (!safe) return;
                                        std::string error;
                                        // Each pick of a feel brings its next progression, so a sketch undone and asked for again is another song.
                                        static std::map<std::string, int> turns;
                                        const std::string chart = Session::stockChart(style, root, error, turns[style]++, true);
                                        if (chart.empty()) safe->host_.log("Sketch: " + juce::String(error));
                                        else safe->host_.songFromChart(chart, style);
                                        safe->repaint();
                                    });
                m.addSubMenu("Sketch a song from scratch", scratch, open);
            }
        } else if (!state_.clocks.empty()) {
            // A song whose drums play a stock beat can be heard another way: the beat, the chords and the bass change where they stand.
            const std::string clock = state_.clocks.front().id;
            const std::string now = host_.session().songStyleInUse(clock);
            if (!now.empty()) {
                juce::PopupMenu styles;
                static bool styleTempo = false;
                const std::pair<const char*, const char*> kStyles[] = {{"A rock song", "rock"},   {"A ballad", "ballad"}, {"A disco track", "disco"},
                                                                       {"A reggae tune", "reggae"}, {"A bossa nova", "bossa"}, {"A swing tune", "swing"},
                                                                       {"A house track", "house"},   {"A hip-hop beat", "hiphop"}, {"A shuffle", "shuffle"},
                                                                       {"A Motown song", "motown"},  {"A funk tune", "funk"}, {"A reggaeton track", "reggaeton"}, {"A trap beat", "trap"},
                                                                       {"A waltz", "waltz"}, {"A 6/8 ballad", "sixeight"}, {"A slow blues in 12/8", "twelveeight"}, {"A tune in 5/4", "fivefour"}, {"A tune in 7/8", "seveneight"}};
                for (const auto& [label, id] : kStyles)
                    styles.addItem(label, now != id && Session::songStyleBeats(id) == Session::songStyleBeats(now), now == id, [safe, clock, style = std::string(id)] {
                        if (!safe) return;
                        std::vector<Session::ChordPartClip> changed;
                        std::string error;
                        const int clips = safe->host_.session().restyleSong(clock, style, changed, error, styleTempo);
                        if (clips < 0) safe->host_.log("Style: " + juce::String(error));
                        else safe->host_.log("Wrote " + juce::String(clips) + (clips == 1 ? " clip" : " clips") + " again in the new style");
                        safe->repaint();
                    });
                // Kept for the session: a ballad at 72, a trap beat at 140, instead of the tempo the song has.
                styles.addSeparator();
                styles.addItem("At the feel's own tempo", true, styleTempo, [] { styleTempo = !styleTempo; });
                m.addSubMenu("Play the song as", styles, open);
            }
        }
    }
    // Everything the review would still ask for that has one plain answer: fills, crashes, levels, an ending, a first mix.
    if (!host_.session().markers().empty())
        m.addItem("Give the song its finishing touches", open, false, [safe] {
            if (!safe) return;
            safe->host_.finishSong();
            safe->repaint();
        });
    // A bar of clicks on the drum track before the song starts; everything moves a bar later.
    {
        juce::PopupMenu count;
        for (const int bars : {1, 2})
            count.addItem(bars == 1 ? "One bar: one, two, three, four" : "Two bars: one, two, one two three four", [safe, bars] {
                if (!safe) return;
                std::string error, clip;
                if (safe->host_.session().addCountIn(safe->referenceClock(), bars, clip, error).empty()) safe->host_.log("Count-in: " + juce::String(error));
                safe->repaint();
            });
        m.addSubMenu("Start the song with a count-in", count, open);
    }
    // A way in: the song's opening bars once more before it, the drums and the bass resting.
    {
        juce::PopupMenu intro;
        for (const int bars : {2, 4, 8})
            intro.addItem(bars == 2 ? "Two bars" : bars == 4 ? "Four bars" : "Eight bars", [safe, bars] {
                if (!safe) return;
                std::vector<std::string> resting;
                std::string error;
                if (safe->host_.session().addIntro(bars, resting, error).empty()) safe->host_.log("Intro: " + juce::String(error));
                safe->markerLane_->repaint();
                safe->repaint();
            });
        m.addSubMenu("Add an intro from the opening bars", intro, open);
    }
    // Somewhere else before the last chorus: eight new bars with chords of the key and a part on every track.
    if (!host_.session().markers().empty())
        m.addItem("Add a bridge before the last chorus", open, false, [safe] {
            if (!safe) return;
            std::vector<signalbox::Session::ChordPartClip> written;
            std::string chords, error;
            if (safe->host_.session().addBridge({}, 8, written, chords, error).empty()) safe->host_.log("Bridge: " + juce::String(error));
            else safe->host_.log("Bridge: " + juce::String(chords));
            safe->markerLane_->repaint();
            safe->repaint();
        });
    // Four bars that climb into every chorus: new bars, chords of the key and a part on every track.
    if (!host_.session().markers().empty())
        m.addItem("Add a pre-chorus before each chorus", open, false, [safe] {
            if (!safe) return;
            std::vector<signalbox::Session::ChordPartClip> written;
            std::string chords, error;
            const auto made = safe->host_.session().addPreChoruses(4, written, chords, error);
            if (made.empty()) safe->host_.log("Pre-chorus: " + juce::String(error));
            else safe->host_.log("Pre-chorus: " + juce::String(chords));
            safe->markerLane_->repaint();
            safe->repaint();
        });
    // A verse's worth of bars before the last chorus where the lead plays another tune over the verse's chords.
    if (!host_.session().markers().empty())
        m.addItem("Add a solo before the last chorus", open, false, [safe] {
            if (!safe) return;
            std::vector<signalbox::Session::ChordPartClip> written;
            std::string chords, error;
            if (safe->host_.session().addSolo({}, written, chords, error).empty()) safe->host_.log("Solo: " + juce::String(error));
            else safe->host_.log("Solo: " + juce::String(chords));
            safe->markerLane_->repaint();
            safe->repaint();
        });
    // The last chorus once more, a step higher, and the song stays up there.
    if (!host_.session().markers().empty()) {
        juce::PopupMenu lift;
        for (const int by : {1, 2})
            lift.addItem(by == 1 ? "A semitone higher" : "A whole tone higher", [safe, by] {
                if (!safe) return;
                std::string made, error;
                if (safe->host_.session().repeatSectionLifted({}, by, made, error) < 0) safe->host_.log("Repeat: " + juce::String(error));
                safe->markerLane_->repaint();
                safe->repaint();
            });
        m.addSubMenu("Repeat the last chorus", lift, open);
    }
    // The record ending: the last section once more, fading out.
    if (!host_.session().markers().empty())
        m.addItem("End the song on a repeat that fades out", open, false, [safe] {
            if (!safe) return;
            std::string made, error;
            if (safe->host_.session().endOnFadingRepeat(made, error) < 0) safe->host_.log("Ending: " + juce::String(error));
            safe->markerLane_->repaint();
            safe->repaint();
        });
    // One last held chord after the last clip, on every track that plays.
    m.addItem("End the song on a held chord", open, false, [safe] {
        if (!safe) return;
        std::string error;
        const auto written = safe->host_.session().addEnding(safe->referenceClock(), 2, error);
        if (written.empty()) safe->host_.log("Ending: " + juce::String(error));
        else safe->host_.log("Wrote an ending on " + juce::String(static_cast<int>(written.size())) + (written.size() == 1 ? " track" : " tracks"));
        safe->repaint();
    });
    // With no chords written yet, the lane can be filled from what the parts already play.
    if (const ClockInfo* lane = findClock(state_, referenceClock()); lane && lane->chords.empty())
        m.addItem("Read the chords from the parts", open, false, [safe] {
            if (!safe) return;
            std::string error;
            const int written = safe->host_.session().chordsFromParts(safe->referenceClock(), error);
            safe->host_.log(written > 0 ? "Read " + juce::String(written) + (written == 1 ? " chord" : " chords") + " from the parts"
                                        : "Chords from the parts: " + juce::String(error));
            safe->repaint();
        });
    // A ritardando over the last two bars: the tempo falls to 70 percent by the end of the last clip.
    m.addItem("Slow down into the end", open, false, [safe] {
        if (!safe) return;
        std::string error;
        if (safe->host_.session().slowIntoEnd(safe->referenceClock(), 2, 70.0, error) < 0.0) safe->host_.log("Slow down: " + juce::String(error));
        safe->repaint();
    });
    {
        // The form the markers make now, to change and write again from the first marker.
        double first = 0.0;
        const std::string now = host_.session().songForm(referenceClock(), first);
        if (!now.empty())
            m.addItem("Edit the song's sections...", open, false, [safe, first, now] {
                if (safe) safe->typeSongForm(first, now);
            });
    }
    m.addItem("Move the playhead here", [safe, at] {
        if (safe) safe->host_.session().locateSeconds(at);
    });
    if (track) {
        m.addSeparator();
        m.addItem("Paste here", open && canPaste(), false, [safe, at, id = track->id] {
            if (!safe) return;
            safe->selectedTrack_ = id;
            safe->pasteClip(at);
        });
        if (track->holdsType("midi")) {
            m.addItem("New MIDI clip here", open, false, [safe, seconds, id = track->id, clock = track->clock] {
                if (!safe) return;
                auto& s = safe->host_.session();
                const ClockInfo* c = findClock(safe->state_, clock);
                if (!c || !c->map) return;
                const double start = std::max(0.0, c->map->barStartAtOrBefore(s.quarterAt(clock, seconds)));
                safe->selectedClip_ = s.addMidiClip(id, start, c->map->nextBarAtOrAfter(start + 1e-6) - start);
                safe->repaint();
            });
            // A drum track: a bar of a stock beat as a pattern clip, over the time selection when there is one.
            // (A trigger track, or a MIDI track with the Drum Machine: the tracks that do not transpose with the song.)
            if (!host_.session().transposesWithSong(track->id)) {
                juce::PopupMenu beats;
                bool fills = false;
                int fillCount = 0;
                // A beat counted another way than the bar under the pointer (one in four under 6/8) is greyed out.
                Meter beatMeter;
                if (const ClockInfo* ci = findClock(state_, track->clock); ci && ci->map)
                    beatMeter = ci->map->meterAt(std::max(0.0, host_.session().quarterAt(track->clock, hasTimeSelection() ? selStart_ : seconds)));
                for (const auto& beat : kStarterBeats) {
                    if (beat.fill && !fills) beats.addSeparator();
                    fills = fills || beat.fill;
                    beats.addItem(beat.name, beatFitsMeter(beat, beatMeter.numerator, beatMeter.denominator), false, [safe, seconds, id = track->id, clock = track->clock, stock = std::string(beat.pattern), fillIndex = beat.fill ? fillCount++ : -1] {
                        if (!safe) return;
                        auto& s = safe->host_.session();
                        const ClockInfo* c = findClock(safe->state_, clock);
                        if (!c || !c->map) return;
                        const bool selection = safe->hasTimeSelection();
                        const double start = std::max(0.0, c->map->barStartAtOrBefore(s.quarterAt(clock, selection ? safe->selStart_ : seconds)));
                        // A fill is the one written for the bar's meter.
                        const Meter meter = c->map->meterAt(start);
                        const std::string text = fillIndex >= 0 ? fillForMeter(fillIndex, meter.numerator, meter.denominator) : stock;
                        const double bar = c->map->nextBarAtOrAfter(start + 1e-6) - start;
                        const double end = selection ? std::max(start + bar, s.quarterAt(clock, safe->selEnd_)) : start + bar;
                        s.beginEdit("Add a beat");
                        const std::string clip = s.addMidiClip(id, start, end - start);
                        std::string error;
                        if (!clip.empty() && !s.setClipPattern(id, clip, text, bar, error)) safe->host_.log("Beat: " + juce::String(error));
                        s.endEdit();
                        safe->selectedClip_ = clip;
                        safe->repaint();
                    });
                }
                m.addSubMenu("Add a beat here", beats, open);
            }
        }
    }
    m.addSeparator();
    m.addItem("Set loop start here", [safe, at, barFrom, hasLoop, tr] {
        if (!safe) return;
        const double end = hasLoop && tr.loopEndSeconds > at + 1e-3 ? tr.loopEndSeconds : barFrom(at, 1);
        safe->host_.session().setLoop(hasLoop ? tr.loopEnabled : true, at, end);
    });
    m.addItem("Set loop end here", at > 1e-3, false, [safe, at, barFrom, hasLoop, tr] {
        if (!safe) return;
        const double start = hasLoop && tr.loopStartSeconds < at - 1e-3 ? tr.loopStartSeconds : barFrom(at, -1);
        safe->host_.session().setLoop(hasLoop ? tr.loopEnabled : true, start, at);
    });
    if (hasTimeSelection()) {
        m.addItem("Loop the time selection", [safe, a = selStart_, b = selEnd_] {
            if (!safe) return;
            safe->host_.session().setLoop(true, a, b);
            safe->clearTimeSelection();
        });
        // A gap: the clips inside go and nothing moves.
        if (track)
            m.addItem("Clear this track here", open, false, [safe, a = selStart_, b = selEnd_, id = track->id] {
                if (safe) safe->host_.session().clearTime({id}, a, b);
            });
        m.addItem("Clear every track here", open, false, [safe, a = selStart_, b = selEnd_] {
            if (safe) safe->host_.session().clearTime({}, a, b);
        });
        // Edits to the whole arrangement: every track, automation, markers, chords and keys move together.
        m.addItem("Insert silence", open, false, [safe, a = selStart_, b = selEnd_] {
            if (!safe) return;
            std::string error;
            safe->host_.session().insertTime(a, b - a, error);
            safe->clearTimeSelection();
        });
        m.addItem("Delete time", open, false, [safe, a = selStart_, b = selEnd_] {
            if (!safe) return;
            std::string error;
            safe->host_.session().deleteTime(a, b, error);
            safe->clearTimeSelection();
        });
        m.addItem("Duplicate time", open, false, [safe, a = selStart_, b = selEnd_] {
            if (!safe) return;
            std::string error;
            safe->host_.session().duplicateTime(a, b, error);
            safe->clearTimeSelection();
        });
    } else {
        // With no selection: the bar of the reference clock under the pointer.
        double barStart = at, barEnd = barFrom(at, 1);
        const auto clock = referenceClock();
        if (const ClockInfo* c = findClock(state_, clock); c && c->map) {
            auto& s = host_.session();
            const double q = std::max(0.0, c->map->barStartAtOrBefore(s.quarterAt(clock, std::max(0.0, seconds))));
            barStart = s.secondsAt(clock, q);
            barEnd = s.secondsAt(clock, c->map->nextBarAtOrAfter(q + 1e-6));
        }
        const bool aBar = barEnd > barStart + 1e-3;
        m.addItem("Insert a bar here", open && aBar, false, [safe, barStart, barEnd] {
            if (!safe) return;
            std::string error;
            safe->host_.session().insertTime(barStart, barEnd - barStart, error);
        });
        m.addItem("Delete this bar", open && aBar, false, [safe, barStart, barEnd] {
            if (!safe) return;
            std::string error;
            safe->host_.session().deleteTime(barStart, barEnd, error);
        });
    }
    m.addItem("Loop", hasLoop, hasLoop && tr.loopEnabled, [safe, tr] {
        if (safe) safe->host_.session().setLoop(!tr.loopEnabled, tr.loopStartSeconds, tr.loopEndSeconds);
    });
    m.addSeparator();
    m.addItem("Chord lane", true, chordLane_->isVisible(), [safe] {
        if (!safe) return;
        safe->chordsWanted_ = !safe->chordLane_->isVisible();
        safe->chordsHidden_ = !safe->chordsWanted_;
        safe->showChordLane();
    });
    m.addItem("Zoom to fit", [safe] {
        if (safe) safe->zoomToFit();
    });
    m.showMenuAsync(juce::PopupMenu::Options().withMousePosition());
}

bool ArrangeView::jumpToMarker(int direction) {
    const double now = state_.transport.positionSeconds;
    const auto& markers = host_.session().markers();
    const MarkerInfo* target = nullptr;
    // Going back while just past a marker (as when playing) skips to the one before.
    const double slack = state_.transport.playing ? 0.5 : 1e-3;
    for (const auto& m : markers) {
        if (direction > 0 && m.seconds > now + 1e-3) {
            target = &m;
            break;
        }
        if (direction < 0 && m.seconds < now - slack) target = &m;
    }
    if (!target) return false;
    host_.session().locateSeconds(target->seconds);
    return true;
}

void ArrangeView::zoomToFit() {
    const double end = std::max(8.0, contentEndSeconds() * 1.05);
    pixelsPerSecond_ = juce::jlimit(2.0, 800.0, static_cast<double>(laneWidth()) / end);
    viewStart_ = 0.0;
    updateScrollRange();
    scrollBarMoved(&hScroll_, 0.0);
}

// ------------------------------------------------------------------ dropping files

std::pair<std::string, double> ArrangeView::dropTarget(juce::Point<int> p) const {
    const double seconds = snapSeconds(std::max(0.0, xToSeconds(static_cast<float>(p.x - laneLeft()))), false);
    const auto inRows = rows_->getLocalPoint(this, p);
    for (auto* c : rows_->order)
        if (c->getBounds().contains(0, inRows.y) && c->isVisible())
            if (auto* t = dynamic_cast<TrackRow*>(c)) return {t->trackId(), seconds};
    return {std::string(), seconds};
}

void ArrangeView::showDropAt(juce::Point<int> p) {
    dropAt_ = p;
    repaint();
}

void ArrangeView::paintOverChildren(juce::Graphics& g) {
    if (!dropAt_) return;
    const auto [track, seconds] = dropTarget(*dropAt_);
    const float x = static_cast<float>(laneLeft()) + secondsToX(seconds);
    g.setColour(T().accent);
    if (!track.empty()) {
        for (auto* c : rows_->order)
            if (auto* t = dynamic_cast<TrackRow*>(c); t && t->trackId() == track) {
                const auto b = getLocalArea(rows_.get(), t->getBounds());
                g.drawRect(b, 2);
                g.fillRect(juce::Rectangle<float>(x - 1.0f, static_cast<float>(b.getY()), 2.0f, static_cast<float>(b.getHeight())));
            }
    } else {
        const int y = getLocalArea(rows_.get(), juce::Rectangle<int>(0, rows_->totalHeight(), 1, 1)).getY();
        g.drawText("Drop for a new track", getLocalBounds().withTop(std::min(y + 6, getHeight() - 30)).withHeight(24),
                   juce::Justification::centred);
        g.fillRect(juce::Rectangle<float>(x - 1.0f, static_cast<float>(y), 2.0f, 24.0f));
    }
}

void ArrangeView::dropFiles(const juce::Array<juce::File>& files, juce::Point<int> p) {
    dropAt_.reset();
    repaint();
    if (locked_) {
        host_.log("Show-safe is on: nothing can be added now.");
        return;
    }
    const auto [track, seconds] = dropTarget(p);
    host_.importFiles(files, track, seconds);
}

bool ArrangeView::isInterestedInDragSource(const SourceDetails& d) {
    if (locked_) return false;
    const auto item = LibraryItem::fromDrag(d);
    return item && (item->loadsIntoSlot() || Importer::canImport(item->file));
}
void ArrangeView::itemDragMove(const SourceDetails& d) { showDropAt(d.localPosition.toInt()); }
void ArrangeView::itemDragExit(const SourceDetails&) {
    dropAt_.reset();
    repaint();
}
void ArrangeView::itemDropped(const SourceDetails& d) {
    const auto item = LibraryItem::fromDrag(d);
    if (!item) return;
    if (!item->loadsIntoSlot()) {
        dropFiles({item->file}, d.localPosition.toInt());
        return;
    }
    dropAt_.reset();
    repaint();
    const auto [track, seconds] = dropTarget(d.localPosition.toInt());
    host_.importItem(*item, track, seconds);
}

bool ArrangeView::isInterestedInFileDrag(const juce::StringArray& files) {
    if (locked_) return false;
    for (const auto& f : files)
        if (Importer::canImport(juce::File(f))) return true;
    return false;
}
void ArrangeView::fileDragMove(const juce::StringArray&, int x, int y) { showDropAt({x, y}); }
void ArrangeView::fileDragExit(const juce::StringArray&) {
    dropAt_.reset();
    repaint();
}
void ArrangeView::filesDropped(const juce::StringArray& files, int x, int y) {
    juce::Array<juce::File> list;
    for (const auto& f : files)
        if (Importer::canImport(juce::File(f))) list.add(juce::File(f));
    dropFiles(list, {x, y});
}

}  // namespace signalbox::app
