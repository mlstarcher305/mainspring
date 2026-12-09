// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "SyncDevices.h"

namespace signalbox::app {

namespace {
juce::File settingsFile() {
    return juce::File::getSpecialLocation(juce::File::userHomeDirectory).getChildFile(".signalbox").getChildFile("sync.json");
}
}  // namespace

SyncDevices::SyncDevices(Session& session) : juce::Thread("MIDI clock out"), session_(session) {
#if SIGNALBOX_WITH_LINK
    session_.registerExternalClock(&link_);
#endif
    startThread(juce::Thread::Priority::highest);
}

SyncDevices::~SyncDevices() {
    session_.registerExternalClock(nullptr);
    stopThread(2000);
}

void SyncDevices::afterBlock(int numSamples, double sampleRate) {
    const auto msgs = session_.syncOutput();
    if (msgs.empty()) return;
    const double now = juce::Time::getMillisecondCounterHiRes() + latencyMs_.load(std::memory_order_relaxed);
    for (const auto& m : msgs) {
        Timed t;
        t.ms = now + 1000.0 * juce::jlimit(0, numSamples, m.offset) / sampleRate;
        t.bytes[0] = m.status;
        t.bytes[1] = m.data1;
        t.bytes[2] = m.data2;
        t.size = m.status == 0xF2 ? 3 : 1;
        queue_.push(t);
    }
}

void SyncDevices::setOutputLatency(double seconds) {
    latencyMs_.store(seconds * 1000.0);
#if SIGNALBOX_WITH_LINK
    link_.setOutputLatency(seconds);
#endif
}

void SyncDevices::run() {
    juce::MidiBuffer buffer;
    while (!threadShouldExit()) {
        buffer.clear();
        double first = 0;
        while (auto t = queue_.pop()) {
            if (buffer.isEmpty()) first = t->ms;
            // Positions in 1/48000 s steps from the first message.
            buffer.addEvent(t->bytes, t->size, static_cast<int>((t->ms - first) * 48.0));
        }
        if (!buffer.isEmpty()) {
            std::lock_guard<std::mutex> lock(outMutex_);
            if (out_) out_->sendBlockOfMessages(buffer, first, 48000.0);
        }
        wait(1);
    }
}

void SyncDevices::openOutput(const juce::String& identifier) {
    std::unique_ptr<juce::MidiOutput> next;
    if (identifier.isNotEmpty()) {
        next = juce::MidiOutput::openDevice(identifier);
        if (next) next->startBackgroundThread();
    }
    std::lock_guard<std::mutex> lock(outMutex_);
    out_ = std::move(next);
    outId_ = out_ ? identifier : juce::String();
}

void SyncDevices::save() const {
    const auto s = session_.syncInfo();
    auto* o = new juce::DynamicObject();
    o->setProperty("midiOutDevice", outId_);
    o->setProperty("midiClockOut", juce::String(s.midiClockOut));
    o->setProperty("midiClockIn", juce::String(s.midiClockIn));
    o->setProperty("link", juce::String(s.externalClock));
    const auto f = settingsFile();
    f.getParentDirectory().createDirectory();
    f.replaceWithText(juce::JSON::toString(juce::var(o)));
}

void SyncDevices::restore() {
    const auto v = juce::JSON::parse(settingsFile());
    if (!v.isObject()) return;
    openOutput(v["midiOutDevice"].toString());
    session_.setMidiClockOut(v["midiClockOut"].toString().toStdString());
    session_.setMidiClockIn(v["midiClockIn"].toString().toStdString());
    session_.setExternalClock(v["link"].toString().toStdString());
}

juce::String SyncDevices::summary() const {
    const auto s = session_.syncInfo();
    juce::StringArray parts;
    if (!s.externalClock.empty()) parts.add("Link");
    if (!s.midiClockIn.empty()) parts.add("MIDI in");
    if (!s.midiClockOut.empty() && outId_.isNotEmpty()) parts.add("MIDI out");
    return parts.isEmpty() ? juce::String("Sync") : "Sync: " + parts.joinIntoString(", ");
}

void SyncDevices::showMenu(juce::Component& anchor) {
    const auto st = session_.state();
    const auto s = session_.syncInfo();
    auto clockMenu = [&](const std::string& current, std::function<void(const std::string&)> pick) {
        juce::PopupMenu m;
        m.addItem("Off", true, current.empty(), [pick] { pick(""); });
        for (const auto& c : st.clocks)
            m.addItem("Clock " + juce::String(c.id), true, current == c.id, [pick, id = c.id] { pick(id); });
        return m;
    };
    auto after = [this] { save(); };

    juce::PopupMenu menu;
#if SIGNALBOX_WITH_LINK
    juce::PopupMenu link = clockMenu(s.externalClock, [this, after](const std::string& id) {
        session_.setExternalClock(id);
        after();
    });
    menu.addSubMenu("Ableton Link" + juce::String(s.externalClock.empty()
                                                       ? ""
                                                       : " (" + juce::String(session_.externalClockPeers()) + " peers)"),
                    link);
#endif
    menu.addSubMenu("Follow MIDI clock in",
                    clockMenu(s.midiClockIn, [this, after](const std::string& id) {
                        session_.setMidiClockIn(id);
                        after();
                    }));
    juce::PopupMenu out = clockMenu(s.midiClockOut, [this, after](const std::string& id) {
        session_.setMidiClockOut(id);
        after();
    });
    out.addSeparator();
    out.addSectionHeader("Send to");
    out.addItem("No device", true, outId_.isEmpty(), [this, after] {
        openOutput({});
        after();
    });
    for (const auto& d : juce::MidiOutput::getAvailableDevices())
        out.addItem(d.name, true, d.identifier == outId_, [this, after, id = d.identifier] {
            openOutput(id);
            after();
        });
    menu.addSubMenu("Send MIDI clock", out);
    if (s.midiClockInBpm > 0)
        menu.addItem("MIDI clock arriving at " + juce::String(s.midiClockInBpm, 1) + " BPM", false, false, [] {});
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&anchor));
}

}  // namespace signalbox::app
