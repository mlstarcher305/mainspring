// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Modulators on mixer strips: they move gain, pan, sends and device
// parameters on top of the hand-set or automated value.
#include <cmath>
#include <doctest/doctest.h>
#include <vector>

#include "signalbox/Modulator.h"
#include "signalbox/Session.h"

using namespace signalbox;

namespace {

void run(Session& s, double seconds) {
    std::vector<float> a(256), b(256);
    float* out[2] = {a.data(), b.data()};
    for (int done = 0; done < static_cast<int>(seconds * 48000.0); done += 256) {
        s.process(nullptr, 0, out, 2, 256);
        s.idle();
    }
}

// An effect with one parameter, "level" (0..10, default 2), that remembers
// what it was last set to and how often.
struct Knob final : Processor {
    void prepare(double, int) override {}
    void process(float* const*, int, int, std::span<const MidiEvent>, const TimeInfo&) override {}
    std::vector<ParameterInfo> parameters() const override {
        ParameterInfo p;
        p.id = "level";
        p.name = "Level";
        p.min = 0.0f;
        p.max = 10.0f;
        p.defaultValue = 2.0f;
        return {p};
    }
    void setParameter(int, float v) override {
        value = v;
        ++sets;
    }
    const char* name() const override { return "knob"; }
    float value = 2.0f;
    int sets = 0;
};

// An instrument that plays a steady 0.5, notes or not.
struct Steady final : Processor {
    void prepare(double, int) override {}
    void process(float* const* audio, int channels, int frames, std::span<const MidiEvent>, const TimeInfo&) override {
        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < frames; ++i) audio[c][i] += 0.5f;
    }
    bool isInstrument() const override { return true; }
    const char* name() const override { return "steady"; }
};

struct Rig {
    Session s;
    Knob* knob = nullptr;
    Rig() {
        s.registerSlotLoader("knob", [this](const SlotSpec&, double, int) {
            SlotLoadResult r;
            auto p = std::make_unique<Knob>();
            knob = p.get();
            r.processor = std::move(p);
            return r;
        }, true);
        s.registerSlotLoader("steady", [](const SlotSpec&, double, int) {
            SlotLoadResult r;
            r.processor = std::make_unique<Steady>();
            return r;
        }, true);
        s.prepare(48000.0, 256, 0, 2);
    }
};

ModulatorInfo mod(const std::string& type, std::map<std::string, float> settings = {}, std::vector<ModRouteInfo> routes = {}) {
    ModulatorInfo m;
    m.type = type;
    m.settings = std::move(settings);
    m.routes = std::move(routes);
    return m;
}

}  // namespace

TEST_SUITE("modulation") {

TEST_CASE("a modulator moves gain, pan and a device parameter on top of the hand-set value") {
    Rig rig;
    Session& s = rig.s;
    std::string error;
    REQUIRE(s.setSlot("t2", 1, {"knob", "", "", "", ""}));
    REQUIRE(rig.knob);
    REQUIRE(s.setGain("t2", 0.8f));
    // A signal modulator held at 1: its output is its value.
    REQUIRE_MESSAGE(s.setModulators("t2", {mod("signal", {{"value", 1.0f}}, {{"gain", -0.5f}, {"pan", 0.25f}, {"param:1:level", 0.5f}})}, error), error);
    auto mods = s.modulators("t2");
    REQUIRE(mods.size() == 1);
    CHECK(mods[0].id == "m1");
    run(s, 0.1);
    StripInfo info;
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.gainNow == doctest::Approx(0.4f));
    CHECK(info.panNow == doctest::Approx(0.25f));
    CHECK(rig.knob->value == doctest::Approx(7.0f));  // 2 + 0.5 of a range of 10
    CHECK(s.modulators("t2")[0].now == doctest::Approx(1.0f));
    // A steady modulator sends the parameter once, not every block.
    const int sets = rig.knob->sets;
    run(s, 0.1);
    CHECK(rig.knob->sets == sets);

    // The hand-set value is what it moves from, and it stays in range.
    REQUIRE(s.setParameter("t2", 1, "level", 4.0f, error));
    run(s, 0.05);
    CHECK(rig.knob->value == doctest::Approx(9.0f));
    REQUIRE(s.routeModulator("t2", "m1", "param:1:level", 1.0f, error));
    run(s, 0.05);
    CHECK(rig.knob->value == doctest::Approx(10.0f));
    // Depth scales every route; off stops it.
    REQUIRE(s.setModulatorSetting("t2", "m1", "depth", 0.5f, error));
    run(s, 0.05);
    CHECK(rig.knob->value == doctest::Approx(9.0f));
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.gainNow == doctest::Approx(0.6f));
    REQUIRE(s.setModulatorSetting("t2", "m1", "on", 0.0f, error));
    run(s, 0.05);
    CHECK(rig.knob->value == doctest::Approx(4.0f));
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.gainNow == doctest::Approx(0.8f));
    REQUIRE(s.setModulatorSetting("t2", "m1", "on", 1.0f, error));
    run(s, 0.05);
    CHECK(rig.knob->value == doctest::Approx(9.0f));

    // An automation lane on the same parameter is the base instead.
    REQUIRE(s.setAutomation("t2", "param:1:level", {{0.0, 1.0f}}, error));
    run(s, 0.05);
    CHECK(rig.knob->value == doctest::Approx(6.0f));
    REQUIRE(s.setAutomation("t2", "param:1:level", {}, error));

    // Taking the route away puts the parameter back where the hand left it.
    REQUIRE(s.routeModulator("t2", "m1", "param:1:level", 0.0f, error));
    run(s, 0.05);
    CHECK(rig.knob->value == doctest::Approx(4.0f));
    CHECK(s.modulators("t2")[0].routes.size() == 2);

    // Checks.
    CHECK_FALSE(s.routeModulator("t2", "m1", "mute", 0.5f, error));
    CHECK_FALSE(s.routeModulator("t2", "m1", "param:1:nothing", 0.5f, error));
    CHECK_FALSE(s.routeModulator("t2", "m9", "gain", 0.5f, error));
    CHECK_FALSE(s.setModulatorSetting("t2", "m1", "rate", 2.0f, error));  // a signal modulator has no rate
    CHECK(s.addModulator("t2", "wobble", error).empty());
    CHECK_FALSE(s.setModulators("nope", {}, error));
}

TEST_CASE("a modulator's own settings are strip controls and automation lanes") {
    Rig rig;
    Session& s = rig.s;
    std::string error;
    REQUIRE(s.setGain("t2", 1.0f));
    // A signal modulator: its output is its value, here taking the gain down by up to half.
    REQUIRE_MESSAGE(s.setModulators("t2", {mod("signal", {{"value", 0.0f}}, {{"gain", -0.5f}})}, error), error);
    StripInfo info;
    auto gain = [&] {
        REQUIRE(s.stripInfo("t2", info));
        return info.gainNow;
    };
    run(s, 0.05);
    CHECK(gain() == doctest::Approx(1.0f));

    // As a strip control: pinned with the setting's name and range, set like any other.
    ControlSpec spec;
    spec.id = spec.target = "mod:m1:value";
    REQUIRE_MESSAGE(s.pinControl("t2", spec, error), error);
    const ControlInfo* pinned = nullptr;
    auto controls = s.controls("t2");
    for (const auto& c : controls)
        if (c.spec.target == "mod:m1:value") pinned = &c;
    REQUIRE(pinned);
    CHECK(pinned->spec.label.find("signal 1") == 0);
    CHECK(pinned->spec.max == doctest::Approx(1.0f));
    REQUIRE_MESSAGE(s.setControl("t2", "mod:m1:value", 1.0f, error), error);
    run(s, 0.05);
    CHECK(gain() == doctest::Approx(0.5f));
    CHECK(s.modulators("t2")[0].settings.at("value") == doctest::Approx(1.0f));
    REQUIRE(s.setControl("t2", "mod:m1:value", 0.0f, error));

    // As a lane: the value steps to 1 at the second quarter, and the hand value comes back at the start.
    REQUIRE_MESSAGE(s.setAutomation("t2", "mod:m1:value", {{0.0, 0.0f, true, 0.0f}, {1.0, 1.0f, true, 0.0f}}, error), error);
    s.play();
    run(s, 0.25);
    CHECK(gain() == doctest::Approx(1.0f));
    run(s, 0.5);  // past the second quarter at 120 BPM
    CHECK(gain() == doctest::Approx(0.5f));
    // The setting itself is where the hand left it: the lane plays over it.
    CHECK(s.modulators("t2")[0].settings.at("value") == doctest::Approx(0.0f));
    // A move by hand while the lane plays takes over until automation is re-enabled.
    REQUIRE(s.setModulatorSetting("t2", "m1", "value", 0.5f, error));
    run(s, 0.05);
    CHECK(gain() == doctest::Approx(0.75f));
    REQUIRE(s.reenableAutomation("t2", "mod:m1:value"));
    run(s, 0.05);
    CHECK(gain() == doctest::Approx(0.5f));
    s.stop();
    s.stop();
    run(s, 0.05);
    CHECK(gain() == doctest::Approx(1.0f));

    // What the modulator has no setting for, or a value out of range, is refused.
    CHECK_FALSE(s.setAutomation("t2", "mod:m1:wobble", {{0.0, 0.0f, false, 0.0f}}, error));
    CHECK_FALSE(s.setAutomation("t2", "mod:m9:value", {{0.0, 0.0f, false, 0.0f}}, error));
    CHECK_FALSE(s.setAutomation("t2", "mod:m1:value", {{0.0, 7.0f, false, 0.0f}}, error));
    spec.id = spec.target = "mod:m1:wobble";
    CHECK_FALSE(s.pinControl("t2", spec, error));

    // The lane is saved; removing the modulator takes its lane and its control along.
    Session again;
    again.prepare(48000.0, 256, 0, 2);
    REQUIRE_MESSAGE(again.loadJson(s.toJson(), "", error), error);
    REQUIRE(again.stripInfo("t2", info));
    REQUIRE(info.automation.size() == 1);
    CHECK(info.automation[0].target == "mod:m1:value");
    REQUIRE(s.removeModulator("t2", "m1", error));
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.automation.empty());
    for (const auto& c : s.controls("t2")) CHECK(c.spec.target != "mod:m1:value");
}

TEST_CASE("modulators are saved with the project, undoable, and follow their slot") {
    Rig rig;
    Session& s = rig.s;
    std::string error;
    REQUIRE(s.setSlot("t2", 1, {"knob", "", "", "", ""}));
    REQUIRE(s.setSlot("t2", 2, {"knob", "", "", "", ""}));
    const std::string id = s.addModulator("t2", "lfo", error);
    REQUIRE(id == "m1");
    REQUIRE(s.setModulatorSetting("t2", id, "rate", 3.0f, error));
    REQUIRE(s.routeModulator("t2", id, "param:2:level", 0.3f, error));
    REQUIRE(s.routeModulator("t2", id, "send:1", -0.2f, error));
    const std::string steps = s.addModulator("t2", "steps", error);
    CHECK(steps == "m2");
    REQUIRE(s.setModulatorSetting("t2", steps, "s2", 0.9f, error));

    Rig other;
    REQUIRE(other.s.loadJson(s.toJson(), "", error));
    auto mods = other.s.modulators("t2");
    REQUIRE(mods.size() == 2);
    CHECK(mods[0].type == "lfo");
    CHECK(mods[0].settings.at("rate") == doctest::Approx(3.0f));
    REQUIRE(mods[0].routes.size() == 2);
    CHECK(mods[0].routes[0].target == "param:2:level");
    CHECK(mods[0].routes[0].amount == doctest::Approx(0.3f));
    CHECK(mods[1].settings.at("s2") == doctest::Approx(0.9f));
    // New ids carry on after the saved ones.
    CHECK(other.s.addModulator("t2", "random", error) == "m3");

    // Moving the device moves the route; removing it drops the route.
    REQUIRE(s.moveSlot("t2", 2, 1, error));
    CHECK(s.modulators("t2")[0].routes[0].target == "param:1:level");
    REQUIRE(s.removeSlot("t2", 1, error));
    mods = s.modulators("t2");
    REQUIRE(mods[0].routes.size() == 1);
    CHECK(mods[0].routes[0].target == "send:1");
    REQUIRE(s.undo());
    CHECK(s.modulators("t2")[0].routes.size() == 2);

    REQUIRE(s.removeModulator("t2", id, error));
    CHECK(s.modulators("t2").size() == 1);
    REQUIRE(s.undo());
    CHECK(s.modulators("t2").size() == 2);
    // A removed modulator's id is not given out again.
    REQUIRE(s.removeModulator("t2", steps, error));
    CHECK(s.addModulator("t2", "lfo", error) == "m3");

    // Groups take modulators too, but have no sends.
    const std::string main = s.groups().front().id;
    const std::string g = s.addModulator(main, "lfo", error);
    REQUIRE_MESSAGE(!g.empty(), error);
    CHECK(s.routeModulator(main, g, "gain", 0.5f, error));
    CHECK_FALSE(s.routeModulator(main, g, "send:0", 0.5f, error));
}

TEST_CASE("an LFO swings, an envelope follows the notes, a follower hears another track, a signal follows a lane") {
    Rig rig;
    Session& s = rig.s;
    std::string error;
    REQUIRE(s.setSlot("t2", 0, {"steady", "", "", "", ""}));

    // Free LFO at 5 Hz: over a second its output covers most of -1..1.
    const std::string lfo = s.addModulator("t1", "lfo", error);
    REQUIRE(s.setModulatorSetting("t1", lfo, "sync", 0.0f, error));
    REQUIRE(s.setModulatorSetting("t1", lfo, "rate", 5.0f, error));
    float lo = 1.0f, hi = -1.0f;
    for (int i = 0; i < 100; ++i) {
        run(s, 0.01);
        const float now = s.modulators("t1")[0].now;
        lo = std::min(lo, now);
        hi = std::max(hi, now);
    }
    CHECK(lo < -0.8f);
    CHECK(hi > 0.8f);

    // A follower on t1 listening to t2, which plays a steady 0.5.
    ModulatorInfo f = mod("follower", {{"gain", 1.0f}, {"attack", 1.0f}});
    f.source = "t2";
    auto mods = s.modulators("t1");
    mods.push_back(f);
    REQUIRE_MESSAGE(s.setModulators("t1", mods, error), error);
    run(s, 0.3);
    CHECK(s.modulators("t1")[1].now == doctest::Approx(0.5f).epsilon(0.05));
    f.source = "t9";
    mods.back() = f;
    CHECK_FALSE(s.setModulators("t1", mods, error));

    // An envelope on t2 opens while its clip's note sounds and closes after.
    const std::string env = s.addModulator("t2", "envelope", error);
    REQUIRE(s.setModulatorSetting("t2", env, "attack", 5.0f, error));
    REQUIRE(s.setModulatorSetting("t2", env, "sustain", 1.0f, error));
    REQUIRE(s.setModulatorSetting("t2", env, "release", 40.0f, error));
    s.addMidiClip("t2", 0.0, 4.0, {{0.0, 1.0, 60, 1.0f}});
    run(s, 0.1);
    CHECK(s.modulators("t2")[0].now == doctest::Approx(0.0f));
    s.play();
    run(s, 0.25);  // 120 BPM: the note lasts half a second
    CHECK(s.modulators("t2")[0].now > 0.9f);
    run(s, 0.75);
    CHECK(s.modulators("t2")[0].now < 0.05f);
    s.stop();

    // A signal modulator following a curve lane of a signal track.
    const std::string sig = s.addSignalTrack("");
    REQUIRE(!sig.empty());
    SignalLane lane;
    lane.id = "ramp";
    lane.max = 200.0;
    lane.points = {{0.0, 0.0}, {4.0, 200.0}};
    REQUIRE_MESSAGE(s.setSignalLane(sig, lane, error), error);
    ModulatorInfo follow = mod("signal", {}, {{"gain", 1.0f}});
    follow.source = sig + ":ramp";
    REQUIRE_MESSAGE(s.setModulators("t2", {follow}, error), error);
    s.locateSeconds(1.0);  // 2 quarters in: half way up the ramp
    run(s, 0.05);
    CHECK(s.modulators("t2")[0].now == doctest::Approx(0.5f).epsilon(0.02));
    // Editing the lane reaches the modulator.
    lane.points = {{0.0, 200.0}};
    REQUIRE(s.setSignalLane(sig, lane, error));
    run(s, 0.05);
    CHECK(s.modulators("t2")[0].now == doctest::Approx(1.0f));
    follow.source = sig + ":nothing";
    CHECK_FALSE(s.setModulators("t2", {follow}, error));
    // Removing the track it follows switches the modulator off.
    REQUIRE(s.removeTrack(sig));
    CHECK(s.modulators("t2")[0].source.empty());
    CHECK(s.modulators("t2")[0].settings.at("on") == doctest::Approx(0.0f));
    run(s, 0.05);
    StripInfo info;
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.gainNow == doctest::Approx(s.state().tracks[1].gain));
}

TEST_CASE("a follower on a track moves the intensity of a group of lights") {
    Rig rig;
    Session& s = rig.s;
    std::string error;
    REQUIRE(s.setSlot("t2", 0, {"steady", "", "", "", ""}));  // t2 plays a steady 0.5
    PortInfo port;
    port.id = "dmx";
    port.owner = "me";
    port.rateHz = 40.0;
    REQUIRE_MESSAGE(s.registerPort(port, error), error);
    const std::string sig = s.addSignalTrack("");
    REQUIRE(!sig.empty());
    SignalLane dim;
    dim.id = "dim";
    dim.max = 200.0;
    dim.level = true;
    dim.points = {{0.0, 200.0}};
    REQUIRE_MESSAGE(s.setSignalLane(sig, dim, error), error);
    const std::string lights = s.addGroup("Lights", "vca", {sig}, error);
    REQUIRE(!lights.empty());
    GroupInfo g;
    for (const auto& x : s.groups())
        if (x.id == lights) g = x;
    g.port = "dmx";
    REQUIRE_MESSAGE(s.updateGroup(g, error), error);
    REQUIRE(s.setControl(lights, "intensity", 0.0f, error));  // dark until the music plays

    std::vector<PortFrame> frames;
    s.setPortSink([&](const PortFrame& f) { frames.push_back(f); });
    auto dimNow = [&](double atMs) {
        frames.clear();
        s.pumpSignals(1.0e13 + atMs);  // far past the wall clock run() pumps with
        REQUIRE_FALSE(frames.empty());
        for (const auto& v : frames.back().values)
            if (v.lane == "dim") return v.value;
        return -1.0;
    };
    CHECK(dimNow(1000.0) == doctest::Approx(0.0));

    // The follower sits on the track it hears; its route names the group.
    const std::string f = s.addModulator("t2", "follower", error);
    REQUIRE(s.setModulatorSetting("t2", f, "attack", 1.0f, error));
    REQUIRE_MESSAGE(s.routeModulator("t2", f, "intensity:" + lights, 1.0f, error), error);
    run(s, 0.3);
    CHECK(dimNow(2000.0) == doctest::Approx(100.0).epsilon(0.05));  // 0 + 0.5, of 200
    // Half the amount, half the light; a negative amount dims from the hand value.
    REQUIRE(s.routeModulator("t2", f, "intensity:" + lights, 0.5f, error));
    run(s, 0.05);
    CHECK(dimNow(3000.0) == doctest::Approx(50.0).epsilon(0.05));
    REQUIRE(s.setControl(lights, "intensity", 1.0f, error));
    REQUIRE(s.routeModulator("t2", f, "intensity:" + lights, -1.0f, error));
    run(s, 0.05);
    CHECK(dimNow(4000.0) == doctest::Approx(100.0).epsilon(0.05));
    // Switched off, it leaves the lights alone.
    REQUIRE(s.setModulatorSetting("t2", f, "on", 0.0f, error));
    CHECK(dimNow(5000.0) == doctest::Approx(200.0));
    REQUIRE(s.setModulatorSetting("t2", f, "on", 1.0f, error));

    // It is saved, a group that is not there is refused, and so is a vca group as the home.
    CHECK(s.toJson().find("intensity:" + lights) != std::string::npos);
    CHECK_FALSE(s.routeModulator("t2", f, "intensity:g99", 1.0f, error));
    ModulatorInfo lfo = mod("lfo", {}, {{"intensity:" + lights, 0.5f}});
    CHECK_FALSE(s.setModulators(lights, {lfo}, error));
    // Removing the group removes the route.
    REQUIRE(s.removeGroup(lights));
    CHECK(s.modulators("t2")[0].routes.empty());
    s.removeOwned("me");
}

}

TEST_CASE("Modulator settings say what their numbers are in, and rates and times turn by ratio") {
    auto setting = [](ModType type, const std::string& id) {
        for (const auto& p : modSettings(type, 0))
            if (p.id == id) return p;
        FAIL("no setting " << id);
        return ParameterInfo{};
    };
    const auto rate = setting(ModType::Lfo, "rate");
    CHECK(rate.name == "Rate");
    CHECK(rate.unit == "Hz");
    CHECK(rate.mid == doctest::Approx(2.0f));
    const auto release = setting(ModType::Envelope, "release");
    CHECK(release.name == "Release");
    CHECK(release.unit == "ms");
    CHECK(release.mid == doctest::Approx(1000.0f));
    CHECK(setting(ModType::Follower, "attack").unit == "ms");
    CHECK(setting(ModType::Lfo, "depth").unit.empty());
    CHECK_FALSE(setting(ModType::Lfo, "depth").skewed());

    // Pinned to the strip, a modulator's rate keeps its unit and its middle.
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    std::string error;
    const std::string id = s.addModulator("t2", "lfo", error);
    REQUIRE_MESSAGE(!id.empty(), error);
    ControlSpec c;
    c.target = "mod:" + id + ":rate";
    REQUIRE_MESSAGE(s.pinControl("t2", c, error), error);
    for (const auto& x : s.controls("t2"))
        if (x.spec.target == c.target) {
            CHECK(x.spec.unit == "Hz");
            CHECK(x.spec.mid == doctest::Approx(2.0f));
        }
}
