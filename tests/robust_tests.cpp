// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Bad or extreme input must be refused or bounded, never hang or crash:
// project files with numbers that aren't, and clips that would make more
// notes than any track could play.

#include <doctest/doctest.h>

#include <chrono>
#include <functional>
#include <limits>
#include <string>

#include "signalbox/Session.h"

using namespace signalbox;

namespace {

std::string project(const std::string& clip) {
    return R"({"format": "signalbox-project", "version": 1,
      "clocks": [{"id": "A", "bpm": 120, "meter": [4, 4]}],
      "tracks": [{"id": "keys", "name": "Keys", "kind": "midi", "clock": "A",
                  "slots": [{"slot": 0, "kind": "builtin", "name": "synth"}],
                  "clips": [)" + clip + "]}]}";
}

double secondsTo(const std::function<void()>& f) {
    const auto t0 = std::chrono::steady_clock::now();
    f();
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

void playABit(Session& s) {
    std::vector<float> a(256), b(256);
    float* o[2] = {a.data(), b.data()};
    s.play();
    for (int i = 0; i < 20; ++i) s.process(nullptr, 0, o, 2, 256);
    s.stop();
    s.idle();
}

}  // namespace

TEST_SUITE("robust") {

TEST_CASE("a tiny loop on a long clip is bounded, not billions of notes") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    std::string error;
    const std::string clip = R"({"id": "k1", "type": "midi", "start": 0, "length": 1000000, "loop": 0.000001,
        "notes": [{"at": 0, "pitch": 60, "length": 0.001}]})";
    double took = secondsTo([&] { CHECK_MESSAGE(s.loadJson(project(clip), {}, error), error); });
    CHECK(took < 5.0);
    playABit(s);

    // The same through edits.
    const std::string t = s.addTrack(TrackKind::Midi, "More");
    const std::string c = s.addMidiClip(t, 0, 4, {{0.0, 0.001, 60, 0.8f}});
    took = secondsTo([&] {
        CHECK(s.setClipLength(t, c, 1000000));
        CHECK(s.setClipLoop(t, c, 1e-9));
    });
    CHECK(took < 5.0);
    playABit(s);
}

TEST_CASE("edits with numbers out of range are refused") {
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    const std::string t = s.addTrack(TrackKind::Midi, "Keys");
    const std::string c = s.addMidiClip(t, 0, 4, {});
    const double inf = std::numeric_limits<double>::infinity();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    CHECK_FALSE(s.setClipLength(t, c, inf));
    CHECK_FALSE(s.setClipLength(t, c, nan));
    CHECK_FALSE(s.setClipLength(t, c, 2e6));
    CHECK_FALSE(s.setClipLoop(t, c, inf));
    CHECK_FALSE(s.setClipLoop(t, c, nan));
    CHECK_FALSE(s.moveClip(t, c, inf));
    CHECK_FALSE(s.moveClip(t, c, nan));
    CHECK(s.setClipLength(t, c, 8));
}

TEST_CASE("project files with impossible numbers are refused with a reason") {
    const char* bad[] = {
        R"({"id": "x", "type": "midi", "start": 1e999, "length": 4})",
        R"({"id": "x", "type": "midi", "start": 0, "length": 1e999})",
        R"({"id": "x", "type": "midi", "start": 0, "length": -4})",
        R"({"id": "x", "type": "midi", "start": 0, "length": 4, "loop": -1})",
        R"({"id": "x", "type": "midi", "start": -3, "length": 4})",
        R"({"id": "x", "type": "midi", "start": 0, "length": 4, "notes": [{"at": 1e999, "pitch": 60}]})",
        R"({"id": "x", "type": "midi", "start": 0, "length": 4, "controls": [{"at": -1e999, "cc": 1, "value": 0.5}]})",
    };
    for (const char* clip : bad) {
        Session s;
        s.prepare(48000.0, 256, 0, 2);
        std::string error;
        CHECK_FALSE_MESSAGE(s.loadJson(project(clip), {}, error), clip);
        // Numbers past a double don't even parse; the rest name the clip.
        CHECK_MESSAGE((error.find("clip 'x'") != std::string::npos || error.find("overflow") != std::string::npos), error);
    }
}

TEST_CASE("project files with the wrong types are refused, not crashed on") {
    const char* bad[] = {
        R"({"id": "x", "type": "midi", "start": "soon", "length": 4})",
        R"({"id": "x", "type": "midi", "start": 0, "length": 4, "notes": [{"at": 0}]})",
        R"({"id": "x", "type": "midi", "start": 0, "length": 4, "notes": {"at": 0}})",
        R"({"id": "x", "type": "audio", "start": 0})",
        R"("just a string")",
        R"(null)",
    };
    for (const char* clip : bad) {
        Session s;
        s.prepare(48000.0, 256, 0, 2);
        std::string error;
        CHECK_FALSE_MESSAGE(s.loadJson(project(clip), {}, error), clip);
        CHECK_FALSE(error.empty());
    }
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    std::string error;
    CHECK_FALSE(s.loadJson("{\"format\": \"signalbox-project\", \"clocks\": 7}", {}, error));
    CHECK_FALSE(s.loadJson("not json", {}, error));
    CHECK_FALSE(s.loadJson("", {}, error));
}

}  // TEST_SUITE
