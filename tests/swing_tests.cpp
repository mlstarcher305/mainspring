// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Swing: every second step of a track's MIDI plays late, by an amount the
// track keeps, saves and can undo.

#include <doctest/doctest.h>

#include <cmath>
#include <filesystem>
#include <random>

#include "signalbox/Session.h"

using namespace signalbox;
namespace fs = std::filesystem;

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

// One note on the off-beat eighth (quarter 0.5) at 120 BPM: 12000 samples in.
const char* kProject = R"({
  "format": "signalbox-project", "version": 1,
  "clocks": [{"id": "A", "bpm": 120, "meter": [4, 4]}],
  "tracks": [
    {"id": "keys", "name": "Keys", "kind": "midi", "clock": "A", "gain": 0.8,
     "slots": [{"slot": 0, "kind": "builtin", "name": "synth"}],
     "clips": [{"id": "k1", "type": "midi", "start": 0, "length": 4,
                "notes": [{"at": 0.5, "pitch": 60, "length": 0.25, "velocity": 0.8}]}]}
  ]})";

// Sample of the first sound, or -1.
int64_t firstSound(Session& s, double seconds) {
    s.stop();
    s.stop();
    s.idle();
    std::vector<float> a(kBlock), b(kBlock);
    float* o[2] = {a.data(), b.data()};
    // Let the last run's release die away first.
    for (int i = 0; i < 400; ++i) s.process(nullptr, 0, o, 2, kBlock);
    s.idle();
    s.play();
    const auto frames = static_cast<int64_t>(seconds * kRate);
    int64_t found = -1;
    for (int64_t done = 0; done < frames && found < 0; done += kBlock) {
        s.process(nullptr, 0, o, 2, kBlock);
        for (int i = 0; i < kBlock; ++i)
            if (std::abs(a[static_cast<size_t>(i)]) > 1e-5f) {
                found = done + i;
                break;
            }
        s.idle();
    }
    s.stop();
    s.idle();
    return found;
}

}  // namespace

TEST_SUITE("swing") {

TEST_CASE("swing warps every second step and keeps the beats") {
    Groove g{1.0 / 3.0, 0.5};
    CHECK(g.warp(0.0) == doctest::Approx(0.0));
    CHECK(g.warp(0.5) == doctest::Approx(2.0 / 3.0));  // the triplet
    CHECK(g.warp(1.0) == doctest::Approx(1.0));
    CHECK(g.warp(1.5) == doctest::Approx(1.0 + 2.0 / 3.0));
    CHECK(g.warp(0.25) == doctest::Approx(1.0 / 3.0));
    Groove s16{0.5, 0.25};
    CHECK(s16.warp(0.25) == doctest::Approx(0.375));
    CHECK(s16.warp(0.5) == doctest::Approx(0.5));
    CHECK(Groove{}.warp(0.5) == 0.5);
    // Monotonic, so events stay in order.
    double last = -1;
    for (double q = 0; q < 4; q += 0.01) {
        CHECK(g.warp(q) >= last);
        last = g.warp(q);
    }

    Clip c;
    c.length = 2;
    c.notes = {{0.5, 0.25, 60, 0.8f}};
    auto set = ClipSet::build({c}, g);
    REQUIRE(set->events.size() == 2);
    CHECK(set->events[0].quarter == doctest::Approx(2.0 / 3.0));
    CHECK(set->events[1].quarter == doctest::Approx(g.warp(0.75)));
}

TEST_CASE("a swung track plays the off-beat late, and undo, save and open keep it") {
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    std::string error;
    REQUIRE_MESSAGE(s.loadJson(kProject, {}, error), error);

    const int64_t straight = firstSound(s, 1.0);
    CHECK(std::abs(straight - 12000) <= kBlock);

    CHECK(s.setSwing("keys", 1.0 / 3.0, 0.5));
    const int64_t swung = firstSound(s, 1.0);
    CHECK(std::abs(swung - 16000) <= kBlock);  // quarter 2/3
    CHECK(swung - straight == doctest::Approx(4000).epsilon(0.02));

    auto find = [](const SessionState& st) {
        for (const auto& t : st.tracks)
            if (t.id == "keys") return t.groove;
        return Groove{};
    };
    CHECK(find(s.state()).swing == doctest::Approx(1.0 / 3.0));

    CHECK_FALSE(s.setSwing("keys", 0.9, 0.5));
    CHECK_FALSE(s.setSwing("keys", 0.2, 0.3));
    CHECK_FALSE(s.setSwing("nope", 0.2, 0.5));

    s.undo();
    CHECK_FALSE(find(s.state()).active());
    s.redo();
    CHECK(find(s.state()).swing == doctest::Approx(1.0 / 3.0));

    const fs::path dir = fs::temp_directory_path() / ("signalbox-swing-" + std::to_string(std::random_device{}()));
    fs::remove_all(dir);
    REQUIRE_MESSAGE(s.save((dir / "Swing.signalbox").string(), error), error);
    Session t;
    t.prepare(kRate, kBlock, 0, 2);
    REQUIRE_MESSAGE(t.open((dir / "Swing.signalbox").string(), error), error);
    const Groove g = find(t.state());
    CHECK(g.swing == doctest::Approx(1.0 / 3.0));
    CHECK(g.grid == 0.5);
    CHECK(std::abs(firstSound(t, 1.0) - swung) <= 1);
    fs::remove_all(dir);
}

}  // TEST_SUITE
