// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "CueListView.h"

#include <cmath>

#include "Theme.h"

namespace signalbox::app {

namespace {

constexpr int kRowHeight = 56;  // name on the first line, "Then:" and its drop-down on the second

juce::String clockText(double seconds) {
    if (seconds < 0) return "--:--";
    const int total = static_cast<int>(std::floor(seconds));
    return juce::String(total / 60) + ":" + juce::String(total % 60).paddedLeft('0', 2);
}

// The follow action as its drop-down shows it.
juce::String followLabel(const CueInfo& q) {
    switch (q.follow) {
        case CueFollow::Stop: return "STOP";
        case CueFollow::Wait:
            return "WAIT " + juce::String(q.wait, q.wait < 10 && std::abs(q.wait - std::round(q.wait)) > 1e-6 ? 1 : 0) + " s";
        case CueFollow::Loop:
            return q.loopFrom > 0 ? "LOOP BARS " + juce::String(q.loopFrom) + (q.loopTo != q.loopFrom ? "-" + juce::String(q.loopTo) : juce::String())
                                  : juce::String("LOOP THE CUE");
        case CueFollow::Next: break;
    }
    return "PLAY NEXT";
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
        auto top = r.removeFromTop(30);
        auto second = r.reduced(0, 3);
        g.setColour(t.textDim);
        g.setFont(t.mono(t.smallFontSize));
        g.drawText(juce::String(index_ + 1) + ".", top.removeFromLeft(26), juce::Justification::centredLeft);

        top.removeFromRight(2);
        auto times = top.removeFromRight(92);
        g.drawText(q.skip ? juce::String("skipped")
                   : span.start < 0 ? juce::String("no marker")
                                    : clockText(span.start) + (span.end >= 0 ? " - " + clockText(span.end) : juce::String(" ->")),
                   times, juce::Justification::centredRight);
        top.removeFromRight(6);
        g.setColour(q.skip ? t.textDim : span.start < 0 ? t.error : t.text);
        g.setFont(t.font(t.fontSize, true));
        juce::String title = owner_.titleOf(index_);
        if (queued) title << "  (next " << (owner_.state_.queuedWhen == "bar" ? "bar" : "at end") << ")";
        g.drawText(title, top, juce::Justification::centredLeft, true);

        // Second line: "Then:" and a drop-down with the follow action.
        second.removeFromLeft(26);
        g.setColour(t.textDim);
        g.setFont(t.font(t.smallFontSize));
        g.drawText("Then:", second.removeFromLeft(40), juce::Justification::centredLeft);
        const juce::Colour chipColour = q.follow == CueFollow::Loop   ? t.automation
                                        : q.follow == CueFollow::Stop ? t.record
                                        : q.follow == CueFollow::Wait ? t.warning
                                                                      : t.textDim;
        chip_ = second.removeFromLeft(juce::jmin(150, second.getWidth()));
        g.setColour(chipColour.withAlpha(0.14f));
        g.fillRoundedRectangle(chip_.toFloat(), t.radius);
        g.setColour(chipColour);
        g.drawRoundedRectangle(chip_.toFloat().reduced(0.5f), t.radius, 1.0f);
        auto inside = chip_.reduced(8, 0);
        auto arrow = inside.removeFromRight(10).toFloat().withSizeKeepingCentre(8.0f, 5.0f);
        juce::Path p;
        p.addTriangle(arrow.getX(), arrow.getY(), arrow.getRight(), arrow.getY(), arrow.getCentreX(), arrow.getBottom());
        g.fillPath(p);
        g.setFont(t.font(t.smallFontSize, true));
        g.drawText(followLabel(q), inside, juce::Justification::centredLeft, true);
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
        else if (e.getDistanceFromDragStart() < 4 && !e.mods.isPopupMenu() && !chip_.contains(e.getPosition()))
            owner_.select(index_);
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
        addButton_.setTooltip("Add a cue (a marker) at the playhead, or play a section again");
        addButton_.onClick = [this] { showAddMenu(); };
        addAndMakeVisible(addButton_);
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

int CueListView::indexOf(const std::string& id) const {
    const auto& cues = session_.cues();
    for (size_t i = 0; i < cues.size(); ++i)
        if (cues[i].id == id) return static_cast<int>(i);
    return -1;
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
        case CueFollow::Loop:
            return q.loopFrom > 0 ? "loops bars " + juce::String(q.loopFrom) + "-" + juce::String(q.loopTo) + " until Go"
                                  : juce::String("loops until Go");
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
        g.drawFittedText("No cues yet",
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
    const float big = juce::jlimit(32.0f, 160.0f, r.getHeight() / 3.8f);

    // The cue now (or the one standing ready).
    g.setColour(t.textDim);
    g.setFont(t.font(big * 0.3f, true));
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
    q.loopFrom = q.loopTo = 0;  // "Loop the cue" loops it whole
    std::string error;
    session_.updateCue(q, error);
}

void CueListView::setLoopBars(int index, int from, int to) {
    const auto& cues = session_.cues();
    if (index < 0 || index >= static_cast<int>(cues.size()) || locked()) return;
    CueInfo q = cues[static_cast<size_t>(index)];
    q.follow = CueFollow::Loop;
    q.loopFrom = from;
    q.loopTo = to;
    std::string error;
    if (!session_.updateCue(q, error)) lastError_ = error;
}

void CueListView::moveRow(int from, int to) {
    const auto& cues = session_.cues();
    if (locked() || from < 0 || from >= static_cast<int>(cues.size())) return;
    session_.moveCue(cues[static_cast<size_t>(from)].id, to);
}

void CueListView::select(int index) {
    // A click makes the cue the next to play. Stopped, the playhead goes to
    // its marker and Go plays it; playing, it is queued for the end of the
    // cue playing (a double-click jumps now).
    const auto& cues = session_.cues();
    if (index < 0 || index >= static_cast<int>(cues.size())) return;
    const std::string id = cues[static_cast<size_t>(index)].id;
    if (session_.cueState().playing)
        jump(id, "end", true);
    else
        jump(id, "now", false);
}

void CueListView::showAddMenu() {
    if (locked()) return;
    juce::PopupMenu menu;
    const double at = session_.cueState().positionSeconds;
    menu.addItem(1, "New cue at the playhead (" + clockText(at).toStdString() + ")");
    const auto markers = session_.markers();
    juce::PopupMenu again;
    for (size_t i = 0; i < markers.size(); ++i)
        again.addItem(100 + static_cast<int>(i), markers[i].name + "  (" + clockText(markers[i].seconds).toStdString() + ")");
    menu.addSubMenu("Play a section again", again, !markers.empty());
    menu.addSeparator();
    menu.addItem(2, "Put the list in timeline order", markers.size() > 1);
    juce::Component::SafePointer<CueListView> safe(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&addButton_), [safe, markers, at](int r) {
        if (!safe || r <= 0) return;
        if (r == 1) {
            safe->session_.addMarker(at, {}, -1);  // its cue joins the list in time order
            return;
        }
        if (r == 2) {
            safe->session_.cuesFromMarkers();
            return;
        }
        if (r < 100 || r >= 100 + static_cast<int>(markers.size())) return;
        CueInfo q;
        q.marker = markers[static_cast<size_t>(r - 100)].id;
        std::string error;
        safe->session_.addCue(q, -1, error);
    });
}

void CueListView::showFollowMenu(int index, juce::Component* target) {
    const auto& cues = session_.cues();
    if (index < 0 || index >= static_cast<int>(cues.size())) return;
    const CueInfo q = cues[static_cast<size_t>(index)];
    juce::PopupMenu menu;
    menu.addSectionHeader("Then, at the end of " + titleOf(index));
    menu.addItem(1, "Play next", true, q.follow == CueFollow::Next);
    menu.addItem(2, "Stop", true, q.follow == CueFollow::Stop);
    juce::PopupMenu waits;
    const double choices[] = {1, 2, 4, 8, 15, 30};
    for (int i = 0; i < 6; ++i)
        waits.addItem(10 + i, juce::String(choices[i], 0) + " seconds", true,
                      q.follow == CueFollow::Wait && std::abs(q.wait - choices[i]) < 1e-6);
    waits.addItem(20, "Other...");
    menu.addSubMenu("Wait, then play next", waits, true, nullptr, q.follow == CueFollow::Wait);
    menu.addItem(3, "Loop the cue (until Go)", true, q.follow == CueFollow::Loop && q.loopFrom == 0);
    menu.addItem(4, "Loop bars... (until Go)", true, q.follow == CueFollow::Loop && q.loopFrom > 0);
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
        if (r == 4) {
            // Bars counted from 1, the bar the cue's marker is in.
            auto* w = new juce::AlertWindow("Loop bars", "Bars of this cue to repeat until Go (bar 1 is where it starts)",
                                            juce::MessageBoxIconType::NoIcon);
            // By default the last bar of the cue: a vamp on its ending.
            const int bars = juce::jmax(1, safe->session_.cueBars(q.id));
            w->addTextEditor("from", juce::String(q.loopFrom > 0 ? q.loopFrom : bars), "From bar");
            w->addTextEditor("to", juce::String(q.loopTo > 0 ? q.loopTo : bars), "To bar");
            w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
            w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
            w->enterModalState(true, juce::ModalCallbackFunction::create([safe, index, w](int ok) {
                                   if (!safe || !ok) return;
                                   const int from = juce::jlimit(1, 9999, w->getTextEditorContents("from").getIntValue());
                                   const int to = juce::jlimit(from, 9999, w->getTextEditorContents("to").getIntValue());
                                   safe->setLoopBars(index, from, to);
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
    menu.addItem(7, "Skip", !lock, q.skip);
    menu.addItem(5, "Rename...", !lock);
    juce::PopupMenu ends;
    ends.addItem(100, "The next marker", !lock, q.endMarker.empty());
    const auto markers = session_.markers();
    for (size_t i = 0; i < markers.size(); ++i)
        ends.addItem(101 + static_cast<int>(i), markers[i].name, !lock && markers[i].id != q.marker,
                     markers[i].id == q.endMarker);
    menu.addSubMenu("Ends at", ends, !lock);
    // A marker's only cue is the marker itself, so removing it removes both.
    int sameMarker = 0;
    for (const auto& c : cues) sameMarker += c.marker == q.marker ? 1 : 0;
    menu.addItem(6, sameMarker > 1 ? "Remove this repeat" : "Remove (the marker too)", !lock);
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
            case 7: {
                CueInfo c = q;
                c.skip = !c.skip;
                s.updateCue(c, error);
                return;
            }
            case 5: {
                // Renames the marker, so the timeline and every cue of it agree.
                auto* w = new juce::AlertWindow("Rename", {}, juce::MessageBoxIconType::NoIcon);
                w->addTextEditor("n", safe->titleOf(safe->indexOf(q.id)));
                w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
                w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
                w->enterModalState(true, juce::ModalCallbackFunction::create([safe, q, w](int ok) {
                                       if (!safe || !ok) return;
                                       const auto name = w->getTextEditorContents("n").trim().toStdString();
                                       if (name.empty()) return;
                                       std::string e;
                                       for (auto m : safe->session_.markers())
                                           if (m.id == q.marker) {
                                               m.name = name;
                                               safe->session_.updateMarker(m, e);
                                           }
                                       if (!q.name.empty()) {
                                           CueInfo c = q;
                                           c.name.clear();
                                           safe->session_.updateCue(c, e);
                                       }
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
