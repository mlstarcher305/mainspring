// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Quantize.h"
#include "signalbox/Scales.h"
#include "PianoRoll.h"
#include "Snap.h"
#include "Theme.h"
#include "signalbox/LaneOrder.h"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <cmath>
#include <vector>

namespace signalbox::app {

namespace {

const Theme& T() { return Theme::current(); }

bool isBlack(int pitch) {
    const int k = ((pitch % 12) + 12) % 12;
    return k == 1 || k == 3 || k == 6 || k == 8 || k == 10;
}

juce::String pitchName(int pitch, bool flats = false) {
    return juce::String(signalbox::noteName(pitch, flats)) + juce::String(pitch / 12 - 1);
}

struct GridChoice {
    const char* name;
    double quarters;
};
const GridChoice kGrids[] = {{"1/4", 1.0},         {"1/8", 0.5},          {"1/16", 0.25}, {"1/32", 0.125},
                             {"1/8 triplet", 1.0 / 3.0}, {"1/16 triplet", 1.0 / 6.0}};

struct LaneChoice {
    const char* name;
    int cc;  // -1: velocity
};
constexpr int kAdaptiveGrid = 100;  // the grid menu's id for Adaptive

constexpr int kNoteLane = -2;       // lane codes -2, -3, -4: a note's own bend, pressure, timbre

const LaneChoice kLanes[] = {{"Velocity", -1},
                             {"Pitch bend", ClipControl::kPitchBend},
                             {"Mod wheel (CC 1)", 1},
                             {"Breath (CC 2)", 2},
                             {"Volume (CC 7)", 7},
                             {"Pan (CC 10)", 10},
                             {"Expression (CC 11)", 11},
                             {"Sustain (CC 64)", 64},
                             {"Resonance (CC 71)", 71},
                             {"Release (CC 72)", 72},
                             {"Attack (CC 73)", 73},
                             {"Brightness (CC 74)", 74},
                             {"Pressure", ClipControl::kPressure},
                             {"Note bend", kNoteLane - NoteExpression::Bend},
                             {"Note pressure", kNoteLane - NoteExpression::Pressure},
                             {"Note timbre", kNoteLane - NoteExpression::Timbre}};
// How far up or down the note bend lane reaches, in semitones.
constexpr float kBendLaneRange = 12.0f;

// The scale menu: nothing, the clock's key, then every scale by name.
constexpr int kNoScale = 1, kClockKey = 2, kFirstScale = 3;

const char* const kRoots[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

struct ChordChoice {
    const char* name;
    std::vector<int> above;  // semitones added above each note; empty: stack the scale's thirds
};
const std::vector<ChordChoice>& chords() {
    static const std::vector<ChordChoice> list = {
        {"Triad in the scale", {}},     {"Octave", {12}},          {"Fifth (power chord)", {7}},
        {"Major triad", {4, 7}},        {"Minor triad", {3, 7}},   {"Sus4", {5, 7}},
        {"Dominant seventh", {4, 7, 10}}, {"Major seventh", {4, 7, 11}}, {"Minor seventh", {3, 7, 10}},
    };
    return list;
}

}  // namespace

PianoRoll::PianoRoll(Session& session) : session_(session) {
    setWantsKeyboardFocus(true);
    title_.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    addAndMakeVisible(title_);
    int id = 1;
    grid_.addItem("Grid: adaptive", kAdaptiveGrid);
    for (const auto& g : kGrids) grid_.addItem(juce::String("Grid ") + g.name, id++);
    grid_.setSelectedId(kAdaptiveGrid, juce::dontSendNotification);
    grid_.setTooltip("Adaptive: the grid follows the zoom (bars far out, down to 1/32 close in). Or a fixed note value.");
    grid_.onChange = [this] { repaint(); };
    addAndMakeVisible(grid_);
    int laneId = 1;
    for (const auto& l : kLanes) lane_.addItem(l.name, laneId++);
    lane_.setSelectedId(1, juce::dontSendNotification);
    lane_.setTooltip("What the lane at the bottom shows and draws: velocity, a controller, or the selected notes' own bend, pressure and timbre (MPE)");
    lane_.onChange = [this] { repaint(); };
    addAndMakeVisible(lane_);
    for (int i = 0; i < 12; ++i) root_.addItem(kRoots[i], i + 1);
    root_.setSelectedId(1, juce::dontSendNotification);
    root_.setTooltip("The scale's root (the clock's, while the scale is the clock's key)");
    root_.onChange = [this] { repaint(); };
    addAndMakeVisible(root_);
    scale_.addItem("No scale", kNoScale);
    scale_.addItem("Clock key", kClockKey);
    int scaleId = kFirstScale;
    for (const auto& sc : kScales) scale_.addItem(sc.name, scaleId++);
    scale_.setSelectedId(kClockKey, juce::dontSendNotification);
    scale_.setTooltip("Shade rows outside a scale; new and moved notes land on it. Clock key follows the key set on the clock.");
    scale_.onChange = [this] {
        root_.setEnabled(scale_.getSelectedId() != kClockKey);
        repaint();
    };
    root_.setEnabled(false);
    addAndMakeVisible(scale_);
    tools_.setTooltip("Quantize, humanize, legato, transpose, half and double speed, fit to scale, chords (on the selection, or every note); write the clip as pattern text");
    tools_.onClick = [this] { showTools(); };
    addAndMakeVisible(tools_);
    lanesButton_.setTooltip("One lane per trigger (the drum kit's sounds, or triggers you add) instead of piano keys");
    lanesButton_.setClickingTogglesState(true);
    lanesButton_.onClick = [this] {
        lanesOn_ = lanesButton_.getToggleState();
        repaint();
    };
    addChildComponent(lanesButton_);
    loop_.setClickingTogglesState(false);
    loop_.setTooltip("Loop the clip's content: its first bar repeats for as long as the clip lasts");
    loop_.onClick = [this] {
        if (!hasClip_) return;
        session_.setClipLoop(trackId_, clipId_, clip_.loopLength > 0 ? 0.0 : std::min(barQuarters_, clip_.length));
    };
    addAndMakeVisible(loop_);
    pattern_.setFont(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::plain));
    pattern_.setTextToShowWhenEmpty("bd*2 [~ sn] hh*4", T().textDim);
    pattern_.setTooltip("Steps share one cycle. ~ rest, [a b] subdivide, a,b together, <a b> take turns, a|b one by chance, s1 s3 s5 steps of the key, *2 faster, /2 slower, (3,8) "
                        "Euclidean, {a b c}%4 polymeter, ? sometimes, ^ accent, ^0.4 velocity, @3 longer, !3 repeat, _ hold. Drum names (bd sn hh oh cp), notes (c4 eb3) or numbers.");
    pattern_.onTextChange = [this] { applyPattern(); };
    pattern_.onReturnKey = [this] { grabKeyboardFocus(); };
    pattern_.onEscapeKey = [this] { grabKeyboardFocus(); };
    pattern_.onFocusLost = [this] {
        if (patternEditing_) session_.endEdit();
        patternEditing_ = false;
    };
    addChildComponent(pattern_);
    cycle_.addItem("1 beat", 1);
    cycle_.addItem("1/2 bar", 2);
    cycle_.addItem("1 bar", 3);
    cycle_.addItem("2 bars", 4);
    cycle_.addItem("4 bars", 5);
    cycle_.setSelectedId(3, juce::dontSendNotification);
    cycle_.setTooltip("How long one cycle of the pattern lasts");
    cycle_.onChange = [this] { applyPattern(); };
    addChildComponent(cycle_);
    patternError_.setFont(juce::FontOptions(12.0f));
    patternError_.setColour(juce::Label::textColourId, T().error);
    patternError_.setMinimumHorizontalScale(0.8f);
    addChildComponent(patternError_);
    close_.onClick = [this] {
        if (onClose) onClose();
    };
    addAndMakeVisible(close_);
    setTooltip("Double-click to add or delete a note. Drag to move, drag a note's end to change its length, drag an "
               "empty spot to select notes and time (Cmd-D repeats it). Alt ignores the grid. In the lane at the "
               "bottom, drag to draw and right-drag to erase. Double-click a faint note to edit that clip. Zoom: "
               "Cmd-wheel, pinch, + and -, or drag the ruler up and down; Alt-wheel or Alt +/- for rows; Z fits.");
}

// The drums of the built-in drum machine, on the General MIDI drum notes.
const char* PianoRoll::drumName(int pitch) {
    switch (pitch) {
        case 36: return "Kick";
        case 37: return "Rim";
        case 38: return "Snare";
        case 39: return "Clap";
        case 42: return "Closed hat";
        case 45: return "Low tom";
        case 46: return "Open hat";
        case 48: return "High tom";
        default: return nullptr;
    }
}

void PianoRoll::setClip(const std::string& trackId, const std::string& clipId) {
    trackId_ = trackId;
    clipId_ = clipId;
    selected_.clear();
    rangeStart_ = rangeEnd_ = 0.0;
    hasClip_ = false;
    patternOpen_ = false;
    patternError_.setText({}, juce::dontSendNotification);
    update(session_.state());
    viewStart_ = 0.0;
    if (hasClip_ && !clip_.notes.empty()) {
        int hi = 0;
        for (const auto& n : clip_.notes) hi = std::max(hi, n.pitch);
        topPitch_ = std::min(127, hi + 8);
    } else {
        topPitch_ = drums_ ? 51 : 79;  // drums: the General MIDI kit from 36 up
    }
    topRow_ = 0;
    // Fit the clip's content across the view.
    const int w = std::max(200, gridArea().getWidth());
    pixelsPerQuarter_ = std::clamp(w / std::max(1.0, contentLength()), 12.0, 400.0);
    grabKeyboardFocus();
    repaint();
}

bool PianoRoll::update(const SessionState& state) {
    const TrackInfo* track = nullptr;
    for (const auto& t : state.tracks)
        if (t.id == trackId_) track = &t;
    const Clip* clip = nullptr;
    if (track)
        for (const auto& c : track->clips)
            if (c.id == clipId_ && c.type == Clip::Type::Midi) clip = &c;
    if (!clip) {
        hasClip_ = false;
        return false;
    }
    const bool notesChanged = !hasClip_ || clip->notes.size() != clip_.notes.size();
    clip_ = *clip;
    clock_ = track->clock;
    {
        // Rows: a drum instrument names its notes. A trigger track (and, when
        // Lanes is on, any track) shows one lane per trigger instead of keys:
        // the drum rack's pads, triggers added by hand and any other note the
        // clip plays, low to high unless the track keeps its own order.
        drums_ = false;
        padNames_.clear();
        padColours_.clear();
        std::vector<int> lanes;
        if (const int slot = session_.drumSlot(track->id); slot >= 0) {
            // A drum rack: its own pad names, so a sample pad reads as its file.
            DrumKit kit;
            if (session_.drumKit(track->id, slot, kit))
                for (const auto& pad : kit.pads)
                    if (pad.source != "empty" && !padNames_.count(pad.note)) {
                        padNames_[pad.note] = pad.displayName();
                        const auto hex = pad.displayColour();
                        if (hex.size() == 7 && hex[0] == '#')
                            padColours_[pad.note] = juce::Colour::fromString("ff" + juce::String(hex.substr(1)));
                        lanes.push_back(pad.note);
                    }
            drums_ = true;
        } else if (!track->slots.empty()) {
            const auto& slot0 = track->slots[0];
            const auto name = juce::String(slot0.spec.name + " " + slot0.loadedName).toLowerCase();
            drums_ = name.contains("drum") || name.contains("kit");
        }
        for (const auto& [note, name] : userTriggers()) {
            if (!name.empty()) padNames_[note] = name;
            if (std::find(lanes.begin(), lanes.end(), note) == lanes.end()) lanes.push_back(note);
        }
        std::set<int> others;
        for (const auto& n : clip_.notes)
            if (std::find(lanes.begin(), lanes.end(), n.pitch) == lanes.end()) others.insert(n.pitch);
        for (int p : others) {
            lanes.push_back(p);
            if (drums_ && !padNames_.count(p))
                if (const char* gm = drumName(p)) padNames_[p] = gm;
        }
        if (lanes.empty())  // nothing yet: the first 16 notes of the General MIDI drum map, unnamed
            for (int p = 36; p < 52; ++p) lanes.push_back(p);
        lanes = orderLanes(std::move(lanes), savedLaneOrder());
        if (lanes != lanes_) {
            lanes_ = std::move(lanes);
            topRow_ = std::clamp(topRow_, 0, std::max(0, static_cast<int>(lanes_.size()) - 1));
            repaint();
        }
        const bool triggers = track->editor == "triggers";
        if (triggers != triggers_) {
            triggers_ = triggers;
            lanesOn_ = triggers;  // a trigger track opens on its lanes, a MIDI track on its keys
            lanesButton_.setToggleState(lanesOn_, juce::dontSendNotification);
            repaint();
        }
        const bool showToggle = triggers_ || drums_;
        if (lanesButton_.isVisible() != showToggle) {
            lanesButton_.setVisible(showToggle);
            resized();
        }
    }
    hasClip_ = true;
    if (notesChanged && !dragging_) {
        for (auto it = selected_.begin(); it != selected_.end();)
            it = *it >= static_cast<int>(clip_.notes.size()) ? selected_.erase(it) : std::next(it);
    }
    for (const auto& c : state.clocks)
        if (c.id == clock_) {
            const Meter m = c.map ? c.map->meterAt(clip_.start) : Meter{c.numerator, c.denominator};
            // The key in force where the clip starts (the key can change along the clock).
            const auto [keyRoot, keyScale] = c.keyAt(clip_.start);
            const ScaleDef* key = findScale(keyScale);
            const int mask = key ? key->mask : 0;
            if (mask != clockMask_ || keyRoot != clockRoot_) {
                clockMask_ = mask;
                clockRoot_ = keyRoot;
                const juce::String text = key ? "Key: " + juce::String(signalbox::keyName(keyRoot, key->id))
                                              : juce::String("Clock key");
                // (Asked first: a combo box whose shown text differs from its item's counts as nothing chosen.)
                const bool chosen = scale_.getSelectedId() == kClockKey;
                scale_.changeItemText(kClockKey, text);
                if (chosen) scale_.setSelectedId(kClockKey, juce::dontSendNotification);
                repaint();
            }
            if (c.chords != chords_) {
                chords_ = c.chords;
                repaint();
            }
            if (c.tuning != tuning_) {
                tuning_ = c.tuning;
                repaint();
            }
            barQuarters_ = m.quartersPerBar();
            beatQuarters_ = m.quartersPerMeterBeat();
        }
    title_.setText(juce::String(clip_.name) + "  (" + juce::String(track->name) + ")", juce::dontSendNotification);

    // The track's other MIDI clips, placed where they sound relative to this one.
    ghosts_.clear();
    if (clip_.loopLength <= 0)
        for (const auto& c : track->clips) {
            if (c.id == clip_.id || c.type != Clip::Type::Midi || c.loopLength > 0) continue;
            for (const auto& n : c.notes) {
                if (n.start < c.offset || n.start >= c.offset + c.length) continue;
                ClipNote g = n;
                g.start = c.start + (n.start - c.offset) - clip_.start + clip_.offset;
                if (g.start + g.length < 0) continue;
                ghosts_.push_back({c.id, g});
            }
        }
    syncPatternRow();
    loop_.setButtonText(clip_.loopLength > 0 ? "Looping " + juce::String(clip_.loopLength, 2) + " q" : "Loop");
    loop_.setColour(juce::TextButton::buttonColourId,
                    clip_.loopLength > 0 ? T().accent.darker(0.3f) : getLookAndFeel().findColour(juce::TextButton::buttonColourId));

    double play = -1.0;
    if (state.transport.playing) {
        const double q = session_.quarterAt(clock_, state.transport.positionSeconds) - clip_.start;
        if (q >= 0 && q < clip_.length) {
            play = clip_.offset + q;
            if (clip_.loopLength > 0) {
                play = std::fmod(play, clip_.loopLength);
                if (play < 0) play += clip_.loopLength;
            }
        }
    }
    playContent_ = play;
    repaint();
    return true;
}

void PianoRoll::resized() {
    auto top = getLocalBounds().removeFromTop(kToolbarHeight).reduced(4, 2);
    close_.setBounds(top.removeFromRight(56));
    top.removeFromRight(4);
    if (lanesButton_.isVisible()) {
        lanesButton_.setBounds(top.removeFromRight(64));
        top.removeFromRight(4);
    }
    loop_.setBounds(top.removeFromRight(96));
    top.removeFromRight(4);
    grid_.setBounds(top.removeFromRight(120));
    top.removeFromRight(4);
    tools_.setBounds(top.removeFromRight(58));
    top.removeFromRight(4);
    scale_.setBounds(top.removeFromRight(140));
    root_.setBounds(top.removeFromRight(56));
    top.removeFromRight(4);
    lane_.setBounds(top.removeFromRight(150));
    title_.setBounds(top.removeFromLeft(std::min(220, top.getWidth())));
    if (patternRowShown_) {
        auto row = getLocalBounds().withTrimmedTop(kToolbarHeight).removeFromTop(kPatternHeight).reduced(4, 2);
        cycle_.setBounds(row.removeFromRight(84));
        row.removeFromRight(4);
        const int errorWidth = patternError_.getText().isEmpty() ? 0 : std::min(row.getWidth() / 2, 320);
        patternError_.setBounds(row.removeFromRight(errorWidth));
        pattern_.setBounds(row);
    }
}

double PianoRoll::cycleChoice() const {
    switch (cycle_.getSelectedId()) {
        case 1: return beatQuarters_;
        case 2: return barQuarters_ / 2.0;
        case 4: return barQuarters_ * 2.0;
        case 5: return barQuarters_ * 4.0;
        default: return barQuarters_;
    }
}

// The row follows the clip: shown while it has a pattern (or the button
// opened it), holding the clip's text unless it is being typed into.
void PianoRoll::syncPatternRow() {
    const bool show = patternRow();
    if (show != patternRowShown_) {
        patternRowShown_ = show;
        pattern_.setVisible(show);
        cycle_.setVisible(show);
        patternError_.setVisible(show);
        resized();
        repaint();
    }
    if (!show || pattern_.hasKeyboardFocus(true)) return;
    if (pattern_.getText().toStdString() != clip_.pattern && (!clip_.pattern.empty() || !patternOpen_)) {
        pattern_.setText(clip_.pattern, juce::dontSendNotification);
        patternError_.setText({}, juce::dontSendNotification);
        resized();
    }
    if (!clip_.pattern.empty() && clip_.patternCycle > 0.0) {
        // The menu shows the clip's cycle when it is one of the choices.
        for (int id = 1; id <= 5; ++id) {
            const double q = id == 1 ? beatQuarters_ : id == 2 ? barQuarters_ / 2.0 : id == 3 ? barQuarters_ : id == 4 ? barQuarters_ * 2.0 : barQuarters_ * 4.0;
            if (std::abs(q - clip_.patternCycle) < 1e-9 && cycle_.getSelectedId() != id && !cycle_.isPopupActive())
                cycle_.setSelectedId(id, juce::dontSendNotification);
        }
    }
}

void PianoRoll::togglePatternRow() {
    if (!hasClip_) return;
    patternOpen_ = !patternRow();
    if (!patternOpen_ && !clip_.pattern.empty()) {
        // Closing the row on a pattern clip makes it an ordinary one; its notes stay.
        std::string error;
        session_.setClipPattern(trackId_, clipId_, "", 0.0, error);
        clip_.pattern.clear();
    }
    syncPatternRow();
    if (patternRowShown_) pattern_.grabKeyboardFocus();
}

// What is typed becomes the clip's notes at once when it can be read.
void PianoRoll::applyPattern() {
    if (!hasClip_) return;
    const std::string text = pattern_.getText().toStdString();
    if (pattern_.hasKeyboardFocus(true) && !patternEditing_) {
        patternEditing_ = true;
        session_.beginEdit("Pattern");
    }
    std::string error;
    int at = 0;
    juce::String shown;
    if (juce::String(text).trim().isEmpty()) {
        // Nothing written yet (or all of it deleted): the notes stay as they are.
        if (!clip_.pattern.empty()) session_.setClipPattern(trackId_, clipId_, "", 0.0, error);
        patternOpen_ = true;
    } else if (session_.setClipPattern(trackId_, clipId_, text, cycleChoice(), error, &at)) {
        patternOpen_ = true;
        // Bring the new notes into view when none of them is.
        update(session_.state());
        if (!laneMode() && !clip_.notes.empty()) {
            const int low = yToPitch(static_cast<float>(gridArea().getBottom()) - 1.0f);
            int hi = 0;
            bool seen = false;
            for (const auto& n : clip_.notes) {
                hi = std::max(hi, n.pitch);
                seen = seen || (n.pitch <= topPitch_ && n.pitch >= low);
            }
            if (!seen) topPitch_ = std::min(127, hi + 8);
        }
    } else {
        shown = juce::String(error) + " (character " + juce::String(at + 1) + ")";
    }
    if (shown != patternError_.getText()) {
        patternError_.setText(shown, juce::dontSendNotification);
        resized();
    }
    if (shown.isEmpty()) pattern_.removeColour(juce::TextEditor::outlineColourId);
    else pattern_.setColour(juce::TextEditor::outlineColourId, T().error);
    pattern_.repaint();
}

juce::Rectangle<int> PianoRoll::gridArea() const {
    return getLocalBounds()
        .withTrimmedTop(topHeight() + kRulerHeight)
        .withTrimmedLeft(keysWidth())
        .withTrimmedBottom(kVelocityHeight);
}

juce::Rectangle<int> PianoRoll::rulerArea() const {
    const auto g = gridArea();
    return {g.getX(), g.getY() - kRulerHeight, g.getWidth(), kRulerHeight};
}

void PianoRoll::zoomX(double factor, float anchorX) {
    const double anchor = xToQuarter(anchorX);
    pixelsPerQuarter_ = std::clamp(pixelsPerQuarter_ * factor, 4.0, 1600.0);
    viewStart_ = std::max(0.0, anchor - (anchorX - static_cast<float>(gridArea().getX())) / pixelsPerQuarter_);
    repaint();
}

void PianoRoll::zoomY(float factor, float anchorY) {
    const int anchorPitch = yToPitch(anchorY);
    const float offset = anchorY - pitchToY(anchorPitch);
    rowHeight_ = std::clamp(rowHeight_ * factor, 4.0f, 40.0f);
    // Keep the row under the mouse where it was.
    const float rows = (anchorY - offset - static_cast<float>(gridArea().getY())) / rowHeight_;
    topPitch_ = std::clamp(anchorPitch + static_cast<int>(std::round(rows)), 12, 127);
    repaint();
}

void PianoRoll::zoomToFit() {
    const auto area = gridArea();
    double lo = 0.0, hi = std::max(1.0, contentLength());
    int pLo = 127, pHi = 0;
    for (const auto& n : clip_.notes) {
        pLo = std::min(pLo, n.pitch);
        pHi = std::max(pHi, n.pitch);
    }
    pixelsPerQuarter_ = std::clamp(area.getWidth() / (hi - lo), 4.0, 1600.0);
    viewStart_ = lo;
    if (pHi >= pLo) {
        // The notes' pitches with a little room above and below.
        const int rows = pHi - pLo + 5;
        rowHeight_ = std::clamp(static_cast<float>(area.getHeight()) / static_cast<float>(rows), 4.0f, 24.0f);
        const int shown = static_cast<int>(static_cast<float>(area.getHeight()) / rowHeight_);
        topPitch_ = std::clamp(pHi + std::max(2, (shown - (pHi - pLo + 1)) / 2), 12, 127);
    }
    repaint();
}

juce::Rectangle<int> PianoRoll::velocityArea() const {
    return getLocalBounds().removeFromBottom(kVelocityHeight).withTrimmedLeft(keysWidth());
}

float PianoRoll::quarterToX(double q) const {
    return static_cast<float>(gridArea().getX() + (q - viewStart_) * pixelsPerQuarter_);
}

double PianoRoll::xToQuarter(float x) const {
    return viewStart_ + (x - static_cast<float>(gridArea().getX())) / pixelsPerQuarter_;
}

float PianoRoll::pitchToY(int pitch) const {
    if (laneMode()) {
        const int row = laneOf(pitch);
        if (row < 0) return -100000.0f;  // not a lane (can't happen: every note's pitch has one)
        return static_cast<float>(gridArea().getY()) + static_cast<float>(row - topRow_) * rowH();
    }
    return static_cast<float>(gridArea().getY()) + static_cast<float>(topPitch_ - pitch) * rowHeight_;
}

int PianoRoll::laneOf(int pitch) const {
    const auto it = std::find(lanes_.begin(), lanes_.end(), pitch);
    return it == lanes_.end() ? -1 : static_cast<int>(it - lanes_.begin());
}

int PianoRoll::shiftPitch(int pitch, int rows) const {
    if (laneMode()) {
        const int row = laneOf(pitch);
        if (row < 0 || lanes_.empty()) return pitch;
        return lanes_[static_cast<size_t>(std::clamp(row - rows, 0, static_cast<int>(lanes_.size()) - 1))];
    }
    return std::clamp(pitch + rows, 0, 127);
}

int PianoRoll::yToPitch(float y) const {
    if (laneMode()) {
        if (lanes_.empty()) return 36;
        const int row = topRow_ + static_cast<int>(std::floor((y - static_cast<float>(gridArea().getY())) / rowH()));
        return lanes_[static_cast<size_t>(std::clamp(row, 0, static_cast<int>(lanes_.size()) - 1))];
    }
    return std::clamp(topPitch_ - static_cast<int>(std::floor((y - static_cast<float>(gridArea().getY())) / rowHeight_)), 0,
                      127);
}

double PianoRoll::gridStep() const {
    if (grid_.getSelectedId() == kAdaptiveGrid) {
        // Follows the zoom: about 14 to 40 pixels a step, from a bar down to a 1/32.
        double step = beatQuarters_;
        while (step * pixelsPerQuarter_ > 40.0 && step > 0.125 + 1e-9) step /= 2.0;
        while (step * pixelsPerQuarter_ < 14.0 && step < barQuarters_ - 1e-9) step = std::min(barQuarters_, step * 2.0);
        return step;
    }
    const int i = std::clamp(grid_.getSelectedId() - 1, 0, static_cast<int>(std::size(kGrids)) - 1);
    return kGrids[i].quarters;
}

double PianoRoll::snap(double q, bool free) const {
    if (free || !snap::on()) return q;
    const double step = gridStep();
    return std::round(q / step) * step;
}

double PianoRoll::contentLength() const {
    double end = clip_.loopLength > 0 ? clip_.loopLength : clip_.offset + clip_.length;
    for (const auto& n : clip_.notes) end = std::max(end, n.start + n.length);
    return std::max(4.0, end);
}

juce::Rectangle<float> PianoRoll::noteBounds(const ClipNote& n) const {
    const float x0 = quarterToX(n.start), x1 = quarterToX(n.start + n.length);
    return {x0, pitchToY(n.pitch) + 1.0f, std::max(3.0f, x1 - x0), rowH() - 1.0f};
}

int PianoRoll::noteAt(juce::Point<float> p, bool* onRightEdge) const {
    for (int i = static_cast<int>(clip_.notes.size()) - 1; i >= 0; --i) {
        const auto r = noteBounds(clip_.notes[static_cast<size_t>(i)]);
        if (!r.expanded(1.0f, 0.0f).contains(p)) continue;
        if (onRightEdge) *onRightEdge = p.x > r.getRight() - std::min(6.0f, r.getWidth() / 3.0f);
        return i;
    }
    return -1;
}

std::vector<std::pair<int, std::string>> PianoRoll::userTriggers() const {
    std::vector<std::pair<int, std::string>> out;
    const auto ui = nlohmann::json::parse(session_.uiJson(), nullptr, false);
    if (!ui.is_object() || !ui.contains("triggers") || !ui["triggers"].is_object()) return out;
    const auto it = ui["triggers"].find(trackId_);
    if (it == ui["triggers"].end() || !it->is_array()) return out;
    for (const auto& t : *it)
        if (t.is_object() && t.contains("note") && t["note"].is_number_integer())
            out.emplace_back(std::clamp(t["note"].get<int>(), 0, 127), t.value("name", std::string()));
    return out;
}

void PianoRoll::setUserTriggers(const std::vector<std::pair<int, std::string>>& triggers) {
    auto ui = nlohmann::json::parse(session_.uiJson(), nullptr, false);
    if (!ui.is_object()) ui = nlohmann::json::object();
    if (!ui.contains("triggers") || !ui["triggers"].is_object()) ui["triggers"] = nlohmann::json::object();
    auto list = nlohmann::json::array();
    for (const auto& [note, name] : triggers) list.push_back({{"note", note}, {"name", name}});
    if (list.empty()) ui["triggers"].erase(trackId_);
    else ui["triggers"][trackId_] = list;
    session_.setUiJson(ui.dump());
    update(session_.state());
    repaint();
}

std::vector<int> PianoRoll::savedLaneOrder() const {
    std::vector<int> out;
    const auto ui = nlohmann::json::parse(session_.uiJson(), nullptr, false);
    if (!ui.is_object() || !ui.contains("laneOrder") || !ui["laneOrder"].is_object()) return out;
    const auto it = ui["laneOrder"].find(trackId_);
    if (it == ui["laneOrder"].end() || !it->is_array()) return out;
    for (const auto& n : *it)
        if (n.is_number_integer()) out.push_back(std::clamp(n.get<int>(), 0, 127));
    return out;
}

void PianoRoll::setLaneOrder(const std::vector<int>& order) {
    auto ui = nlohmann::json::parse(session_.uiJson(), nullptr, false);
    if (!ui.is_object()) ui = nlohmann::json::object();
    if (!ui.contains("laneOrder") || !ui["laneOrder"].is_object()) ui["laneOrder"] = nlohmann::json::object();
    if (order.empty() || isNoteOrder(order)) ui["laneOrder"].erase(trackId_);
    else ui["laneOrder"][trackId_] = order;
    if (ui["laneOrder"].empty()) ui.erase("laneOrder");
    session_.setUiJson(ui.dump());
    update(session_.state());
    repaint();
}

int PianoRoll::laneRowAt(float y) const {
    return topRow_ + static_cast<int>(std::floor((y - static_cast<float>(gridArea().getY())) / rowH()));
}

// Right-click on a lane's name: add a trigger (any note, with a name),
// rename this one, or remove one added by hand.
void PianoRoll::laneMenu(int pitch) {
    const auto triggers = userTriggers();
    const bool mine = std::any_of(triggers.begin(), triggers.end(), [pitch](const auto& t) { return t.first == pitch; });
    juce::PopupMenu m;
    m.addSectionHeader(padNames_.count(pitch) ? juce::String(padNames_.at(pitch)) + " (" + pitchName(pitch) + ")" : pitchName(pitch));
    m.addItem(1, "Add a trigger...");
    m.addItem(2, "Rename...");
    m.addItem(3, "Remove this trigger", mine);
    m.addSeparator();
    m.addItem(4, "Sort lanes by note", !savedLaneOrder().empty());
    m.showMenuAsync(juce::PopupMenu::Options().withMousePosition(), [safe = juce::Component::SafePointer<PianoRoll>(this), pitch](int r) {
        if (!safe || r <= 0) return;
        if (r == 4) {
            safe->setLaneOrder({});
            return;
        }
        if (r == 3) {
            auto list = safe->userTriggers();
            list.erase(std::remove_if(list.begin(), list.end(), [pitch](const auto& t) { return t.first == pitch; }), list.end());
            safe->setUserTriggers(list);
            return;
        }
        const bool add = r == 1;
        auto* w = new juce::AlertWindow(add ? "Add a trigger" : "Rename trigger",
                                        add ? "A lane for one MIDI note (0-127), and its name" : "", juce::MessageBoxIconType::NoIcon);
        int suggested = pitch;
        if (add)
            while (suggested < 127 && std::find(safe->lanes_.begin(), safe->lanes_.end(), suggested) != safe->lanes_.end()) ++suggested;
        if (add) w->addTextEditor("note", juce::String(suggested), "Note");
        w->addTextEditor("name", add ? juce::String() : juce::String(safe->padNames_.count(pitch) ? safe->padNames_.at(pitch) : ""), "Name");
        w->addButton(add ? "Add" : "Rename", 1, juce::KeyPress(juce::KeyPress::returnKey));
        w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        w->enterModalState(true, juce::ModalCallbackFunction::create([safe, w, add, pitch](int ok) {
                               if (!safe || !ok) return;
                               const int note = add ? std::clamp(w->getTextEditorContents("note").getIntValue(), 0, 127) : pitch;
                               const auto name = w->getTextEditorContents("name").trim().toStdString();
                               auto list = safe->userTriggers();
                               bool found = false;
                               for (auto& t : list)
                                   if (t.first == note) {
                                       t.second = name;
                                       found = true;
                                   }
                               if (!found) list.emplace_back(note, name);
                               safe->setUserTriggers(list);
                           }),
                           true);
    });
}

void PianoRoll::paintLanes(juce::Graphics& g) {
    const auto area = gridArea();
    const float rh = rowH();
    g.saveState();
    g.reduceClipRegion(0, area.getY(), getWidth(), area.getHeight());
    for (int row = topRow_; row < static_cast<int>(lanes_.size()); ++row) {
        const int p = lanes_[static_cast<size_t>(row)];
        const float y = pitchToY(p);
        if (y > static_cast<float>(area.getBottom())) break;
        g.setColour(row % 2 ? T().panel : T().panelAlt);
        g.fillRect(juce::Rectangle<float>(static_cast<float>(area.getX()), y, static_cast<float>(area.getWidth()), rh));
        // The sound's name where the keys would be, with its pad's colour.
        const auto label = juce::Rectangle<float>(0.0f, y, static_cast<float>(keysWidth()) - 2.0f, rh - 1.0f);
        const auto colour = padColours_.count(p) ? padColours_.at(p) : T().control;
        g.setColour(colour.withAlpha(0.45f));
        g.fillRect(label);
        g.setColour(colour);
        g.fillRect(label.withWidth(4.0f));
        const auto named = padNames_.find(p);
        g.setColour(named != padNames_.end() ? T().text : T().textDim);
        g.setFont(juce::FontOptions(std::min(12.0f, rh * 0.7f)));
        g.drawText(named != padNames_.end() ? juce::String(named->second) : pitchName(p), label.withTrimmedLeft(8.0f),
                   juce::Justification::centredLeft, true);
        g.setColour(T().textDim.withAlpha(0.7f));
        g.setFont(juce::FontOptions(std::min(10.0f, rh * 0.6f)));
        g.drawText(pitchName(p), label.withTrimmedRight(4.0f), juce::Justification::centredRight);
        g.setColour(T().gridBar.withAlpha(0.35f));
        g.drawHorizontalLine(static_cast<int>(y + rh), static_cast<float>(area.getX()), static_cast<float>(area.getRight()));
    }
    if (drag_ == Drag::Lane && laneDragRow_ >= 0 && laneDropRow_ >= 0 && laneDragRow_ < static_cast<int>(lanes_.size())) {
        // The lane being dragged, and a line where it will land.
        const float top = static_cast<float>(area.getY());
        const float from = top + static_cast<float>(laneDragRow_ - topRow_) * rh;
        g.setColour(T().accent.withAlpha(0.25f));
        g.fillRect(juce::Rectangle<float>(0.0f, from, static_cast<float>(keysWidth()) - 2.0f, rh - 1.0f));
        if (laneDropRow_ != laneDragRow_) {
            const int edge = laneDropRow_ > laneDragRow_ ? laneDropRow_ + 1 : laneDropRow_;
            const float y = top + static_cast<float>(edge - topRow_) * rh;
            g.setColour(T().accent);
            g.fillRect(juce::Rectangle<float>(0.0f, y - 1.0f, static_cast<float>(area.getRight()), 2.0f));
        }
    }
    g.restoreState();
}

void PianoRoll::paint(juce::Graphics& g) {
    g.fillAll(T().panel);
    const auto area = gridArea();
    if (!hasClip_) {
        g.setColour(T().textDim);
        g.drawText("No clip", area, juce::Justification::centred);
        return;
    }
    const int lowPitch = yToPitch(static_cast<float>(area.getBottom()) - 1.0f);

    // Keys and rows.
    if (laneMode()) {
        paintLanes(g);
    } else {
    g.saveState();
    g.reduceClipRegion(0, area.getY(), getWidth(), area.getHeight());
    for (int p = topPitch_; p >= lowPitch; --p) {
        const float y = pitchToY(p);
        g.setColour(darkKey(p) ? T().panel : T().panelAlt);
        const auto row = juce::Rectangle<float>(static_cast<float>(area.getX()), y, static_cast<float>(area.getWidth()), rowHeight_);
        g.fillRect(row);
        if (scaleMask() != 0) {
            g.setColour(inScale(p) ? T().scaleRow : T().window.withAlpha(0.35f));
            g.fillRect(row);
        }
        g.setColour(darkKey(p) ? T().keyBlack : T().keyWhite);
        g.fillRect(juce::Rectangle<float>(0.0f, y, kKeysWidth - 2.0f, rowHeight_ - 1.0f));
        if (drums_ && rowHeight_ >= 7.0f) {
            const auto named = padNames_.find(p);
            const char* drum = named != padNames_.end() ? named->second.c_str() : padNames_.empty() ? drumName(p) : nullptr;
            if (drum) {
                g.setColour(T().textDim);
                g.setFont(juce::FontOptions(std::min(11.0f, rowHeight_)));
                g.drawText(drum, juce::Rectangle<float>(static_cast<float>(area.getX()) + 4.0f, y, 90.0f, rowHeight_),
                           juce::Justification::left);
            }
        }
        if (namedKey(p)) {
            g.setColour(juce::Colours::black);
            g.setFont(juce::FontOptions(std::min(11.0f, rowHeight_)));
            g.drawText(keyName(p), juce::Rectangle<float>(2.0f, y, kKeysWidth - 6.0f, rowHeight_), juce::Justification::right);
            g.setColour(T().gridBar.withAlpha(0.5f));
            g.drawHorizontalLine(static_cast<int>(y + rowHeight_), static_cast<float>(area.getX()),
                                 static_cast<float>(area.getRight()));
        } else if ((!tuning_.cents.empty() || !tuning_.keys.empty()) && rowHeight_ >= 9.0f) {
            // In a tuning, how many cents the key sits from the nearest of the twelve usual notes.
            const double sounds = tuning_.scalePitch(p);
            const int cents = static_cast<int>(std::lround((sounds - std::round(sounds)) * 100.0));
            if (!tuning_.sounds(p)) {
                // A key the keyboard map leaves silent.
                g.setColour(darkKey(p) ? T().keyWhite.withAlpha(0.6f) : T().keyBlack.withAlpha(0.6f));
                g.setFont(juce::FontOptions(std::min(9.5f, rowHeight_)));
                g.drawText("x", juce::Rectangle<float>(2.0f, y, kKeysWidth - 6.0f, rowHeight_ - 1.0f), juce::Justification::right);
            } else if (cents != 0) {
                g.setColour(darkKey(p) ? T().keyWhite.withAlpha(0.75f) : T().keyBlack.withAlpha(0.75f));
                g.setFont(juce::FontOptions(std::min(9.5f, rowHeight_)));
                g.drawText((cents > 0 ? "+" : "") + juce::String(cents), juce::Rectangle<float>(2.0f, y, kKeysWidth - 6.0f, rowHeight_ - 1.0f),
                           juce::Justification::right);
            }
        }
    }
    // The tones of each chord along the clock, tinted over the stretch the
    // chord holds (for the clip's first pass when it loops).
    if (!drums_) {
        const double first = clip_.offset, last = clip_.offset + (clip_.loopLength > 0 ? std::min(clip_.loopLength, clip_.length) : clip_.length);
        for (size_t i = 0; i < chords_.size(); ++i) {
            const uint16_t tones = chordTones(chords_[i]);
            if (tones == 0) continue;
            const double from = chords_[i].quarter - clip_.start + clip_.offset;
            const double to = i + 1 < chords_.size() ? chords_[i + 1].quarter - clip_.start + clip_.offset : last;
            const float xa = std::max(quarterToX(std::max(from, first)), static_cast<float>(area.getX()));
            const float xb = std::min(quarterToX(std::min(to, last)), static_cast<float>(area.getRight()));
            if (xb <= xa) continue;
            g.setColour(T().accent.withAlpha(0.11f));
            for (int p = topPitch_; p >= lowPitch; --p)
                if (signalbox::inScale(p, chords_[i].root, tones)) g.fillRect(xa, pitchToY(p), xb - xa, rowHeight_ - 1.0f);
        }
    }
    g.restoreState();
    }

    g.saveState();
    g.reduceClipRegion(area.getUnion(velocityArea()));
    // Grid lines.
    const double q0 = xToQuarter(static_cast<float>(area.getX())), q1 = xToQuarter(static_cast<float>(area.getRight()));
    const double step = gridStep();
    if (step * pixelsPerQuarter_ > 5)
        for (double q = std::floor(q0 / step) * step; q <= q1; q += step) {
            const bool bar = std::abs(std::remainder(q, barQuarters_)) < 1e-6;
            const bool beat = std::abs(std::remainder(q, beatQuarters_)) < 1e-6;
            g.setColour(bar ? T().gridBar : beat ? T().gridBeat : T().gridSub);
            g.drawVerticalLine(static_cast<int>(quarterToX(q)), static_cast<float>(area.getY()),
                               static_cast<float>(velocityArea().getBottom()));
        }
    for (double q = std::floor(q0 / barQuarters_) * barQuarters_; q <= q1; q += barQuarters_) {
        g.setColour(T().gridBar);
        g.drawVerticalLine(static_cast<int>(quarterToX(q)), static_cast<float>(area.getY()),
                           static_cast<float>(velocityArea().getBottom()));
    }

    // What the clip actually plays: the loop, or the window from offset.
    const double a = clip_.loopLength > 0 ? 0.0 : clip_.offset;
    const double b = clip_.loopLength > 0 ? clip_.loopLength : clip_.offset + clip_.length;
    g.setColour(T().window.withAlpha(0.6f));
    const float xa = quarterToX(a), xb = quarterToX(b);
    if (xa > area.getX()) g.fillRect(juce::Rectangle<float>(static_cast<float>(area.getX()), static_cast<float>(area.getY()), xa - area.getX(), static_cast<float>(area.getHeight())));
    if (xb < area.getRight()) g.fillRect(juce::Rectangle<float>(xb, static_cast<float>(area.getY()), area.getRight() - xb, static_cast<float>(area.getHeight())));
    g.setColour(clip_.loopLength > 0 ? T().accent : T().text.withAlpha(0.6f));
    g.fillRect(juce::Rectangle<float>(xa, static_cast<float>(area.getY()), xb - xa, 3.0f));
    if (clip_.loopLength > 0 && clip_.offset > 0) {
        // Where the clip starts playing inside the loop.
        const float xs = quarterToX(std::fmod(clip_.offset, clip_.loopLength));
        g.setColour(T().text);
        g.fillRect(juce::Rectangle<float>(xs - 1.0f, static_cast<float>(area.getY()), 2.0f, 8.0f));
    }

    drawGhosts(g);
    const bool velocityLane = laneController() == -1;
    if (laneExpression() >= 0) drawExpression(g);
    else if (!velocityLane) drawController(g);

    // Notes.
    for (size_t i = 0; i < clip_.notes.size(); ++i) {
        const auto& n = clip_.notes[i];
        const auto r = noteBounds(n);
        const bool sel = selected_.count(static_cast<int>(i)) > 0;
        g.setColour((sel ? T().noteSelected : T().note).withMultipliedBrightness(0.55f + 0.45f * n.velocity));
        g.fillRoundedRectangle(r, 2.0f);
        g.setColour(juce::Colours::black.withAlpha(0.6f));
        g.drawRoundedRectangle(r, 2.0f, 1.0f);
        if (!velocityLane) continue;
        // Velocity lane.
        const auto v = velocityArea().toFloat().reduced(0, 3);
        const float h = n.velocity * v.getHeight();
        g.setColour(sel ? T().noteSelected : T().note);
        g.fillRect(juce::Rectangle<float>(r.getX(), v.getBottom() - h, 3.0f, h));
        g.fillEllipse(r.getX() - 2.0f, v.getBottom() - h - 2.0f, 7.0f, 4.0f);
    }

    // Where each bent note's pitch really goes: a line through the grid, a row for a semitone, over the notes.
    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(area);
        for (size_t i = 0; i < clip_.notes.size(); ++i) {
            const auto& n = clip_.notes[i];
            bool bent = false;
            for (const auto& p : n.expression) bent = bent || (p.kind == NoteExpression::Bend && p.value != 0.0f);
            if (!bent) continue;
            const float mid = pitchToY(n.pitch) + rowH() * 0.5f;
            auto yOf = [&](float semitones) { return mid - semitones * rowH(); };
            juce::Path line;
            line.startNewSubPath(quarterToX(n.start), yOf(expressionAt(n.expression, NoteExpression::Bend, 0.0, 0.0f)));
            for (const auto& p : n.expression)
                if (p.kind == NoteExpression::Bend && p.at > 0.0 && p.at < n.length) line.lineTo(quarterToX(n.start + p.at), yOf(p.value));
            line.lineTo(quarterToX(n.start + n.length), yOf(expressionAt(n.expression, NoteExpression::Bend, n.length, 0.0f)));
            g.setColour(juce::Colours::black.withAlpha(0.55f));
            g.strokePath(line, juce::PathStrokeType(3.0f));
            g.setColour(selected_.count(static_cast<int>(i)) > 0 ? T().text : T().noteSelected.brighter(0.6f));
            g.strokePath(line, juce::PathStrokeType(1.4f));
        }
    }

    if (playContent_ >= 0) {
        g.setColour(T().playhead);
        g.fillRect(juce::Rectangle<float>(quarterToX(playContent_) - 0.5f, static_cast<float>(area.getY()), 1.5f,
                                          static_cast<float>(velocityArea().getBottom() - area.getY())));
    }
    if (hasRange()) {
        // The selected stretch of time: shaded top to bottom, edges marked.
        const float xa = quarterToX(rangeStart_), xb = quarterToX(rangeEnd_);
        const auto full = juce::Rectangle<float>(xa, static_cast<float>(area.getY()), xb - xa,
                                                 static_cast<float>(velocityArea().getBottom() - area.getY()));
        g.setColour(T().noteSelected.withAlpha(0.08f));
        g.fillRect(full);
        g.setColour(T().noteSelected.withAlpha(0.7f));
        g.fillRect(full.withWidth(1.0f));
        g.fillRect(full.withX(xb - 1.0f).withWidth(1.0f));
        g.fillRect(full.withHeight(3.0f));
    }
    if (drag_ == Drag::Box) {
        g.setColour(T().noteSelected.withAlpha(0.15f));
        g.fillRect(box_);
        g.setColour(T().noteSelected);
        g.drawRect(box_, 1.0f);
    }
    g.restoreState();

    // The ruler: bar numbers, and where the grid falls.
    {
        const auto ruler = rulerArea();
        g.setColour(T().header);
        g.fillRect(ruler.withLeft(0));
        g.saveState();
        g.reduceClipRegion(ruler);
        const double q0 = xToQuarter(static_cast<float>(ruler.getX())), q1 = xToQuarter(static_cast<float>(ruler.getRight()));
        const double step = gridStep();
        g.setColour(T().textDim);
        if (step * pixelsPerQuarter_ > 4)
            for (double q = std::floor(q0 / step) * step; q <= q1; q += step)
                g.drawVerticalLine(static_cast<int>(quarterToX(q)), static_cast<float>(ruler.getBottom() - 4),
                                   static_cast<float>(ruler.getBottom()));
        // Label every bar, or every 2nd, 4th ... when bars get narrow.
        int every = 1;
        while (barQuarters_ * every * pixelsPerQuarter_ < 28.0) every *= 2;
        g.setFont(juce::FontOptions(10.0f));
        for (double q = std::floor(q0 / barQuarters_) * barQuarters_; q <= q1; q += barQuarters_) {
            const int bar = static_cast<int>(std::round(q / barQuarters_));
            const float x = quarterToX(q);
            g.setColour(T().textDim);
            g.drawVerticalLine(static_cast<int>(x), static_cast<float>(ruler.getY() + 3), static_cast<float>(ruler.getBottom()));
            if (bar % every == 0)
                g.drawText(juce::String(bar + 1), juce::Rectangle<float>(x + 3.0f, static_cast<float>(ruler.getY()), 40.0f,
                                                                       static_cast<float>(ruler.getHeight())),
                           juce::Justification::centredLeft, false);
        }
        g.restoreState();
        g.setColour(T().border);
        g.drawHorizontalLine(ruler.getBottom() - 1, 0.0f, static_cast<float>(getWidth()));
    }

    g.setColour(juce::Colours::black);
    g.drawHorizontalLine(velocityArea().getY(), 0.0f, static_cast<float>(getWidth()));
    g.setColour(T().textDim);
    g.setFont(juce::FontOptions(10.0f));
    const int laneIndex = std::clamp(lane_.getSelectedId() - 1, 0, static_cast<int>(std::size(kLanes)) - 1);
    const juce::String laneName = laneIndex == 0 ? juce::String("velocity")
                                  : laneExpression() == NoteExpression::Bend ? juce::String("note bend")
                                  : laneExpression() == NoteExpression::Pressure ? juce::String("note pr.")
                                  : laneExpression() == NoteExpression::Timbre ? juce::String("timbre")
                                  : kLanes[laneIndex].cc == ClipControl::kPitchBend ? juce::String("bend")
                                  : kLanes[laneIndex].cc == ClipControl::kPressure  ? juce::String("press.")
                                                                                     : "CC " + juce::String(kLanes[laneIndex].cc);
    g.drawText(laneName, 2, velocityArea().getY() + 2, keysWidth() - 4, 12, juce::Justification::left);
}

void PianoRoll::commit(std::vector<ClipNote> notes, const char*) {
    clip_.notes = notes;
    // A note drawn past the clip's end would never play: grow the clip to the
    // bar line after its last note (not for looping clips, whose length is
    // how often the loop repeats).
    double end = 0.0;
    for (const auto& n : notes) end = std::max(end, n.start + n.length - clip_.offset);
    end = std::max(end, growTo_ - clip_.offset);  // a duplicated stretch's empty tail counts too
    double grown = 0.0;
    if (clip_.loopLength <= 0.0 && end > clip_.length + 1e-6) {
        grown = end;
        for (const auto& c : session_.state().clocks)
            if (c.id == clock_ && c.map) grown = c.map->nextBarAtOrAfter(clip_.start + end - 1e-6) - clip_.start;
        grown = std::max(grown, end);
    }
    if (grown > 0.0) session_.beginEdit("Add notes");
    session_.setClipNotes(trackId_, clipId_, notes);
    if (grown > 0.0) {
        session_.setClipLength(trackId_, clipId_, grown);
        clip_.length = grown;
        session_.endEdit();
    }
    repaint();
}

void PianoRoll::beginDrag(const char* label) {
    if (dragging_) return;
    dragging_ = true;
    session_.beginEdit(label);
}

void PianoRoll::endDrag() {
    if (dragging_) session_.endEdit();
    dragging_ = false;
}

void PianoRoll::mouseDown(const juce::MouseEvent& e) {
    grabKeyboardFocus();
    if (!hasClip_) return;
    drag_ = Drag::None;
    dragFrom_ = e.position;
    dragOriginal_ = clip_.notes;
    if (rulerArea().toFloat().contains(e.position)) {
        // Drag on the ruler: up and down zoom around the press, sideways scrolls.
        drag_ = Drag::Zoom;
        zoomFromPpq_ = pixelsPerQuarter_;
        zoomFromStart_ = viewStart_;
        return;
    }
    if (laneMode() && e.position.x < static_cast<float>(keysWidth()) && gridArea().toFloat().getVerticalRange().contains(e.position.y)) {
        if (e.mods.isPopupMenu()) {
            laneMenu(yToPitch(e.position.y));
            return;
        }
        // Drag a lane's name up or down to reorder the lanes.
        const int row = laneRowAt(e.position.y);
        if (row >= 0 && row < static_cast<int>(lanes_.size())) {
            drag_ = Drag::Lane;
            laneDragRow_ = laneDropRow_ = row;
        }
        return;
    }
    if (velocityArea().toFloat().contains(e.position)) {
        if (laneExpression() >= 0) {
            expressionDrag_ = expressionTargets(xToQuarter(e.position.x));
            if (expressionDrag_.empty()) return;
            drag_ = Drag::Expression;
        } else if (laneController() >= 0) {
            drag_ = Drag::Controller;
            dragControls_ = clip_.controls;
        } else {
            drag_ = Drag::Velocity;
        }
        mouseDrag(e);
        return;
    }
    if (!gridArea().toFloat().contains(e.position)) return;
    bool edge = false;
    const int idx = noteAt(e.position, &edge);
    if (idx >= 0) {
        if (e.mods.isPopupMenu()) {
            auto notes = clip_.notes;
            notes.erase(notes.begin() + idx);
            selected_.clear();
            commit(notes);
            return;
        }
        if (e.mods.isShiftDown()) {
            if (!selected_.erase(idx)) selected_.insert(idx);
        } else if (!selected_.count(idx)) {
            selected_ = {idx};
            rangeStart_ = rangeEnd_ = 0.0;
        }
        dragNote_ = idx;
        drag_ = edge ? Drag::Resize : Drag::Move;
        lastVelocity_ = clip_.notes[static_cast<size_t>(idx)].velocity;
        lastLength_ = clip_.notes[static_cast<size_t>(idx)].length;
        repaint();
        return;
    }
    // An empty spot: drag a box to select.
    if (!e.mods.isShiftDown()) selected_.clear();
    rangeStart_ = rangeEnd_ = 0.0;
    drag_ = Drag::Box;
    box_ = {};
    repaint();
}

void PianoRoll::mouseDrag(const juce::MouseEvent& e) {
    if (!hasClip_ || drag_ == Drag::None) return;
    const bool free = e.mods.isAltDown();
    if (drag_ == Drag::Zoom) {
        const double anchor = zoomFromStart_ + (dragFrom_.x - static_cast<float>(gridArea().getX())) / zoomFromPpq_;
        pixelsPerQuarter_ = std::clamp(zoomFromPpq_ * std::pow(1.01, -e.getDistanceFromDragStartY()), 4.0, 1600.0);
        // The quarter that was under the press follows the mouse.
        viewStart_ = std::max(0.0, anchor - (e.position.x - static_cast<float>(gridArea().getX())) / pixelsPerQuarter_);
        repaint();
        return;
    }
    if (drag_ == Drag::Lane) {
        const int row = std::clamp(laneRowAt(e.position.y), 0, std::max(0, static_cast<int>(lanes_.size()) - 1));
        if (row != laneDropRow_) {
            laneDropRow_ = row;
            repaint();
        }
        return;
    }
    if (drag_ == Drag::Velocity) {
        beginDrag("Velocity");
        const auto v = velocityArea().toFloat().reduced(0, 3);
        const float vel = std::clamp((v.getBottom() - e.position.y) / v.getHeight(), 0.01f, 1.0f);
        auto notes = clip_.notes;
        bool changed = false;
        for (size_t i = 0; i < notes.size(); ++i) {
            const float x = quarterToX(notes[i].start);
            const bool hit = std::abs(x - e.position.x) < 5.0f;
            // With a selection, only selected notes change.
            if (hit && (selected_.empty() || selected_.count(static_cast<int>(i)))) {
                notes[i].velocity = vel;
                changed = true;
            }
        }
        if (changed) {
            lastVelocity_ = vel;
            commit(notes);
        }
        return;
    }
    if (drag_ == Drag::Expression) {
        beginDrag("Draw note expression");
        const int kind = laneExpression();
        const auto v = velocityArea().toFloat().reduced(0, 3);
        const double step = free ? 1.0 / 64.0 : gridStep() / 4.0;
        const double qa = std::max(0.0, std::min(xToQuarter(dragFrom_.x), xToQuarter(e.position.x)));
        const double qb = std::max(0.0, std::max(xToQuarter(dragFrom_.x), xToQuarter(e.position.x)));
        // Height to value: bend in semitones around the middle (whole ones unless Alt), the others 0..1.
        auto valueAt = [&](float y) {
            const float t = std::clamp((v.getBottom() - y) / v.getHeight(), 0.0f, 1.0f);
            if (kind != NoteExpression::Bend) return t;
            const float semis = (t * 2.0f - 1.0f) * kBendLaneRange;
            return free ? semis : std::round(semis);
        };
        const float va = valueAt(dragFrom_.y), vb = valueAt(e.position.y);
        const bool leftToRight = e.position.x >= dragFrom_.x;
        auto notes = dragOriginal_;
        for (int i : expressionDrag_) {
            if (i < 0 || i >= static_cast<int>(notes.size())) continue;
            auto& n = notes[static_cast<size_t>(i)];
            // The part of the drag that falls inside this note, in quarters from its start.
            const double a = std::max(0.0, qa - n.start), b = std::min(n.length, qb - n.start);
            if (b < a) continue;
            const double from = std::floor(a / step) * step, to = std::floor(b / step) * step;
            n.expression.erase(std::remove_if(n.expression.begin(), n.expression.end(),
                                              [&](const NoteExpression& x) {
                                                  return x.kind == kind && x.at >= from - 1e-9 && x.at < to + step - 1e-9;
                                              }),
                               n.expression.end());
            if (!e.mods.isPopupMenu()) {
                for (double q = from; q <= to + 1e-9; q += step) {
                    const double t = qb > qa ? std::clamp((n.start + q - qa) / (qb - qa), 0.0, 1.0) : 1.0;
                    const float val = leftToRight ? va + (vb - va) * static_cast<float>(t) : vb + (va - vb) * static_cast<float>(t);
                    n.expression.push_back({q, kind, val});
                }
            }
            tidyExpression(n.expression);
        }
        commit(notes);
        return;
    }
    if (drag_ == Drag::Controller) {
        beginDrag("Draw controllers");
        const int cc = laneController();
        const auto v = velocityArea().toFloat().reduced(0, 3);
        const double step = free ? 1.0 / 64.0 : gridStep() / 2.0;
        // Every grid step the mouse has passed since the press gets one point.
        const double qa = std::max(0.0, std::min(xToQuarter(dragFrom_.x), xToQuarter(e.position.x)));
        const double qb = std::max(0.0, std::max(xToQuarter(dragFrom_.x), xToQuarter(e.position.x)));
        const double from = std::floor(qa / step) * step, to = std::floor(qb / step) * step;
        auto list = dragControls_;
        list.erase(std::remove_if(list.begin(), list.end(),
                                  [&](const ClipControl& k) { return k.cc == cc && k.quarter >= from - 1e-9 && k.quarter < to + step - 1e-9; }),
                   list.end());
        if (!e.mods.isPopupMenu()) {
            // A straight line from the press to here.
            const float va = std::clamp((v.getBottom() - dragFrom_.y) / v.getHeight(), 0.0f, 1.0f);
            const float vb = std::clamp((v.getBottom() - e.position.y) / v.getHeight(), 0.0f, 1.0f);
            const bool leftToRight = e.position.x >= dragFrom_.x;
            for (double q = from; q <= to + 1e-9; q += step) {
                const double t = to > from ? (q - from) / (to - from) : 1.0;
                const float val = leftToRight ? va + (vb - va) * static_cast<float>(t) : vb + (va - vb) * static_cast<float>(t);
                list.push_back({q, cc, val});
            }
        }
        commitControls(list);
        return;
    }
    if (drag_ == Drag::Box) {
        box_ = juce::Rectangle<float>(dragFrom_, e.position);
        // The box also selects its stretch of time, empty space included, on
        // the grid (Alt: free), so Cmd-D repeats the whole stretch.
        const double qa = std::max(0.0, xToQuarter(box_.getX())), qb = std::max(0.0, xToQuarter(box_.getRight()));
        const double step = gridStep();
        const bool onGrid = !free && snap::on();
        rangeStart_ = onGrid ? std::floor(qa / step + 1e-9) * step : qa;
        rangeEnd_ = onGrid ? std::ceil(qb / step - 1e-9) * step : qb;
        if (rangeEnd_ - rangeStart_ < 1e-9) rangeEnd_ = rangeStart_ = 0.0;
        selected_.clear();
        for (size_t i = 0; i < clip_.notes.size(); ++i)
            if (noteBounds(clip_.notes[i]).intersects(box_)) selected_.insert(static_cast<int>(i));
        repaint();
        return;
    }
    if (e.getDistanceFromDragStart() < 3 || dragNote_ < 0 || dragNote_ >= static_cast<int>(dragOriginal_.size())) return;
    const auto& anchor = dragOriginal_[static_cast<size_t>(dragNote_)];
    const double dq = xToQuarter(e.position.x) - xToQuarter(dragFrom_.x);
    auto notes = dragOriginal_;
    if (drag_ == Drag::Move) {
        beginDrag("Move notes");
        const double shift = std::max(snap(anchor.start + dq, free), 0.0) - anchor.start;
        // Rows moved: lanes on a drum track, semitones otherwise.
        const int dp = laneMode() ? laneOf(yToPitch(dragFrom_.y)) - laneOf(yToPitch(e.position.y))
                                  : yToPitch(e.position.y) - yToPitch(dragFrom_.y);
        for (int i : selected_) {
            auto& n = notes[static_cast<size_t>(i)];
            n.start = std::max(0.0, n.start + shift);
            n.pitch = shiftPitch(n.pitch, dp);
            if (dp != 0 && !laneMode()) n.pitch = toScale(n.pitch);
        }
    } else {
        beginDrag("Note length");
        const double end = snap(anchor.start + anchor.length + dq, free);
        const double newLength = std::max(free ? 1.0 / 64.0 : gridStep() / 2.0, end - anchor.start);
        const double change = newLength - anchor.length;
        for (int i : selected_) {
            auto& n = notes[static_cast<size_t>(i)];
            n.length = std::max(1.0 / 64.0, n.length + change);
        }
        lastLength_ = newLength;
    }
    commit(notes);
}

void PianoRoll::mouseUp(const juce::MouseEvent&) {
    if (drag_ == Drag::Lane) {
        const int from = laneDragRow_, to = laneDropRow_;
        laneDragRow_ = laneDropRow_ = -1;
        drag_ = Drag::None;
        if (from >= 0 && to >= 0 && from != to) setLaneOrder(moveLane(lanes_, from, to));
        else repaint();
        return;
    }
    endDrag();
    if (drag_ == Drag::Box) repaint();
    drag_ = Drag::None;
    dragNote_ = -1;
}

void PianoRoll::mouseDoubleClick(const juce::MouseEvent& e) {
    if (!hasClip_ || !gridArea().toFloat().contains(e.position)) return;
    auto notes = clip_.notes;
    const int idx = noteAt(e.position);
    if (idx < 0) {
        const int ghost = ghostAt(e.position);
        if (ghost >= 0) {
            setClip(trackId_, ghosts_[static_cast<size_t>(ghost)].clip);
            return;
        }
    }
    if (idx >= 0) {
        notes.erase(notes.begin() + idx);
        selected_.clear();
        commit(notes);
        return;
    }
    // Add a note on the grid line at or before the mouse.
    const double step = gridStep();
    double at = xToQuarter(e.position.x);
    at = e.mods.isAltDown() || !snap::on() ? at : std::floor(at / step) * step;
    notes.push_back({std::max(0.0, at), std::max(lastLength_, 1.0 / 64.0), toScale(yToPitch(e.position.y)), lastVelocity_});
    selected_ = {static_cast<int>(notes.size()) - 1};
    commit(notes);
}

void PianoRoll::mouseMove(const juce::MouseEvent& e) {
    bool edge = false;
    const int idx = gridArea().toFloat().contains(e.position) ? noteAt(e.position, &edge) : -1;
    if (rulerArea().contains(e.getPosition())) {
        setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
        return;
    }
    if (laneMode() && e.position.x < static_cast<float>(keysWidth()) && gridArea().toFloat().getVerticalRange().contains(e.position.y)) {
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);  // lane names drag to reorder
        return;
    }
    setMouseCursor(idx < 0 ? juce::MouseCursor::NormalCursor
                   : edge  ? juce::MouseCursor::LeftRightResizeCursor
                           : juce::MouseCursor::DraggingHandCursor);
}

void PianoRoll::mouseMagnify(const juce::MouseEvent& e, float scale) {
    zoomX(scale, e.position.x);  // trackpad pinch
}

void PianoRoll::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    if ((e.mods.isCommandDown() || e.mods.isCtrlDown()) && e.mods.isShiftDown()) {
        zoomY(w.deltaY > 0 ? 1.15f : 1.0f / 1.15f, e.position.y);
        return;
    }
    if (e.mods.isCommandDown() || e.mods.isCtrlDown()) {
        zoomX(w.deltaY > 0 ? 1.25 : 0.8, e.position.x);
        return;
    } else if (e.mods.isAltDown()) {
        zoomY(w.deltaY > 0 ? 1.15f : 1.0f / 1.15f, e.position.y);
        return;
    } else if (e.mods.isShiftDown() || std::abs(w.deltaX) > std::abs(w.deltaY)) {
        const float d = std::abs(w.deltaX) > std::abs(w.deltaY) ? w.deltaX : w.deltaY;
        viewStart_ = std::max(0.0, viewStart_ - d * 200.0 / pixelsPerQuarter_);
    } else if (laneMode()) {
        const int rows = static_cast<int>(std::floor(gridArea().getHeight() / rowH()));
        const int maxTop = std::max(0, static_cast<int>(lanes_.size()) - rows);
        topRow_ = std::clamp(topRow_ - (w.deltaY > 0 ? 1 : -1) * std::max(1, static_cast<int>(std::round(std::abs(w.deltaY) * 8.0f))), 0, maxTop);
    } else {
        topPitch_ = std::clamp(topPitch_ + static_cast<int>(std::round(w.deltaY * 24.0f)), 12, 127);
    }
    repaint();
}

bool PianoRoll::keyPressed(const juce::KeyPress& key) {
    if (!hasClip_) return false;
    const auto mods = key.getModifiers();
    // Letters can arrive lower-case (Linux): compare them upper-case.
    const int raw = key.getKeyCode();
    const int code = raw >= 'a' && raw <= 'z' ? raw - 'a' + 'A' : raw;
    // Zoom: + and - (Alt: rows), Z fits the clip.
    if (!mods.isCommandDown() && (code == '=' || code == '+' || code == '-' || code == '_')) {
        const bool in = code == '=' || code == '+';
        const auto c = gridArea().getCentre().toFloat();
        if (mods.isAltDown()) zoomY(in ? 1.25f : 0.8f, c.y);
        else zoomX(in ? 1.4 : 1.0 / 1.4, c.x);
        return true;
    }
    if (!mods.isCommandDown() && !mods.isAltDown() && code == 'Z') {
        zoomToFit();
        return true;
    }
    if (key == juce::KeyPress::escapeKey && (hasRange() || !selected_.empty())) {
        rangeStart_ = rangeEnd_ = 0.0;
        selected_.clear();
        repaint();
        return true;
    }
    if (mods.isCommandDown() && code == 'D' && hasRange()) {
        // Repeat the selected stretch of time right after itself: its notes
        // (the selected ones) move by its whole length, empty space included,
        // and the selection moves on so Cmd-D again keeps going.
        auto notes = clip_.notes;
        const double span = rangeEnd_ - rangeStart_;
        std::set<int> copies;
        for (int i : selected_) {
            ClipNote n = notes[static_cast<size_t>(i)];
            n.start += span;
            notes.push_back(n);
            copies.insert(static_cast<int>(notes.size()) - 1);
        }
        selected_ = copies;
        rangeStart_ += span;
        rangeEnd_ += span;
        growTo_ = rangeEnd_;
        commit(notes);
        growTo_ = 0.0;
        return true;
    }
    if (mods.isCommandDown() && code == 'A') {
        selected_.clear();
        for (size_t i = 0; i < clip_.notes.size(); ++i) selected_.insert(static_cast<int>(i));
        repaint();
        return true;
    }
    if (selected_.empty()) return false;
    auto notes = clip_.notes;
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) {
        std::vector<ClipNote> kept;
        for (size_t i = 0; i < notes.size(); ++i)
            if (!selected_.count(static_cast<int>(i))) kept.push_back(notes[i]);
        selected_.clear();
        commit(kept);
        return true;
    }
    if (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey) {
        const int d = (code == juce::KeyPress::upKey ? 1 : -1) * (mods.isShiftDown() && !laneMode() ? 12 : 1);
        for (int i : selected_) notes[static_cast<size_t>(i)].pitch = shiftPitch(notes[static_cast<size_t>(i)].pitch, d);
        commit(notes);
        return true;
    }
    if (code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey) {
        const double d = (code == juce::KeyPress::rightKey ? 1.0 : -1.0) * gridStep();
        for (int i : selected_) notes[static_cast<size_t>(i)].start = std::max(0.0, notes[static_cast<size_t>(i)].start + d);
        commit(notes);
        return true;
    }
    if (mods.isCommandDown() && code == 'D') {
        double lo = 1e300, hi = 0.0;
        for (int i : selected_) {
            lo = std::min(lo, notes[static_cast<size_t>(i)].start);
            hi = std::max(hi, notes[static_cast<size_t>(i)].start + notes[static_cast<size_t>(i)].length);
        }
        const double span = std::ceil((hi - lo) / gridStep() - 1e-9) * gridStep();
        std::set<int> copies;
        for (int i : selected_) {
            ClipNote n = notes[static_cast<size_t>(i)];
            n.start += span;
            notes.push_back(n);
            copies.insert(static_cast<int>(notes.size()) - 1);
        }
        selected_ = copies;
        commit(notes);
        return true;
    }
    return false;
}

// ------------------------------------------------------------------ lanes, scales, tools

int PianoRoll::laneController() const {
    const int i = std::clamp(lane_.getSelectedId() - 1, 0, static_cast<int>(std::size(kLanes)) - 1);
    return kLanes[i].cc;
}

bool PianoRoll::darkKey(int pitch) const {
    if (tuning_.keys.empty() && (tuning_.cents.empty() || tuning_.cents.size() == 12)) return isBlack(pitch);
    // The first key of each period is always light, so it can carry its name.
    if (namedKey(pitch)) return false;
    return isBlack(static_cast<int>(std::lround(tuning_.scalePitch(pitch))));
}

bool PianoRoll::namedKey(int pitch) const {
    if (tuning_.keys.empty() && (tuning_.cents.empty() || tuning_.cents.size() == 12)) return pitch % 12 == 0;
    // With a keyboard map, the first key of each round of the map.
    const int n = static_cast<int>(tuning_.keys.empty() ? tuning_.cents.size() : tuning_.keys.size());
    return (((pitch - tuning_.root) % n) + n) % n == 0;
}

juce::String PianoRoll::keyName(int pitch) const {
    // In a flat key the black keys are flats.
    const bool flats = signalbox::keySpellsFlat(clockRoot_, static_cast<uint16_t>(clockMask_));
    if (tuning_.keys.empty() && (tuning_.cents.empty() || tuning_.cents.size() == 12)) return pitchName(pitch, flats);
    // Named for the note it sounds nearest to.
    return pitchName(static_cast<int>(std::lround(tuning_.scalePitch(pitch))), flats);
}

int PianoRoll::scaleMask() const {
    const int id = scale_.getSelectedId();
    if (id == kClockKey) return clockMask_;
    if (id >= kFirstScale && id - kFirstScale < static_cast<int>(kScales.size())) return kScales[static_cast<size_t>(id - kFirstScale)].mask;
    return 0;
}

int PianoRoll::scaleRoot() const { return scale_.getSelectedId() == kClockKey ? clockRoot_ : root_.getSelectedId() - 1; }

bool PianoRoll::inScale(int pitch) const { return signalbox::inScale(pitch, scaleRoot(), static_cast<uint16_t>(scaleMask())); }

int PianoRoll::toScale(int pitch) const { return signalbox::toScale(pitch, scaleRoot(), static_cast<uint16_t>(scaleMask())); }

int PianoRoll::laneExpression() const {
    const int code = laneController();
    return code <= kNoteLane ? kNoteLane - code : -1;
}

std::vector<int> PianoRoll::expressionTargets(double quarter) const {
    std::vector<int> out;
    for (int i : selected_)
        if (i >= 0 && i < static_cast<int>(clip_.notes.size())) out.push_back(i);
    if (!out.empty()) return out;
    for (size_t i = 0; i < clip_.notes.size(); ++i)
        if (quarter >= clip_.notes[i].start && quarter < clip_.notes[i].start + clip_.notes[i].length) out.push_back(static_cast<int>(i));
    return out;
}

void PianoRoll::drawExpression(juce::Graphics& g) {
    const int kind = laneExpression();
    const auto v = velocityArea().toFloat().reduced(0, 3);
    const float rest = kind == NoteExpression::Timbre ? 0.5f : 0.0f;
    auto yOf = [&](float value) {
        const float t = kind == NoteExpression::Bend ? 0.5f + 0.5f * std::clamp(value / kBendLaneRange, -1.0f, 1.0f) : std::clamp(value, 0.0f, 1.0f);
        return v.getBottom() - t * v.getHeight();
    };
    if (kind != NoteExpression::Pressure) {
        g.setColour(T().gridBeat);
        g.drawHorizontalLine(static_cast<int>(yOf(rest)), v.getX(), v.getRight());
    }
    // Each note's curve over its own length; selected notes on top and brighter.
    for (int pass = 0; pass < 2; ++pass)
        for (size_t i = 0; i < clip_.notes.size(); ++i) {
            const auto& n = clip_.notes[i];
            const bool sel = selected_.count(static_cast<int>(i)) > 0;
            if (sel != (pass == 1)) continue;
            bool any = false;
            for (const auto& p : n.expression) any = any || p.kind == kind;
            if (!any && !sel) continue;
            juce::Path line;
            line.startNewSubPath(quarterToX(n.start), yOf(expressionAt(n.expression, kind, 0.0, rest)));
            for (const auto& p : n.expression)
                if (p.kind == kind && p.at > 0.0 && p.at < n.length) line.lineTo(quarterToX(n.start + p.at), yOf(p.value));
            line.lineTo(quarterToX(n.start + n.length), yOf(expressionAt(n.expression, kind, n.length, rest)));
            g.setColour((sel ? T().noteSelected : T().note).withAlpha(any ? 1.0f : 0.45f));
            g.strokePath(line, juce::PathStrokeType(sel ? 1.8f : 1.2f));
            if (!sel) continue;
            for (const auto& p : n.expression)
                if (p.kind == kind && p.at <= n.length) g.fillEllipse(quarterToX(n.start + p.at) - 2.0f, yOf(p.value) - 2.0f, 4.0f, 4.0f);
        }
}

void PianoRoll::commitControls(std::vector<ClipControl> controls) {
    std::stable_sort(controls.begin(), controls.end(), [](const ClipControl& a, const ClipControl& b) { return a.quarter < b.quarter; });
    clip_.controls = controls;
    session_.setClipControls(trackId_, clipId_, std::move(controls));
    repaint();
}

void PianoRoll::drawController(juce::Graphics& g) {
    const int cc = laneController();
    const auto v = velocityArea().toFloat().reduced(0, 3);
    auto yOf = [&](float value) { return v.getBottom() - value * v.getHeight(); };
    if (cc == ClipControl::kPitchBend) {
        g.setColour(T().gridBeat);
        g.drawHorizontalLine(static_cast<int>(yOf(0.5f)), v.getX(), v.getRight());
    }
    std::vector<ClipControl> pts;
    for (const auto& k : clip_.controls)
        if (k.cc == cc) pts.push_back(k);
    if (pts.empty()) {
        g.setColour(T().textDim);
        g.setFont(T().font(T().smallFontSize));
        return;
    }
    // A step graph: each value holds until the next point.
    juce::Path line, fill;
    const float right = v.getRight();
    fill.startNewSubPath(quarterToX(pts.front().quarter), v.getBottom());
    for (size_t i = 0; i < pts.size(); ++i) {
        const float x = quarterToX(pts[i].quarter);
        const float xn = i + 1 < pts.size() ? quarterToX(pts[i + 1].quarter) : right;
        const float y = yOf(pts[i].value);
        if (i == 0) line.startNewSubPath(x, y);
        else line.lineTo(x, y);
        line.lineTo(xn, y);
        fill.lineTo(x, y);
        fill.lineTo(xn, y);
    }
    fill.lineTo(right, v.getBottom());
    fill.closeSubPath();
    g.setColour(T().velocity.withAlpha(0.18f));
    g.fillPath(fill);
    g.setColour(T().velocity);
    g.strokePath(line, juce::PathStrokeType(1.5f));
    for (const auto& k : pts) g.fillEllipse(quarterToX(k.quarter) - 2.0f, yOf(k.value) - 2.0f, 4.0f, 4.0f);
}

void PianoRoll::drawGhosts(juce::Graphics& g) {
    for (const auto& gh : ghosts_) {
        const auto r = noteBounds(gh.note);
        g.setColour(T().note.withAlpha(0.18f));
        g.fillRoundedRectangle(r, 2.0f);
        g.setColour(T().note.withAlpha(0.35f));
        g.drawRoundedRectangle(r, 2.0f, 1.0f);
    }
}

int PianoRoll::ghostAt(juce::Point<float> p) const {
    for (int i = static_cast<int>(ghosts_.size()) - 1; i >= 0; --i)
        if (noteBounds(ghosts_[static_cast<size_t>(i)].note).expanded(1.0f, 0.0f).contains(p)) return i;
    return -1;
}

void PianoRoll::quantize(double strength, bool ends) {
    if (!hasClip_) return;
    QuantizeOptions o;
    o.grid = gridStep();
    o.strength = strength;
    o.ends = ends;
    o.origin = clip_.offset - clip_.start;  // lines of the timeline, wherever the clip starts
    auto notes = clip_.notes;
    if (quantizeNotes(notes, o, std::vector<int>(selected_.begin(), selected_.end())) > 0) commit(notes);
}

void PianoRoll::showTools() {
    if (!hasClip_) return;
    const bool hasScale = scaleMask() != 0;
    bool hasChords = false;
    {
        const auto state = session_.state();
        for (const auto& t : state.tracks)
            if (t.id == trackId_)
                for (const auto& c : state.clocks)
                    if (c.id == t.clock) hasChords = !c.chords.empty();
    }
    juce::PopupMenu m, chordMenu;
    m.addSectionHeader(selected_.empty() ? "On every note" : "On the " + juce::String(static_cast<int>(selected_.size())) + " selected notes");
    m.addItem(1, "Quantize starts to the grid");
    m.addItem(2, "Quantize starts halfway (50%)");
    m.addItem(3, "Quantize starts and ends");
    m.addItem(4, "Humanize timing and velocity");
    m.addItem(5, "Legato: each note lasts until the next");
    m.addItem(6, "Fit to the scale", hasScale);
    m.addItem(12, "Fit to the chords", hasChords);
    m.addItem(9, "Glide: slide each note into the next");
    m.addItem(10, "Strum chords upward");
    m.addItem(11, "Strum chords downward");
    for (size_t i = 0; i < chords().size(); ++i)
        chordMenu.addItem(100 + static_cast<int>(i), chords()[i].name, i > 0 || hasScale);
    m.addSubMenu("Add a chord on each note", chordMenu);
    juce::PopupMenu transpose;
    transpose.addItem(20, "Up an octave");
    transpose.addItem(21, "Down an octave");
    transpose.addItem(22, "Up a semitone");
    transpose.addItem(23, "Down a semitone");
    transpose.addSeparator();
    transpose.addItem(24, "Up a step of the key", hasScale);
    transpose.addItem(25, "Down a step of the key", hasScale);
    transpose.addItem(26, "Up a third in the key", hasScale);
    transpose.addItem(27, "Down a third in the key", hasScale);
    m.addSubMenu("Transpose", transpose);
    m.addItem(30, "Half speed: twice as long");
    m.addItem(31, "Double speed: half as long");
    m.addItem(32, "Double the clip: the same again, to vary");
    {
        // Ids 60..63: each note into that many equal notes.
        juce::PopupMenu divide;
        const int parts[] = {2, 3, 4, 8};
        for (int i = 0; i < 4; ++i) divide.addItem(60 + i, "Into " + juce::String(parts[i]));
        m.addSubMenu("Divide each note", divide);
    }
    m.addItem(64, "Join touching notes of the same pitch");
    {
        // Ids 75, 76: one line out of chords.
        juce::PopupMenu keep;
        keep.addItem(75, "The top line (the melody)");
        keep.addItem(76, "The bottom line (the bass)");
        // Ids 244, 245: a sparser part.
        keep.addSeparator();
        keep.addItem(244, "Every other note");
        keep.addItem(245, "The notes on the beat");
        // Ids 256, 257: room for an answer from another part.
        keep.addSeparator();
        keep.addItem(256, "Every other bar: the first, third, fifth");
        keep.addItem(257, "Every other bar: the second, fourth, sixth");
        m.addSubMenu("Keep only", keep);
    }
    {
        // Ids 252..255: the same notes in an instrument's range.
        juce::PopupMenu range;
        range.addItem(252, "Bass (E1 to G2)");
        range.addItem(253, "Low (C2 to B3)");
        range.addItem(254, "Middle (C3 to B4)");
        range.addItem(255, "High (C5 to B6)");
        m.addSubMenu("Fit into a range", range);
    }
    {
        // Ids 77..79: the same chords in another shape.
        juce::PopupMenu turn;
        turn.addItem(77, "Up: the lowest note goes on top");
        turn.addItem(78, "Down: the highest note goes underneath");
        turn.addItem(79, "Smooth: keep each chord close to the one before");
        turn.addSeparator();
        turn.addItem(250, "Open: drop the second note from the top an octave");
        turn.addItem(251, "Close: gather each chord into one octave");
        m.addSubMenu("Chord inversion", turn);
    }
    {
        // Ids 220..225: chords played one note at a time, a note per grid step or per sixteenth.
        juce::PopupMenu arp;
        arp.addItem(220, "Up, a note on each grid line");
        arp.addItem(221, "Down, a note on each grid line");
        arp.addItem(222, "Up and down, a note on each grid line");
        arp.addSeparator();
        arp.addItem(223, "Up in sixteenths");
        arp.addItem(224, "Down in sixteenths");
        arp.addItem(225, "Up and down in sixteenths");
        m.addSubMenu("Arpeggiate chords", arp);
    }
    {
        // Ids 230..235: a second voice with each note, in the key (thirds and sixths) or an octave away.
        juce::PopupMenu harmony;
        harmony.addItem(230, "A third above, in the key", hasScale);
        harmony.addItem(231, "A third below, in the key", hasScale);
        harmony.addItem(232, "A sixth above, in the key", hasScale);
        harmony.addItem(233, "A sixth below, in the key", hasScale);
        harmony.addSeparator();
        harmony.addItem(234, "An octave above");
        harmony.addItem(235, "An octave below");
        m.addSubMenu("Add a harmony", harmony);
    }
    {
        // Ids 246..249: the pattern turned round its clip; what leaves one end comes in at the other.
        juce::PopupMenu rotate;
        rotate.addItem(246, "A grid step later");
        rotate.addItem(247, "A grid step earlier");
        rotate.addSeparator();
        rotate.addItem(248, "A beat later");
        rotate.addItem(249, "A beat earlier");
        m.addSubMenu("Rotate", rotate);
    }
    {
        // Ids 240..243: each note again, softer each time, like a delay written into the notes.
        juce::PopupMenu echo;
        echo.addItem(240, "In sixteenths");
        echo.addItem(241, "In eighths");
        echo.addItem(242, "In dotted eighths");
        echo.addItem(243, "In quarters");
        m.addSubMenu("Echo", echo);
    }
    {
        // Ids 70..74: note lengths.
        juce::PopupMenu length;
        length.addItem(70, "Staccato: half as long");
        length.addItem(71, "Twice as long");
        length.addSeparator();
        length.addItem(72, "A sixteenth each");
        length.addItem(73, "An eighth each");
        length.addItem(74, "A quarter each");
        m.addSubMenu("Length", length);
    }
    m.addItem(40, "Reverse: play the notes backwards");
    m.addItem(41, "Invert: turn the notes upside down");
    juce::PopupMenu velocity;
    velocity.addItem(50, "Louder");
    velocity.addItem(51, "Softer");
    velocity.addItem(52, "Crescendo: soft to loud");
    velocity.addItem(53, "Diminuendo: loud to soft");
    velocity.addItem(54, "All the same");
    velocity.addSeparator();
    velocity.addItem(55, "Accent the beats");
    velocity.addItem(56, "Accent the first beat of each bar");
    m.addSubMenu("Velocity", velocity);
    {
        // Ids 210..212 (100 and up are the chord menu's): change which notes are chosen; nothing in the clip is edited.
        juce::PopupMenu select;
        select.addItem(210, "Every note of the same pitch", !selected_.empty());
        select.addItem(211, "The same pitch in every octave", !selected_.empty());
        select.addItem(212, "Invert the selection", !selected_.empty());
        m.addSubMenu("Select", select, !clip_.notes.empty());
    }
    m.addSeparator();
    m.addItem(8, "Write as pattern text", true, patternRow());
    m.addSeparator();
    if (laneExpression() >= 0) m.addItem(7, "Clear this lane's note expression");
    else m.addItem(7, "Clear this lane's controller points", laneController() >= 0);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(tools_), [safe = juce::Component::SafePointer<PianoRoll>(this)](int r) {
        if (!safe || r <= 0 || !safe->hasClip_) return;
        auto& self = *safe;
        auto notes = self.clip_.notes;
        std::vector<size_t> which;
        for (size_t i = 0; i < notes.size(); ++i)
            if (self.selected_.empty() || self.selected_.count(static_cast<int>(i))) which.push_back(i);
        const double step = self.gridStep();
        auto q = [&](double x) { return std::round(x / step) * step; };
        if (r == 8) {
            self.togglePatternRow();
            return;
        }
        if (r >= 210 && r <= 212) {
            // Pitches (or pitch classes) of the chosen notes, then every note that shares one; 112 swaps chosen and not.
            std::set<int> pitches, next;
            for (int i : self.selected_)
                if (i < static_cast<int>(notes.size())) pitches.insert(r == 211 ? notes[static_cast<size_t>(i)].pitch % 12 : notes[static_cast<size_t>(i)].pitch);
            for (size_t i = 0; i < notes.size(); ++i) {
                const bool chosen = self.selected_.count(static_cast<int>(i)) > 0;
                if (r == 212 ? !chosen : pitches.count(r == 211 ? notes[i].pitch % 12 : notes[i].pitch) > 0) next.insert(static_cast<int>(i));
            }
            self.selected_ = next;
            self.repaint();
            return;
        }
        if (r == 7 && self.laneExpression() >= 0) {
            const int kind = self.laneExpression();
            for (size_t i : which)
                notes[i].expression.erase(std::remove_if(notes[i].expression.begin(), notes[i].expression.end(),
                                                         [&](const NoteExpression& x) { return x.kind == kind; }),
                                          notes[i].expression.end());
            self.commit(notes);
            return;
        }
        if (r == 7) {
            auto list = self.clip_.controls;
            const int cc = self.laneController();
            list.erase(std::remove_if(list.begin(), list.end(), [&](const ClipControl& k) { return k.cc == cc; }), list.end());
            self.commitControls(list);
            return;
        }
        if (r == 9) {
            // Each note bends to the next one's pitch over its last sixteenth (MPE note bends).
            self.session_.glideClip(self.trackId_, self.clipId_, 0.25, std::vector<int>(self.selected_.begin(), self.selected_.end()));
            return;
        }
        if (r >= 20 && r <= 27) {
            static const int kSteps[] = {12, -12, 1, -1, 1, -1, 2, -2};
            self.session_.transposeClip(self.trackId_, self.clipId_, kSteps[r - 20], r >= 24,
                                        std::vector<int>(self.selected_.begin(), self.selected_.end()));
            return;
        }
        if (r >= 60 && r <= 63) {
            const int parts[] = {2, 3, 4, 8};
            const std::vector<int> which(self.selected_.begin(), self.selected_.end());
            // The notes' places in the list change, so the selection cannot be kept.
            if (self.session_.divideClipNotes(self.trackId_, self.clipId_, parts[r - 60], which) > 0) self.selected_.clear();
            return;
        }
        if (r == 64) {
            const std::vector<int> which(self.selected_.begin(), self.selected_.end());
            // The notes' places in the list change, so the selection cannot be kept.
            if (self.session_.joinClipNotes(self.trackId_, self.clipId_, which) > 0) self.selected_.clear();
            return;
        }
        if (r == 12) {
            self.session_.fitClipToChords(self.trackId_, self.clipId_, std::vector<int>(self.selected_.begin(), self.selected_.end()));
            return;
        }
        if (r >= 246 && r <= 249) {
            const double by = (r >= 248 ? 1.0 : step) * (r % 2 == 0 ? 1.0 : -1.0);
            self.session_.rotateClipNotes(self.trackId_, self.clipId_, by, std::vector<int>(self.selected_.begin(), self.selected_.end()));
            return;
        }
        if (r >= 240 && r <= 243) {
            static const double kEcho[] = {0.25, 0.5, 0.75, 1.0};
            const std::vector<int> which(self.selected_.begin(), self.selected_.end());
            self.session_.echoClip(self.trackId_, self.clipId_, kEcho[r - 240], 3, 0.6, which);
            return;
        }
        if (r >= 230 && r <= 235) {
            static const int kHarmony[] = {2, -2, 5, -5, 12, -12};
            const std::vector<int> which(self.selected_.begin(), self.selected_.end());
            self.session_.harmonizeClip(self.trackId_, self.clipId_, kHarmony[r - 230], r < 234, which);
            return;
        }
        if (r >= 220 && r <= 225) {
            const std::vector<int> which(self.selected_.begin(), self.selected_.end());
            // The notes' places in the list change, so the selection cannot be kept.
            self.selected_.clear();
            const int kind = (r - 220) % 3;
            self.session_.arpeggiateClip(self.trackId_, self.clipId_, r >= 223 ? 0.25 : step,
                                         kind == 0 ? ArpOrder::Up : kind == 1 ? ArpOrder::Down : ArpOrder::UpDown, which);
            return;
        }
        if ((r >= 77 && r <= 79) || r == 250 || r == 251) {
            self.session_.turnClipChords(self.trackId_, self.clipId_,
                                         r == 77    ? ChordTurn::Up
                                         : r == 78  ? ChordTurn::Down
                                         : r == 250 ? ChordTurn::Open
                                         : r == 251 ? ChordTurn::Close
                                                    : ChordTurn::Smooth,
                                         std::vector<int>(self.selected_.begin(), self.selected_.end()));
            return;
        }
        if (r >= 252 && r <= 255) {
            static constexpr int ranges[4][2] = {{28, 43}, {36, 59}, {48, 71}, {72, 95}};
            self.session_.foldClipNotes(self.trackId_, self.clipId_, ranges[r - 252][0], ranges[r - 252][1],
                                        std::vector<int>(self.selected_.begin(), self.selected_.end()));
            return;
        }
        if (r == 244 || r == 245 || r == 256 || r == 257) {
            const std::vector<int> which(self.selected_.begin(), self.selected_.end());
            // The notes' places in the list change, so the selection cannot be kept.
            if (self.session_.thinClipNotes(self.trackId_, self.clipId_, r == 244 ? NoteThin::EveryOther : r == 245 ? NoteThin::OnBeats : r == 256 ? NoteThin::OddBars : NoteThin::EvenBars,
                                            which) > 0)
                self.selected_.clear();
            return;
        }
        if (r == 75 || r == 76) {
            const std::vector<int> which(self.selected_.begin(), self.selected_.end());
            // The notes' places in the list change, so the selection cannot be kept.
            if (self.session_.keepClipNoteLine(self.trackId_, self.clipId_, r == 75 ? NoteLine::Top : NoteLine::Bottom, which) > 0)
                self.selected_.clear();
            return;
        }
        if (r >= 70 && r <= 74) {
            const double scale = r == 70 ? 0.5 : r == 71 ? 2.0 : 1.0;
            const double fixed = r == 72 ? 0.25 : r == 73 ? 0.5 : r == 74 ? 1.0 : 0.0;
            self.session_.setClipNoteLengths(self.trackId_, self.clipId_, scale, fixed,
                                             std::vector<int>(self.selected_.begin(), self.selected_.end()));
            return;
        }
        if (r == 40 || r == 41) {
            self.session_.mirrorClip(self.trackId_, self.clipId_, r == 41 ? NoteMirror::Pitch : NoteMirror::Time,
                                     std::vector<int>(self.selected_.begin(), self.selected_.end()));
            return;
        }
        if (r >= 50 && r <= 56) {
            VelocityChange change;
            if (r >= 55) change.accent = 0.15, change.accentEvery = r == 55 ? 1.0 : -1.0;
            else if (r == 50) change.scale = 1.25;
            else if (r == 51) change.scale = 0.8;
            else if (r == 52) change.rampFrom = 0.35, change.rampTo = 1.0;
            else if (r == 53) change.rampFrom = 1.0, change.rampTo = 0.35;
            else change.rampFrom = change.rampTo = 0.8;
            self.session_.changeClipVelocities(self.trackId_, self.clipId_, change,
                                               std::vector<int>(self.selected_.begin(), self.selected_.end()));
            return;
        }
        if (r == 32) {
            self.session_.doubleClip(self.trackId_, self.clipId_);
            return;
        }
        if (r == 30 || r == 31) {
            self.session_.scaleClipNotes(self.trackId_, self.clipId_, r == 30 ? 2.0 : 0.5,
                                         std::vector<int>(self.selected_.begin(), self.selected_.end()));
            return;
        }
        if (r == 10 || r == 11) {
            self.session_.strumClip(self.trackId_, self.clipId_, 0.0625, r == 11, std::vector<int>(self.selected_.begin(), self.selected_.end()));
            return;
        }
        if (r == 1 || r == 2 || r == 3) {
            self.quantize(r == 2 ? 0.5 : 1.0, r == 3);
            return;
        } else if (r == 4) {
            juce::Random rnd;
            for (size_t i : which) {
                auto& n = notes[i];
                n.start = std::max(0.0, n.start + (rnd.nextDouble() * 2.0 - 1.0) * step * 0.08);
                n.velocity = std::clamp(n.velocity + (rnd.nextFloat() * 2.0f - 1.0f) * 0.08f, 0.05f, 1.0f);
            }
        } else if (r == 5) {
            legatoNotes(notes, std::vector<int>(self.selected_.begin(), self.selected_.end()));
        } else if (r == 6) {
            for (size_t i : which) notes[i].pitch = self.toScale(notes[i].pitch);
        } else if (r >= 100 && r - 100 < static_cast<int>(chords().size())) {
            const auto& chord = chords()[static_cast<size_t>(r - 100)];
            std::vector<ClipNote> added;
            for (size_t i : which) {
                const auto& n = notes[i];
                std::vector<int> above = chord.above;
                if (above.empty()) {
                    // Stack thirds inside the scale: two and four scale steps up.
                    int p = n.pitch, steps = 0;
                    while (steps < 4 && p < 127) {
                        ++p;
                        if (self.inScale(p)) {
                            ++steps;
                            if (steps == 2 || steps == 4) above.push_back(p - n.pitch);
                        }
                    }
                }
                for (int a : above)
                    if (n.pitch + a <= 127) added.push_back({n.start, n.length, n.pitch + a, n.velocity * 0.9f});
            }
            notes.insert(notes.end(), added.begin(), added.end());
        }
        self.commit(notes);
    });
}

}  // namespace signalbox::app
