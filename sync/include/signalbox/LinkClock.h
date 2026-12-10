// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>

#include "signalbox/Sync.h"

namespace signalbox {

// Ableton Link as an external clock: one Signalbox clock follows the Link
// session's tempo and its phase within a quantum (the clock's bar), and
// start and stop are shared with the other apps on the network.
//
// Link shares one tempo, so only one clock can follow it; the others keep
// their own tempo or link to that clock at a ratio, as usual.
class LinkClock final : public ExternalClock {
public:
    LinkClock();
    ~LinkClock() override;

    // ExternalClock (audio thread)
    ExternalTime read(int numFrames, double sampleRate) override;
    void transportChanged(bool playing, double quarter) override;
    // Message thread
    void setActive(bool on, double bpm) override;
    void tempoRequested(double bpm) override;
    void setQuantum(double quarters) override { quantum_.store(quarters > 0 ? quarters : 4.0); }
    int peers() const override;
    const char* name() const override { return "Ableton Link"; }

    // Time from the start of a block to when it is heard (output latency).
    void setOutputLatency(double seconds) { latencyMicros_.store(static_cast<int64_t>(seconds * 1e6)); }

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    std::atomic<double> quantum_{4.0};
    std::atomic<int64_t> latencyMicros_{0};
};

}  // namespace signalbox
