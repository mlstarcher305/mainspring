// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/LinkClock.h"

#include <ableton/Link.hpp>
#include <chrono>

namespace signalbox {

struct LinkClock::Impl {
    ableton::Link link{120.0};
};

LinkClock::LinkClock() : impl_(std::make_unique<Impl>()) { impl_->link.enableStartStopSync(true); }

LinkClock::~LinkClock() { impl_->link.enable(false); }

ExternalTime LinkClock::read(int numFrames, double sampleRate) {
    (void)numFrames;
    (void)sampleRate;
    ExternalTime t;
    auto& link = impl_->link;
    if (!link.isEnabled()) return t;
    const auto state = link.captureAudioSessionState();
    const auto heard = link.clock().micros() + std::chrono::microseconds(latencyMicros_.load(std::memory_order_relaxed));
    t.valid = true;
    t.bpm = state.tempo();
    t.quantum = quantum_.load(std::memory_order_relaxed);
    t.beat = state.beatAtTime(heard, t.quantum);
    t.sharesTransport = link.isStartStopSyncEnabled();
    t.playing = state.isPlaying();
    return t;
}

void LinkClock::transportChanged(bool playing, double quarter) {
    auto& link = impl_->link;
    if (!link.isEnabled() || !link.isStartStopSyncEnabled()) return;
    auto state = link.captureAudioSessionState();
    if (state.isPlaying() == playing) return;
    const auto heard = link.clock().micros() + std::chrono::microseconds(latencyMicros_.load(std::memory_order_relaxed));
    // Map our position onto the session's beats; with other peers Link keeps
    // their phase and the engine bends into it.
    state.setIsPlayingAndRequestBeatAtTime(playing, heard, quarter, quantum_.load(std::memory_order_relaxed));
    link.commitAudioSessionState(state);
}

void LinkClock::setActive(bool on, double bpm) {
    auto& link = impl_->link;
    if (on == link.isEnabled()) return;
    link.enable(on);
    // Alone on the network, the session takes our tempo; with peers, theirs.
    if (on && link.numPeers() == 0 && bpm > 0) tempoRequested(bpm);
}

void LinkClock::tempoRequested(double bpm) {
    auto& link = impl_->link;
    if (!link.isEnabled() || !(bpm > 0)) return;
    auto state = link.captureAppSessionState();
    state.setTempo(bpm, link.clock().micros());
    link.commitAppSessionState(state);
}

int LinkClock::peers() const { return static_cast<int>(impl_->link.numPeers()); }

}  // namespace signalbox
