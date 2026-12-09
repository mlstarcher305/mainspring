// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PianoRoll.h"

#include <algorithm>
#include <cmath>

namespace mainspring::app {

namespace {

const juce::Colour kWhiteRow{0xff2b2e33}, kBlackRow{0xff25282c}, kBarLine{0xff545a63}, kBeatLine{0xff3a3e45},
    kGridLine{0xff303339}, kNote{0xff5a9fe0}, kNoteSelected{0xfff0c040}, kOutside{0x99000000},
    kPlayhead{0xffff5050}, kLoopBar{0xff40a0ff};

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

}  // namespace

PianoRoll::PianoRoll(Session& session) : session_(session) {
    setWantsKeyboardFocus(true);
    title_.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    addAndMakeVisible(title_);
    int id = 1;
    for (const auto& g : kGrids) grid_.addItem(juce::String("Grid ") + g.name, id++);
    grid_.setSelectedId(3, juce::dontSendNotification);
    grid_.onChange = [this] { repaint(); };
    addAndMakeVisible(grid_);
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
    hint_.setFont(juce::FontOptions(11.0f));
    hint_.setColour(juce::Label::textColourId, juce::Colours::grey);
    hint_.setText("double-click: add or delete   drag: move   drag right end: length   drag empty: select   Alt: off grid",
                  juce::dontSendNotification);
    addAndMakeVisible(hint_);
}

void PianoRoll::setClip(const std::string& trackId, const std::string& clipId) {
    trackId_ = trackId;
    clipId_ = clipId;
    selected_.clear();
    hasClip_ = false;
    update(session_.state());
    viewStart_ = 0.0;
    if (hasClip_ && !clip_.notes.empty()) {
        int hi = 0;
        for (const auto& n : clip_.notes) hi = std::max(hi, n.pitch);
        topPitch_ = std::min(127, hi + 8);
    } else {
        topPitch_ = 79;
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
    loop_.setButtonText(clip_.loopLength > 0 ? "Looping " + juce::String(clip_.loopLength, 2) + " q" : "Loop");
    loop_.setColour(juce::TextButton::buttonColourId,
                    clip_.loopLength > 0 ? kLoopBar.darker(0.3f) : getLookAndFeel().findColour(juce::TextButton::buttonColourId));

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
    close_.setBounds(top.removeFromRight(64));
    top.removeFromRight(6);
    loop_.setBounds(top.removeFromRight(110));
    top.removeFromRight(6);
    grid_.setBounds(top.removeFromRight(140));
    title_.setBounds(top.removeFromLeft(260));
    hint_.setBounds(top);
}

juce::Rectangle<int> PianoRoll::gridArea() const {
    return getLocalBounds().withTrimmedTop(kToolbarHeight).withTrimmedLeft(kKeysWidth).withTrimmedBottom(kVelocityHeight);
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
    const int i = std::clamp(grid_.getSelectedId() - 1, 0, static_cast<int>(std::size(kGrids)) - 1);
    return kGrids[i].quarters;
}

double PianoRoll::snap(double q, bool free) const {
    if (free) return q;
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
    g.fillAll(juce::Colour(0xff1e2023));
    const auto area = gridArea();
    if (!hasClip_) {
        g.setColour(juce::Colours::grey);
        g.drawText("No clip", area, juce::Justification::centred);
        return;
    }
    const int lowPitch = yToPitch(static_cast<float>(area.getBottom()) - 1.0f);

    // Keys and rows.
    g.saveState();
    g.reduceClipRegion(0, area.getY(), getWidth(), area.getHeight());
    for (int p = topPitch_; p >= lowPitch; --p) {
        const float y = pitchToY(p);
        g.setColour(isBlack(p) ? kBlackRow : kWhiteRow);
        g.fillRect(juce::Rectangle<float>(static_cast<float>(area.getX()), y, static_cast<float>(area.getWidth()), rowHeight_));
        g.setColour(isBlack(p) ? juce::Colour(0xff222222) : juce::Colour(0xffd8d8d8));
        g.fillRect(juce::Rectangle<float>(0.0f, y, kKeysWidth - 2.0f, rowHeight_ - 1.0f));
        if (p % 12 == 0) {
            g.setColour(juce::Colours::black);
            g.setFont(juce::FontOptions(std::min(11.0f, rowHeight_)));
            g.drawText(pitchName(p), juce::Rectangle<float>(2.0f, y, kKeysWidth - 6.0f, rowHeight_), juce::Justification::right);
            g.setColour(kBarLine.withAlpha(0.5f));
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
            g.setColour(bar ? kBarLine : beat ? kBeatLine : kGridLine);
            g.drawVerticalLine(static_cast<int>(quarterToX(q)), static_cast<float>(area.getY()),
                               static_cast<float>(velocityArea().getBottom()));
        }
    for (double q = std::floor(q0 / barQuarters_) * barQuarters_; q <= q1; q += barQuarters_) {
        g.setColour(kBarLine);
        g.drawVerticalLine(static_cast<int>(quarterToX(q)), static_cast<float>(area.getY()),
                           static_cast<float>(velocityArea().getBottom()));
    }

    // What the clip actually plays: the loop, or the window from offset.
    const double a = clip_.loopLength > 0 ? 0.0 : clip_.offset;
    const double b = clip_.loopLength > 0 ? clip_.loopLength : clip_.offset + clip_.length;
    g.setColour(kOutside);
    const float xa = quarterToX(a), xb = quarterToX(b);
    if (xa > area.getX()) g.fillRect(juce::Rectangle<float>(static_cast<float>(area.getX()), static_cast<float>(area.getY()), xa - area.getX(), static_cast<float>(area.getHeight())));
    if (xb < area.getRight()) g.fillRect(juce::Rectangle<float>(xb, static_cast<float>(area.getY()), area.getRight() - xb, static_cast<float>(area.getHeight())));
    g.setColour(clip_.loopLength > 0 ? kLoopBar : juce::Colours::white.withAlpha(0.6f));
    g.fillRect(juce::Rectangle<float>(xa, static_cast<float>(area.getY()), xb - xa, 3.0f));
    if (clip_.loopLength > 0 && clip_.offset > 0) {
        // Where the clip starts playing inside the loop.
        const float xs = quarterToX(std::fmod(clip_.offset, clip_.loopLength));
        g.setColour(juce::Colours::white);
        g.fillRect(juce::Rectangle<float>(xs - 1.0f, static_cast<float>(area.getY()), 2.0f, 8.0f));
    }

    // Notes.
    for (size_t i = 0; i < clip_.notes.size(); ++i) {
        const auto& n = clip_.notes[i];
        const auto r = noteBounds(n);
        const bool sel = selected_.count(static_cast<int>(i)) > 0;
        g.setColour((sel ? kNoteSelected : kNote).withMultipliedBrightness(0.55f + 0.45f * n.velocity));
        g.fillRoundedRectangle(r, 2.0f);
        g.setColour(juce::Colours::black.withAlpha(0.6f));
        g.drawRoundedRectangle(r, 2.0f, 1.0f);
        // Velocity lane.
        const auto v = velocityArea().toFloat().reduced(0, 3);
        const float h = n.velocity * v.getHeight();
        g.setColour(sel ? kNoteSelected : kNote);
        g.fillRect(juce::Rectangle<float>(r.getX(), v.getBottom() - h, 3.0f, h));
        g.fillEllipse(r.getX() - 2.0f, v.getBottom() - h - 2.0f, 7.0f, 4.0f);
    }

    if (playContent_ >= 0) {
        g.setColour(kPlayhead);
        g.fillRect(juce::Rectangle<float>(quarterToX(playContent_) - 0.5f, static_cast<float>(area.getY()), 1.5f,
                                          static_cast<float>(velocityArea().getBottom() - area.getY())));
    }
    if (drag_ == Drag::Box) {
        g.setColour(kNoteSelected.withAlpha(0.15f));
        g.fillRect(box_);
        g.setColour(kNoteSelected);
        g.drawRect(box_, 1.0f);
    }
    g.restoreState();

    g.setColour(juce::Colours::black);
    g.drawHorizontalLine(velocityArea().getY(), 0.0f, static_cast<float>(getWidth()));
    g.setColour(juce::Colours::grey);
    g.setFont(juce::FontOptions(10.0f));
    g.drawText("velocity", 2, velocityArea().getY() + 2, kKeysWidth - 4, 12, juce::Justification::left);
}

void PianoRoll::commit(std::vector<ClipNote> notes, const char*) {
    clip_.notes = notes;
    session_.setClipNotes(trackId_, clipId_, notes);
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
    if (velocityArea().toFloat().contains(e.position)) {
        drag_ = Drag::Velocity;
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
    drag_ = Drag::Box;
    box_ = {};
    repaint();
}

void PianoRoll::mouseDrag(const juce::MouseEvent& e) {
    if (!hasClip_ || drag_ == Drag::None) return;
    const bool free = e.mods.isAltDown();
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
    if (drag_ == Drag::Box) {
        box_ = juce::Rectangle<float>(dragFrom_, e.position);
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
    if (idx >= 0) {
        notes.erase(notes.begin() + idx);
        selected_.clear();
        commit(notes);
        return;
    }
    // Add a note on the grid line at or before the mouse.
    const double step = gridStep();
    double at = xToQuarter(e.position.x);
    at = e.mods.isAltDown() ? at : std::floor(at / step) * step;
    notes.push_back({std::max(0.0, at), std::max(lastLength_, 1.0 / 64.0), yToPitch(e.position.y), lastVelocity_});
    selected_ = {static_cast<int>(notes.size()) - 1};
    commit(notes);
}

void PianoRoll::mouseMove(const juce::MouseEvent& e) {
    bool edge = false;
    const int idx = gridArea().toFloat().contains(e.position) ? noteAt(e.position, &edge) : -1;
    setMouseCursor(idx < 0 ? juce::MouseCursor::NormalCursor
                   : edge  ? juce::MouseCursor::LeftRightResizeCursor
                           : juce::MouseCursor::DraggingHandCursor);
}

void PianoRoll::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    if (e.mods.isCommandDown() || e.mods.isCtrlDown()) {
        const double anchor = xToQuarter(e.position.x);
        pixelsPerQuarter_ = std::clamp(pixelsPerQuarter_ * (w.deltaY > 0 ? 1.25 : 0.8), 8.0, 800.0);
        viewStart_ = std::max(0.0, anchor - (e.position.x - gridArea().getX()) / pixelsPerQuarter_);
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
    const int code = key.getKeyCode();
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

}  // namespace mainspring::app
