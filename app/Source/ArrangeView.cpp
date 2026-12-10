// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ArrangeView.h"
#include "Theme.h"

#include <cmath>
#include <set>

namespace signalbox::app {

namespace {

const Theme& T() { return Theme::current(); }

// A track's colour: its kind's own, or the theme's for what it holds.
juce::Colour kindColour(const TrackInfo& t) {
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
        const float px = owner_.secondsToX(st.transport.positionSeconds);
        g.setColour(T().playhead);
        g.fillRect(juce::Rectangle<float>(px - 1, 0, 2, h));
    }

    void mouseMove(const juce::MouseEvent& e) override {
        const auto m = hit(e);
        setMouseCursor(m == Mode::ResizeStart || m == Mode::ResizeEnd ? juce::MouseCursor::LeftRightResizeCursor
                       : m == Mode::Move                             ? juce::MouseCursor::DraggingHandCursor
                                                                     : juce::MouseCursor::NormalCursor);
    }

    void mouseDown(const juce::MouseEvent& e) override {
        downSeconds_ = std::max(0.0, owner_.xToSeconds(e.position.x));
        mode_ = hit(e);
        const auto& t = owner_.state_.transport;
        loopStart_ = t.loopStartSeconds;
        loopEnd_ = t.loopEndSeconds;
        enabled_ = t.loopEnabled;
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (e.getDistanceFromDragStart() < 3) return;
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
        if (e.getDistanceFromDragStart() >= 3) return;
        if (mode_ == Mode::Move) s.setLoop(!enabled_, loopStart_, loopEnd_);  // click the loop: on or off
        else if (mode_ == Mode::Locate || mode_ == Mode::New) s.locateSeconds(downSeconds_);
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
        owner_.zoom(w.deltaY > 0 ? 1.25f : 0.8f, e.position.x);
    }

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
};

// ------------------------------------------------------------------ a track row

class ArrangeView::TrackRow final : public juce::Component {
public:
    TrackRow(ArrangeView& owner, std::string id) : owner_(owner), id_(std::move(id)) {
        name_.setEditable(false, true);
        name_.setFont(juce::FontOptions(14.0f, juce::Font::bold));
        name_.onTextChange = [this] { session().renameTrack(id_, name_.getText().toStdString()); };
        name_.setTooltip("Double-click to rename");
        addAndMakeVisible(name_);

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

        gain_.setSliderStyle(juce::Slider::LinearHorizontal);
        gain_.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        gain_.setRange(0.0, 1.5, 0.01);
        gain_.setTooltip("Volume");
        gain_.onValueChange = [this] { session().setGain(id_, static_cast<float>(gain_.getValue())); };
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
        instrument_.setTooltip("Choose the instrument: built-in, a plugin, or a Faust file");
        effects_.setTooltip("Effects: plugins or live-coded Faust files, in four insert slots");
        edit_.setTooltip("Open the plugin windows on this track");
        remove_.setTooltip("Remove this track");
        for (auto* b : {&instrument_, &effects_, &edit_, &remove_}) addAndMakeVisible(*b);
    }

    Session& session() { return owner_.host_.session(); }

    void update(const TrackInfo& t, const SessionState& st) {
        info_ = t;
        if (!name_.isBeingEdited()) name_.setText(t.name, juce::dontSendNotification);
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
        if (!gain_.isMouseButtonDown()) gain_.setValue(t.gain, juce::dontSendNotification);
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

        instrument_.setVisible(t.holdsType("midi"));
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

    void resized() override {
        auto r = getLocalBounds().removeFromLeft(kHeaderWidth).reduced(6, 5);
        auto top = r.removeFromTop(28);
        name_.setBounds(top.removeFromLeft(118));
        clock_.setBounds(top.removeFromLeft(52).reduced(1, 2));
        top.removeFromLeft(4);
        arm_.setBounds(top.removeFromLeft(28).reduced(1, 2));
        mute_.setBounds(top.removeFromLeft(28).reduced(1, 2));
        solo_.setBounds(top.removeFromLeft(28).reduced(1, 2));
        gain_.setBounds(top);
        r.removeFromTop(4);
        auto bottom = r.removeFromTop(26);
        input_.setBounds(bottom.removeFromLeft(104).reduced(1, 1));
        monitor_.setBounds(bottom.removeFromLeft(88).reduced(1, 1));
        remove_.setBounds(bottom.removeFromRight(24).reduced(1, 1));
        edit_.setBounds(bottom.removeFromRight(36).reduced(1, 1));
        effects_.setBounds(bottom.removeFromRight(40).reduced(1, 1));
        instrument_.setBounds(bottom.reduced(1, 1));
    }

    void paint(juce::Graphics& g) override {
        const auto& st = owner_.state_;
        const bool selected = owner_.selectedTrack_ == id_;
        g.setColour(selected ? T().header.brighter(0.08f) : T().header);
        g.fillRect(0, 0, kHeaderWidth, getHeight());
        g.setColour(kindColour(info_));
        g.fillRect(0, 0, 4, getHeight());
        if (info_.peak > 0.001f) {
            g.setColour(T().meterLow);
            const float h = std::min(1.0f, std::sqrt(info_.peak)) * static_cast<float>(getHeight() - 8);
            g.fillRect(juce::Rectangle<float>(kHeaderWidth - 5.0f, getHeight() - 4.0f - h, 3.0f, h));
        }

        // Lane.
        auto lane = getLocalBounds().withTrimmedLeft(kHeaderWidth);
        g.saveState();
        g.reduceClipRegion(lane);
        g.setOrigin(kHeaderWidth, 0);
        const int w = lane.getWidth(), h = getHeight();
        g.setColour(rowIndex_ % 2 ? T().panel : T().panelAlt);
        g.fillRect(0, 0, w, h);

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
        for (const auto& c : info_.clips) {
            const auto r = clipBounds(c);
            if (r.getRight() < 0 || r.getX() > w) continue;
            const bool sel = owner_.selectedClip_ == c.id;
            g.setColour((c.type == Clip::Type::Midi ? T().clipMidi : T().clipAudio).withAlpha(0.85f));
            g.fillRoundedRectangle(r, 3.0f);
            g.setColour(sel ? T().selection : juce::Colours::black.withAlpha(0.5f));
            g.drawRoundedRectangle(r, 3.0f, sel ? 2.0f : 1.0f);
            g.setColour(T().clipText.withAlpha(0.9f));
            g.setFont(juce::FontOptions(11.0f));
            g.drawText(c.name, r.reduced(4, 1).removeFromTop(13).toNearestInt(), juce::Justification::left, true);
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
                const double fpq = 60.0 / c.sourceBpm * sr;
                size_t envCursor = 0;
                juce::Path envLine;  // the gain envelope, 0 at the bottom, 2 at the top
                for (float x = std::max(0.0f, r.getX()); x < std::min(static_cast<float>(w), r.getRight()); x += 1.0f) {
                    double frame;
                    if (c.stretch) {
                        // Where in the source this moment is, through the clip's offset and loop.
                        double cq = c.offset + session().quarterAt(info_.clock, owner_.xToSeconds(x)) - c.start;
                        if (c.loopLength > 0) cq -= std::floor(cq / c.loopLength) * c.loopLength;
                        frame = static_cast<double>(c.sourceOffset) + cq * fpq;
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

        if (owner_.selEnd_ > owner_.selStart_) {
            const float a = owner_.secondsToX(owner_.selStart_), b = owner_.secondsToX(owner_.selEnd_);
            g.setColour(T().selection.withAlpha(0.14f));
            g.fillRect(juce::Rectangle<float>(a, 0, b - a, static_cast<float>(h)));
        }
        const float px = owner_.secondsToX(st.transport.positionSeconds);
        g.setColour(T().playhead);
        g.fillRect(juce::Rectangle<float>(px - 0.5f, 0, 1.5f, static_cast<float>(h)));
        g.restoreState();
        g.setColour(juce::Colours::black.withAlpha(0.4f));
        g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));
    }

    void mouseDown(const juce::MouseEvent& e) override {
        owner_.selectedTrack_ = id_;
        owner_.grabKeyboardFocus();
        dragClip_.clear();
        if (e.x < kHeaderWidth) {
            owner_.repaint();
            return;
        }
        const auto p = e.position.translated(-static_cast<float>(kHeaderWidth), 0);
        for (auto it = info_.clips.rbegin(); it != info_.clips.rend(); ++it) {
            const auto r = clipBounds(*it);
            if (!r.expanded(3.0f, 0.0f).contains(p)) continue;
            owner_.selectedClip_ = it->id;
            owner_.clearTimeSelection();  // Cmd-L now loops this clip
            if (owner_.locked_) {  // show-safe: select only
                owner_.repaint();
                return;
            }
            if (e.mods.isPopupMenu()) {
                clipMenu(*it);
                return;
            }
            dragClip_ = it->id;
            dragStartQuarter_ = it->start;
            dragEndQuarter_ = clipEndQuarter(session(), info_.clock, *it);
            dragGrabQuarter_ = session().quarterAt(info_.clock, owner_.xToSeconds(p.x));
            dragFadeIn_ = it->fadeIn;
            dragFadeOut_ = it->fadeOut;
            dragMode_ = hitMode(*it, r, p);
            dragging_ = false;
            owner_.repaint();
            return;
        }
        owner_.selectedClip_.clear();
        selDown_ = owner_.xToSeconds(p.x);
        owner_.repaint();
    }

    void mouseMove(const juce::MouseEvent& e) override {
        auto cur = juce::MouseCursor::NormalCursor;
        if (e.x >= kHeaderWidth && !owner_.locked_) {
            const auto p = e.position.translated(-static_cast<float>(kHeaderWidth), 0);
            for (auto it = info_.clips.rbegin(); it != info_.clips.rend(); ++it) {
                const auto r = clipBounds(*it);
                if (!r.expanded(3.0f, 0.0f).contains(p)) continue;
                const auto m = hitMode(*it, r, p);
                cur = m == DragMode::TrimStart || m == DragMode::TrimEnd ? juce::MouseCursor::LeftRightResizeCursor
                         : m == DragMode::FadeIn || m == DragMode::FadeOut  ? juce::MouseCursor::PointingHandCursor
                                                                             : juce::MouseCursor::DraggingHandCursor;
                break;
            }
        }
        setMouseCursor(cur);
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (e.getDistanceFromDragStart() < 3) return;
        if (dragClip_.empty()) {
            // Dragging over empty lane: a time selection (Cmd-L loops it).
            if (e.mouseDownPosition.x < kHeaderWidth || e.mods.isPopupMenu()) return;
            const bool free = e.mods.isAltDown();
            owner_.setTimeSelection(owner_.snapSeconds(std::max(0.0, selDown_), free),
                                    owner_.snapSeconds(std::max(0.0, owner_.xToSeconds(e.position.x - static_cast<float>(kHeaderWidth))), free));
            return;
        }
        if (!dragging_) {
            dragging_ = true;
            // One undo step for the whole drag, however long it takes.
            session().beginEdit(dragMode_ == DragMode::Move ? "Move clip" : dragMode_ == DragMode::TrimStart || dragMode_ == DragMode::TrimEnd ? "Trim clip" : "Clip fades");
        }
        const float x = e.position.x - static_cast<float>(kHeaderWidth);
        const double q = session().quarterAt(info_.clock, owner_.xToSeconds(x));
        const double delta = q - dragGrabQuarter_;
        auto snap = [&](double v) {
            if (e.mods.isAltDown()) return v;  // hold Alt to move freely
            if (const ClockInfo* c = findClock(owner_.state_, info_.clock); c && c->map) {
                // Snap within the bar, so odd meters keep their beats.
                const double barStart = c->map->barStartAtOrBefore(v);
                const double step = c->map->meterAt(v).quartersPerMeterBeat() / snapDivision();
                return barStart + std::round((v - barStart) / step) * step;
            }
            return v;
        };
        switch (dragMode_) {
            case DragMode::Move:
                session().moveClip(id_, dragClip_, std::max(0.0, snap(dragStartQuarter_ + delta)));
                break;
            case DragMode::TrimStart:
                session().trimClip(id_, dragClip_, std::clamp(snap(dragStartQuarter_ + delta), 0.0, dragEndQuarter_ - 1.0 / 16.0),
                                   dragEndQuarter_);
                break;
            case DragMode::TrimEnd:
                session().trimClip(id_, dragClip_, dragStartQuarter_,
                                   std::max(dragStartQuarter_ + 1.0 / 16.0, snap(dragEndQuarter_ + delta)));
                break;
            case DragMode::FadeIn:
            case DragMode::FadeOut: {
                const double ds = owner_.xToSeconds(x) - owner_.xToSeconds(e.mouseDownPosition.x - static_cast<float>(kHeaderWidth));
                if (dragMode_ == DragMode::FadeIn) session().setClipFades(id_, dragClip_, std::max(0.0, dragFadeIn_ + ds), dragFadeOut_);
                else session().setClipFades(id_, dragClip_, dragFadeIn_, std::max(0.0, dragFadeOut_ - ds));
                break;
            }
        }
    }

    void mouseUp(const juce::MouseEvent& e) override {
        if (e.x >= kHeaderWidth && dragClip_.empty() && !e.mods.isPopupMenu() && e.getDistanceFromDragStart() < 3 &&
            e.getNumberOfClicks() == 1) {
            owner_.clearTimeSelection();
            session().locateSeconds(std::max(0.0, owner_.xToSeconds(e.position.x - static_cast<float>(kHeaderWidth))));
        }
        if (dragging_) session().endEdit();
        dragging_ = false;
        dragClip_.clear();
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override {
        if (e.x < kHeaderWidth || owner_.locked_) return;
        if (!owner_.selectedClip_.empty()) {
            for (const auto& c : info_.clips)
                if (c.id == owner_.selectedClip_) {
                    if (c.type == Clip::Type::Midi) owner_.host_.openPianoRoll(id_, c.id);
                    else owner_.host_.openAudioEditor(id_, c.id);
                }
            return;
        }
        if (!info_.holdsType("midi")) return;
        // Double-click an empty spot on a MIDI track: a one-bar clip there.
        const ClockInfo* c = findClock(owner_.state_, info_.clock);
        if (!c || !c->map) return;
        const double q = session().quarterAt(info_.clock, owner_.xToSeconds(e.position.x - static_cast<float>(kHeaderWidth)));
        const double start = c->map->barStartAtOrBefore(q);
        owner_.selectedClip_ = session().addMidiClip(id_, std::max(0.0, start), c->map->nextBarAtOrAfter(start + 1e-6) - start);
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
        if (e.mods.isCommandDown() || e.mods.isCtrlDown()) {
            owner_.zoom(w.deltaY > 0 ? 1.25f : 0.8f, e.position.x - static_cast<float>(kHeaderWidth));
        } else if (std::abs(w.deltaX) > std::abs(w.deltaY)) {
            owner_.hScroll_.setCurrentRangeStart(owner_.viewStart_ - w.deltaX * 400.0 / owner_.pixelsPerSecond_);
        } else {
            Component::mouseWheelMove(e, w);  // vertical: let the viewport scroll
        }
    }

    int rowIndex_ = 0;

private:
    double selDown_ = 0.0;
    juce::Rectangle<float> clipBounds(const Clip& c) {
        const float x0 = owner_.secondsToX(session().secondsAt(info_.clock, c.start));
        const float x1 = owner_.secondsToX(session().secondsAt(info_.clock, clipEndQuarter(session(), info_.clock, c)));
        return {x0, 3.0f, std::max(4.0f, x1 - x0), static_cast<float>(getHeight() - 18)};
    }

    enum class DragMode { Move, TrimStart, TrimEnd, FadeIn, FadeOut };

    DragMode hitMode(const Clip& c, const juce::Rectangle<float>& r, juce::Point<float> p) const {
        const float edge = std::min(8.0f, r.getWidth() / 4.0f);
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

    // Finer snapping when zoomed in: beats, then halves, quarters of a beat.
    double snapDivision() const {
        const ClockInfo* c = findClock(owner_.state_, info_.clock);
        if (!c) return 1.0;
        const double beatSeconds = 60.0 / std::max(1.0, c->bpm) * c->baseMeter.quartersPerMeterBeat();
        const double beatPx = beatSeconds * owner_.pixelsPerSecond_;
        return beatPx > 160 ? 4.0 : beatPx > 80 ? 2.0 : 1.0;
    }

    void clipMenu(const Clip& c) {
        juce::PopupMenu m;
        const double playQ = session().quarterAt(info_.clock, owner_.state_.transport.positionSeconds);
        const double end = clipEndQuarter(session(), info_.clock, c);
        m.addItem(3, "Split at playhead", playQ > c.start && playQ < end);
        m.addItem(4, "Duplicate after");
        if (c.type == Clip::Type::Midi) {
            m.addItem(5, c.loopLength > 0 ? "Stop looping" : "Loop its first bar");
            m.addItem(6, "Edit notes...");
        } else {
            m.addItem(11, "Edit audio...");
            m.addItem(9, "Follow the track's tempo", true, c.stretch);
            m.addItem(10, "Source tempo...", c.stretch);
            if (c.stretch) m.addItem(5, c.loopLength > 0 ? "Stop looping" : "Loop its first bar");
            m.addItem(7, "Remove fades", c.fadeIn > 0 || c.fadeOut > 0);
            m.addItem(8, "Short fades (10 ms)");
        }
        m.addSeparator();
        m.addItem(1, "Delete clip");
        if (c.type == Clip::Type::Audio) m.addItem(2, "File: " + juce::String(c.file), false);
        juce::Component::SafePointer<TrackRow> safe(this);
        const Clip clip = c;
        m.showMenuAsync({}, [safe, clip, playQ, end](int r) {
            if (!safe) return;
            Session& s = safe->session();
            const std::string& t = safe->id_;
            if (r == 1) s.removeClip(t, clip.id);
            if (r == 3) s.splitClip(t, clip.id, playQ);
            if (r == 4) safe->owner_.selectedClip_ = s.duplicateClip(t, clip.id, end);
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
    juce::Slider gain_;
    std::string dragClip_;
    double dragStartQuarter_ = 0.0, dragEndQuarter_ = 0.0, dragGrabQuarter_ = 0.0;
    double dragFadeIn_ = 0.0, dragFadeOut_ = 0.0;
    DragMode dragMode_ = DragMode::Move;
    bool dragging_ = false;
};

class ArrangeView::Rows final : public juce::Component {
public:
    juce::OwnedArray<TrackRow> rows;
    void resized() override {
        int y = 0;
        for (auto* r : rows) {
            r->setBounds(0, y, getWidth(), kRowHeight);
            y += kRowHeight;
        }
    }
};

// ------------------------------------------------------------------ view

ArrangeView::ArrangeView(ArrangeHost& host) : host_(host) {
    ruler_ = std::make_unique<Ruler>(*this);
    rows_ = std::make_unique<Rows>();
    addAndMakeVisible(*ruler_);
    viewport_.setViewedComponent(rows_.get(), false);
    viewport_.setScrollBarsShown(true, false);
    addAndMakeVisible(viewport_);
    hScroll_.addListener(this);
    hScroll_.setAutoHide(false);
    addAndMakeVisible(hScroll_);
    setWantsKeyboardFocus(true);
}

ArrangeView::~ArrangeView() { hScroll_.removeListener(this); }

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
    std::vector<std::string> ids;
    for (const auto& t : state_.tracks) ids.push_back(t.id);
    if (ids != rowIds_) {
        rowIds_ = ids;
        rebuildRows();
    }
    // Forget waveform caches for audio no longer in the project.
    std::set<const AudioData*> live;
    for (const auto& t : state_.tracks)
        for (const auto& c : t.clips)
            if (c.audio) live.insert(c.audio.get());
    for (auto it = peaks_.begin(); it != peaks_.end();)
        it = live.count(it->first) ? std::next(it) : peaks_.erase(it);

    for (int i = 0; i < rows_->rows.size(); ++i) rows_->rows[i]->update(state_.tracks[static_cast<size_t>(i)], state_);

    // Keep the playhead in view while playing.
    const double visible = std::max(1, getWidth() - kHeaderWidth) / pixelsPerSecond_;
    const double pos = state_.transport.positionSeconds;
    if (state_.transport.playing && (pos > viewStart_ + visible * 0.95 || pos < viewStart_))
        hScroll_.setCurrentRangeStart(std::max(0.0, pos - visible * 0.05));
    updateScrollRange();
    ruler_->repaint();
}

void ArrangeView::rebuildRows() {
    rows_->rows.clear();
    int i = 0;
    for (const auto& id : rowIds_) {
        auto* r = rows_->rows.add(new TrackRow(*this, id));
        r->rowIndex_ = i++;
        rows_->addAndMakeVisible(r);
    }
    resized();
}

void ArrangeView::updateScrollRange() {
    double end = 60.0;
    for (const auto& t : state_.tracks)
        for (const auto& c : t.clips)
            end = std::max(end, host_.session().secondsAt(t.clock, clipEndQuarter(host_.session(), t.clock, c)) + 30.0);
    end = std::max(end, state_.transport.positionSeconds + 30.0);
    const double visible = std::max(1, getWidth() - kHeaderWidth) / pixelsPerSecond_;
    hScroll_.setRangeLimits(0.0, std::max(end, viewStart_ + visible), juce::dontSendNotification);
    hScroll_.setCurrentRange(viewStart_, visible, juce::dontSendNotification);
}

void ArrangeView::scrollBarMoved(juce::ScrollBar*, double newRangeStart) {
    viewStart_ = std::max(0.0, newRangeStart);
    repaint();
    ruler_->repaint();
    for (auto* r : rows_->rows) r->repaint();
}

void ArrangeView::zoom(float factor, float anchorX) {
    const double anchor = xToSeconds(anchorX);
    pixelsPerSecond_ = juce::jlimit(2.0, 800.0, pixelsPerSecond_ * factor);
    viewStart_ = std::max(0.0, anchor - anchorX / pixelsPerSecond_);
    updateScrollRange();
    scrollBarMoved(&hScroll_, viewStart_);
}

void ArrangeView::resized() {
    auto r = getLocalBounds();
    auto top = r.removeFromTop(kRulerHeight);
    ruler_->setBounds(top.withTrimmedLeft(kHeaderWidth));
    hScroll_.setBounds(r.removeFromBottom(12).withTrimmedLeft(kHeaderWidth));
    viewport_.setBounds(r);
    rows_->setSize(r.getWidth() - (rows_->rows.size() * kRowHeight > r.getHeight() ? viewport_.getScrollBarThickness() : 0),
                   std::max(1, rows_->rows.size() * kRowHeight));
    rows_->resized();
    updateScrollRange();
}

void ArrangeView::paint(juce::Graphics& g) {
    g.fillAll(T().panel);
    g.setColour(T().textDim);
    g.setFont(juce::FontOptions(12.0f));
    g.drawText("Tracks   (double-click a clip to edit it, drag in a lane to select a range)", 8, 0,
               kHeaderWidth - 8, kRulerHeight, juce::Justification::left, true);
    if (rows_->rows.isEmpty()) {
        g.drawText("No tracks yet. Use Add track.", getLocalBounds().withTrimmedTop(kRulerHeight + 20),
                   juce::Justification::centredTop);
    }
}

std::string ArrangeView::referenceClock() const {
    for (const auto& t : state_.tracks)
        if (t.id == selectedTrack_) return t.clock;
    return state_.clocks.empty() ? std::string() : state_.clocks.front().id;
}

double ArrangeView::snapSeconds(double seconds, bool free) const {
    if (free) return seconds;
    const auto clock = referenceClock();
    const ClockInfo* c = findClock(state_, clock);
    if (!c || !c->map) return seconds;
    auto& session = host_.session();
    const double q = session.quarterAt(clock, seconds);
    const Meter m = c->map->meterAt(q);
    const double beatSeconds = 60.0 / std::max(1.0, c->bpm) * m.quartersPerMeterBeat();
    const double beatPx = beatSeconds * pixelsPerSecond_;
    // Bars when zoomed far out, beats, then halves and quarters of a beat.
    const double barStart = c->map->barStartAtOrBefore(q);
    const double step = beatPx < 10 ? m.quartersPerBar() : m.quartersPerMeterBeat() / (beatPx > 160 ? 4.0 : beatPx > 80 ? 2.0 : 1.0);
    const double snapped = barStart + std::round((q - barStart) / step) * step;
    return std::max(0.0, session.secondsAt(clock, snapped));
}

void ArrangeView::setTimeSelection(double a, double b) {
    selStart_ = std::min(a, b);
    selEnd_ = std::max(a, b);
    repaint();
    ruler_->repaint();
    for (auto* r : rows_->rows) r->repaint();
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
    if (locked_) return false;
    const bool cmd = key.getModifiers().isCommandDown();
    if (cmd && !selectedClip_.empty() && (key.getKeyCode() == 'E' || key.getKeyCode() == 'D')) {
        Session& s = host_.session();
        for (const auto& t : state_.tracks)
            for (const auto& c : t.clips)
                if (c.id == selectedClip_) {
                    if (key.getKeyCode() == 'E')
                        s.splitClip(t.id, c.id, s.quarterAt(t.clock, state_.transport.positionSeconds));
                    else
                        selectedClip_ = s.duplicateClip(t.id, c.id, clipEndQuarter(s, t.clock, c));
                    return true;
                }
    }
    if ((key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) && !selectedClip_.empty()) {
        for (const auto& t : state_.tracks)
            for (const auto& c : t.clips)
                if (c.id == selectedClip_) {
                    host_.session().removeClip(t.id, c.id);
                    selectedClip_.clear();
                    return true;
                }
    }
    return false;
}

}  // namespace signalbox::app
