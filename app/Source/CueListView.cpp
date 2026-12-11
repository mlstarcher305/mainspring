// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "CueListView.h"

#include <cmath>

#include "Theme.h"

namespace signalbox::app {

namespace {

constexpr int kRowHeight = 36;

juce::String clockText(double seconds) {
    if (seconds < 0) return "--:--";
    const int total = static_cast<int>(std::floor(seconds));
    return juce::String(total / 60) + ":" + juce::String(total % 60).paddedLeft('0', 2);
}

const char* followGlyph(CueFollow f) {
    switch (f) {
        case CueFollow::Stop: return "Stop";
        case CueFollow::Wait: return "Wait";
        case CueFollow::Loop: return "Loop";
        case CueFollow::Next: break;
    }
    return "Next";
}

}  // namespace

// ------------------------------------------------------------------ one row

class CueListView::Row final : public juce::Component {
public:
    Row(CueListView& owner, int index) : owner_(owner), index_(index) {}

    void paint(juce::Graphics& g) override {
        const auto& t = Theme::current();
        const auto& cues = owner_.session_.cues();
        if (index_ >= static_cast<int>(cues.size())) return;
        const CueInfo& q = cues[static_cast<size_t>(index_)];
        const bool current = owner_.state_.current == q.id;
        const bool queued = owner_.state_.queued == q.id;
        const auto span = index_ < static_cast<int>(owner_.spans_.size()) ? owner_.spans_[static_cast<size_t>(index_)]
                                                                           : Session::CueSpan{};
        auto r = getLocalBounds();
        g.setColour(index_ % 2 ? t.panelAlt : t.panel);
        g.fillRect(r);
        if (current) {
            g.setColour((owner_.state_.playing ? t.automation : t.accent).withAlpha(0.18f));
            g.fillRect(r);
            // How far through the cue the playhead is.
            if (owner_.state_.playing && span.end > span.start && span.start >= 0) {
                const double f = (owner_.state_.positionSeconds - span.start) / (span.end - span.start);
                g.setColour(t.automation.withAlpha(0.22f));
                g.fillRect(r.withWidth(static_cast<int>(r.getWidth() * juce::jlimit(0.0, 1.0, f))));
            }
            g.setColour(owner_.state_.playing ? t.automation : t.accent);
            g.fillRect(r.removeFromLeft(4));
        } else if (queued) {
            g.setColour(t.warning);
            g.fillRect(r.removeFromLeft(4));
        } else {
            r.removeFromLeft(4);
        }
        if (owner_.dragFrom_ == index_) {
            g.setColour(t.selection);
            g.drawRect(getLocalBounds(), 1);
        }
        g.setColour(t.border);
        g.drawHorizontalLine(getHeight() - 1, 0.0f, static_cast<float>(getWidth()));

        r.reduce(6, 0);
        g.setColour(t.textDim);
        g.setFont(t.mono(t.smallFontSize));
        g.drawText(juce::String(index_ + 1), r.removeFromLeft(22), juce::Justification::centredLeft);

        // Follow chip on the right.
        chip_ = r.removeFromRight(64).reduced(0, 7);
        const juce::Colour chipColour = q.follow == CueFollow::Loop   ? t.automation
                                        : q.follow == CueFollow::Stop ? t.record
                                        : q.follow == CueFollow::Wait ? t.warning
                                                                      : t.textDim;
        g.setColour(chipColour.withAlpha(0.18f));
        g.fillRoundedRectangle(chip_.toFloat(), t.radius);
        g.setColour(chipColour);
        g.drawRoundedRectangle(chip_.toFloat().reduced(0.5f), t.radius, 1.0f);
        g.setFont(t.font(t.smallFontSize, true));
        juce::String chipText = followGlyph(q.follow);
        if (q.follow == CueFollow::Wait) chipText << " " << juce::String(q.wait, q.wait < 10 && std::abs(q.wait - std::round(q.wait)) > 1e-6 ? 1 : 0) << "s";
        g.drawText(chipText, chip_, juce::Justification::centred);

        r.removeFromRight(8);
        auto times = r.removeFromRight(92);
        g.setColour(t.textDim);
        g.setFont(t.mono(t.smallFontSize));
        g.drawText(span.start < 0 ? juce::String("no marker")
                                  : clockText(span.start) + (span.end >= 0 ? " - " + clockText(span.end) : juce::String(" ->")),
                   times, juce::Justification::centredRight);

        r.removeFromRight(6);
        g.setColour(span.start < 0 ? t.error : t.text);
        g.setFont(t.font(t.fontSize, current));
        juce::String title = owner_.titleOf(index_);
        if (queued) title << "  (next " << (owner_.state_.queuedWhen == "bar" ? "bar" : "at end") << ")";
        g.drawText(title, r, juce::Justification::centredLeft, true);
    }

    void mouseDown(const juce::MouseEvent& e) override {
        if (e.mods.isPopupMenu()) {
            owner_.showRowMenu(index_);
            return;
        }
        if (chip_.contains(e.getPosition()) && !owner_.locked()) {
            owner_.showFollowMenu(index_, this);
            return;
        }
        owner_.dragFrom_ = owner_.locked() ? -1 : index_;
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (owner_.dragFrom_ < 0 || e.getDistanceFromDragStart() < 4) return;
        const int to = juce::jlimit(0, static_cast<int>(owner_.rows_.size()) - 1,
                                    index_ + static_cast<int>(std::floor(static_cast<double>(e.getDistanceFromDragStartY() + kRowHeight / 2) / kRowHeight)));
        if (to != owner_.dragTarget_) {
            owner_.dragTarget_ = to;
            owner_.rowsHolder_.repaint();
        }
    }
    void mouseUp(const juce::MouseEvent& e) override {
        const int from = owner_.dragFrom_;
        const int to = owner_.dragTarget_;
        owner_.dragFrom_ = -1;
        owner_.dragTarget_ = -1;
        if (from >= 0 && to >= 0 && to != from && e.getDistanceFromDragStart() >= 4) owner_.moveRow(from, to);
        owner_.rowsHolder_.repaint();
    }
    void mouseDoubleClick(const juce::MouseEvent& e) override {
        if (chip_.contains(e.getPosition())) return;
        const auto& cues = owner_.session_.cues();
        if (index_ < static_cast<int>(cues.size())) owner_.jump(cues[static_cast<size_t>(index_)].id, "now", true);
    }

private:
    CueListView& owner_;
    int index_;
    juce::Rectangle<int> chip_;
};

// ------------------------------------------------------------------ the view

CueListView::CueListView(Session& session, Mode mode) : session_(session), mode_(mode) {
    setWantsKeyboardFocus(true);
    goButton_.setTooltip("Go (Return): play the cue that is ready; while playing, go on to the next cue at the end of "
                         "this one (ends a loop, skips a stop); while waiting, play now");
    setRole(goButton_, "play");
    goButton_.setClickingTogglesState(false);
    goButton_.onClick = [this] { go(); };
    if (mode_ == Mode::Stage) goButton_.setButtonText({});
    lookAndFeelChanged();
    addAndMakeVisible(goButton_);

    stopButton_.setButtonText("Stop");
    stopButton_.setTooltip("Stop (during a wait, only cancels the wait)");
    stopButton_.onClick = [this] { session_.stop(); };
    addAndMakeVisible(stopButton_);

    cancelButton_.setTooltip("Forget the queued jump and stop the wait");
    cancelButton_.onClick = [this] { session_.cueCancel(); };
    addChildComponent(cancelButton_);

    if (mode_ == Mode::List) {
        addButton_.setTooltip("Add a cue that starts at a marker");
        addButton_.onClick = [this] { showAddMenu(); };
        addAndMakeVisible(addButton_);
        fromMarkersButton_.setTooltip("Replace the list with one cue per marker, in time order, each going on to the next");
        fromMarkersButton_.onClick = [this] { session_.cuesFromMarkers(); };
        addAndMakeVisible(fromMarkersButton_);
        viewport_.setViewedComponent(&rowsHolder_, false);
        viewport_.setScrollBarsShown(true, false);
        addAndMakeVisible(viewport_);
    }
    refresh(true);
    startTimerHz(20);
}

CueListView::~CueListView() { stopTimer(); }

void CueListView::lookAndFeelChanged() {
    // GO is the biggest, greenest thing in the view.
    const auto& t = Theme::current();
    goButton_.setColour(juce::TextButton::buttonColourId, t.automation.withAlpha(0.85f));
    goButton_.setColour(juce::TextButton::textColourOffId, t.textOnAccent);
    repaint();
}

void CueListView::go() {
    std::string error;
    if (!session_.cueGo(error)) {
        lastError_ = error;
        repaint();
    } else {
        lastError_.clear();
    }
}

bool CueListView::keyPressed(const juce::KeyPress& key) {
    if (key == juce::KeyPress::returnKey) {
        go();
        return true;
    }
    if (key == juce::KeyPress::escapeKey) {
        session_.cueCancel();
        return true;
    }
    return false;
}

juce::String CueListView::titleOf(int index) const {
    const auto& cues = session_.cues();
    if (index < 0 || index >= static_cast<int>(cues.size())) return {};
    const CueInfo& q = cues[static_cast<size_t>(index)];
    if (!q.name.empty()) return juce::String(q.name);
    for (const auto& m : session_.markers())
        if (m.id == q.marker) return juce::String(m.name);
    return "(marker removed)";
}

juce::String CueListView::followText(int index) const {
    const auto& cues = session_.cues();
    if (index < 0 || index >= static_cast<int>(cues.size())) return {};
    const CueInfo& q = cues[static_cast<size_t>(index)];
    switch (q.follow) {
        case CueFollow::Stop: return "then stop";
        case CueFollow::Wait: return "then wait " + juce::String(q.wait, 1) + " s";
        case CueFollow::Loop: return "loops until Go";
        case CueFollow::Next: break;
    }
    return "then on";
}

void CueListView::timerCallback() { refresh(false); }

void CueListView::refresh(bool force) {
    if (force || session_.cuesGeneration() != cuesGen_ || session_.markersGeneration() != markersGen_ ||
        locked() != lockedShown_) {
        cuesGen_ = session_.cuesGeneration();
        markersGen_ = session_.markersGeneration();
        lockedShown_ = locked();
        spans_ = session_.cueSpans();
        rebuildRows();
    }
    const CueState s = session_.cueState();
    const bool changed = s.current != state_.current || s.queued != state_.queued || s.playing != state_.playing ||
                         std::abs(s.waitLeft - state_.waitLeft) > 0.05 ||
                         std::abs(s.positionSeconds - state_.positionSeconds) > 0.05;
    if (!changed && !force) return;
    const bool rowsChanged = s.current != state_.current || s.queued != state_.queued || s.playing != state_.playing;
    state_ = s;
    cancelButton_.setVisible(!s.queued.empty() || s.waitLeft >= 0);
    stopButton_.setButtonText(s.waitLeft >= 0 && !s.playing ? "Hold" : "Stop");
    resized();
    repaint(nowArea_);
    if (mode_ == Mode::Stage) repaint();
    if (rowsChanged || state_.playing) rowsHolder_.repaint();
}

void CueListView::rebuildRows() {
    if (mode_ != Mode::List) return;
    rows_.clear();
    const int n = static_cast<int>(session_.cues().size());
    for (int i = 0; i < n; ++i) {
        rows_.push_back(std::make_unique<Row>(*this, i));
        rowsHolder_.addAndMakeVisible(*rows_.back());
    }
    addButton_.setEnabled(!locked());
    fromMarkersButton_.setEnabled(!locked() && !session_.markers().empty());
    resized();
    repaint();
}

void CueListView::resized() {
    auto r = getLocalBounds();
    const auto& t = Theme::current();
    if (mode_ == Mode::Stage) {
        auto bottom = r.removeFromBottom(juce::jmax(70, getHeight() / 6)).reduced(16, 10);
        stopButton_.setBounds(bottom.removeFromRight(juce::jmin(160, bottom.getWidth() / 4)));
        bottom.removeFromRight(12);
        if (cancelButton_.isVisible()) {
            cancelButton_.setBounds(bottom.removeFromRight(juce::jmin(160, bottom.getWidth() / 4)));
            bottom.removeFromRight(12);
        }
        goButton_.setBounds(bottom);
        nowArea_ = r;
        return;
    }
    auto bar = r.removeFromTop(44).reduced(6);
    goButton_.setBounds(bar.removeFromLeft(88));
    bar.removeFromLeft(6);
    stopButton_.setBounds(bar.removeFromLeft(56));
    bar.removeFromLeft(6);
    if (cancelButton_.isVisible()) cancelButton_.setBounds(bar.removeFromLeft(64));
    fromMarkersButton_.setBounds(bar.removeFromRight(100));
    bar.removeFromRight(6);
    addButton_.setBounds(bar.removeFromRight(60));
    nowArea_ = r.removeFromTop(juce::roundToInt(t.titleFontSize * 2.0f + t.fontSize * 2.6f + 22));
    viewport_.setBounds(r);
    const int w = viewport_.getMaximumVisibleWidth();
    rowsHolder_.setSize(w, juce::jmax(static_cast<int>(rows_.size()) * kRowHeight, viewport_.getHeight()));
    for (size_t i = 0; i < rows_.size(); ++i) {
        int y = static_cast<int>(i) * kRowHeight;
        // While dragging, rows make room where the dragged one would land.
        if (dragFrom_ >= 0 && dragTarget_ >= 0 && static_cast<int>(i) != dragFrom_) {
            const int k = static_cast<int>(i);
            if (dragFrom_ < dragTarget_ && k > dragFrom_ && k <= dragTarget_) y -= kRowHeight;
            if (dragFrom_ > dragTarget_ && k < dragFrom_ && k >= dragTarget_) y += kRowHeight;
        } else if (dragFrom_ >= 0 && dragTarget_ >= 0) {
            y = dragTarget_ * kRowHeight;
        }
        rows_[i]->setBounds(0, y, w, kRowHeight);
    }
}

void CueListView::paintNow(juce::Graphics& g, juce::Rectangle<int> area) {
    const auto& t = Theme::current();
    g.setColour(t.header);
    g.fillRect(area);
    g.setColour(t.border);
    g.drawHorizontalLine(area.getBottom() - 1, static_cast<float>(area.getX()), static_cast<float>(area.getRight()));
    auto r = area.reduced(10, 8);
    const auto& cues = session_.cues();
    int cur = -1;
    for (size_t i = 0; i < cues.size(); ++i)
        if (cues[i].id == state_.current) cur = static_cast<int>(i);

    auto line1 = r.removeFromTop(juce::roundToInt(t.titleFontSize * 2.0f));
    if (cues.empty()) {
        g.setColour(t.textDim);
        g.setFont(t.font(t.fontSize));
        g.drawFittedText(session_.markers().empty() ? "No cues yet. Add markers on the timeline, then press From markers."
                                                    : "No cues yet. Press From markers for one cue per marker, or + Cue.",
                         area.reduced(10, 8), juce::Justification::centredLeft, 3);
        return;
    }
    // Now: the cue's title and the time left in it.
    const bool waiting = state_.waitLeft >= 0 && !state_.playing;
    juce::String left;
    if (waiting)
        left = "in " + juce::String(state_.waitLeft, 1) + " s";
    else if (cur >= 0 && state_.endSeconds >= 0)
        left = "-" + clockText(juce::jmax(0.0, state_.endSeconds - state_.positionSeconds));
    g.setFont(t.mono(t.titleFontSize * 1.6f, true));
    g.setColour(waiting ? t.warning : t.text);
    const int leftW = juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(), left) + 8;
    g.drawText(left, line1.removeFromRight(leftW), juce::Justification::centredRight);
    g.setFont(t.font(t.titleFontSize * 1.6f, true));
    g.setColour(cur < 0 ? t.textDim : (state_.playing ? t.automation : t.accent));
    juce::String nowText = cur < 0 ? juce::String("Ready") : (waiting ? "Next: " : "") + titleOf(cur);
    if (cur < 0 && !state_.playing) nowText = "Ready: " + titleOf(0);
    g.drawText(nowText, line1, juce::Justification::centredLeft, true);

    // Progress through the cue.
    auto bar = r.removeFromTop(6);
    g.setColour(t.control);
    g.fillRoundedRectangle(bar.toFloat(), 3.0f);
    if (cur >= 0 && state_.endSeconds > state_.startSeconds && state_.startSeconds >= 0) {
        const double f = (state_.positionSeconds - state_.startSeconds) / (state_.endSeconds - state_.startSeconds);
        g.setColour(state_.playing ? t.automation : t.accent);
        g.fillRoundedRectangle(bar.withWidth(juce::roundToInt(bar.getWidth() * juce::jlimit(0.0, 1.0, f))).toFloat(), 3.0f);
    }
    r.removeFromTop(4);

    // Then: what this cue does at its end, and what comes after.
    g.setFont(t.font(t.fontSize));
    g.setColour(t.textDim);
    juce::String then;
    if (!state_.queued.empty()) {
        int q = -1;
        for (size_t i = 0; i < cues.size(); ++i)
            if (cues[i].id == state_.queued) q = static_cast<int>(i);
        then = "Next: " + titleOf(q) + (state_.queuedWhen == "bar" ? "  at the next bar" : "  at the end of this cue");
        g.setColour(t.warning);
    } else if (cur >= 0 && !waiting) {
        then = followText(cur);
        if (cues[static_cast<size_t>(cur)].follow != CueFollow::Loop)
            then << (cur + 1 < static_cast<int>(cues.size()) ? ": " + titleOf(cur + 1) : juce::String(": end of the list"));
    }
    if (!lastError_.isEmpty()) {
        then = lastError_;
        g.setColour(t.warning);
    }
    g.drawText(then, r.removeFromTop(juce::roundToInt(t.fontSize * 1.6f)), juce::Justification::centredLeft, true);
}

void CueListView::paintStage(juce::Graphics& g) {
    const auto& t = Theme::current();
    g.fillAll(t.window);
    auto r = nowArea_.reduced(24, 16);
    const auto& cues = session_.cues();
    int cur = -1;
    for (size_t i = 0; i < cues.size(); ++i)
        if (cues[i].id == state_.current) cur = static_cast<int>(i);
    const bool waiting = state_.waitLeft >= 0 && !state_.playing;
    const float big = juce::jlimit(28.0f, 140.0f, r.getHeight() / 5.0f);

    // The cue now (or the one standing ready).
    g.setColour(t.textDim);
    g.setFont(t.font(big * 0.28f, true));
    g.drawText(waiting ? "NEXT IN" : (state_.playing ? "NOW" : "READY"), r.removeFromTop(juce::roundToInt(big * 0.4f)),
               juce::Justification::centredLeft);
    auto titleRow = r.removeFromTop(juce::roundToInt(big * 1.2f));
    juce::String left = waiting ? juce::String(state_.waitLeft, 1)
                                : (cur >= 0 && state_.endSeconds >= 0
                                       ? "-" + clockText(juce::jmax(0.0, state_.endSeconds - state_.positionSeconds))
                                       : juce::String());
    g.setFont(t.mono(big, true));
    g.setColour(waiting ? t.warning : t.text);
    const int leftW = juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(), left) + 16;
    g.drawText(left, titleRow.removeFromRight(leftW), juce::Justification::centredRight);
    g.setFont(t.font(big, true));
    g.setColour(cues.empty() ? t.textDim : (state_.playing ? t.automation : t.accent));
    const juce::String nowTitle = cues.empty()       ? juce::String("No cues")
                                  : cur >= 0         ? titleOf(cur)
                                                     : titleOf(0);
    g.drawFittedText(nowTitle, titleRow, juce::Justification::centredLeft, 1, 0.6f);

    auto bar = r.removeFromTop(juce::roundToInt(big * 0.18f));
    g.setColour(t.control);
    g.fillRoundedRectangle(bar.toFloat(), bar.getHeight() / 2.0f);
    if (cur >= 0 && state_.endSeconds > state_.startSeconds && state_.startSeconds >= 0) {
        const double f = (state_.positionSeconds - state_.startSeconds) / (state_.endSeconds - state_.startSeconds);
        g.setColour(state_.playing ? t.automation : t.accent);
        g.fillRoundedRectangle(bar.withWidth(juce::roundToInt(bar.getWidth() * juce::jlimit(0.0, 1.0, f))).toFloat(),
                               bar.getHeight() / 2.0f);
    }
    r.removeFromTop(juce::roundToInt(big * 0.3f));

    // What happens next.
    if (cur >= 0 && !cues.empty()) {
        g.setFont(t.font(big * 0.38f, true));
        g.setColour(t.textDim);
        juce::String then = followText(cur).toUpperCase();
        if (!state_.queued.empty()) {
            int q = -1;
            for (size_t i = 0; i < cues.size(); ++i)
                if (cues[i].id == state_.queued) q = static_cast<int>(i);
            then = (state_.queuedWhen == "bar" ? "NEXT BAR: " : "AT END: ") + titleOf(q);
            g.setColour(t.warning);
        } else if (cues[static_cast<size_t>(cur)].follow != CueFollow::Loop) {
            then << "  " << (cur + 1 < static_cast<int>(cues.size()) ? titleOf(cur + 1) : juce::String("END"));
        } else {
            g.setColour(t.automation);
        }
        g.drawFittedText(then, r.removeFromTop(juce::roundToInt(big * 0.6f)), juce::Justification::centredLeft, 1, 0.6f);
    }
    if (session_.showSafe()) {
        g.setColour(t.show);
        g.setFont(t.font(big * 0.22f, true));
        g.drawText("SHOW-SAFE", r.removeFromBottom(juce::roundToInt(big * 0.35f)), juce::Justification::bottomLeft);
    }
}

void CueListView::paintOverChildren(juce::Graphics& g) {
    // The stage's GO is too big for a button font: draw its label here.
    if (mode_ != Mode::Stage) return;
    const auto& t = Theme::current();
    const auto b = goButton_.getBounds();
    g.setColour(t.textOnAccent);
    g.setFont(t.font(juce::jlimit(18.0f, 72.0f, b.getHeight() * 0.55f), true));
    g.drawText("GO", b, juce::Justification::centred);
}

void CueListView::paint(juce::Graphics& g) {
    const auto& t = Theme::current();
    if (mode_ == Mode::Stage) {
        paintStage(g);
        return;
    }
    g.fillAll(t.panel);
    g.setColour(t.header);
    g.fillRect(getLocalBounds().removeFromTop(44));
    paintNow(g, nowArea_);
}

void CueListView::jump(const std::string& id, const char* when, bool play) {
    std::string error;
    if (!session_.cueJump(id, when, play, error)) lastError_ = error;
    else lastError_.clear();
    repaint();
}

void CueListView::setFollow(int index, CueFollow follow, double wait) {
    const auto& cues = session_.cues();
    if (index < 0 || index >= static_cast<int>(cues.size()) || locked()) return;
    CueInfo q = cues[static_cast<size_t>(index)];
    q.follow = follow;
    if (follow == CueFollow::Wait) q.wait = wait;
    std::string error;
    session_.updateCue(q, error);
}

void CueListView::moveRow(int from, int to) {
    const auto& cues = session_.cues();
    if (locked() || from < 0 || from >= static_cast<int>(cues.size())) return;
    session_.moveCue(cues[static_cast<size_t>(from)].id, to);
}

void CueListView::showAddMenu() {
    if (locked()) return;
    juce::PopupMenu menu;
    const auto markers = session_.markers();
    if (markers.empty()) menu.addItem(-1, "No markers yet: add some on the timeline", false);
    for (size_t i = 0; i < markers.size(); ++i)
        menu.addItem(static_cast<int>(i) + 1, markers[i].name + "  (" + clockText(markers[i].seconds).toStdString() + ")");
    juce::Component::SafePointer<CueListView> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&addButton_), [safe, markers](int r) {
        if (!safe || r <= 0 || r > static_cast<int>(markers.size())) return;
        CueInfo q;
        q.marker = markers[static_cast<size_t>(r - 1)].id;
        std::string error;
        safe->session_.addCue(q, -1, error);
    });
}

void CueListView::showFollowMenu(int index, juce::Component* target) {
    const auto& cues = session_.cues();
    if (index < 0 || index >= static_cast<int>(cues.size())) return;
    const CueInfo q = cues[static_cast<size_t>(index)];
    juce::PopupMenu menu;
    menu.addSectionHeader("At the end of " + titleOf(index));
    menu.addItem(1, "Next: play the next cue", true, q.follow == CueFollow::Next);
    menu.addItem(2, "Stop: wait for Go", true, q.follow == CueFollow::Stop);
    juce::PopupMenu waits;
    const double choices[] = {1, 2, 4, 8, 15, 30};
    for (int i = 0; i < 6; ++i)
        waits.addItem(10 + i, juce::String(choices[i], 0) + " seconds", true,
                      q.follow == CueFollow::Wait && std::abs(q.wait - choices[i]) < 1e-6);
    waits.addItem(20, "Other...");
    menu.addSubMenu("Wait, then play the next cue", waits, true, nullptr, q.follow == CueFollow::Wait);
    menu.addItem(3, "Loop: repeat until Go", true, q.follow == CueFollow::Loop);
    juce::Component::SafePointer<CueListView> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target), [safe, index, q, choices](int r) {
        if (!safe || r == 0) return;
        if (r == 1) safe->setFollow(index, CueFollow::Next, 0);
        if (r == 2) safe->setFollow(index, CueFollow::Stop, 0);
        if (r == 3) safe->setFollow(index, CueFollow::Loop, 0);
        if (r >= 10 && r < 16) safe->setFollow(index, CueFollow::Wait, choices[r - 10]);
        if (r == 20) {
            auto* w = new juce::AlertWindow("Wait", "Seconds to wait before the next cue plays", juce::MessageBoxIconType::NoIcon);
            w->addTextEditor("s", juce::String(q.wait > 0 ? q.wait : 5.0));
            w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
            w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
            w->enterModalState(true, juce::ModalCallbackFunction::create([safe, index, w](int ok) {
                                   if (safe && ok)
                                       safe->setFollow(index, CueFollow::Wait,
                                                       juce::jlimit(0.0, 3600.0, w->getTextEditorContents("s").getDoubleValue()));
                               }),
                               true);
        }
    });
}

void CueListView::showRowMenu(int index) {
    const auto& cues = session_.cues();
    if (index < 0 || index >= static_cast<int>(cues.size())) return;
    const CueInfo q = cues[static_cast<size_t>(index)];
    const bool lock = locked();
    juce::PopupMenu menu;
    menu.addSectionHeader(titleOf(index));
    menu.addItem(1, "Jump here now and play");
    menu.addItem(2, "Jump here at the next bar");
    menu.addItem(3, "Jump here at the end of this cue");
    menu.addItem(4, "Stand ready here (Go plays it)");
    menu.addSeparator();
    menu.addItem(5, "Rename...", !lock);
    juce::PopupMenu ends;
    ends.addItem(100, "The next marker", !lock, q.endMarker.empty());
    const auto markers = session_.markers();
    for (size_t i = 0; i < markers.size(); ++i)
        ends.addItem(101 + static_cast<int>(i), markers[i].name, !lock && markers[i].id != q.marker,
                     markers[i].id == q.endMarker);
    menu.addSubMenu("Ends at", ends, !lock);
    menu.addItem(6, "Remove cue", !lock);
    juce::Component::SafePointer<CueListView> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withMousePosition(), [safe, q, markers](int r) {
        if (!safe || r == 0) return;
        auto& s = safe->session_;
        std::string error;
        switch (r) {
            case 1: safe->jump(q.id, "now", true); return;
            case 2: safe->jump(q.id, "bar", true); return;
            case 3: safe->jump(q.id, "end", true); return;
            case 4: safe->jump(q.id, "now", false); return;
            case 6: s.removeCue(q.id); return;
            case 5: {
                auto* w = new juce::AlertWindow("Rename cue", "Leave empty to use the marker's name", juce::MessageBoxIconType::NoIcon);
                w->addTextEditor("n", juce::String(q.name));
                w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
                w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
                w->enterModalState(true, juce::ModalCallbackFunction::create([safe, q, w](int ok) {
                                       if (!safe || !ok) return;
                                       CueInfo c = q;
                                       c.name = w->getTextEditorContents("n").trim().toStdString();
                                       std::string e;
                                       safe->session_.updateCue(c, e);
                                   }),
                                   true);
                return;
            }
            default: break;
        }
        if (r >= 100) {
            CueInfo c = q;
            c.endMarker = r == 100 ? std::string() : markers[static_cast<size_t>(r - 101)].id;
            s.updateCue(c, error);
        }
    });
}

}  // namespace signalbox::app
