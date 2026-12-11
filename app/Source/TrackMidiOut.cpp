// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "TrackMidiOut.h"

#include <set>

namespace signalbox::app {

namespace {
int messageSize(uint8_t status) {
    const uint8_t hi = status & 0xF0;
    if (hi == 0xC0 || hi == 0xD0 || status == 0xF1 || status == 0xF3) return 2;
    if (status >= 0xF4) return 1;
    return 3;
}
}  // namespace

TrackMidiOut::TrackMidiOut(Session& session) : juce::Thread("Track MIDI out"), session_(session) {
    startThread(juce::Thread::Priority::highest);
}

TrackMidiOut::~TrackMidiOut() { stopThread(2000); }

juce::StringArray TrackMidiOut::deviceNames() {
    juce::StringArray names;
    for (const auto& d : juce::MidiOutput::getAvailableDevices()) names.addIfNotAlreadyThere(d.name);
    return names;
}

void TrackMidiOut::afterBlock(int numSamples, double sampleRate) {
    const auto msgs = session_.midiOutput();
    if (msgs.empty()) return;
    const double now = juce::Time::getMillisecondCounterHiRes() + latencyMs_.load(std::memory_order_relaxed);
    for (const auto& m : msgs) {
        Timed t;
        t.ms = now + 1000.0 * juce::jlimit(0, numSamples, m.event.offset) / sampleRate;
        t.port = m.port;
        t.bytes[0] = m.event.status;
        t.bytes[1] = m.event.data1;
        t.bytes[2] = m.event.data2;
        t.size = messageSize(m.event.status);
        queue_.push(t);  // a full queue drops the message rather than wait
    }
}

void TrackMidiOut::refresh() {
    const auto inUse = session_.midiOutputsInUse();
    const std::set<std::string> wanted(inUse.begin(), inUse.end());
    // Open what is new outside the lock (opening can take a while).
    std::map<std::string, std::unique_ptr<juce::MidiOutput>> opened;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& name : wanted)
            if (!open_.count(name)) opened[name] = nullptr;
    }
    for (auto& [name, out] : opened)
        for (const auto& d : juce::MidiOutput::getAvailableDevices())
            if (d.name == juce::String(name)) {
                out = juce::MidiOutput::openDevice(d.identifier);
                if (out) out->startBackgroundThread();  // sendBlockOfMessages times messages on it
                break;
            }
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& [name, out] : opened)
        if (out) open_[name] = std::move(out);
    for (auto it = open_.begin(); it != open_.end();)
        it = wanted.count(it->first) ? std::next(it) : open_.erase(it);
    byPort_.clear();
    for (int port = 0; port < 64; ++port) {
        const auto name = session_.midiOutputName(port);
        if (name.empty()) continue;
        if (auto it = open_.find(name); it != open_.end()) byPort_[port] = it->second.get();
    }
}

void TrackMidiOut::run() {
    std::map<int, juce::MidiBuffer> buffers;
    std::map<int, double> firsts;
    while (!threadShouldExit()) {
        buffers.clear();
        firsts.clear();
        while (auto t = queue_.pop()) {
            auto& b = buffers[t->port];
            if (b.isEmpty()) firsts[t->port] = t->ms;
            // Positions in 1/48000 s steps from the port's first message.
            b.addEvent(t->bytes, t->size, static_cast<int>((t->ms - firsts[t->port]) * 48.0));
        }
        if (!buffers.empty()) {
            std::lock_guard<std::mutex> lock(mutex_);
            for (auto& [port, b] : buffers)
                if (auto it = byPort_.find(port); it != byPort_.end() && it->second)
                    it->second->sendBlockOfMessages(b, firsts[port], 48000.0);
        }
        wait(1);
    }
}

}  // namespace signalbox::app
