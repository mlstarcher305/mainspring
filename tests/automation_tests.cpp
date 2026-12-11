// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Automation: curves, modes (off, read, touch, latch, write), overriding by
// hand and re-enabling, recording, lanes for any control, and automation
// that follows moved clips.

#include <cmath>
#include <doctest/doctest.h>
#include <vector>

#include "signalbox/Session.h"

using namespace signalbox;

namespace {

// Runs a session for `seconds` (its transport as it is).
void run(Session& s, double seconds) {
    std::vector<float> a(256), b(256);
    float* out[2] = {a.data(), b.data()};
    for (int done = 0; done < static_cast<int>(seconds * 48000.0); done += 256) {
        s.process(nullptr, 0, out, 2, 256);
        s.idle();
    }
}

const AutomationLaneInfo* laneOf(const StripInfo& info, const std::string& target) {
    for (const auto& l : info.automation)
        if (l.target == target) return &l;
    return nullptr;
}

double quarterNow(Session& s) { return s.state().clocks[0].quarter; }

float gainNow(Session& s, const std::string& strip) {
    StripInfo info;
    s.stripInfo(strip, info);
    return info.gainNow;
}

Session& fresh(Session& s) {
    s.prepare(48000.0, 256, 0, 2);
    s.setTempo(s.state().clocks[0].id, 120.0);  // a quarter is half a second
    return s;
}

}  // namespace

TEST_SUITE("automation") {

TEST_CASE("ramps bend with a curve; steps hold") {
    std::vector<AutomationPoint> pts{{0.0, 0.0f, false, 0.0f}, {4.0, 1.0f, false, 0.0f}};
    CHECK(automationValueAt(pts, 2.0) == doctest::Approx(0.5f));
    pts[0].curve = 0.8f;  // slow start
    CHECK(automationValueAt(pts, 2.0) < 0.2f);
    pts[0].curve = -0.8f;  // fast start
    CHECK(automationValueAt(pts, 2.0) > 0.8f);
    CHECK(automationValueAt(pts, 4.0) == doctest::Approx(1.0f));
    pts[0].step = true;
    CHECK(automationValueAt(pts, 3.9) == doctest::Approx(0.0f));
    CHECK(automationValueAt({}, 1.0) == 0.0f);
}

TEST_CASE("moving an automated control by hand overrides its lane until re-enabled") {
    Session s;
    fresh(s);
    std::string error;
    REQUIRE(s.setAutomation("t2", "gain", {{0.0, 0.25f}, {100.0, 0.25f}}, error));
    s.play();
    run(s, 0.2);
    CHECK(gainNow(s, "t2") == doctest::Approx(0.25f));
    CHECK_FALSE(s.automationOverridden());

    REQUIRE(s.setGain("t2", 1.0f));
    run(s, 0.1);
    CHECK(gainNow(s, "t2") == doctest::Approx(1.0f));
    CHECK(s.automationOverridden());
    StripInfo info;
    REQUIRE(s.stripInfo("t2", info));
    REQUIRE(info.overridden.size() == 1);
    CHECK(info.overridden[0] == "gain");
    // The control no longer shows as automated.
    for (const auto& c : s.controls("t2"))
        if (c.spec.target == "gain") CHECK_FALSE(c.automated);

    // Kept with the project.
    Session s2;
    fresh(s2);
    REQUIRE(s2.loadJson(s.toJson(), "", error));
    CHECK(s2.automationOverridden());

    CHECK(s.reenableAutomation());
    CHECK_FALSE(s.reenableAutomation());
    run(s, 0.1);
    CHECK(gainNow(s, "t2") == doctest::Approx(0.25f));

    // Off: lanes are kept but don't play, and a hand move overrides nothing.
    REQUIRE(s.setAutomationMode("t2", AutomationMode::Off, error));
    REQUIRE(s.setGain("t2", 0.5f));
    run(s, 0.1);
    CHECK(gainNow(s, "t2") == doctest::Approx(0.5f));
    CHECK_FALSE(s.automationOverridden());
}

TEST_CASE("touch records while a control is held, then glides back to the lane") {
    Session s;
    fresh(s);
    std::string error;
    REQUIRE(s.setGain("t2", 0.8f));
    REQUIRE(s.setAutomationMode("t2", AutomationMode::Touch, error));
    s.play();
    run(s, 1.0);  // to quarter 2
    const double start = quarterNow(s);
    s.touchControl("t2", "gain", true);
    REQUIRE(s.setGain("t2", 0.2f));
    run(s, 0.5);
    REQUIRE(s.setGain("t2", 0.6f));
    run(s, 0.5);
    StripInfo info;
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.recording == std::vector<std::string>{"gain"});
    CHECK(gainNow(s, "t2") == doctest::Approx(0.6f));  // what the hand does plays while recording
    const double end = quarterNow(s);
    s.touchControl("t2", "gain", false);
    CHECK(s.undoLabel() == "Record automation");

    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.recording.empty());
    const auto* lane = laneOf(info, "gain");
    REQUIRE(lane);
    CHECK(automationValueAt(lane->points, start - 0.5) == doctest::Approx(0.8f));  // before: as it was
    CHECK(automationValueAt(lane->points, start + 0.5) == doctest::Approx(0.2f));
    CHECK(automationValueAt(lane->points, end - 0.2) == doctest::Approx(0.6f));
    CHECK(automationValueAt(lane->points, end + 1.0) == doctest::Approx(0.8f));  // glided back
    CHECK(lane->points.size() < 12);  // thinned

    REQUIRE(s.undo());
    REQUIRE(s.stripInfo("t2", info));
    CHECK_FALSE(laneOf(info, "gain"));
}

TEST_CASE("touch lets go of a control that stops moving; latch keeps writing until stop") {
    Session s;
    fresh(s);
    std::string error;
    REQUIRE(s.setAutomation("t2", "pan", {{0.0, -1.0f}, {64.0, -1.0f}}, error));
    REQUIRE(s.setAutomationMode("t2", AutomationMode::Latch, error));
    s.play();
    run(s, 0.5);
    REQUIRE(s.setPan("t2", 0.5f));  // no touchControl: a MIDI knob, say
    run(s, 1.5);
    StripInfo info;
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.recording.size() == 1);
    const double stopAt = quarterNow(s);
    s.stop();
    run(s, 0.02);
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.recording.empty());
    const auto* lane = laneOf(info, "pan");
    REQUIRE(lane);
    CHECK(automationValueAt(lane->points, 0.5) == doctest::Approx(-1.0f));
    CHECK(automationValueAt(lane->points, stopAt - 0.1) == doctest::Approx(0.5f));
    CHECK(automationValueAt(lane->points, stopAt + 1.0) == doctest::Approx(-1.0f));
    CHECK(automationValueAt(lane->points, 40.0) == doctest::Approx(-1.0f));
}

TEST_CASE("write flattens every lane from play to stop, then latches") {
    Session s;
    fresh(s);
    std::string error;
    REQUIRE(s.setAutomation("t2", "gain", {{0.0, 0.0f}, {8.0, 1.0f}}, error));
    REQUIRE(s.setAutomationMode("t2", AutomationMode::Write, error));
    s.locateSeconds(1.0);  // quarter 2: the lane is at 0.25
    s.play();
    run(s, 1.0);
    s.stop();
    run(s, 0.02);
    StripInfo info;
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.automationMode == AutomationMode::Latch);
    const auto* lane = laneOf(info, "gain");
    REQUIRE(lane);
    CHECK(automationValueAt(lane->points, 1.0) == doctest::Approx(0.125f));  // before the pass: kept
    CHECK(automationValueAt(lane->points, 3.0) == doctest::Approx(0.25f).epsilon(0.02));  // held flat
    CHECK(automationValueAt(lane->points, 7.0) == doctest::Approx(0.875f));  // after the glide: the old ramp
}

TEST_CASE("show-safe never records; a hand move only overrides") {
    Session s;
    fresh(s);
    std::string error;
    REQUIRE(s.setAutomation("t2", "gain", {{0.0, 0.25f}}, error));
    REQUIRE(s.setAutomationMode("t2", AutomationMode::Latch, error));
    s.setShowSafe(true);
    s.play();
    run(s, 0.2);
    REQUIRE(s.setGain("t2", 1.0f));
    run(s, 0.5);
    StripInfo info;
    REQUIRE(s.stripInfo("t2", info));
    CHECK(info.recording.empty());
    CHECK(info.overridden.size() == 1);
    s.stop();
    run(s, 0.02);
    REQUIRE(s.stripInfo("t2", info));
    CHECK(laneOf(info, "gain")->points.size() == 1);
}

TEST_CASE("automation follows moved and duplicated clips") {
    Session s;
    fresh(s);
    std::string error;
    const std::string clip = s.addMidiClip("t2", 4.0, 4.0);
    REQUIRE_FALSE(clip.empty());
    REQUIRE(s.setAutomation("t2", "pan", {{0.0, 0.0f}, {5.0, 1.0f}, {6.0, -1.0f}, {12.0, 0.0f}}, error));
    CHECK(s.automationFollowsClips());
    REQUIRE(s.moveClip("t2", clip, 12.0));
    StripInfo info;
    REQUIRE(s.stripInfo("t2", info));
    auto pts = laneOf(info, "pan")->points;
    CHECK(automationValueAt(pts, 13.0) == doctest::Approx(1.0f));
    CHECK(automationValueAt(pts, 14.0) == doctest::Approx(-1.0f));
    CHECK(automationValueAt(pts, 2.0) == doctest::Approx(0.4f));  // before the old place: unchanged
    REQUIRE(s.undo());
    REQUIRE(s.stripInfo("t2", info));
    CHECK(automationValueAt(laneOf(info, "pan")->points, 5.0) == doctest::Approx(1.0f));

    const std::string copy = s.duplicateClip("t2", clip, 20.0);
    REQUIRE_FALSE(copy.empty());
    REQUIRE(s.stripInfo("t2", info));
    pts = laneOf(info, "pan")->points;
    CHECK(automationValueAt(pts, 5.0) == doctest::Approx(1.0f));   // the original stays
    CHECK(automationValueAt(pts, 21.0) == doctest::Approx(1.0f));  // and the copy has it too
    CHECK(automationValueAt(pts, 22.0) == doctest::Approx(-1.0f));

    s.setAutomationFollowsClips(false);
    REQUIRE(s.moveClip("t2", clip, 30.0));
    REQUIRE(s.stripInfo("t2", info));
    CHECK(automationValueAt(laneOf(info, "pan")->points, 5.0) == doctest::Approx(1.0f));
    Session s2;
    fresh(s2);
    REQUIRE(s2.loadJson(s.toJson(), "", error));
    CHECK_FALSE(s2.automationFollowsClips());
}

TEST_CASE("any control can have a lane: values, ports and slot mix play from the message thread") {
    Session s;
    fresh(s);
    std::string error;
    std::vector<std::pair<std::string, float>> heard;
    s.setControlHook([&](const std::string& strip, const std::string& target, float v) {
        if (strip == "t2") heard.push_back({target, v});
        return true;
    });
    REQUIRE(s.setAutomation("t2", "value:brightness", {{0.0, 0.0f}, {4.0, 10.0f}}, error));
    CHECK_FALSE(s.setAutomation("t2", "intensity", {{0.0, 0.5f}}, error));  // groups only
    CHECK_FALSE(s.setAutomation("t2", "mix:1", {{0.0, 2.0f}}, error));     // 0..1
    REQUIRE(s.setAutomation("t2", "mix:1", {{0.0, 0.5f}}, error));
    s.play();
    run(s, 1.0);
    REQUIRE_FALSE(heard.empty());
    CHECK(heard.back().first == "value:brightness");
    CHECK(heard.back().second == doctest::Approx(5.0f).epsilon(0.05));
    // A hand value overrides it like any other control.
    ControlSpec c;
    c.target = "value:brightness";
    c.max = 10.0f;
    REQUIRE(s.pinControl("t2", c, error));
    REQUIRE(s.setControl("t2", "value:brightness", 7.0f, error));
    const size_t n = heard.size();
    run(s, 0.5);
    CHECK(heard.size() == n);  // the lane stays quiet
    CHECK(s.automationOverridden());
}

TEST_CASE("modes, curves and lanes on moved slots survive saving") {
    Session s;
    fresh(s);
    std::string error;
    REQUIRE(s.setAutomation("t2", "param:0:tone", {{0.0, 0.1f, false, 0.5f}, {4.0, 0.9f}}, error));
    REQUIRE(s.setAutomationMode("t2", AutomationMode::Touch, error));
    Session s2;
    fresh(s2);
    REQUIRE(s2.loadJson(s.toJson(), "", error));
    StripInfo info;
    REQUIRE(s2.stripInfo("t2", info));
    CHECK(info.automationMode == AutomationMode::Touch);
    REQUIRE(laneOf(info, "param:0:tone"));
    CHECK(laneOf(info, "param:0:tone")->points[0].curve == doctest::Approx(0.5f));
    REQUIRE(s.setAutomation("t2", "gain", {{0.0, 0.5f, false, std::nanf("")}}, error));
    REQUIRE(s.stripInfo("t2", info));
}

}  // TEST_SUITE
