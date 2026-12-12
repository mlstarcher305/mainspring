// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <mutex>

#include "signalbox/Session.h"
#include "signalbox/SpscQueue.h"
#if SIGNALBOX_WITH_LINK
#include "signalbox/LinkClock.h"
#endif

namespace signalbox::app {

// The app's side of sync: sends the engine's MIDI clock to a MIDI output,
// owns the Ableton Link connection, and keeps the choices in
// ~/.signalbox/sync.json. MIDI clock in needs nothing here: every enabled
// MIDI input already reaches the engine.
class SyncDevices final : private juce::Thread {
public:
    explicit SyncDevices(Session& session);
    ~SyncDevices() override;

    // Audio thread, right after Session::process().
    void afterBlock(int numSamples, double sampleRate);
    // When the device changes: time from a block to the speakers.
    void setOutputLatency(double seconds);

    // Message thread.
    void showMenu(juce::Component& anchor);
    // Applies saved choices (after the session has a project).
    void restore();
    juce::String summary() const;  // for the toolbar button
    // Writes the settings file when something changed since it was last
    // written, so changes made over the API (sync.set) are kept as well as
    // those made in the menu. Cheap; call it now and then.
    void saveIfChanged();

private:
    void run() override;
    void openOutput(const juce::String& identifier);
    void save();
    juce::String settingsText() const;
    juce::String saved_;  // what the settings file holds

    struct Timed {
        double ms = 0;  // juce::Time::getMillisecondCounterHiRes() time to send at
        uint8_t bytes[10]{};  // long enough for a timecode full frame
        int size = 0;
    };

    Session& session_;
    SpscQueue<Timed> queue_{4096};
    std::mutex outMutex_;
    std::unique_ptr<juce::MidiOutput> out_;
    juce::String outId_;
    std::atomic<double> latencyMs_{0.0};
#if SIGNALBOX_WITH_LINK
    LinkClock link_;
#endif
};

}  // namespace signalbox::app
