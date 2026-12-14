// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>

#include "LibraryItem.h"
#include "StripRows.h"
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "signalbox/Session.h"

namespace signalbox::app {

// The mix view, docked under the arrange view. One strip per track and per
// group, in the group tree's order: what is inside a group sits just left of
// the group's strip, and a group's "hide" button folds it away. Groups going
// straight to outputs (Main, in a new project) stay pinned on the right.
//
// A strip draws whatever controls the Session lists for it
// (Session::controls): an audio track has its volume in dB (a number to drag or type), pan, mute,
// solo and a knob per send in use, but a track kind from an extension can
// declare a fader in %, knobs in rpm and its own buttons, and anyone can pin
// a plugin parameter to a strip. Every control can be MIDI-learned from its
// right-click menu. Strips also show their clock, groups, slots, sends,
// output and a peak/RMS meter, and sum groups a compact loudness readout
// (short-term and integrated LUFS) that opens the full loudness meter; the
// header has groups, export and the loudness of the mix outputs.
//
// In a side rail (narrow and tall) the strips lie down as rows instead, with
// groups as folders that open and close, so the mixer fits beside the
// arrangement; slots, sends and output move into each row's menu there.
//
// Like the arrange view it only draws what the Session says, and changes go
// through the Session (and its undo), so the API and the window agree.
class MixerView final : public juce::Component, private juce::Timer {
public:
    struct Host {
        // Effect menu for a group's slot, and for a track slot (0 = instrument).
        std::function<void(const std::string& bus, int slot, juce::Component& target)> busSlotMenu;
        std::function<void(const std::string& track, int slot, juce::Component& target)> trackSlotMenu;
        std::function<void(const std::string& track)> openEditors;
        std::function<void(const std::string& strip)> showDevices;
        // The full loudness meter for the mix ("mix") or a sum group.
        std::function<void(const std::string& strip)> showLoudness;
        std::function<void(const juce::String&)> log;
        // A library item (plugin, sound, file) dropped on a strip; slot -1
        // means "wherever it fits".
        std::function<void(const std::string& strip, int slot, const LibraryItem& item)> dropItem;
    };

    MixerView(Session& session, Host host);
    ~MixerView() override;

    void resized() override;
    void paint(juce::Graphics& g) override;

    // Show-safe: faders, knobs, mutes and solos stay live; adding groups,
    // routing, the effect chain, pins and MIDI learn are locked.
    void setLocked(bool locked);

    class Strip;

private:
    friend class Strip;
    void timerCallback() override;
    void refresh();
    void startExport();
    void showExportMenu();
    int headerHeight() const;
    void showGroupMenu();
    void layoutStrips();
    void alignStrips(bool force);
    void toggleCollapsed(const std::string& group);

    Session& session_;
    Host host_;
    juce::TextButton addBusButton_{"+ Group"}, groupButton_{"Groups"}, exportButton_{"Export..."};
    juce::ComboBox formatBox_;
    juce::ToggleButton stemsButton_{"Stems"};
    juce::ToggleButton loopOnlyButton_{"Loop only"};  // export only between the loop's ends
    juce::ToggleButton normalizeButton_{"Normalize"};  // one gain for every file so the mix peaks at -1 dBFS
    juce::Label statusLabel_;
    juce::TextButton loudnessButton_;
    juce::Viewport viewport_;
    juce::Component strips_;
    std::vector<std::unique_ptr<Strip>> scrolling_, pinned_;  // the tree; groups going straight to outputs
    std::vector<std::string> keys_;                           // what the strips show, in order
    std::unique_ptr<juce::FileChooser> chooser_;
    bool exportWasRunning_ = false;
    bool locked_ = false;
    bool rows_ = false;                 // narrow and tall: one row per strip
    std::set<std::string> collapsed_;   // groups folded away
    std::vector<std::string> bounce_;   // groups to bounce when exporting
    StripRows sharedRows_;              // the rows every strip reserves, so they line up
};

}  // namespace signalbox::app
