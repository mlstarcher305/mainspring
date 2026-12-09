// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <string>
#include <vector>

#include "mainspring/Session.h"

namespace mainspring::app {

// The mixer (M8): one strip per track, then one per bus, then the master bus.
// Each strip has its fader, pan, mute and solo, its meter, and an "auto"
// switch for its automation. Track strips choose their output (master or a
// bus) and four sends; bus and master strips have four effect slots.
// A header row adds buses and exports the mix and stems.
//
// Like the arrange view it only draws what the Session says, and changes go
// through the Session, so the API and the window always agree.
class MixerView final : public juce::Component, private juce::Timer {
public:
    // `busSlotMenu` shows the effect menu for a bus slot (the window owns the
    // plugin list and the Faust file chooser).
    MixerView(Session& session, std::function<void(const std::string& bus, int slot, juce::Component& target)> busSlotMenu);
    ~MixerView() override;

    void resized() override;
    void paint(juce::Graphics& g) override;

    class Strip;

private:
    void timerCallback() override;
    void refresh();
    void startExport();

    Session& session_;
    std::function<void(const std::string&, int, juce::Component&)> busSlotMenu_;
    juce::TextButton addBusButton_{"Add bus"}, exportButton_{"Export..."};
    juce::ComboBox formatBox_;
    juce::ToggleButton stemsButton_{"Stems"};
    juce::Label statusLabel_;
    juce::Viewport viewport_;
    juce::Component strips_;
    std::vector<std::unique_ptr<Strip>> stripList_;
    std::vector<std::string> ids_;  // what stripList_ shows, in order
    std::unique_ptr<juce::FileChooser> chooser_;
    bool exportWasRunning_ = false;
};

}  // namespace mainspring::app
