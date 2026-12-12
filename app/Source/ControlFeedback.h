// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <map>
#include <memory>

#include "signalbox/Session.h"

namespace signalbox::app {

// Tells MIDI controllers where the controls they move stand, so motor faders,
// LED rings and lit buttons show the truth after the mouse, automation, undo
// or another controller moved a control.
//
// A controller is a MIDI input that has sent a control change; what it is
// told goes to the MIDI output with the same name, if there is one. All of
// it runs on the message thread.
class ControlFeedback {
public:
    // A control change came in. Returns false when it is only our own message
    // coming back (a loopback port), which must not move anything.
    bool heard(const juce::String& device, int channel, int cc, int value);
    // Now and then: sends what changed.
    void update(const Session& session);

private:
    struct Sent {
        int value = -1;
        double heardMs = 0;  // when the controller last moved it itself
        double sentMs = 0;
    };
    struct Out {
        std::unique_ptr<juce::MidiOutput> device;
        double triedMs = 0;
    };
    juce::MidiOutput* output(const juce::String& name, Out& out, double now);

    std::map<juce::String, Out> controllers_;  // by input device name
    std::map<std::pair<int, int>, Sent> sent_;  // by channel and controller number
};

}  // namespace signalbox::app
