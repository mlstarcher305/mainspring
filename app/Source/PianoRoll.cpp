// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PianoRoll.h"
#include "Snap.h"
#include "Theme.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace signalbox::app {

namespace {

const Theme& T() { return Theme::current(); }

bool isBlack(int pitch) {
    const int k = ((pitch % 12) + 12) % 12;
    return k == 1 || k == 3 || k == 6 || k == 8 || k == 10;
}

juce::String pitchName(int pitch) {
    static const char* names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return juce::String(names[((pitch % 12) + 12) % 12]) + juce::String(pitch / 12 - 1);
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
                             {"Pressure", ClipControl::kPressure}};

struct ScaleChoice {
    const char* name;
    std::vector<int> steps;  // semitones above the root
};
const std::vector<ScaleChoice>& scales() {
    static const std::vector<ScaleChoice> list = {
        {"No scale", {}},
        {"Major", {0, 2, 4, 5, 7, 9, 11}},
        {"Minor", {0, 2, 3, 5, 7, 8, 10}},
        {"Harmonic minor", {0, 2, 3, 5, 7, 8, 11}},
        {"Dorian", {0, 2, 3, 5, 7, 9, 10}},
        {"Phrygian", {0, 1, 3, 5, 7, 8, 10}},
        {"Lydian", {0, 2, 4, 6, 7, 9, 11}},
        {"Mixolydian", {0, 2, 4, 5, 7, 9, 10}},
        {"Pentatonic major", {0, 2, 4, 7, 9}},
        {"Pentatonic minor", {0, 3, 5, 7, 10}},
        {"Blues", {0, 3, 5, 6, 7, 10}},
        {"Whole tone", {0, 2, 4, 6, 8, 10}},
    };
    return list;
}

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
    lane_.setTooltip("What the lane at the bottom shows and draws: velocity, or a controller");
    lane_.onChange = [this] { repaint(); };
    addAndMakeVisible(lane_);
    for (int i = 0; i < 12; ++i) root_.addItem(kRoots[i], i + 1);
    root_.setSelectedId(1, juce::dontSendNotification);
    root_.setTooltip("The scale's root");
    root_.onChange = [this] { repaint(); };
    addAndMakeVisible(root_);
    int scaleId = 1;
    for (const auto& sc : scales()) scale_.addItem(sc.name, scaleId++);
    scale_.setSelectedId(1, juce::dontSendNotification);
    scale_.setTooltip("Shade rows outside a scale; new and moved notes land on it");
    scale_.onChange = [this] { repaint(); };
    addAndMakeVisible(scale_);
    tools_.setTooltip("Quantize, humanize, legato, fit to scale, chords (on the selection, or every note)");
    tools_.onClick = [this] { showTools(); };
    addAndMakeVisible(tools_);
    loop_.setClickingTogglesState(false);
    loop_.setTooltip("Loop the clip's content: its first bar repeats for as long as the clip lasts");
    loop_.onClick = [this] {
        if (!hasClip_) return;
        session_.setClipLoop(trackId_, clipId_, clip_.loopLength > 0 ? 0.0 : std::min(barQuarters_, clip_.length));
    };
    addAndMakeVisible(loop_);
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
    update(session_.state());
    viewStart_ = 0.0;
    if (hasClip_ && !clip_.notes.empty()) {
        int hi = 0;
        for (const auto& n : clip_.notes) hi = std::max(hi, n.pitch);
        topPitch_ = std::min(127, hi + 8);
    } else {
        topPitch_ = drums_ ? 51 : 79;  // drums: the General MIDI kit from 36 up
    }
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
        // A drum instrument: name the drum rows and open on the drum notes.
        drums_ = false;
        if (!track->slots.empty()) {
            const auto& slot0 = track->slots[0];
            const auto name = juce::String(slot0.spec.name + " " + slot0.loadedName).toLowerCase();
            drums_ = name.contains("drum") || name.contains("kit");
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
}

juce::Rectangle<int> PianoRoll::gridArea() const {
    return getLocalBounds()
        .withTrimmedTop(kToolbarHeight + kRulerHeight)
        .withTrimmedLeft(kKeysWidth)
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
    return getLocalBounds().removeFromBottom(kVelocityHeight).withTrimmedLeft(kKeysWidth);
}

float PianoRoll::quarterToX(double q) const {
    return static_cast<float>(gridArea().getX() + (q - viewStart_) * pixelsPerQuarter_);
}

double PianoRoll::xToQuarter(float x) const {
    return viewStart_ + (x - static_cast<float>(gridArea().getX())) / pixelsPerQuarter_;
}

float PianoRoll::pitchToY(int pitch) const {
    return static_cast<float>(gridArea().getY()) + static_cast<float>(topPitch_ - pitch) * rowHeight_;
}

int PianoRoll::yToPitch(float y) const {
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
    return {x0, pitchToY(n.pitch) + 1.0f, std::max(3.0f, x1 - x0), rowHeight_ - 1.0f};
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
    g.saveState();
    g.reduceClipRegion(0, area.getY(), getWidth(), area.getHeight());
    for (int p = topPitch_; p >= lowPitch; --p) {
        const float y = pitchToY(p);
        g.setColour(isBlack(p) ? T().panel : T().panelAlt);
        const auto row = juce::Rectangle<float>(static_cast<float>(area.getX()), y, static_cast<float>(area.getWidth()), rowHeight_);
        g.fillRect(row);
        if (scale_.getSelectedId() > 1) {
            g.setColour(inScale(p) ? T().scaleRow : T().window.withAlpha(0.35f));
            g.fillRect(row);
        }
        g.setColour(isBlack(p) ? T().keyBlack : T().keyWhite);
        g.fillRect(juce::Rectangle<float>(0.0f, y, kKeysWidth - 2.0f, rowHeight_ - 1.0f));
        if (drums_ && rowHeight_ >= 7.0f) {
            if (const char* drum = drumName(p)) {
                g.setColour(T().textDim);
                g.setFont(juce::FontOptions(std::min(11.0f, rowHeight_)));
                g.drawText(drum, juce::Rectangle<float>(static_cast<float>(area.getX()) + 4.0f, y, 90.0f, rowHeight_),
                           juce::Justification::left);
            }
        }
        if (p % 12 == 0) {
            g.setColour(juce::Colours::black);
            g.setFont(juce::FontOptions(std::min(11.0f, rowHeight_)));
            g.drawText(pitchName(p), juce::Rectangle<float>(2.0f, y, kKeysWidth - 6.0f, rowHeight_), juce::Justification::right);
            g.setColour(T().gridBar.withAlpha(0.5f));
            g.drawHorizontalLine(static_cast<int>(y + rowHeight_), static_cast<float>(area.getX()),
                                 static_cast<float>(area.getRight()));
        }
    }
    g.restoreState();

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
    const bool velocityLane = laneController() < 0;
    if (!velocityLane) drawController(g);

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
                                  : kLanes[laneIndex].cc == ClipControl::kPitchBend ? juce::String("bend")
                                  : kLanes[laneIndex].cc == ClipControl::kPressure  ? juce::String("press.")
                                                                                     : "CC " + juce::String(kLanes[laneIndex].cc);
    g.drawText(laneName, 2, velocityArea().getY() + 2, kKeysWidth - 4, 12, juce::Justification::left);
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
    if (velocityArea().toFloat().contains(e.position)) {
        if (laneController() >= 0) {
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
        const int dp = yToPitch(e.position.y) - yToPitch(dragFrom_.y);
        for (int i : selected_) {
            auto& n = notes[static_cast<size_t>(i)];
            n.start = std::max(0.0, n.start + shift);
            n.pitch = std::clamp(n.pitch + dp, 0, 127);
            if (dp != 0) n.pitch = toScale(n.pitch);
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
        const int d = (code == juce::KeyPress::upKey ? 1 : -1) * (mods.isShiftDown() ? 12 : 1);
        for (int i : selected_) notes[static_cast<size_t>(i)].pitch = std::clamp(notes[static_cast<size_t>(i)].pitch + d, 0, 127);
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

bool PianoRoll::inScale(int pitch) const {
    const int i = scale_.getSelectedId() - 1;
    if (i <= 0 || i >= static_cast<int>(scales().size())) return true;
    const int rel = ((pitch - (root_.getSelectedId() - 1)) % 12 + 12) % 12;
    const auto& steps = scales()[static_cast<size_t>(i)].steps;
    return std::find(steps.begin(), steps.end(), rel) != steps.end();
}

int PianoRoll::toScale(int pitch) const {
    for (int d = 0; d < 7; ++d) {
        if (pitch - d >= 0 && inScale(pitch - d)) return pitch - d;
        if (pitch + d <= 127 && inScale(pitch + d)) return pitch + d;
    }
    return pitch;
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

void PianoRoll::showTools() {
    if (!hasClip_) return;
    const bool hasScale = scale_.getSelectedId() > 1;
    juce::PopupMenu m, chordMenu;
    m.addSectionHeader(selected_.empty() ? "On every note" : "On the " + juce::String(static_cast<int>(selected_.size())) + " selected notes");
    m.addItem(1, "Quantize starts to the grid");
    m.addItem(2, "Quantize starts halfway (50%)");
    m.addItem(3, "Quantize starts and ends");
    m.addItem(4, "Humanize timing and velocity");
    m.addItem(5, "Legato: each note lasts until the next");
    m.addItem(6, "Fit to the scale", hasScale);
    for (size_t i = 0; i < chords().size(); ++i)
        chordMenu.addItem(100 + static_cast<int>(i), chords()[i].name, i > 0 || hasScale);
    m.addSubMenu("Add a chord on each note", chordMenu);
    m.addSeparator();
    m.addItem(7, "Clear this lane's controller points", laneController() >= 0);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(tools_), [safe = juce::Component::SafePointer<PianoRoll>(this)](int r) {
        if (!safe || r <= 0 || !safe->hasClip_) return;
        auto& self = *safe;
        auto notes = self.clip_.notes;
        std::vector<size_t> which;
        for (size_t i = 0; i < notes.size(); ++i)
            if (self.selected_.empty() || self.selected_.count(static_cast<int>(i))) which.push_back(i);
        const double step = self.gridStep();
        auto q = [&](double x) { return std::round(x / step) * step; };
        if (r == 7) {
            auto list = self.clip_.controls;
            const int cc = self.laneController();
            list.erase(std::remove_if(list.begin(), list.end(), [&](const ClipControl& k) { return k.cc == cc; }), list.end());
            self.commitControls(list);
            return;
        }
        if (r == 1 || r == 2 || r == 3) {
            const double strength = r == 2 ? 0.5 : 1.0;
            for (size_t i : which) {
                auto& n = notes[i];
                const double end = n.start + n.length;
                n.start = std::max(0.0, n.start + (q(n.start) - n.start) * strength);
                if (r == 3) n.length = std::max(step, q(end) - n.start);
            }
        } else if (r == 4) {
            juce::Random rnd;
            for (size_t i : which) {
                auto& n = notes[i];
                n.start = std::max(0.0, n.start + (rnd.nextDouble() * 2.0 - 1.0) * step * 0.08);
                n.velocity = std::clamp(n.velocity + (rnd.nextFloat() * 2.0f - 1.0f) * 0.08f, 0.05f, 1.0f);
            }
        } else if (r == 5) {
            std::vector<double> starts;
            for (size_t i : which) starts.push_back(notes[i].start);
            std::sort(starts.begin(), starts.end());
            for (size_t i : which) {
                auto next = std::upper_bound(starts.begin(), starts.end(), notes[i].start + 1e-9);
                if (next != starts.end()) notes[i].length = *next - notes[i].start;
            }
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
