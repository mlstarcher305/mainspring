// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <string>

#include "mainspring/Session.h"

namespace mainspring::app {

// Tempo and meter changes along one clock, as two short lists. Positions are
// bars and beats as people count them (from 1). Every change goes through
// Session::setTempoMap / setMeterMap, so it is undoable like any edit.
class ClockMapEditor final : public juce::Component {
public:
    ClockMapEditor(Session& session, std::string clockId);
    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    void rebuild();
    void rebuildSoon();
    void commitTempos(std::vector<TempoPoint> points);
    void commitMeters(std::vector<MeterPoint> points);
    double quarterOf(int bar, double beat) const;  // 1-based bar and beat

    Session& session_;
    std::string clock_;
    std::shared_ptr<const TimeMap> map_;
    bool linked_ = false;
    juce::OwnedArray<juce::Component> rowParts_;
    juce::TextButton addTempo_{"+ Tempo change"}, addMeter_{"+ Meter change"};
    juce::Label tempoTitle_, meterTitle_, note_;
    std::vector<int> tempoRowY_, meterRowY_;
};

}  // namespace mainspring::app
