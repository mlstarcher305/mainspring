// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <map>
#include <memory>
#include <mutex>

#include "signalbox/Session.h"
#include "signalbox/SpscQueue.h"

namespace signalbox::app {

// Sends the MIDI that tracks play to their MIDI outputs (Track "MIDI
// output"). The audio thread queues each block's messages with the time they
// should leave; a thread of its own hands them to the devices, which the
// message thread opens and closes as tracks choose them.
class TrackMidiOut final : private juce::Thread {
public:
    explicit TrackMidiOut(Session& session);
    ~TrackMidiOut() override;

    // Audio thread, right after Session::process().
    void afterBlock(int numSamples, double sampleRate);
    // Message thread, now and then: opens the outputs tracks use, closes the rest.
    void refresh();
    void setOutputLatency(double seconds) { latencyMs_.store(seconds * 1000.0); }

    // The MIDI output devices there are, by name.
    static juce::StringArray deviceNames();

private:
    void run() override;

    struct Timed {
        double ms = 0;
        int port = 0;
        uint8_t bytes[3]{};
        int size = 0;
    };

    Session& session_;
    SpscQueue<Timed> queue_{8192};
    std::mutex mutex_;  // guards the two maps below
    std::map<std::string, std::unique_ptr<juce::MidiOutput>> open_;  // by device name
    std::map<int, juce::MidiOutput*> byPort_;                         // the engine's port index -> device
    std::atomic<double> latencyMs_{0.0};
};

}  // namespace signalbox::app
