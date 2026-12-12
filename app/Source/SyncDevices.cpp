// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "SyncDevices.h"

#include "signalbox/Sync.h"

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
    for (size_t i = 0; i < msgs.size(); ++i) {
        const auto& m = msgs[i];
        Timed t;
        t.ms = now + 1000.0 * juce::jlimit(0, numSamples, m.offset) / sampleRate;
        if (m.status == 0xF0) {
            // A timecode full frame comes as a pair (see MidiTimecodeOut).
            if (i + 1 >= msgs.size() || msgs[i + 1].status != 0xF7) continue;
            MidiTimecodeOut::fullFrameBytes(m, msgs[i + 1], t.bytes);
            t.size = 10;
            ++i;
        } else if (m.status == 0xF7) {
            continue;
        } else {
            t.bytes[0] = m.status;
            t.bytes[1] = m.data1;
            t.bytes[2] = m.data2;
            t.size = m.status == 0xF2 ? 3 : m.status == 0xF1 ? 2 : 1;  // song position, timecode quarter frame, clock
        }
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

void SyncDevices::save() {
    saved_ = settingsText();
    const auto f = settingsFile();
    f.getParentDirectory().createDirectory();
    f.replaceWithText(saved_);
}

void SyncDevices::saveIfChanged() {
    if (settingsText() != saved_) save();
}

juce::String SyncDevices::settingsText() const {
    const auto s = session_.syncInfo();
    auto* o = new juce::DynamicObject();
    o->setProperty("midiOutDevice", outId_);
    o->setProperty("midiClockOut", juce::String(s.midiClockOut));
    o->setProperty("midiClockIn", juce::String(s.midiClockIn));
    o->setProperty("link", juce::String(s.externalClock));
    o->setProperty("timecodeFps", s.timecodeFps);
    o->setProperty("timecodeOffset", s.timecodeOffset);
    o->setProperty("timecodeIn", s.timecodeIn);
    o->setProperty("ltcInput", s.ltcInput);
    return juce::JSON::toString(juce::var(o));
}

void SyncDevices::restore() {
    const auto v = juce::JSON::parse(settingsFile());
    if (!v.isObject()) return;
    openOutput(v["midiOutDevice"].toString());
    session_.setMidiClockOut(v["midiClockOut"].toString().toStdString());
    session_.setMidiClockIn(v["midiClockIn"].toString().toStdString());
    session_.setExternalClock(v["link"].toString().toStdString());
    session_.setTimecodeOut(static_cast<int>(v.getProperty("timecodeFps", 0)), static_cast<double>(v.getProperty("timecodeOffset", 0.0)));
    session_.setTimecodeIn(static_cast<bool>(v.getProperty("timecodeIn", false)));
    session_.setLtcInput(static_cast<int>(v.getProperty("ltcInput", 0)));
    saved_ = settingsText();
}

juce::String SyncDevices::summary() const {
    const auto s = session_.syncInfo();
    juce::StringArray parts;
    if (!s.externalClock.empty()) parts.add("Link");
    if (!s.midiClockIn.empty()) parts.add("MIDI in");
    if (!s.midiClockOut.empty() && outId_.isNotEmpty()) parts.add("MIDI out");
    if (s.timecodeIn || s.ltcInput > 0) parts.add("timecode in");
    if (s.timecodeFps > 0 && outId_.isNotEmpty()) parts.add("timecode out");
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
    // MIDI clock and timecode share one output device; both submenus offer it.
    const auto devices = juce::MidiOutput::getAvailableDevices();
    auto addDevices = [&](juce::PopupMenu& m) {
        m.addSeparator();
        m.addSectionHeader("Send to");
        m.addItem("No device", true, outId_.isEmpty(), [this, after] {
            openOutput({});
            after();
        });
        for (const auto& d : devices)
            m.addItem(d.name, true, d.identifier == outId_, [this, after, id = d.identifier] {
                openOutput(id);
                after();
            });
    };
    addDevices(out);
    menu.addSubMenu("Send MIDI clock", out);
    juce::PopupMenu tc;
    auto setTc = [this, after](int fps, double offset) {
        session_.setTimecodeOut(fps, offset);
        after();
    };
    tc.addItem("Off", true, s.timecodeFps == 0, [setTc, o = s.timecodeOffset] { setTc(0, o); });
    for (int fps : {24, 25, 30})
        tc.addItem(juce::String(fps) + " frames a second", true, s.timecodeFps == fps, [setTc, fps, o = s.timecodeOffset] { setTc(fps, o); });
    // One start time for both directions.
    auto addStarts = [&](juce::PopupMenu& m) {
        m.addSeparator();
        m.addSectionHeader("Timeline starts at");
        for (int hours : {0, 1, 10})
            m.addItem(juce::String(hours).paddedLeft('0', 2) + ":00:00:00", true, std::abs(s.timecodeOffset - hours * 3600.0) < 0.001,
                      [setTc, hours, fps = s.timecodeFps] { setTc(fps, hours * 3600.0); });
    };
    addStarts(tc);
    addDevices(tc);
    juce::PopupMenu tcIn;
    auto setTcIn = [this, after](bool on) {
        session_.setTimecodeIn(on);
        after();
    };
    tcIn.addItem("Off", true, !s.timecodeIn, [setTcIn] { setTcIn(false); });
    tcIn.addItem("Follow with the transport", true, s.timecodeIn, [setTcIn] { setTcIn(true); });
    addStarts(tcIn);
    menu.addSubMenu("Follow MIDI timecode in", tcIn);
    // Timecode as audio (LTC) on one of the audio interface's inputs.
    juce::PopupMenu ltcIn;
    auto setLtcIn = [this, after](int input) {
        session_.setLtcInput(input);
        after();
    };
    ltcIn.addItem("Off", true, s.ltcInput == 0, [setLtcIn] { setLtcIn(0); });
    for (int input = 1; input <= std::max(8, s.ltcInput); ++input)
        ltcIn.addItem("Input " + juce::String(input), true, s.ltcInput == input, [setLtcIn, input] { setLtcIn(input); });
    addStarts(ltcIn);
    menu.addSubMenu("Follow timecode on an audio input (LTC)", ltcIn);
    menu.addSubMenu("Send MIDI timecode", tc);
    if (!s.timecodeInHeard.empty())
        menu.addItem("Timecode arriving: " + juce::String(s.timecodeInHeard) + " at " + juce::String(s.timecodeInFps, s.timecodeInFps == 29.97 ? 2 : 0) +
                         " frames a second",
                     false, false, [] {});
    if (s.midiClockInBpm > 0)
        menu.addItem("MIDI clock arriving at " + juce::String(s.midiClockInBpm, 1) + " BPM", false, false, [] {});
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&anchor));
}

}  // namespace signalbox::app
