// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ArrangeAutomation.h"
#include "Snap.h"

#include "Theme.h"
#include "Widgets.h"
#include "signalbox/Modulator.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace signalbox::app {

namespace {

const Theme& T() { return Theme::current(); }

constexpr int kGuide = 6;
constexpr float kPad = 5.0f;     // above and below the curve
constexpr float kDot = 4.0f;     // a point's radius
constexpr float kHit = 6.0f;

bool startsWith(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }

const ClockInfo* clockOf(const SessionState& s, const std::string& id) {
    for (const auto& c : s.clocks)
        if (c.id == id) return &c;
    return nullptr;
}

const TrackInfo* trackOf(const SessionState& s, const std::string& id) {
    for (const auto& t : s.tracks)
        if (t.id == id) return &t;
    return nullptr;
}

// The name of what is in a slot of a strip.
juce::String slotName(Session& s, const SessionState& st, const std::string& strip, int slot) {
    if (const TrackInfo* t = trackOf(st, strip)) {
        if (slot >= 0 && slot < static_cast<int>(t->slots.size()) && !t->slots[static_cast<size_t>(slot)].loadedName.empty())
            return t->slots[static_cast<size_t>(slot)].loadedName;
        return slot == 0 ? juce::String("Instrument") : "Insert " + juce::String(slot);
    }
    for (const auto& b : s.buses())
        if (b.id == strip && slot >= 0 && slot < static_cast<int>(b.slots.size()) && !b.slots[static_cast<size_t>(slot)].loadedName.empty())
            return b.slots[static_cast<size_t>(slot)].loadedName;
    return "Slot " + juce::String(slot + 1);
}

int slotCountOf(Session& s, const SessionState& st, const std::string& strip) {
    if (const TrackInfo* t = trackOf(st, strip)) return static_cast<int>(t->slots.size());
    StripInfo info;
    return s.stripInfo(strip, info) ? static_cast<int>(info.slotMix.size()) : 0;
}

std::vector<AutomationPoint> sorted(std::vector<AutomationPoint> pts, std::vector<bool>* sel = nullptr) {
    std::vector<size_t> order(pts.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return pts[a].quarter < pts[b].quarter; });
    std::vector<AutomationPoint> out;
    std::vector<bool> outSel;
    for (size_t i : order) {
        out.push_back(pts[i]);
        if (sel) outSel.push_back(i < sel->size() && (*sel)[i]);
    }
    if (sel) *sel = outSel;
    return out;
}

}  // namespace

// ------------------------------------------------------------------ targets

std::vector<std::pair<std::string, juce::String>> ArrangeView::AutoLane::targetsOf(Session& s, const std::string& strip) {
    std::vector<std::pair<std::string, juce::String>> out;
    std::set<std::string> seen;
    auto add = [&](const std::string& t, const juce::String& label) {
        if (seen.insert(t).second) out.push_back({t, label});
    };
    // What the strip shows (mixer controls, pinned knobs, an extension track's own).
    for (const auto& c : s.controls(strip)) {
        if (c.spec.target == "solo") continue;  // solo is not automatable
        add(c.spec.target, c.spec.label);
    }
    // Every parameter of every device.
    const auto st = s.state();
    const int slots = slotCountOf(s, st, strip);
    for (int slot = 0; slot < slots; ++slot) {
        const auto params = s.parameters(strip, slot);
        if (params.empty()) continue;
        const juce::String dev = slotName(s, st, strip, slot);
        for (const auto& p : params)
            add("param:" + std::to_string(slot) + ":" + p.info.id, dev + ": " + juce::String(p.info.name));
        add("mix:" + std::to_string(slot), dev + ": Wet/dry");
        add("bypass:" + std::to_string(slot), dev + ": Bypass");
    }
    // Every setting of the strip's own modulators.
    for (const auto& mod : s.modulators(strip)) {
        ModType type = ModType::Lfo;
        if (!modTypeFrom(mod.type, type)) continue;
        const juce::String dev = "Modulator " + juce::String(mod.name.empty() ? mod.type + " " + mod.id.substr(1) : mod.name);
        for (const auto& p : modSettings(type, mod.steps)) add("mod:" + mod.id + ":" + p.id, dev + ": " + juce::String(p.name));
    }
    // Every parameter of every MIDI effect in front of the instrument.
    for (const auto& fx : s.midiEffects(strip)) {
        const juce::String dev = fx.loadedName.empty() ? "MIDI effect " + juce::String(fx.index + 1) : juce::String(fx.loadedName);
        for (const auto& p : fx.params)
            add("midifx:" + std::to_string(fx.index) + ":" + p.info.id, dev + ": " + juce::String(p.info.name));
    }
    return out;
}

juce::String ArrangeView::AutoLane::labelOf(Session& s, const std::string& strip, const std::string& t) {
    if (t == "gain") return "Volume";
    if (t == "pan") return "Pan";
    if (t == "mute") return "Mute";
    if (t == "intensity") return "Intensity";
    for (const auto& c : s.controls(strip))
        if (c.spec.target == t && !c.spec.label.empty()) return c.spec.label;
    const auto st = s.state();
    if (startsWith(t, "param:")) {
        const auto colon = t.find(':', 6);
        if (colon != std::string::npos) {
            const int slot = std::atoi(t.substr(6, colon - 6).c_str());
            for (const auto& p : s.parameters(strip, slot))
                if (p.info.id == t.substr(colon + 1)) return slotName(s, st, strip, slot) + ": " + juce::String(p.info.name);
            return slotName(s, st, strip, slot) + ": " + juce::String(t.substr(colon + 1)) + " (not loaded)";
        }
    }
    if (startsWith(t, "mod:")) {
        ParameterInfo info;
        float value = 0.0f;
        std::string mod;
        if (s.modTarget(strip, t, info, value, &mod)) return "Modulator " + juce::String(mod) + ": " + juce::String(info.name);
        return "Modulator setting (gone)";
    }
    if (startsWith(t, "midifx:")) {
        const auto colon = t.find(':', 7);
        if (colon != std::string::npos) {
            const int index = std::atoi(t.substr(7, colon - 7).c_str());
            for (const auto& fx : s.midiEffects(strip)) {
                if (fx.index != index) continue;
                for (const auto& p : fx.params)
                    if (p.info.id == t.substr(colon + 1))
                        return (fx.loadedName.empty() ? juce::String("MIDI effect") : juce::String(fx.loadedName)) + ": " + juce::String(p.info.name);
            }
            return "MIDI effect: " + juce::String(t.substr(colon + 1)) + " (not loaded)";
        }
    }
    if (startsWith(t, "mix:")) return slotName(s, st, strip, std::atoi(t.c_str() + 4)) + ": Wet/dry";
    if (startsWith(t, "bypass:")) return slotName(s, st, strip, std::atoi(t.c_str() + 7)) + ": Bypass";
    if (startsWith(t, "send:")) return "Send " + juce::String(std::atoi(t.c_str() + 5) + 1);
    if (startsWith(t, "value:")) return juce::String(t.substr(6));
    return juce::String(t);
}

// ------------------------------------------------------------------ lane

ArrangeView::AutoLane::AutoLane(ArrangeView& owner, std::string strip, std::string target)
    : owner_(owner), strip_(std::move(strip)), target_(std::move(target)) {
    setWantsKeyboardFocus(true);
    targetButton_.setTooltip("What this lane moves. Click to choose another control or device parameter");
    targetButton_.onClick = [this] { showTargetMenu(); };
    modeButton_.setTooltip("This strip's automation mode. Read plays the lanes; Touch records a control while you hold it "
                           "during playback; Latch keeps recording until stop; Write records every lane from play to "
                           "stop; Off ignores the lanes");
    modeButton_.onClick = [this] { showModeMenu(); };
    remove_.setTooltip("Hide this lane (its automation stays)");
    remove_.onClick = [this] {
        auto* view = &owner_;
        const auto s = strip_, t = target_;
        juce::MessageManager::callAsync([view, s, t] { view->removeAutomationLane(s, t); });
    };
    reenable_.setTooltip("You moved this control by hand, so it holds your value. Click to play the lane again");
    setRole(reenable_, "automation");
    reenable_.onClick = [this] { session().reenableAutomation(strip_, target_); };
    pencil_.setButtonText(juce::String::fromUTF8("\xe2\x9c\x8e"));  // a pencil
    pencil_.setClickingTogglesState(true);
    pencil_.setTooltip("Draw: drag across any automation lane to draw (or hold Cmd while dragging)");
    pencil_.onClick = [this] {
        owner_.autoDraw_ = pencil_.getToggleState();  // every lane picks it up on its next update
    };
    value_.setFont(juce::FontOptions(11.0f));
    value_.setJustificationType(juce::Justification::centredLeft);
    value_.setInterceptsMouseClicks(false, false);
    for (juce::Component* c : {static_cast<juce::Component*>(&targetButton_), static_cast<juce::Component*>(&modeButton_),
                               static_cast<juce::Component*>(&remove_), static_cast<juce::Component*>(&pencil_),
                               static_cast<juce::Component*>(&value_)})
        addAndMakeVisible(c);
    addChildComponent(reenable_);
}

ArrangeView::AutoLane::~AutoLane() {
    if (inEdit_) session().endEdit();
}

Session& ArrangeView::AutoLane::session() { return owner_.host_.session(); }

void ArrangeView::AutoLane::setPlace(int depth, std::vector<int> guides) {
    depth_ = depth;
    guides_ = std::move(guides);
    resized();
}

void ArrangeView::AutoLane::update(const StripInfo& info, const std::string& clock) {
    clock_ = clock;
    mode_ = info.automationMode;
    automationOn_ = info.automationOn;
    overridden_ = std::find(info.overridden.begin(), info.overridden.end(), target_) != info.overridden.end();
    recording_ = std::find(info.recording.begin(), info.recording.end(), target_) != info.recording.end();
    if (drag_ == Drag::None) {
        std::vector<AutomationPoint> pts;
        for (const auto& l : info.automation)
            if (l.target == target_) pts = l.points;
        if (pts.size() != pts_.size()) sel_.assign(pts.size(), false);
        pts_ = std::move(pts);
    }
    const juce::String label = labelOf(session(), strip_, target_);
    if (label != label_) {
        label_ = label;
        targetButton_.setButtonText(label_ + juce::String::fromUTF8("  \xe2\x96\xbe"));
        readRange();
    }
    const char* modeText[] = {"Off", "Read", "Touch", "Latch", "Write"};
    modeButton_.setButtonText(modeText[static_cast<int>(mode_)]);
    const bool writes = mode_ == AutomationMode::Touch || mode_ == AutomationMode::Latch || mode_ == AutomationMode::Write;
    modeButton_.setColour(juce::TextButton::buttonColourId, writes ? T().record.withAlpha(0.75f)
                                                         : mode_ == AutomationMode::Off ? T().bypass
                                                                                        : T().button);
    reenable_.setVisible(overridden_);
    pencil_.setToggleState(owner_.autoDraw_, juce::dontSendNotification);
    const double q = session().quarterAt(clock_, owner_.state_.transport.positionSeconds);
    value_.setText(pts_.empty() ? juce::String("no points")
                                : (recording_ ? "REC " : "") + format(automationValueAt(pts_, q)),
                   juce::dontSendNotification);
    value_.setColour(juce::Label::textColourId, recording_ ? T().record : overridden_ ? T().textDim : T().text);
    const bool open = editable();
    remove_.setEnabled(true);
    targetButton_.setEnabled(open);
    repaint();
}

void ArrangeView::AutoLane::readRange() {
    range_ = {};
    const std::string& t = target_;
    if (t == "gain" || startsWith(t, "send:")) {
        range_ = {0.0f, 4.0f, 1.0f, false, "dB"};
    } else if (t == "pan") {
        range_ = {-1.0f, 1.0f, kNoMid, false, ""};
    } else if (t == "mute" || startsWith(t, "bypass:")) {
        range_ = {0.0f, 1.0f, kNoMid, true, ""};
    } else if (t == "intensity" || startsWith(t, "mix:")) {
        range_ = {0.0f, 1.0f, kNoMid, false, "%"};
    } else if (startsWith(t, "param:")) {
        const auto colon = t.find(':', 6);
        if (colon != std::string::npos)
            for (const auto& p : session().parameters(strip_, std::atoi(t.substr(6, colon - 6).c_str())))
                if (p.info.id == t.substr(colon + 1) && p.info.max > p.info.min)
                    range_ = {p.info.min, p.info.max, p.info.mid, false, juce::String(p.info.unit), true};
    } else if (startsWith(t, "mod:")) {
        ParameterInfo info;
        float value = 0.0f;
        if (session().modTarget(strip_, t, info, value) && info.max > info.min)
            range_ = {info.min, info.max, info.mid, info.choices.size() == 2 || info.id == "on", juce::String(info.unit), true};
    } else if (startsWith(t, "midifx:")) {
        const auto colon = t.find(':', 7);
        if (colon != std::string::npos)
            for (const auto& fx : session().midiEffects(strip_))
                if (fx.index == std::atoi(t.substr(7, colon - 7).c_str()))
                    for (const auto& p : fx.params)
                        if (p.info.id == t.substr(colon + 1) && p.info.max > p.info.min)
                            range_ = {p.info.min, p.info.max, p.info.mid, !p.info.choices.empty() && p.info.choices.size() == 2, juce::String(p.info.unit), true};
    } else {
        for (const auto& c : session().controls(strip_))
            if (c.spec.target == t && c.spec.max > c.spec.min)
                range_ = {c.spec.min, c.spec.max, c.spec.skewed() ? c.spec.mid : kNoMid,
                          c.spec.kind == "toggle", juce::String(c.spec.unit), c.spec.plain};
    }
    // Points outside the range (a parameter that changed) still show.
    for (const auto& p : pts_) {
        range_.lo = std::min(range_.lo, p.value);
        range_.hi = std::max(range_.hi, p.value);
    }
}

float ArrangeView::AutoLane::toNorm(float v) const {
    const float span = range_.hi - range_.lo;
    if (span <= 0.0f) return 0.5f;
    if (range_.centre > range_.lo && range_.centre < range_.hi) {
        juce::NormalisableRange<float> r(range_.lo, range_.hi);
        r.setSkewForCentre(range_.centre);
        return r.convertTo0to1(juce::jlimit(range_.lo, range_.hi, v));
    }
    return juce::jlimit(0.0f, 1.0f, (v - range_.lo) / span);
}

float ArrangeView::AutoLane::fromNorm(float n) const {
    n = juce::jlimit(0.0f, 1.0f, n);
    float v;
    if (range_.centre > range_.lo && range_.centre < range_.hi) {
        juce::NormalisableRange<float> r(range_.lo, range_.hi);
        r.setSkewForCentre(range_.centre);
        v = r.convertFrom0to1(n);
    } else {
        v = range_.lo + (range_.hi - range_.lo) * n;
    }
    if (range_.toggle) v = n >= 0.5f ? range_.hi : range_.lo;
    return v;
}

juce::String ArrangeView::AutoLane::format(float v) const {
    if (range_.toggle) return v >= (range_.lo + range_.hi) * 0.5f ? "On" : "Off";
    if (range_.direct) {
        ParameterInfo info;
        info.min = range_.lo;
        info.max = range_.hi;
        info.mid = range_.centre;
        info.unit = range_.unit.toStdString();
        return formatParameter(info, v);
    }
    if (range_.unit == "dB" && !range_.direct) return v <= 1e-5f ? juce::String("-inf dB") : juce::String(20.0f * std::log10(v), 1) + " dB";
    if (target_ == "pan") {
        const int p = juce::roundToInt(v * 100.0f);
        return p == 0 ? juce::String("C") : p < 0 ? "L" + juce::String(-p) : "R" + juce::String(p);
    }
    if (range_.unit == "%") return juce::String(juce::roundToInt(v * 100.0f)) + "%";
    return juce::String(v, std::abs(range_.hi - range_.lo) >= 100.0f ? 0 : 2) + (range_.unit.isEmpty() ? "" : " " + range_.unit);
}

// ------------------------------------------------------------------ geometry

juce::Rectangle<int> ArrangeView::AutoLane::headerRect() const {
    return owner_.headerRight_ ? getLocalBounds().removeFromRight(owner_.headerWidth_)
                               : getLocalBounds().removeFromLeft(owner_.headerWidth_);
}

juce::Rectangle<int> ArrangeView::AutoLane::laneRect() const {
    return getLocalBounds().withTrimmedLeft(owner_.laneLeft()).withWidth(owner_.laneWidth());
}

float ArrangeView::AutoLane::xOfQuarter(double q) const {
    return static_cast<float>(owner_.laneLeft()) + owner_.secondsToX(owner_.host_.session().secondsAt(clock_, q));
}

double ArrangeView::AutoLane::quarterOfX(float x) const {
    return std::max(0.0, owner_.host_.session().quarterAt(clock_, owner_.xToSeconds(x - static_cast<float>(owner_.laneLeft()))));
}

float ArrangeView::AutoLane::yOfValue(float v) const {
    const float h = static_cast<float>(getHeight()) - 2.0f * kPad;
    return kPad + (1.0f - toNorm(v)) * h;
}

float ArrangeView::AutoLane::valueOfY(float y) const {
    const float h = static_cast<float>(getHeight()) - 2.0f * kPad;
    return fromNorm(1.0f - (y - kPad) / std::max(1.0f, h));
}

double ArrangeView::AutoLane::snap(double q, bool free) const {
    if (free) return std::max(0.0, q);
    const ClockInfo* c = clockOf(owner_.state_, clock_);
    if (!c || !c->map) return std::max(0.0, q);
    const Meter m = c->map->meterAt(q);
    const double beatPx = xOfQuarter(q + m.quartersPerMeterBeat()) - xOfQuarter(q);
    // The window's snap setting (toolbar, Cmd-4) applies here like everywhere else.
    return std::max(0.0, snap::toGrid(q, c->map->barStartAtOrBefore(q), m.quartersPerBar(), m.quartersPerMeterBeat(),
                                      beatPx, false));
}

int ArrangeView::AutoLane::pointAt(juce::Point<float> p) const {
    int best = -1;
    float bestD = kHit * kHit;
    for (size_t i = 0; i < pts_.size(); ++i) {
        const float dx = xOfQuarter(pts_[i].quarter) - p.x, dy = yOfValue(pts_[i].value) - p.y;
        const float d = dx * dx + dy * dy;
        if (d <= bestD) {
            bestD = d;
            best = static_cast<int>(i);
        }
    }
    return best;
}

int ArrangeView::AutoLane::segmentAt(juce::Point<float> p) const {
    if (pts_.size() < 2) return -1;
    const double q = quarterOfX(p.x);
    for (size_t i = 0; i + 1 < pts_.size(); ++i)
        if (q > pts_[i].quarter && q < pts_[i + 1].quarter) {
            const float y = yOfValue(automationValueAt(pts_, q));
            return std::abs(y - p.y) <= kHit * 1.5f ? static_cast<int>(i) : -1;
        }
    return -1;
}

bool ArrangeView::AutoLane::editable() const { return !owner_.locked_; }

void ArrangeView::AutoLane::resized() {
    auto head = headerRect();
    const int indent = 6 + depth_ * kGuide + 8;
    if (owner_.headerRight_) head.removeFromRight(indent);
    else head.removeFromLeft(indent);
    head = head.reduced(4, 4);
    auto row1 = head.removeFromTop(24);
    head.removeFromTop(4);
    auto row2 = head.removeFromTop(22);
    remove_.setBounds(row1.removeFromRight(22).reduced(1));
    modeButton_.setBounds(row1.removeFromRight(58).reduced(1));
    targetButton_.setBounds(row1.reduced(1));
    pencil_.setBounds(row2.removeFromRight(26).reduced(1));
    if (reenable_.isVisible() || overridden_) reenable_.setBounds(row2.removeFromRight(80).reduced(1));
    value_.setBounds(row2);
}

// ------------------------------------------------------------------ paint

void ArrangeView::AutoLane::paint(juce::Graphics& g) {
    const auto& t = T();
    const auto head = headerRect();
    g.setColour(t.header.darker(0.15f));
    g.fillRect(head);
    for (size_t i = 0; i < guides_.size(); ++i) {
        g.setColour(t.clockColour(guides_[i]).withAlpha(0.8f));
        const int x = owner_.headerRight_ ? head.getRight() - 3 - static_cast<int>(i) * kGuide : head.getX() + static_cast<int>(i) * kGuide;
        g.fillRect(x, 0, 3, getHeight());
    }
    // A bracket joining the lane to its strip above.
    const int indent = depth_ * kGuide + 6;
    const int bx = owner_.headerRight_ ? head.getRight() - indent - 2 : head.getX() + indent;
    g.setColour(t.automation.withAlpha(0.8f));
    g.fillRect(bx, 0, 2, getHeight() - 6);
    g.fillRect(owner_.headerRight_ ? bx - 6 : bx, getHeight() / 2, 8, 2);
    g.setColour(t.border);
    g.drawVerticalLine(owner_.headerRight_ ? head.getX() : head.getRight() - 1, 0.0f, static_cast<float>(getHeight()));
    g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));

    const auto lane = laneRect();
    g.saveState();
    g.reduceClipRegion(lane);
    g.setColour(recording_ ? t.panel.interpolatedWith(t.record, 0.10f) : t.panel.darker(0.12f));
    g.fillRect(lane);
    const float w = static_cast<float>(lane.getRight());
    const float h = static_cast<float>(getHeight());

    // The strip's grid: bars, and beats when there is room.
    if (const ClockInfo* c = clockOf(owner_.state_, clock_); c && c->map) {
        const TimeMap& map = *c->map;
        const double q0 = quarterOfX(static_cast<float>(lane.getX())), q1 = quarterOfX(w);
        const double beatPx = xOfQuarter(q0 + map.meterAt(q0).quartersPerMeterBeat()) - xOfQuarter(q0);
        if (beatPx > 10) {
            g.setColour(t.gridBeat);
            bool bar = false;
            for (double q = map.nextBeat(q0, bar); q <= q1; q = map.nextBeat(q + 1e-6, bar))
                g.drawVerticalLine(static_cast<int>(xOfQuarter(q)), 0.0f, h);
        }
        const double barPx = xOfQuarter(q0 + map.meterAt(q0).quartersPerBar()) - xOfQuarter(q0);
        const int barStep = barPx > 30 ? 1 : barPx > 8 ? 4 : 16;
        g.setColour(t.gridBar);
        for (int bar = std::max(0, map.barAt(q0)); map.barQuarter(bar) <= q1; ++bar)
            if (bar % barStep == 0) g.drawVerticalLine(static_cast<int>(xOfQuarter(map.barQuarter(bar))), 0.0f, h);
    }
    // The centre line (0 dB, pan centre) as a guide.
    if ((range_.centre > range_.lo && range_.centre < range_.hi) || target_ == "pan") {
        g.setColour(t.border.withAlpha(0.6f));
        g.drawHorizontalLine(static_cast<int>(yOfValue(target_ == "pan" ? 0.0f : range_.centre)), static_cast<float>(lane.getX()), w);
    }
    // The arrange view's time selection.
    if (owner_.selEnd_ > owner_.selStart_) {
        const float a = static_cast<float>(owner_.laneLeft()) + owner_.secondsToX(owner_.selStart_);
        const float b = static_cast<float>(owner_.laneLeft()) + owner_.secondsToX(owner_.selEnd_);
        g.setColour(t.selection.withAlpha(0.15f));
        g.fillRect(juce::Rectangle<float>(a, 0.0f, b - a, h));
    }

    const bool live = automationOn_ && !overridden_ && !recording_;
    const juce::Colour colour = live ? t.automation : t.textDim;
    if (pts_.empty()) {
        g.setColour(t.textDim);
        g.setFont(t.font(t.smallFontSize));
        if (!editable())
            g.drawText("Locked by show-safe", lane.reduced(10, 0), juce::Justification::centredLeft);
    } else {
        // The curve, sampled every few pixels so bends show.
        juce::Path path;
        const float x0 = static_cast<float>(lane.getX()), step = 3.0f;
        bool first = true;
        float lastY = 0.0f;
        for (float x = x0; x <= w + step; x += step) {
            const double q = quarterOfX(x);
            const float y = yOfValue(automationValueAt(pts_, q));
            if (first) {
                path.startNewSubPath(x, y);
                first = false;
            } else {
                // Steps: square corners.
                if (std::abs(y - lastY) > 0.5f) {
                    bool stepped = false;
                    for (size_t i = 0; i + 1 < pts_.size(); ++i) {
                        const float px = xOfQuarter(pts_[i + 1].quarter);
                        if (pts_[i].step && px > x - step && px <= x) {
                            path.lineTo(px, lastY);
                            path.lineTo(px, y);
                            stepped = true;
                        }
                    }
                    (void)stepped;
                }
                path.lineTo(x, y);
            }
            lastY = y;
        }
        juce::Path fill(path);
        fill.lineTo(w + step, h);
        fill.lineTo(x0, h);
        fill.closeSubPath();
        g.setColour(colour.withAlpha(live ? 0.16f : 0.07f));
        g.fillPath(fill);
        g.setColour(colour.withAlpha(live ? 1.0f : 0.6f));
        if (live) g.strokePath(path, juce::PathStrokeType(1.6f));
        else {
            juce::Path dashed;
            const float dashes[] = {5.0f, 4.0f};
            juce::PathStrokeType(1.4f).createDashedStroke(dashed, path, dashes, 2);
            g.fillPath(dashed);
        }
        for (size_t i = 0; i < pts_.size(); ++i) {
            const float x = xOfQuarter(pts_[i].quarter), y = yOfValue(pts_[i].value);
            if (x < x0 - kDot || x > w + kDot) continue;
            const bool s = i < sel_.size() && sel_[i];
            g.setColour(s ? t.selection : t.panel);
            g.fillEllipse(x - kDot, y - kDot, kDot * 2.0f, kDot * 2.0f);
            g.setColour(s ? t.text : colour);
            g.drawEllipse(x - kDot, y - kDot, kDot * 2.0f, kDot * 2.0f, 1.4f);
        }
    }
    if (overridden_ || recording_ || !automationOn_) {
        g.setFont(t.font(t.smallFontSize, true));
        const juce::String note = recording_ ? "Recording" : overridden_ ? "Overridden by hand: Re-enable to play the lane" : "Automation off";
        g.setColour(recording_ ? t.record : t.warning);
        g.drawText(note, lane.reduced(8, 2), juce::Justification::topRight);
    }
    if (drag_ == Drag::Select) {
        g.setColour(t.selection.withAlpha(0.2f));
        g.fillRect(band_);
        g.setColour(t.selection);
        g.drawRect(band_, 1.0f);
    }
    // Playhead.
    const float px = static_cast<float>(owner_.laneLeft()) + owner_.secondsToX(owner_.state_.transport.positionSeconds);
    g.setColour(t.playhead);
    g.drawVerticalLine(static_cast<int>(px), 0.0f, h);
    g.restoreState();
}

// ------------------------------------------------------------------ editing

void ArrangeView::AutoLane::commit(std::vector<AutomationPoint> pts, std::vector<bool> sel) {
    pts = sorted(std::move(pts), &sel);
    for (auto& p : pts) {
        p.quarter = std::max(0.0, p.quarter);
        p.value = juce::jlimit(std::min(range_.lo, range_.hi), std::max(range_.lo, range_.hi), p.value);
    }
    std::string error;
    if (!session().setAutomation(strip_, target_, pts, error)) {
        owner_.host_.log("Automation: " + juce::String(error));
        return;
    }
    pts_ = std::move(pts);
    sel_ = std::move(sel);
    repaint();
}

void ArrangeView::AutoLane::deleteSelected() {
    std::vector<AutomationPoint> keep;
    for (size_t i = 0; i < pts_.size(); ++i)
        if (!(i < sel_.size() && sel_[i])) keep.push_back(pts_[i]);
    if (keep.size() == pts_.size()) return;
    commit(keep, std::vector<bool>(keep.size(), false));
}

void ArrangeView::AutoLane::copySelected() {
    AutoClip clip;
    clip.target = target_;
    double first = -1.0;
    for (size_t i = 0; i < pts_.size(); ++i) {
        if (!(i < sel_.size() && sel_[i])) continue;
        if (first < 0) first = pts_[i].quarter;
        auto p = pts_[i];
        p.quarter -= first;
        clip.points.push_back(p);
    }
    if (!clip.points.empty()) owner_.autoClipboard_ = clip;
}

void ArrangeView::AutoLane::pasteAt(double q) {
    if (!owner_.autoClipboard_ || owner_.autoClipboard_->points.empty()) return;
    const auto& src = owner_.autoClipboard_->points;
    const double end = q + src.back().quarter;
    std::vector<AutomationPoint> next;
    std::vector<bool> sel;
    for (const auto& p : pts_)
        if (p.quarter < q - 1e-6 || p.quarter > end + 1e-6) {
            next.push_back(p);
            sel.push_back(false);
        }
    const bool sameKind = owner_.autoClipboard_->target == target_;
    for (auto p : src) {
        p.quarter += q;
        if (!sameKind) p.value = juce::jlimit(range_.lo, range_.hi, p.value);
        next.push_back(p);
        sel.push_back(true);
    }
    commit(next, sel);
}

// ------------------------------------------------------------------ mouse

void ArrangeView::AutoLane::mouseMove(const juce::MouseEvent& e) {
    if (!laneRect().contains(e.getPosition())) {
        setMouseCursor(juce::MouseCursor::NormalCursor);
        setTooltip({});
        return;
    }
    const int pi = pointAt(e.position);
    if (pi >= 0) {
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        setTooltip(format(pts_[static_cast<size_t>(pi)].value));
    } else if (owner_.autoDraw_ || e.mods.isCommandDown()) {
        setMouseCursor(juce::MouseCursor::CrosshairCursor);
        setTooltip("Drag to draw");
    } else {
        setMouseCursor(segmentAt(e.position) >= 0 && e.mods.isAltDown() ? juce::MouseCursor::UpDownResizeCursor
                                                                         : juce::MouseCursor::NormalCursor);
        setTooltip("Click to add a point; Shift-drag to select; Alt-drag a line to bend it; double-click a point to delete it");
    }
}

void ArrangeView::AutoLane::mouseDown(const juce::MouseEvent& e) {
    grabKeyboardFocus();
    drag_ = Drag::None;
    if (!laneRect().contains(e.getPosition())) return;
    if (e.mods.isPopupMenu()) {
        showMenu(e);
        return;
    }
    if (!editable()) return;
    dragStart_ = pts_;
    const int pi = pointAt(e.position);
    if (pi >= 0) {
        // Select (Shift adds), then drag the selection.
        if (e.mods.isShiftDown()) sel_[static_cast<size_t>(pi)] = !sel_[static_cast<size_t>(pi)];
        else if (!sel_[static_cast<size_t>(pi)]) sel_.assign(pts_.size(), false), sel_[static_cast<size_t>(pi)] = true;
        dragSel_ = sel_;
        grabbed_ = pi;
        grabQuarter_ = pts_[static_cast<size_t>(pi)].quarter;
        grabNorm_ = toNorm(pts_[static_cast<size_t>(pi)].value);
        drag_ = Drag::Points;
        repaint();
        return;
    }
    if (owner_.autoDraw_ || e.mods.isCommandDown()) {
        drag_ = Drag::Draw;
        drawn_.clear();
        session().beginEdit("Draw automation");
        inEdit_ = true;
        mouseDrag(e);
        return;
    }
    if (e.mods.isShiftDown()) {
        drag_ = Drag::Select;
        band_ = {e.position, e.position};
        return;
    }
    const int seg = segmentAt(e.position);
    if (seg >= 0 && e.mods.isAltDown()) {
        drag_ = Drag::Bend;
        grabbed_ = seg;
        grabNorm_ = pts_[static_cast<size_t>(seg)].curve;
        session().beginEdit("Bend automation");
        inEdit_ = true;
        return;
    }
    // A new point: on the line it keeps the line's value.
    const double q = snap(quarterOfX(e.position.x), e.mods.isAltDown());
    float v = valueOfY(e.position.y);
    if (!pts_.empty() && seg >= 0) v = automationValueAt(pts_, q);
    if (pts_.empty() && range_.toggle) v = valueOfY(e.position.y);
    auto next = pts_;
    std::vector<bool> sel(next.size(), false);
    next.push_back({q, v, range_.toggle, 0.0f});
    sel.push_back(true);
    session().beginEdit("Add automation point");
    inEdit_ = true;
    commit(next, sel);
    // And drag it straight away.
    for (size_t i = 0; i < sel_.size(); ++i)
        if (sel_[i]) grabbed_ = static_cast<int>(i);
    dragStart_ = pts_;
    dragSel_ = sel_;
    grabQuarter_ = q;
    grabNorm_ = toNorm(v);
    drag_ = Drag::Points;
}

void ArrangeView::AutoLane::mouseDrag(const juce::MouseEvent& e) {
    switch (drag_) {
        case Drag::None: return;
        case Drag::Select: {
            band_ = juce::Rectangle<float>(e.mouseDownPosition, e.position);
            for (size_t i = 0; i < pts_.size(); ++i)
                sel_[i] = band_.contains(xOfQuarter(pts_[i].quarter), yOfValue(pts_[i].value));
            repaint();
            return;
        }
        case Drag::Bend: {
            if (grabbed_ < 0 || grabbed_ + 1 >= static_cast<int>(pts_.size())) return;
            auto next = pts_;
            auto& a = next[static_cast<size_t>(grabbed_)];
            const auto& b = next[static_cast<size_t>(grabbed_) + 1];
            // Dragging toward the later point's value eases in; away bends out.
            const float dir = b.value >= a.value ? 1.0f : -1.0f;
            a.curve = juce::jlimit(-1.0f, 1.0f, grabNorm_ + dir * e.getDistanceFromDragStartY() / 60.0f);
            commit(next, sel_);
            return;
        }
        case Drag::Draw: {
            // Pencil: points along the drag on the snap grid (Alt: free),
            // replacing whatever was under it.
            const double q = snap(quarterOfX(e.position.x), e.mods.isAltDown());
            const float v = valueOfY(e.position.y);
            auto it = std::find_if(drawn_.begin(), drawn_.end(), [&](const auto& p) { return std::abs(p.quarter - q) < 1e-6; });
            if (it != drawn_.end()) it->value = v;
            else drawn_.push_back({q, v, range_.toggle, 0.0f});
            std::sort(drawn_.begin(), drawn_.end(), [](const auto& a, const auto& b) { return a.quarter < b.quarter; });
            const double a = drawn_.front().quarter, b = drawn_.back().quarter;
            std::vector<AutomationPoint> next;
            for (const auto& p : dragStart_)
                if (p.quarter < a - 1e-6 || p.quarter > b + 1e-6) next.push_back(p);
            next.insert(next.end(), drawn_.begin(), drawn_.end());
            commit(next, std::vector<bool>(next.size(), false));
            return;
        }
        case Drag::Points: {
            if (e.getDistanceFromDragStart() < 2 || grabbed_ < 0) return;
            if (!inEdit_) {
                session().beginEdit("Move automation");
                inEdit_ = true;
            }
            const bool fine = e.mods.isShiftDown();
            const double target = snap(quarterOfX(e.position.x), e.mods.isAltDown());
            double dq = fine ? 0.0 : target - grabQuarter_;
            const float h = static_cast<float>(getHeight()) - 2.0f * kPad;
            const float dn = -static_cast<float>(e.getDistanceFromDragStartY()) / std::max(1.0f, h) * (fine ? 0.15f : 1.0f);
            // The selection keeps its order: it can't pass the points around it.
            double lo = -1e9, hi = 1e9;
            int firstSel = -1, lastSel = -1;
            for (size_t i = 0; i < dragStart_.size(); ++i)
                if (dragSel_[i]) {
                    if (firstSel < 0) firstSel = static_cast<int>(i);
                    lastSel = static_cast<int>(i);
                }
            if (firstSel > 0) lo = dragStart_[static_cast<size_t>(firstSel) - 1].quarter - dragStart_[static_cast<size_t>(firstSel)].quarter;
            if (lastSel >= 0 && lastSel + 1 < static_cast<int>(dragStart_.size()))
                hi = dragStart_[static_cast<size_t>(lastSel) + 1].quarter - dragStart_[static_cast<size_t>(lastSel)].quarter;
            if (firstSel >= 0) lo = std::max(lo, -dragStart_[static_cast<size_t>(firstSel)].quarter);
            dq = juce::jlimit(lo, hi, dq);
            auto next = dragStart_;
            for (size_t i = 0; i < next.size(); ++i) {
                if (!dragSel_[i]) continue;
                next[i].quarter += dq;
                next[i].value = fromNorm(toNorm(dragStart_[i].value) + dn);
            }
            commit(next, dragSel_);
            setTooltip(format(next[static_cast<size_t>(grabbed_)].value));
            return;
        }
    }
}

void ArrangeView::AutoLane::mouseUp(const juce::MouseEvent& e) {
    // A click on empty lane without moving moves the playhead, like the track lanes.
    if (drag_ == Drag::Select && e.getDistanceFromDragStart() < 3) {
        sel_.assign(pts_.size(), false);
        session().locateSeconds(owner_.snapSeconds(std::max(0.0, owner_.xToSeconds(e.position.x - static_cast<float>(owner_.laneLeft()))), e.mods.isAltDown()));
    }
    if (inEdit_) session().endEdit();
    inEdit_ = false;
    drag_ = Drag::None;
    grabbed_ = -1;
    repaint();
}

void ArrangeView::AutoLane::mouseDoubleClick(const juce::MouseEvent& e) {
    if (!editable() || !laneRect().contains(e.getPosition())) return;
    const int pi = pointAt(e.position);
    if (pi < 0) return;
    auto next = pts_;
    next.erase(next.begin() + pi);
    commit(next, std::vector<bool>(next.size(), false));
}

bool ArrangeView::AutoLane::keyPressed(const juce::KeyPress& key) {
    if (!editable()) return false;
    const auto cmd = juce::ModifierKeys::commandModifier;
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) {
        deleteSelected();
        return true;
    }
    if (key == juce::KeyPress('a', cmd, 0)) {
        sel_.assign(pts_.size(), true);
        repaint();
        return true;
    }
    if (key == juce::KeyPress('c', cmd, 0)) {
        copySelected();
        return true;
    }
    if (key == juce::KeyPress('v', cmd, 0)) {
        pasteAt(session().quarterAt(clock_, owner_.state_.transport.positionSeconds));
        return true;
    }
    if (key == juce::KeyPress('d', cmd, 0)) {
        double first = -1.0, last = -1.0;
        for (size_t i = 0; i < pts_.size(); ++i)
            if (sel_[i]) {
                if (first < 0) first = pts_[i].quarter;
                last = pts_[i].quarter;
            }
        if (first < 0) return true;
        copySelected();
        // Right after the selection, a whole number of beats on.
        pasteAt(last + std::max(1.0, std::ceil(last - first)));
        return true;
    }
    return false;
}

// ------------------------------------------------------------------ menus

void ArrangeView::AutoLane::showMenu(const juce::MouseEvent& e) {
    const bool open = editable();
    const int pi = pointAt(e.position);
    if (pi >= 0 && !sel_[static_cast<size_t>(pi)]) {
        sel_.assign(pts_.size(), false);
        sel_[static_cast<size_t>(pi)] = true;
        repaint();
    }
    const auto anySel = std::any_of(sel_.begin(), sel_.end(), [](bool b) { return b; });
    const double atQ = snap(quarterOfX(e.position.x), false);
    juce::PopupMenu m;
    juce::Component::SafePointer<AutoLane> safe(this);
    m.addItem("Add point here", open, false, [safe, atQ, y = e.position.y] {
        if (!safe) return;
        auto next = safe->pts_;
        next.push_back({atQ, safe->pts_.empty() ? safe->valueOfY(y) : automationValueAt(safe->pts_, atQ), safe->range_.toggle, 0.0f});
        safe->commit(next, std::vector<bool>(next.size(), false));
    });
    m.addItem("Delete selected points", open && anySel, false, [safe] { if (safe) safe->deleteSelected(); });
    m.addItem("Copy selected points", anySel, false, [safe] { if (safe) safe->copySelected(); });
    m.addItem("Paste at playhead", open && owner_.autoClipboard_.has_value(), false, [safe] {
        if (safe) safe->pasteAt(safe->session().quarterAt(safe->clock_, safe->owner_.state_.transport.positionSeconds));
    });
    m.addItem("Select all points", !pts_.empty(), false, [safe] {
        if (!safe) return;
        safe->sel_.assign(safe->pts_.size(), true);
        safe->repaint();
    });
    if (owner_.selEnd_ > owner_.selStart_) {
        const double a = session().quarterAt(clock_, owner_.selStart_), b = session().quarterAt(clock_, owner_.selEnd_);
        m.addItem("Select points in the time selection", !pts_.empty(), false, [safe, a, b] {
            if (!safe) return;
            for (size_t i = 0; i < safe->pts_.size(); ++i) safe->sel_[i] = safe->pts_[i].quarter >= a && safe->pts_[i].quarter <= b;
            safe->repaint();
        });
        m.addItem("Ramp across the time selection", open, false, [safe, a, b] {
            if (!safe) return;
            // Keeps the values at the edges and joins them with a straight line.
            const float va = automationValueAt(safe->pts_, a), vb = automationValueAt(safe->pts_, b);
            std::vector<AutomationPoint> next;
            for (const auto& p : safe->pts_)
                if (p.quarter < a || p.quarter > b) next.push_back(p);
            next.push_back({a, safe->pts_.empty() ? safe->fromNorm(0.0f) : va, false, 0.0f});
            next.push_back({b, safe->pts_.empty() ? safe->fromNorm(1.0f) : vb, false, 0.0f});
            safe->commit(next, std::vector<bool>(next.size(), false));
        });
    }
    m.addSeparator();
    juce::PopupMenu shape;
    auto setShape = [safe](std::function<void(AutomationPoint&)> f) {
        if (!safe) return;
        auto next = safe->pts_;
        for (size_t i = 0; i < next.size(); ++i)
            if (safe->sel_[i]) f(next[i]);
        safe->commit(next, safe->sel_);
    };
    shape.addItem("Straight", open && anySel, false, [setShape] { setShape([](AutomationPoint& p) { p.curve = 0.0f; p.step = false; }); });
    shape.addItem("Ease in (slow start)", open && anySel, false, [setShape] { setShape([](AutomationPoint& p) { p.curve = 0.6f; p.step = false; }); });
    shape.addItem("Ease out (fast start)", open && anySel, false, [setShape] { setShape([](AutomationPoint& p) { p.curve = -0.6f; p.step = false; }); });
    shape.addItem("Hold until the next point (step)", open && anySel, false, [setShape] { setShape([](AutomationPoint& p) { p.step = true; }); });
    m.addSubMenu("Shape of the selected points", shape, open && anySel);
    m.addSeparator();
    m.addItem("Clear this lane", open && !pts_.empty(), false, [safe] {
        if (safe) safe->commit({}, {});
    });
    m.addItem("Automation follows clips", open, session().automationFollowsClips(), [safe] {
        if (safe) safe->session().setAutomationFollowsClips(!safe->session().automationFollowsClips());
    });
    m.addItem("Hide this lane", true, false, [safe] {
        if (!safe) return;
        auto* view = &safe->owner_;
        const auto s = safe->strip_, t = safe->target_;
        juce::MessageManager::callAsync([view, s, t] { view->removeAutomationLane(s, t); });
    });
    m.showMenuAsync({});
}

void ArrangeView::AutoLane::showTargetMenu() {
    juce::PopupMenu m;
    auto& s = session();
    StripInfo info;
    s.stripInfo(strip_, info);
    std::set<std::string> withPoints;
    for (const auto& l : info.automation)
        if (!l.points.empty()) withPoints.insert(l.target);
    const auto targets = targetsOf(s, strip_);
    juce::Component::SafePointer<AutoLane> safe(this);
    std::map<juce::String, juce::PopupMenu> devices;
    std::vector<juce::String> deviceOrder;
    for (const auto& [t, label] : targets) {
        const bool tick = t == target_;
        const juce::String text = label + (withPoints.count(t) ? juce::String::fromUTF8("  \xe2\x80\xa2") : "");
        auto pick = [safe, t = t] {
            if (!safe) return;
            auto* view = &safe->owner_;
            const auto strip = safe->strip_, old = safe->target_;
            juce::MessageManager::callAsync([view, strip, old, t] {
                view->removeAutomationLane(strip, old);
                view->addAutomationLane(strip, t);
            });
        };
        const auto colon = label.indexOf(": ");
        if (startsWith(t, "param:") || startsWith(t, "mix:") || startsWith(t, "bypass:") || startsWith(t, "midifx:") || startsWith(t, "mod:")) {
            const juce::String dev = colon > 0 ? label.substring(0, colon) : juce::String("Device");
            if (!devices.count(dev)) deviceOrder.push_back(dev);
            devices[dev].addItem(colon > 0 ? label.substring(colon + 2) + (withPoints.count(t) ? juce::String::fromUTF8("  \xe2\x80\xa2") : "") : text,
                                 true, tick, pick);
        } else {
            m.addItem(text, true, tick, pick);
        }
    }
    if (!deviceOrder.empty()) m.addSeparator();
    for (const auto& d : deviceOrder) m.addSubMenu(d, devices[d]);
    m.addSeparator();
    m.addSectionHeader(juce::String::fromUTF8("\xe2\x80\xa2 has automation"));
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&targetButton_));
}

void ArrangeView::AutoLane::showModeMenu() {
    juce::PopupMenu m;
    juce::Component::SafePointer<AutoLane> safe(this);
    const std::pair<AutomationMode, const char*> modes[] = {
        {AutomationMode::Off, "Off: ignore the lanes"},
        {AutomationMode::Read, "Read: play the lanes"},
        {AutomationMode::Touch, "Touch: record while a control is held"},
        {AutomationMode::Latch, "Latch: record from the first move until stop"},
        {AutomationMode::Write, "Write: record every lane from play to stop"}};
    for (const auto& [mode, label] : modes)
        m.addItem(label, true, mode == mode_, [safe, mode = mode] {
            std::string error;
            if (safe) safe->session().setAutomationMode(safe->strip_, mode, error);
        });
    m.addSeparator();
    m.addItem("Re-enable this strip's lanes", overridden_ || true, false, [safe] {
        if (safe) safe->session().reenableAutomation(safe->strip_);
    });
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&modeButton_));
}

// ------------------------------------------------------------------ the view's side

std::vector<std::string> ArrangeView::lanesOf(const std::string& strip) const {
    auto it = autoLanes_.find(strip);
    if (it != autoLanes_.end() && !it->second.empty()) return it->second;
    // Nothing chosen yet: the lanes that have automation, else volume.
    std::vector<std::string> out;
    StripInfo info;
    if (host_.session().stripInfo(strip, info))
        for (const auto& l : info.automation)
            if (!l.points.empty()) out.push_back(l.target);
    if (out.empty()) out.push_back("gain");
    return out;
}

void ArrangeView::saveAutomationLanes() {
    auto j = nlohmann::json::parse(host_.session().uiJson(), nullptr, false);
    if (!j.is_object()) j = nlohmann::json::object();
    if (autoOpen_.empty()) j.erase("automationOpen");
    else j["automationOpen"] = autoOpen_;
    nlohmann::json lanes = nlohmann::json::object();
    for (const auto& [strip, targets] : autoLanes_)
        if (!targets.empty()) lanes[strip] = targets;
    if (lanes.empty()) j.erase("automationLanes");
    else j["automationLanes"] = lanes;
    host_.session().setUiJson(j.dump());
    heightsSeen_ = host_.session().uiJson();
    rowKey_.clear();  // rebuild the rows
    update(state_);
}

void ArrangeView::toggleAutomation(const std::string& strip) {
    if (!autoOpen_.erase(strip)) {
        autoOpen_.insert(strip);
        if (autoLanes_[strip].empty()) autoLanes_[strip] = lanesOf(strip);
    }
    saveAutomationLanes();
}

void ArrangeView::addAutomationLane(const std::string& strip, const std::string& target) {
    autoOpen_.insert(strip);
    auto& lanes = autoLanes_[strip];
    if (lanes.empty()) lanes = lanesOf(strip);
    if (std::find(lanes.begin(), lanes.end(), target) == lanes.end()) lanes.push_back(target);
    saveAutomationLanes();
}

void ArrangeView::removeAutomationLane(const std::string& strip, const std::string& target) {
    auto& lanes = autoLanes_[strip];
    if (lanes.empty()) lanes = lanesOf(strip);
    lanes.erase(std::remove(lanes.begin(), lanes.end(), target), lanes.end());
    if (lanes.empty()) autoOpen_.erase(strip);
    saveAutomationLanes();
}

}  // namespace signalbox::app
