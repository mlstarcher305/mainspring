// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The mixer: gain and pan, buses and sends, automation, delay compensation,
// parameter automation and the FLAC writer.

#include <cmath>
#include <cstdio>
#include <doctest/doctest.h>
#include <filesystem>
#include <fstream>

#include "signalbox/Engine.h"
#include "signalbox/Flac.h"
#include "signalbox/Mixer.h"
#include "signalbox/Session.h"
#include "signalbox/Wav.h"

using namespace signalbox;

namespace {

// Plays a constant level (its "level" parameter) while the transport runs,
// delayed by `latency` samples, which it reports.
class DcSource : public Processor {
public:
    explicit DcSource(float level, int latency = 0) : level_(level), latency_(latency) {}
    void prepare(double, int) override {}
    void process(float* const* audio, int channels, int n, std::span<const MidiEvent>, const TimeInfo& t) override {
        for (int i = 0; i < n; ++i) {
            const bool on = t.playing && started_ + i >= latency_;
            for (int c = 0; c < channels; ++c) audio[c][i] += on ? level_ : 0.0f;
        }
        if (t.playing) started_ += n;
    }
    bool isInstrument() const override { return true; }
    std::vector<ParameterInfo> parameters() const override { return {{"level", "Level", 0.0f, 1.0f, 0.5f}}; }
    void setParameter(int index, float value) override {
        if (index == 0) level_ = value;
    }
    int latencySamples() const override { return latency_; }

private:
    float level_;
    int latency_;
    int64_t started_ = 0;
};

// Halves what goes through it.
class Halve : public Processor {
public:
    void prepare(double, int) override {}
    void process(float* const* audio, int channels, int n, std::span<const MidiEvent>, const TimeInfo&) override {
        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < n; ++i) audio[c][i] *= 0.5f;
    }
};

struct Rig {
    Engine engine;
    std::vector<float> l, r;
    Rig() {
        engine.addClock("a", Clock(48000.0, 120.0, Meter{4, 4}));  // a quarter is 24000 samples
    }
    Track& add(std::unique_ptr<Processor> p) {
        auto t = std::make_unique<Track>("t" + std::to_string(engine.numTracks()), 0);
        t->setInitialInstrument(std::move(p));
        t->gain = 1.0f;
        const int i = engine.addTrack(std::move(t));
        return engine.track(i);
    }
    void start() {
        engine.prepare(48000.0, 256, 2);
        engine.play();
    }
    // Renders `n` samples and keeps them.
    void run(int n) {
        std::vector<float> a(256), b(256);
        float* out[2] = {a.data(), b.data()};
        for (int done = 0; done < n; done += 256) {
            engine.process(out, 2, 256);
            l.insert(l.end(), a.begin(), a.end());
            r.insert(r.end(), b.begin(), b.end());
        }
    }
};

constexpr float kCenter = 0.70710678f * 1.41421356f;  // pan law gain at centre (1.0)

}  // namespace

TEST_SUITE("mixer") {

TEST_CASE("automation lanes ramp, hold steps and clamp at the ends") {
    AutomationLane lane;
    lane.points = {{0.0, 0.0f, false}, {4.0, 1.0f, true}, {8.0, 0.25f, false}};
    CHECK(lane.valueAt(-1.0) == doctest::Approx(0.0f));
    CHECK(lane.valueAt(2.0) == doctest::Approx(0.5f));
    CHECK(lane.valueAt(6.0) == doctest::Approx(1.0f));  // step: held
    CHECK(lane.valueAt(100.0) == doctest::Approx(0.25f));
    AutomationSet set;
    set.lanes.push_back(lane);
    CHECK(automationValue(&set, AutomationTarget::Gain, 0, 2.0, 9.0f) == doctest::Approx(0.5f));
    CHECK(automationValue(&set, AutomationTarget::Pan, 0, 2.0, 9.0f) == doctest::Approx(9.0f));
}

TEST_CASE("gain and pan reach the master output") {
    Rig rig;
    Track& t = rig.add(std::make_unique<DcSource>(0.5f));
    t.gain = 0.5f;
    t.pan = -1.0f;  // hard left
    rig.start();
    rig.run(1024);
    CHECK(rig.l[1000] == doctest::Approx(0.5f * 0.5f * 1.41421356f).epsilon(1e-4));
    CHECK(std::abs(rig.r[1000]) < 1e-6f);
}

TEST_CASE("a track routed to a bus goes through the bus's effects and fader") {
    Rig rig;
    Track& t = rig.add(std::make_unique<DcSource>(0.5f));
    Mixer& mx = rig.engine.mixer();
    const int key = mx.addBus("drums");
    REQUIRE(key > 0);
    t.mix.output = key;
    Bus* bus = mx.bus(key);
    bus->gain = 0.5f;
    rig.start();
    bus->insert(0).requestSwap(std::make_unique<Halve>(), 0.0);
    rig.run(2048);
    // 0.5 (source) * centre pan * 0.5 (halve) * 0.5 (bus gain) * centre pan.
    CHECK(rig.l[2000] == doctest::Approx(0.5f * kCenter * 0.5f * 0.5f * kCenter).epsilon(1e-4));
    mx.removeBus(key);
    rig.run(1024);  // falls back to master
    CHECK(rig.l.back() == doctest::Approx(0.5f * kCenter).epsilon(1e-3));
}

TEST_CASE("sends add a copy into a bus, before or after the fader") {
    Rig rig;
    Track& t = rig.add(std::make_unique<DcSource>(0.5f));
    t.gain = 0.0f;  // direct path silent
    Mixer& mx = rig.engine.mixer();
    const int fx = mx.addBus("reverb");
    t.mix.sends[0].bus = fx;
    t.mix.sends[0].level = 0.5f;
    t.mix.sends[0].preFader = true;
    rig.start();
    rig.run(1024);
    // Pre-fader: 0.5 * 0.5 send, bus at unity, centre pan on the bus.
    CHECK(rig.l[1000] == doctest::Approx(0.25f * kCenter).epsilon(1e-4));
    t.mix.sends[0].preFader = false;  // post-fader: the fader is at 0
    rig.run(1024);
    CHECK(std::abs(rig.l.back()) < 1e-6f);
}

TEST_CASE("delay compensation lines up a track whose plugin adds latency") {
    Rig rig;
    Track& slow = rig.add(std::make_unique<DcSource>(0.5f, 300));  // reports 300 samples of latency
    Track& fast = rig.add(std::make_unique<DcSource>(0.5f, 0));
    slow.pan = -1.0f;
    fast.pan = 1.0f;
    rig.start();
    rig.run(2048);
    auto firstNonZero = [](const std::vector<float>& v) {
        for (size_t i = 0; i < v.size(); ++i)
            if (std::abs(v[i]) > 1e-6f) return static_cast<int>(i);
        return -1;
    };
    CHECK(firstNonZero(rig.l) == 300);
    CHECK(firstNonZero(rig.r) == 300);
    CHECK(rig.engine.mixer().latency() == 300);
}

TEST_CASE("gain automation follows the track's clock") {
    Rig rig;
    Track& t = rig.add(std::make_unique<DcSource>(1.0f));
    auto set = std::make_unique<AutomationSet>();
    AutomationLane lane;
    lane.target = AutomationTarget::Gain;
    lane.points = {{0.0, 0.0f, false}, {1.0, 1.0f, false}};  // fade in over one quarter
    set->lanes.push_back(lane);
    rig.engine.mixer().setAutomation(t.mix, std::move(set));
    rig.start();
    rig.run(24064);
    CHECK(std::abs(rig.l[255]) < 0.02f);
    CHECK(rig.l[12032] == doctest::Approx(0.5f * kCenter).epsilon(0.02));
    CHECK(rig.l[24000] == doctest::Approx(kCenter).epsilon(0.01));
    // Automation off: the fader value again.
    t.mix.automationOn = false;
    t.gain = 0.25f;
    rig.run(1024);
    CHECK(rig.l.back() == doctest::Approx(0.25f * kCenter).epsilon(1e-3));
}

TEST_CASE("parameters set by hand and by automation reach the processor") {
    Rig rig;
    Track& t = rig.add(std::make_unique<DcSource>(1.0f));
    auto params = std::make_unique<ParameterSet>();
    params->values.push_back({0, 0, 0.25f});
    rig.engine.mixer().setParameters(t.mix, std::move(params));
    rig.start();
    rig.run(1024);
    CHECK(rig.l[1000] == doctest::Approx(0.25f * kCenter).epsilon(1e-4));
    auto set = std::make_unique<AutomationSet>();
    AutomationLane lane;
    lane.target = AutomationTarget::Param;
    lane.index = 0;  // instrument slot
    lane.param = 0;
    lane.points = {{0.0, 0.75f, true}};
    set->lanes.push_back(lane);
    rig.engine.mixer().setAutomation(t.mix, std::move(set));
    rig.run(1024);
    CHECK(rig.l.back() == doctest::Approx(0.75f * kCenter).epsilon(1e-4));
    rig.engine.collectGarbage();
}

TEST_CASE("FLAC files start with a valid stream header") {
    AudioData a;
    a.sampleRate = 48000;
    a.channels.assign(2, std::vector<float>(10000));
    for (size_t i = 0; i < 10000; ++i) a.channels[0][i] = a.channels[1][i] = 0.5f * std::sin(0.01f * float(i));
    const auto path = (std::filesystem::temp_directory_path() / "signalbox-test.flac").string();
    std::string error;
    REQUIRE_MESSAGE(writeFlac(path, a, 24, error), error);
    std::ifstream f(path, std::ios::binary);
    char magic[4];
    f.read(magic, 4);
    CHECK(std::string(magic, 4) == "fLaC");
    CHECK(std::filesystem::file_size(path) < 10000 * 2 * 3);  // smaller than raw 24-bit
    CHECK(floatToPcm(1.5f, 16) == 32767);
    CHECK(floatToPcm(-1.0f, 16) == -32768);
    CHECK_FALSE(writeFlac(path, a, 8, error));
    std::filesystem::remove(path);
}

TEST_CASE("a session's buses, sends and automation survive a save and load") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    const std::string verb = s.addBus("Verb");
    REQUIRE_FALSE(verb.empty());
    CHECK(s.setSend("t2", 0, verb, 0.5f, false));
    CHECK(s.setBusGain(verb, 0.5f));
    std::string error;
    CHECK(s.setAutomation("t2", "gain", {{0.0, 0.0f, false}, {4.0, 1.0f, false}}, error));
    CHECK_FALSE(s.setAutomation("t2", "gain", {{0.0, 9.0f, false}}, error));
    CHECK_FALSE(s.setAutomation("t2", "wobble", {{0.0, 1.0f, false}}, error));
    CHECK(s.setAutomation(verb, "pan", {{0.0, -0.5f, true}}, error));
    CHECK_FALSE(s.setSend("t2", 0, "nope", 0.5f, false));
    CHECK_FALSE(s.setOutput("t2", "nope"));

    Session s2;
    s2.prepare(48000.0, 256, 0, 2);
    REQUIRE_MESSAGE(s2.loadJson(s.toJson(), "", error), error);
    const auto buses = s2.buses();
    REQUIRE(buses.size() == 2);
    CHECK(buses[0].id == "main");
    CHECK(buses[1].id == verb);
    CHECK(buses[1].name == "Verb");
    CHECK(buses[1].gain == doctest::Approx(0.5f));
    StripInfo info;
    REQUIRE(s2.stripInfo("t2", info));
    CHECK(info.sends[0].bus == verb);
    CHECK(info.sends[0].level == doctest::Approx(0.5f));
    REQUIRE(info.automation.size() == 1);
    CHECK(info.automation[0].target == "gain");
    REQUIRE(s2.stripInfo(verb, info));
    CHECK(info.automation.size() == 1);
    CHECK(info.automation[0].points[0].step);

    // Removing the bus clears the send that used it.
    CHECK(s2.removeBus(verb));
    REQUIRE(s2.stripInfo("t2", info));
    CHECK(info.sends[0].bus.empty());
    CHECK(s2.buses().size() == 1);
}

TEST_CASE("mixer changes undo and redo") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    const std::string bus = s.addBus("Echo");
    CHECK(s.undoLabel() == "Add group");
    CHECK(s.setSend("t2", 0, bus, 0.5f, false));
    CHECK(s.setOutput("t2", bus));
    std::string error;
    CHECK(s.setAutomation("t2", "gain", {{0.0, 0.0f, false}, {4.0, 1.0f, false}}, error));
    CHECK(s.setParameter("t2", 0, "tone", 0.8f, error));
    StripInfo info;

    REQUIRE(s.undo());  // parameter
    auto params = s.parameters("t2", 0);
    REQUIRE_FALSE(params.empty());
    CHECK(params[0].value == doctest::Approx(0.25f));
    REQUIRE(s.undo());  // automation
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.automation.empty());
    REQUIRE(s.undo());  // output
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.output == "main");
    REQUIRE(s.undo());  // send
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.sends[0].bus.empty());
    REQUIRE(s.undo());  // bus
    CHECK(s.buses().size() == 1);

    REQUIRE(s.redo());
    REQUIRE(s.redo());
    CHECK(s.buses().size() == 2);
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.sends[0].bus == bus);
    CHECK(s.parameters("t2", 0)[0].info.id == "tone");  // the slot still knows its parameters
}

TEST_CASE("export writes the mix and stems that add up to it") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    const std::string verb = s.addBus("Verb");
    REQUIRE(s.setSend("t2", 0, verb, 0.7f, false));
    REQUIRE(s.setBusPan(verb, 0.5f));
    std::vector<ClipNote> notes = {{0.0, 1.0, 60, 0.9f}, {1.0, 1.0, 64, 0.9f}, {2.0, 1.0, 67, 0.9f}};
    REQUIRE_FALSE(s.addMidiClip("t2", 0.0, 4.0, notes).empty());
    const auto dir = std::filesystem::temp_directory_path() / "signalbox-export-test";
    std::filesystem::remove_all(dir);
    ExportOptions o;
    o.folder = dir.string();
    o.name = "song";
    o.format = "wav32f";
    o.stems = true;
    o.tailSeconds = 1.0;
    std::string error;
    REQUIRE_MESSAGE(s.startExport(o, error), error);
    CHECK_FALSE(s.startExport(o, error));  // one at a time
    for (int i = 0; i < 2000 && s.exportStatus().running; ++i) s.idle();
    const ExportStatus st = s.exportStatus();
    REQUIRE(st.finished);
    REQUIRE_MESSAGE(st.error.empty(), st.error);
    CHECK(st.seconds == doctest::Approx(3.0));  // 4 quarters at 120 BPM + 1 s tail
    CHECK(st.files.size() == 4);                // mix, two tracks, one bus

    AudioData mix, a, b, bus;
    REQUIRE(readWav((dir / "song.wav").string(), mix, error));
    REQUIRE(readWav((dir / "song - Audio 1.wav").string(), a, error));
    REQUIRE(readWav((dir / "song - MIDI 1.wav").string(), b, error));
    REQUIRE(readWav((dir / "song - Verb.wav").string(), bus, error));
    CHECK(mix.numFrames() == 144000);
    double energy = 0.0, worst = 0.0;
    for (size_t c = 0; c < 2; ++c)
        for (size_t i = 0; i < mix.numFrames(); ++i) {
            energy += std::abs(mix.channels[c][i]);
            const float sum = a.channels[c][i] + b.channels[c][i] + bus.channels[c][i];
            worst = std::max(worst, double(std::abs(sum - mix.channels[c][i])));
        }
    CHECK(energy > 100.0);  // there is sound
    CHECK(worst < 1e-4);    // and the stems line up with it

    // Normalize: one gain for every file, so the mix peaks where asked and
    // the stems still add up to it.
    double peakBefore = 0.0;
    for (size_t c = 0; c < 2; ++c)
        for (float v : mix.channels[c]) peakBefore = std::max(peakBefore, double(std::abs(v)));
    o.normalize = true;
    o.normalizeDb = -6.0;
    o.format = "wav32f";
    REQUIRE_MESSAGE(s.startExport(o, error), error);
    for (int i = 0; i < 2000 && s.exportStatus().running; ++i) s.idle();
    REQUIRE_MESSAGE(s.exportStatus().error.empty(), s.exportStatus().error);
    CHECK(s.exportStatus().gainDb == doctest::Approx(-6.0 - 20.0 * std::log10(peakBefore)).epsilon(0.01));
    REQUIRE(readWav((dir / "song.wav").string(), mix, error));
    REQUIRE(readWav((dir / "song - Audio 1.wav").string(), a, error));
    REQUIRE(readWav((dir / "song - MIDI 1.wav").string(), b, error));
    REQUIRE(readWav((dir / "song - Verb.wav").string(), bus, error));
    double peak = 0.0;
    worst = 0.0;
    for (size_t c = 0; c < 2; ++c)
        for (size_t i = 0; i < mix.numFrames(); ++i) {
            peak = std::max(peak, double(std::abs(mix.channels[c][i])));
            const float sum = a.channels[c][i] + b.channels[c][i] + bus.channels[c][i];
            worst = std::max(worst, double(std::abs(sum - mix.channels[c][i])));
        }
    CHECK(20.0 * std::log10(peak) == doctest::Approx(-6.0).epsilon(0.001));
    CHECK(worst < 1e-4);
    o.normalizeDb = 3.0;  // above full scale is refused
    CHECK_FALSE(s.startExport(o, error));
    o.normalize = false;
    o.normalizeDb = -1.0;

    o.format = "flac16";
    o.stems = false;
    REQUIRE_MESSAGE(s.startExport(o, error), error);
    for (int i = 0; i < 2000 && s.exportStatus().running; ++i) s.idle();
    REQUIRE(s.exportStatus().files.size() == 1);
    CHECK(std::filesystem::exists(dir / "song.flac"));
    for (const auto& e : std::filesystem::directory_iterator(dir))
        CHECK(e.path().filename().string().rfind(".signalbox-export", 0) != 0);  // spool removed

    o.endSeconds = 600;  // long: cancel part way
    REQUIRE(s.startExport(o, error));
    s.idle();
    s.cancelExport();
    CHECK(s.exportStatus().error == "cancelled");
    for (const auto& e : std::filesystem::directory_iterator(dir))
        CHECK(e.path().filename().string().rfind(".signalbox-export", 0) != 0);

    o.format = "mp3";
    CHECK_FALSE(s.startExport(o, error));
    std::filesystem::remove_all(dir);
}

}  // TEST_SUITE
