// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Nested groups: groups that hold tracks and groups, routing to output
// pairs with no built-in master, old projects migrating, signal groups.

#include <algorithm>
#include <cmath>
#include <doctest/doctest.h>
#include <filesystem>
#include <nlohmann/json.hpp>

#include "signalbox/Engine.h"
#include "signalbox/Loudness.h"
#include "signalbox/Mixer.h"
#include "signalbox/Session.h"
#include "signalbox/Wav.h"

using namespace signalbox;

namespace {

// A constant level while playing, `latency` samples late (and it says so).
class Dc : public Processor {
public:
    explicit Dc(float level, int latency = 0) : level_(level), latency_(latency) {}
    void prepare(double, int) override {}
    void process(float* const* audio, int channels, int n, std::span<const MidiEvent>, const TimeInfo& t) override {
        for (int i = 0; i < n; ++i)
            for (int c = 0; c < channels; ++c) audio[c][i] += t.playing && started_ + i >= latency_ ? level_ : 0.0f;
        if (t.playing) started_ += n;
    }
    bool isInstrument() const override { return true; }
    int latencySamples() const override { return latency_; }

private:
    float level_;
    int latency_;
    int64_t started_ = 0;
};

constexpr float kCenter = 0.70710678f * 1.41421356f;

// Renders `frames` of a session into `channels` outputs.
std::vector<std::vector<float>> render(Session& s, int channels, int frames) {
    std::vector<std::vector<float>> out(static_cast<size_t>(channels));
    std::vector<std::vector<float>> block(static_cast<size_t>(channels), std::vector<float>(256));
    std::vector<float*> ptrs;
    for (auto& b : block) ptrs.push_back(b.data());
    for (int done = 0; done < frames; done += 256) {
        s.process(nullptr, 0, ptrs.data(), channels, 256);
        s.idle();
        for (int c = 0; c < channels; ++c)
            out[static_cast<size_t>(c)].insert(out[static_cast<size_t>(c)].end(), block[static_cast<size_t>(c)].begin(),
                                               block[static_cast<size_t>(c)].end());
    }
    return out;
}

float peak(const std::vector<float>& v, size_t from = 0) {
    float p = 0.0f;
    for (size_t i = from; i < v.size(); ++i) p = std::max(p, std::abs(v[i]));
    return p;
}

GroupInfo groupOf(const Session& s, const std::string& id) {
    GroupInfo g;
    REQUIRE_MESSAGE(s.group(id, g), "no group " << id);
    return g;
}

std::string outputOf(const Session& s, const std::string& id) {
    StripInfo info;
    REQUIRE(s.stripInfo(id, info));
    return info.output;
}

}  // namespace

TEST_SUITE("groups") {

TEST_CASE("engine: nested buses sum children first and every output pair lines up") {
    Engine engine;
    engine.addClock("a", Clock(48000.0, 120.0, Meter{4, 4}));
    auto add = [&](std::unique_ptr<Processor> p) -> Track& {
        auto t = std::make_unique<Track>("t" + std::to_string(engine.numTracks()), 0);
        t->setInitialInstrument(std::move(p));
        t->gain = 1.0f;
        return engine.track(engine.addTrack(std::move(t)));
    };
    Track& slow = add(std::make_unique<Dc>(0.5f, 300));  // 300 samples late
    Track& click = add(std::make_unique<Dc>(0.25f, 0));
    Mixer& mx = engine.mixer();
    const int outer = mx.addBus("outer");
    const int inner = mx.addBus("inner");  // made after outer, but must run before it
    mx.bus(inner)->mix.output = outer;
    mx.bus(inner)->mix.hwOut = -1;
    mx.bus(outer)->mix.hwOut = 0;
    slow.mix.output = inner;
    click.mix.output = -1;
    click.mix.hwOut = 1;  // outputs 3-4
    engine.prepare(48000.0, 256, 4);
    engine.play();
    std::vector<std::vector<float>> out(4);
    std::vector<std::vector<float>> block(4, std::vector<float>(256));
    float* ptrs[4] = {block[0].data(), block[1].data(), block[2].data(), block[3].data()};
    for (int done = 0; done < 2048; done += 256) {
        engine.process(ptrs, 4, 256);
        for (int c = 0; c < 4; ++c) out[static_cast<size_t>(c)].insert(out[static_cast<size_t>(c)].end(), block[static_cast<size_t>(c)].begin(), block[static_cast<size_t>(c)].end());
    }
    CHECK(mx.latency() == 300);
    // Both start at the same sample: the click on 3-4 waits for the slow path.
    auto first = [](const std::vector<float>& v) {
        for (size_t i = 0; i < v.size(); ++i)
            if (std::abs(v[i]) > 1e-6f) return static_cast<int>(i);
        return -1;
    };
    CHECK(first(out[0]) == 300);  // its own latency; the click is held back to match
    CHECK(first(out[2]) == first(out[0]));
    CHECK(out[0][1500] == doctest::Approx(0.5f * kCenter * kCenter * kCenter).epsilon(1e-4));
    CHECK(out[2][1500] == doctest::Approx(0.25f * kCenter).epsilon(1e-4));
    CHECK(std::abs(out[1][1500] - out[0][1500]) < 1e-6f);

    // A loop of buses (which the Session refuses) is cut, not followed forever.
    mx.bus(outer)->mix.output = inner;
    engine.process(ptrs, 4, 256);
    CHECK(std::abs(block[0][100]) < 1e-6f);
}

TEST_CASE("a new project has one group, Main, going to outputs 1-2 and holding the tracks") {
    Session s;
    const auto gs = s.groups();
    REQUIRE(gs.size() == 1);
    CHECK(gs[0].id == "main");
    CHECK(gs[0].name == "Main");
    CHECK(gs[0].kind == "sum");
    CHECK(gs[0].output == "out:1-2");
    CHECK(gs[0].members == std::vector<std::string>{"t1", "t2"});
    CHECK(gs[0].holdsAudio);
    CHECK(s.mixTarget() == "out:1-2");
    CHECK(outputOf(s, "t1") == "main");
    StripInfo info;
    REQUIRE(s.stripInfo("master", info));  // the old name still finds it
    CHECK(info.id == "main");
    // A new track goes into Main too.
    const std::string t = s.addTrack("audio");
    CHECK(outputOf(s, t) == "main");
}

TEST_CASE("no master is required: tracks can go straight to outputs, and a group needs no Main") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    s.addMidiClip("t2", 0.0, 16.0, {{0.0, 16.0, 60, 1.0f}});
    CHECK(s.removeGroup("main"));
    CHECK(s.groups().empty());
    CHECK(outputOf(s, "t2") == "out:1-2");  // where Main went
    s.play();
    auto out = render(s, 2, 9600);
    CHECK(peak(out[0], 4800) > 0.01f);
    std::string error;
    const std::string g = s.addGroup("Synths", "sum", {"t2"}, error);
    REQUIRE_MESSAGE(!g.empty(), error);
    CHECK(groupOf(s, g).output == "out:1-2");
    CHECK(outputOf(s, "t2") == g);
    CHECK(s.setOutput("t2", "none"));
    out = render(s, 2, 9600);
    CHECK(peak(out[0], 4800) < 1e-6f);
}

TEST_CASE("groups nest, refuse to go into themselves, and ungroup into their parent") {
    Session s;
    std::string error;
    const std::string drums = s.addGroup("Drums", "sum", {"t1"}, error);
    const std::string band = s.addGroup("Band", "sum", {drums, "t2"}, error);
    REQUIRE(!band.empty());
    CHECK(groupOf(s, band).output == "main");
    CHECK(groupOf(s, drums).output == band);
    CHECK(groupOf(s, band).members == std::vector<std::string>{"t2", drums});
    // Parents come before their children.
    const auto gs = s.groups();
    REQUIRE(gs.size() == 3);
    CHECK(gs[0].id == "main");
    CHECK(gs[1].id == band);
    CHECK(gs[2].id == drums);
    CHECK_FALSE(s.setOutput(band, drums, error));
    CHECK(error.find("itself") != std::string::npos);
    CHECK_FALSE(s.setOutput(band, band, error));
    CHECK_FALSE(s.setOutput("t1", "out:2-3", error));
    CHECK_FALSE(s.setOutput("t1", "nope", error));
    CHECK(s.setOutput(drums, "out:3-4", error));
    CHECK(s.removeGroup(band));
    CHECK(groupOf(s, drums).output == "out:3-4");
    CHECK(outputOf(s, "t2") == "main");
    REQUIRE(s.undo());
    CHECK(groupOf(s, band).members.size() == 1);  // drums went to 3-4 before Band was removed
    CHECK(outputOf(s, "t2") == band);
}

TEST_CASE("playback rigs: groups on different output pairs, and the mix target") {
    Session s;
    s.prepare(48000.0, 256, 0, 4);
    std::string error;
    s.addMidiClip("t2", 0.0, 16.0, {{0.0, 16.0, 60, 1.0f}});
    const std::string click = s.addGroup("Click", "sum", {"t2"}, error);
    REQUIRE(s.setOutput(click, "out:3-4", error));
    s.play();
    auto out = render(s, 4, 9600);
    CHECK(peak(out[2], 4800) > 0.01f);
    CHECK(peak(out[0], 4800) < 1e-6f);
    CHECK(s.loudness().momentary < -100.0f);  // nothing on the mix outputs
    CHECK_FALSE(s.setMixTarget("main", error));
    REQUIRE(s.setMixTarget("out:3-4", error));
    render(s, 4, 24000);
    CHECK(s.loudness().momentary > -60.0f);
    // Saved with the project.
    Session s2;
    REQUIRE(s2.loadJson(s.toJson(), "", error));
    CHECK(s2.mixTarget() == "out:3-4");
    CHECK(groupOf(s2, click).output == "out:3-4");
}

TEST_CASE("every sum group has its own loudness meter") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    std::string error;
    s.addMidiClip("t2", 0.0, 64.0, {{0.0, 64.0, 60, 1.0f}});
    const std::string band = s.addGroup("Band", "sum", {"t2"}, error);
    const std::string level = s.addGroup("Level", "vca", {}, error);
    REQUIRE_FALSE(band.empty());
    REQUIRE_FALSE(level.empty());
    LoudnessInfo l;
    REQUIRE(s.loudness(band, l));
    CHECK(l.momentary == Loudness::kSilence);
    CHECK_FALSE(s.loudness(level, l));  // vca groups have no audio of their own
    CHECK_FALSE(s.loudness("t2", l));   // tracks have plain meters
    CHECK_FALSE(s.loudness("nope", l));
    REQUIRE(s.loudness("mix", l));

    s.play();
    render(s, 2, 48000 * 4);
    REQUIRE(s.loudness(band, l));
    CHECK(l.momentary > -60.0f);
    CHECK(l.shortTerm > -60.0f);
    CHECK(l.integrated > -60.0f);
    CHECK(l.maxTruePeak >= l.maxPeak - 0.01f);
    CHECK(l.correlation > 0.5f);  // a centred synth
    LoudnessInfo main;
    REQUIRE(s.loudness("main", main));  // Band sits in Main
    CHECK(main.integrated > -60.0f);
    // The group's fader moves its meter: it measures what the group sends on.
    REQUIRE(s.setControl(band, "gain", 0.5f, error));
    REQUIRE(s.resetLoudness(band));
    render(s, 2, 48000);
    LoudnessInfo quieter;
    REQUIRE(s.loudness(band, quieter));
    CHECK(quieter.momentary < l.momentary - 3.0f);
    // Resetting one meter leaves the others.
    CHECK(quieter.maxShortTerm < -100.0f);  // less than 3 s since the reset
    REQUIRE(s.loudness("main", l));
    CHECK(l.maxShortTerm > -60.0f);
    CHECK_FALSE(s.resetLoudness(level));
    s.resetMeters();
    render(s, 2, 512);
    REQUIRE(s.loudness("main", l));
    CHECK(l.maxShortTerm < -100.0f);
}

TEST_CASE("vca groups have no audio: their fader scales the children, whose audio goes on") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    std::string error;
    s.addMidiClip("t2", 0.0, 16.0, {{0.0, 16.0, 60, 1.0f}});
    s.play();
    const float before = peak(render(s, 2, 9600)[0], 4800);
    const std::string vca = s.addGroup("Level", "vca", {"t2"}, error);
    CHECK(s.buses().size() == 1);  // only Main has audio
    CHECK(s.setControl(vca, "gain", 0.5f, error));
    const float after = peak(render(s, 2, 9600)[0], 4800);
    CHECK(after == doctest::Approx(before * 0.5f).epsilon(0.05));
    std::string e2;
    CHECK_FALSE(s.setBusSlot(vca, 0, SlotSpec{}, e2));
    // Turned into a sum group, it gets a bus.
    GroupInfo g = groupOf(s, vca);
    g.kind = "sum";
    REQUIRE_MESSAGE(s.updateGroup(g, error), error);
    CHECK(s.buses().size() == 2);
    CHECK(peak(render(s, 2, 9600)[0], 4800) == doctest::Approx(before * 0.5f).epsilon(0.05));  // its fader is the bus's
}

TEST_CASE("old projects: master becomes Main, buses become groups, vca and link groups hold their members") {
    using nlohmann::json;
    Session s;
    json j = json::parse(s.toJson());
    j["mixer"] = json::parse(R"({
        "master": {"gain": 0.5, "slots": [], "automation": [{"target": "pan", "points": [{"quarter": 0, "value": -1}]}]},
        "buses": [{"id": "b1", "name": "Verb", "gain": 0.7, "slots": []}],
        "tracks": {"t1": {"output": "master", "sends": [{"bus": "b1", "level": 0.3}]},
                   "t2": {"output": "b1"}},
        "groups": [{"id": "g1", "name": "Drums", "kind": "vca", "members": ["t1"], "gain": 0.25, "muted": true},
                   {"id": "g2", "name": "Pair", "kind": "link", "members": ["t1", "t2"]}],
        "controls": {"master": [{"id": "param:0:x", "target": "value:x", "kind": "knob"}]},
        "learn": [{"strip": "master", "control": "gain", "channel": 1, "cc": 7}]
    })");
    std::string error;
    Session o;
    REQUIRE_MESSAGE(o.loadJson(j.dump(), "", error), error);
    const GroupInfo main = groupOf(o, "main");
    CHECK(main.name == "Main");
    CHECK(main.output == "out:1-2");
    CHECK(main.gain == doctest::Approx(0.5f));
    StripInfo info;
    REQUIRE(o.stripInfo("main", info));
    CHECK(info.automation.size() == 1);
    CHECK(groupOf(o, "b1").output == "main");
    CHECK(groupOf(o, "b1").name == "Verb");
    const GroupInfo drums = groupOf(o, "g1");
    CHECK(drums.kind == "vca");
    CHECK(drums.muted);
    CHECK(drums.gain == doctest::Approx(0.25f));
    CHECK(drums.output == "main");  // where t1 went
    const GroupInfo pair = groupOf(o, "g2");
    CHECK(pair.kind == "vca");
    CHECK(pair.link);
    CHECK(pair.gain == doctest::Approx(1.0f));
    CHECK(pair.output == "g1");  // t1's place by then
    CHECK(outputOf(o, "t1") == "g2");
    CHECK(outputOf(o, "t2") == "g2");  // moved out of b1 into the link group
    REQUIRE(o.stripInfo("t1", info));
    CHECK(info.sends[0].bus == "b1");
    bool learned = false;
    for (const auto& c : o.controls("main")) learned = learned || c.learned == "ch1 cc7";
    CHECK(learned);
    // Saved again in the new form, and loaded the same.
    const std::string again = o.toJson();
    CHECK(json::parse(again)["mixer"]["routing"] == 2);
    Session o2;
    REQUIRE(o2.loadJson(again, "", error));
    CHECK(o2.toJson() == again);
}

TEST_CASE("signal groups: intensity scales level lanes, mute sends defaults, the group's port is used") {
    Session s;
    std::string error;
    PortInfo p;
    p.id = "dmx";
    p.owner = "me";
    p.rateHz = 40.0;
    REQUIRE(s.registerPort(p, error));
    const std::string id = s.addSignalTrack("");
    SignalTrack sig = s.state().tracks.back().signal;
    sig.port.clear();  // takes the group's
    SignalLane dim;
    dim.id = "dim";
    dim.max = 255.0;
    dim.level = true;
    dim.points = {{0.0, 200.0}};
    SignalLane pan;
    pan.id = "pan";
    pan.max = 255.0;
    pan.points = {{0.0, 100.0}};
    sig.lanes = {dim, pan};
    REQUIRE(s.setSignalTrack(id, sig, error));
    const std::string lights = s.addGroup("Lights", "vca", {id}, error);
    REQUIRE(!lights.empty());
    const GroupInfo g = groupOf(s, lights);
    CHECK(g.holdsSignal);
    CHECK_FALSE(g.holdsAudio);
    // A group of lights shows an intensity fader, not dB.
    const auto controls = s.controls(lights);
    REQUIRE_FALSE(controls.empty());
    CHECK(controls[0].spec.id == "intensity");
    CHECK(controls[0].spec.main);
    CHECK(controls[0].spec.unit == "%");

    std::vector<PortFrame> frames;
    s.setPortSink([&](const PortFrame& f) { frames.push_back(f); });
    s.pumpSignals(1000.0);
    REQUIRE_FALSE(frames.empty());
    CHECK(frames.back().values.empty());  // no port on the track or its group yet
    GroupInfo withPort = g;
    withPort.port = "dmx";
    REQUIRE(s.updateGroup(withPort, error));
    s.pumpSignals(2000.0);
    REQUIRE_FALSE(frames.empty());
    REQUIRE(frames.back().values.size() == 2);
    CHECK(frames.back().values[0].value == doctest::Approx(200.0));
    REQUIRE(s.setControl(lights, "intensity", 0.5f, error));
    frames.clear();
    s.pumpSignals(3000.0);
    CHECK(frames.back().values[0].value == doctest::Approx(100.0));  // the dimmer, halved
    CHECK(frames.back().values[1].value == doctest::Approx(100.0));  // pan untouched
    REQUIRE(s.setControl(lights, "mute", 1.0f, error));
    frames.clear();
    s.pumpSignals(4000.0);
    CHECK(frames.back().values[0].value == doctest::Approx(0.0));
    CHECK(frames.back().values[1].value == doctest::Approx(0.0));
    s.removeOwned("me");
}

TEST_CASE("export bounces the groups asked for, and stems skip the group that is the mix") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    std::string error;
    s.addMidiClip("t2", 0.0, 2.0, {{0.0, 1.0, 60, 0.9f}});
    const std::string synths = s.addGroup("Synths", "sum", {"t2"}, error);
    const auto dir = std::filesystem::temp_directory_path() / "signalbox-groups-export";
    std::filesystem::remove_all(dir);
    ExportOptions o;
    o.folder = dir.string();
    o.name = "song";
    o.mix = false;
    o.groups = {synths};
    o.tailSeconds = 0.5;
    REQUIRE_MESSAGE(s.startExport(o, error), error);
    for (int i = 0; i < 2000 && s.exportStatus().running; ++i) s.idle();
    ExportStatus st = s.exportStatus();
    REQUIRE_MESSAGE(st.error.empty(), st.error);
    REQUIRE(st.files.size() == 1);
    CHECK(std::filesystem::path(st.files[0]).filename() == "song - Synths.wav");
    AudioData a;
    REQUIRE(readWav(st.files[0], a, error));
    CHECK(peak(a.channels[0]) > 0.01f);

    o.groups = {"nope"};
    CHECK_FALSE(s.startExport(o, error));
    o.groups.clear();
    o.mix = true;
    o.stems = true;
    REQUIRE(s.startExport(o, error));
    for (int i = 0; i < 2000 && s.exportStatus().running; ++i) s.idle();
    st = s.exportStatus();
    REQUIRE_MESSAGE(st.error.empty(), st.error);
    CHECK(st.files.size() == 4);  // mix, two tracks, Synths (Main is the mix)
    std::filesystem::remove_all(dir);
}

}  // TEST_SUITE
