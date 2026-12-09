// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ClockMapEditor.h"
#include "Theme.h"

#include <cmath>

namespace signalbox::app {

namespace {
constexpr int kRow = 26;
const int kDenominators[] = {1, 2, 4, 8, 16};

std::unique_ptr<juce::Label> numberField(const juce::String& text, std::function<void(double)> onSet) {
    auto l = std::make_unique<juce::Label>();
    l->setText(text, juce::dontSendNotification);
    l->setEditable(true);
    l->setColour(juce::Label::outlineColourId, Theme::current().border);
    l->setJustificationType(juce::Justification::centred);
    auto* raw = l.get();
    l->onTextChange = [raw, onSet = std::move(onSet)] { onSet(raw->getText().getDoubleValue()); };
    return l;
}
}  // namespace

ClockMapEditor::ClockMapEditor(Session& session, std::string clockId) : session_(session), clock_(std::move(clockId)) {
    tempoTitle_.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    meterTitle_.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    tempoTitle_.setText("Tempo  (bar, beat, BPM; ramp glides to the next point)", juce::dontSendNotification);
    meterTitle_.setText("Meter  (from the start of a bar)", juce::dontSendNotification);
    note_.setFont(juce::FontOptions(12.0f));
    note_.setColour(juce::Label::textColourId, Theme::current().textDim);
    addAndMakeVisible(tempoTitle_);
    addAndMakeVisible(meterTitle_);
    addAndMakeVisible(note_);
    addAndMakeVisible(addTempo_);
    addAndMakeVisible(addMeter_);
    addTempo_.onClick = [this] {
        auto t = map_->tempos();
        // Four bars after the last change, at the same tempo.
        const int bar = map_->barAt(t.back().quarter) + 4;
        t.push_back({map_->barQuarter(bar), map_->bpmAt(t.back().quarter), false});
        commitTempos(t);
    };
    addMeter_.onClick = [this] {
        auto m = map_->meters();
        m.push_back({m.back().bar + 4, {3, 4}});
        commitMeters(m);
    };
    rebuild();
}

double ClockMapEditor::quarterOf(int bar, double beat) const {
    const double start = map_->barQuarter(std::max(0, bar - 1));
    return start + std::max(0.0, beat - 1.0) * map_->meterAt(start).quartersPerMeterBeat();
}

void ClockMapEditor::commitTempos(std::vector<TempoPoint> points) {
    session_.setTempoMap(clock_, std::move(points));
    rebuildSoon();
}

void ClockMapEditor::commitMeters(std::vector<MeterPoint> points) {
    // Tempo points sit at quarters; keep them on the same bar and beat when
    // the bars before them change length.
    const auto oldMap = map_;
    std::vector<std::pair<int, double>> where;
    for (const auto& t : oldMap->tempos()) {
        const int bar = oldMap->barAt(t.quarter);
        const double start = oldMap->barQuarter(bar);
        where.push_back({bar, (t.quarter - start) / oldMap->meterAt(start).quartersPerMeterBeat()});
    }
    session_.beginEdit("Meter changes");
    session_.setMeterMap(clock_, std::move(points));
    map_ = session_.clockMap(clock_);
    auto tempos = oldMap->tempos();
    for (size_t i = 0; i < tempos.size(); ++i) tempos[i].quarter = quarterOf(where[i].first + 1, where[i].second + 1.0);
    if (tempos != oldMap->tempos()) session_.setTempoMap(clock_, tempos);
    session_.endEdit();
    rebuildSoon();
}

void ClockMapEditor::rebuildSoon() {
    juce::Component::SafePointer<ClockMapEditor> safe(this);
    juce::MessageManager::callAsync([safe] {
        if (safe) safe->rebuild();
    });
}

void ClockMapEditor::rebuild() {
    map_ = session_.clockMap(clock_);
    if (!map_) return;
    linked_ = false;
    for (const auto& c : session_.state().clocks)
        if (c.id == clock_) linked_ = !c.linkedTo.empty();
    note_.setText(linked_ ? "This clock is linked: it takes its tempo from the other clock. Editing tempo here unlinks it."
                          : "Click a number to type a new one.",
                  juce::dontSendNotification);
    rowParts_.clear();
    tempoRowY_.clear();
    meterRowY_.clear();

    const auto tempos = map_->tempos();
    for (size_t i = 0; i < tempos.size(); ++i) {
        const auto& t = tempos[i];
        const int bar = map_->barAt(t.quarter);
        const double start = map_->barQuarter(bar);
        const double beat = (t.quarter - start) / map_->meterAt(start).quartersPerMeterBeat() + 1.0;
        auto setPos = [this, i](int newBar, double newBeat) {
            auto pts = map_->tempos();
            pts[i].quarter = quarterOf(newBar, newBeat);
            commitTempos(pts);
        };
        if (i == 0) {
            auto l = std::make_unique<juce::Label>("", "start");
            addAndMakeVisible(*l);
            rowParts_.add(l.release());
            auto l2 = std::make_unique<juce::Label>("", "");
            addAndMakeVisible(*l2);
            rowParts_.add(l2.release());
        } else {
            auto b = numberField(juce::String(bar + 1), [setPos, beat](double v) { setPos(std::max(1, static_cast<int>(v)), beat); });
            addAndMakeVisible(*b);
            rowParts_.add(b.release());
            auto bt = numberField(juce::String(beat, std::abs(beat - std::floor(beat)) < 1e-9 ? 0 : 2),
                                  [setPos, bar](double v) { setPos(bar + 1, std::max(1.0, v)); });
            addAndMakeVisible(*bt);
            rowParts_.add(bt.release());
        }
        auto bpm = numberField(juce::String(t.bpm, 1), [this, i](double v) {
            if (v <= 0) return;
            auto pts = map_->tempos();
            pts[i].bpm = v;
            commitTempos(pts);
        });
        addAndMakeVisible(*bpm);
        rowParts_.add(bpm.release());
        auto ramp = std::make_unique<juce::ToggleButton>("ramp");
        ramp->setToggleState(t.ramp, juce::dontSendNotification);
        ramp->setEnabled(i + 1 < tempos.size());
        auto* rr = ramp.get();
        ramp->onClick = [this, i, rr] {
            auto pts = map_->tempos();
            pts[i].ramp = rr->getToggleState();
            commitTempos(pts);
        };
        addAndMakeVisible(*ramp);
        rowParts_.add(ramp.release());
        auto del = std::make_unique<juce::TextButton>(juce::String::fromUTF8("\xc3\x97"));
        del->setEnabled(i > 0);
        del->onClick = [this, i] {
            auto pts = map_->tempos();
            pts.erase(pts.begin() + static_cast<std::ptrdiff_t>(i));
            commitTempos(pts);
        };
        addAndMakeVisible(*del);
        rowParts_.add(del.release());
        tempoRowY_.push_back(0);
    }

    const auto meters = map_->meters();
    for (size_t i = 0; i < meters.size(); ++i) {
        const auto& m = meters[i];
        if (i == 0) {
            auto l = std::make_unique<juce::Label>("", "start");
            addAndMakeVisible(*l);
            rowParts_.add(l.release());
        } else {
            auto b = numberField(juce::String(m.bar + 1), [this, i](double v) {
                auto pts = map_->meters();
                pts[i].bar = std::max(1, static_cast<int>(v)) - 1;
                commitMeters(pts);
            });
            addAndMakeVisible(*b);
            rowParts_.add(b.release());
        }
        auto num = std::make_unique<juce::ComboBox>();
        for (int n = 1; n <= 16; ++n) num->addItem(juce::String(n), n);
        num->setSelectedId(m.meter.numerator, juce::dontSendNotification);
        auto den = std::make_unique<juce::ComboBox>();
        for (int d : kDenominators) den->addItem(juce::String(d), d);
        den->setSelectedId(m.meter.denominator, juce::dontSendNotification);
        auto* nr = num.get();
        auto* dr = den.get();
        auto apply = [this, i, nr, dr] {
            auto pts = map_->meters();
            pts[i].meter = {nr->getSelectedId(), dr->getSelectedId()};
            commitMeters(pts);
        };
        num->onChange = apply;
        den->onChange = apply;
        addAndMakeVisible(*num);
        rowParts_.add(num.release());
        addAndMakeVisible(*den);
        rowParts_.add(den.release());
        auto del = std::make_unique<juce::TextButton>(juce::String::fromUTF8("\xc3\x97"));
        del->setEnabled(i > 0);
        del->onClick = [this, i] {
            auto pts = map_->meters();
            pts.erase(pts.begin() + static_cast<std::ptrdiff_t>(i));
            commitMeters(pts);
        };
        addAndMakeVisible(*del);
        rowParts_.add(del.release());
        meterRowY_.push_back(0);
    }
    const int h = 24 + kRow * static_cast<int>(tempos.size()) + 34 + 24 + kRow * static_cast<int>(meters.size()) + 34 + 24;
    setSize(420, h);
    resized();
    repaint();
}

void ClockMapEditor::resized() {
    auto r = getLocalBounds().reduced(8, 4);
    tempoTitle_.setBounds(r.removeFromTop(22));
    int part = 0;
    for (size_t i = 0; i < tempoRowY_.size(); ++i) {
        auto row = r.removeFromTop(kRow).reduced(0, 2);
        rowParts_[part++]->setBounds(row.removeFromLeft(60));
        row.removeFromLeft(4);
        rowParts_[part++]->setBounds(row.removeFromLeft(50));
        row.removeFromLeft(8);
        rowParts_[part++]->setBounds(row.removeFromLeft(80));
        row.removeFromLeft(8);
        rowParts_[part++]->setBounds(row.removeFromLeft(80));
        rowParts_[part++]->setBounds(row.removeFromRight(28));
    }
    addTempo_.setBounds(r.removeFromTop(32).reduced(0, 4).removeFromLeft(150));
    meterTitle_.setBounds(r.removeFromTop(22));
    for (size_t i = 0; i < meterRowY_.size(); ++i) {
        auto row = r.removeFromTop(kRow).reduced(0, 2);
        rowParts_[part++]->setBounds(row.removeFromLeft(60));
        row.removeFromLeft(62);
        rowParts_[part++]->setBounds(row.removeFromLeft(60));
        row.removeFromLeft(4);
        rowParts_[part++]->setBounds(row.removeFromLeft(60));
        rowParts_[part++]->setBounds(row.removeFromRight(28));
    }
    addMeter_.setBounds(r.removeFromTop(32).reduced(0, 4).removeFromLeft(150));
    note_.setBounds(r.removeFromTop(22));
}

void ClockMapEditor::paint(juce::Graphics& g) { g.fillAll(Theme::current().panel); }

}  // namespace signalbox::app
