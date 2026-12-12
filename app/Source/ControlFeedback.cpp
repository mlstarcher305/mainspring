// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ControlFeedback.h"

namespace signalbox::app {

namespace {
// A fader that is being moved by hand is left alone for this long after its
// last message, so a motor does not pull against the hand.
constexpr double kHandsOffMs = 400.0;
// Our own message coming back through a loopback port arrives well within this.
constexpr double kEchoMs = 500.0;
constexpr double kRetryMs = 5000.0;
}  // namespace

bool ControlFeedback::heard(const juce::String& device, int channel, int cc, int value) {
    const double now = juce::Time::getMillisecondCounterHiRes();
    auto& s = sent_[{channel, cc}];
    if (s.value == value && now - s.sentMs < kEchoMs && now - s.heardMs > kEchoMs) return false;
    if (device.isNotEmpty()) controllers_.try_emplace(device);
    s.value = value;
    s.heardMs = now;
    return true;
}

juce::MidiOutput* ControlFeedback::output(const juce::String& name, Out& out, double now) {
    if (out.device) return out.device.get();
    if (out.triedMs > 0 && now - out.triedMs < kRetryMs) return nullptr;
    out.triedMs = now;
    for (const auto& d : juce::MidiOutput::getAvailableDevices())
        if (d.name == name) {
            out.device = juce::MidiOutput::openDevice(d.identifier);
            break;
        }
    return out.device.get();
}

void ControlFeedback::update(const Session& session) {
    if (controllers_.empty()) return;
    const auto positions = session.midiControlPositions();
    if (positions.empty()) return;
    const double now = juce::Time::getMillisecondCounterHiRes();
    for (const auto& p : positions) {
        auto& s = sent_[{p.channel, p.cc}];
        if (s.value == p.value || now - s.heardMs < kHandsOffMs) continue;
        bool any = false;
        const auto message = juce::MidiMessage::controllerEvent(std::clamp(p.channel, 1, 16), std::clamp(p.cc, 0, 127), std::clamp(p.value, 0, 127));
        for (auto& [name, out] : controllers_)
            if (auto* device = output(name, out, now)) {
                device->sendMessageNow(message);
                any = true;
            }
        // With no output open yet the value stays unsent, so the first one that opens gets it.
        if (any) {
            s.value = p.value;
            s.sentMs = now;
        }
    }
}

}  // namespace signalbox::app
