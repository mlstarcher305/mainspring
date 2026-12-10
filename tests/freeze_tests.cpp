// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Freezing a track and bouncing it in place: a render of the track, made
// offline, takes the place of its instrument and inserts (freeze) or goes on
// a new audio track (bounce). Either way it must sound like the track did.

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

const char* kProject = R"({
  "format": "signalbox-project", "version": 1,
  "clocks": [{"id": "A", "bpm": 120, "meter": [4, 4]}],
  "tracks": [
    {"id": "click", "name": "Click", "kind": "midi", "clock": "A", "pattern": "metronome",
     "instrument": "click", "gain": 0.8, "muted": true, "input": {"audio": [-1, -1], "midi": false}},
    {"id": "keys", "name": "Keys", "kind": "midi", "clock": "A", "gain": 0.5, "pan": -0.3,
     "slots": [{"slot": 0, "kind": "builtin", "name": "synth"}],
     "clips": [{"id": "k1", "type": "midi", "start": 0, "length": 4,
                "notes": [{"at": 0, "pitch": 60, "length": 1, "velocity": 0.8},
                          {"at": 2, "pitch": 67, "length": 1.5, "velocity": 0.6}]}]}
  ]})";

std::vector<std::vector<float>> render(Session& s, double seconds) {
    s.stop();
    s.stop();  // the second stop goes back to 0
    s.idle();
    s.play();
    std::vector<std::vector<float>> out(2);
    std::vector<float> a(kBlock), b(kBlock);
    float* o[2] = {a.data(), b.data()};
    const auto frames = static_cast<int64_t>(seconds * kRate);
    for (int64_t done = 0; done < frames; done += kBlock) {
        s.process(nullptr, 0, o, 2, kBlock);
        out[0].insert(out[0].end(), a.begin(), a.end());
        out[1].insert(out[1].end(), b.begin(), b.end());
        s.idle();
    }
    s.stop();
    s.idle();
    return out;
}

float maxDiff(const std::vector<std::vector<float>>& x, const std::vector<std::vector<float>>& y, size_t from = 0) {
    float d = 0.0f;
    for (size_t c = 0; c < 2; ++c)
        for (size_t i = from; i < std::min(x[c].size(), y[c].size()); ++i) d = std::max(d, std::abs(x[c][i] - y[c][i]));
    return d;
}

float peak(const std::vector<std::vector<float>>& x) {
    float p = 0.0f;
    for (const auto& ch : x)
        for (float v : ch) p = std::max(p, std::abs(v));
    return p;
}

const TrackInfo* find(const SessionState& st, const std::string& id) {
    for (const auto& t : st.tracks)
        if (t.id == id) return &t;
    return nullptr;
}

// Idles until no track is rendering.
void waitRendered(Session& s) {
    for (int i = 0; i < 2000; ++i) {
        s.idle();
        bool busy = false;
        for (const auto& t : s.state().tracks) busy = busy || t.freezing >= 0.0;
        if (!busy) return;
    }
    FAIL("render did not finish");
}

void prepared(Session& s) {
    s.prepare(kRate, kBlock, 0, 2);
    std::string error;
    REQUIRE_MESSAGE(s.loadJson(kProject, {}, error), error);
    for (int i = 0; i < 50; ++i) s.idle();
}

}  // namespace

TEST_SUITE("freeze") {
    TEST_CASE("a frozen track sounds the same, ignores its instrument until unfrozen, and undoes") {
        Session s;
        prepared(s);
        const auto live = render(s, 3.5);
        REQUIRE(peak(live) > 0.05f);

        std::string error;
        REQUIRE_MESSAGE(s.freezeTrack("keys", 1.0, 0.0, error), error);
        CHECK(find(s.state(), "keys")->freezing >= 0.0);
        CHECK_FALSE(s.freezeTrack("keys", 1.0, 0.0, error));  // already rendering
        waitRendered(s);
        {
            const auto st = s.state();
            const TrackInfo* k = find(st, "keys");
            REQUIRE(k->frozen);
            CHECK_FALSE(k->frozenStale);
            REQUIRE(k->frozenClip);
            // Two seconds of clips and one of tail.
            CHECK(k->frozenClip->sourceFrames == static_cast<int64_t>(3.0 * kRate));
            CHECK(k->clips.size() == 1);  // its own clips are kept
            CHECK(fs::exists(k->frozenClip->file));
        }
        const auto frozen = render(s, 3.5);
        CHECK(maxDiff(live, frozen) < 1e-4f);

        // A changed instrument isn't heard while frozen, and the track says so.
        SlotSpec click;
        click.kind = "builtin";
        click.name = "click";
        REQUIRE(s.setSlot("keys", 0, click));
        for (int i = 0; i < 50; ++i) s.idle();
        CHECK(find(s.state(), "keys")->frozenStale);
        CHECK(maxDiff(live, render(s, 3.5)) < 1e-4f);

        // A frozen track hears no input, so it cannot be armed.
        CHECK_FALSE(s.setArmed("keys", true));

        // Unfrozen, the new instrument plays; undo freezes it again.
        REQUIRE(s.unfreezeTrack("keys", error));
        CHECK_FALSE(find(s.state(), "keys")->frozen);
        CHECK(maxDiff(live, render(s, 3.5)) > 0.05f);
        REQUIRE(s.undo());
        CHECK(find(s.state(), "keys")->frozen);
        CHECK(maxDiff(live, render(s, 3.5)) < 1e-4f);
    }

    TEST_CASE("a frozen track stays frozen through save and open") {
        const fs::path dir = fs::temp_directory_path() / ("signalbox-freeze-" + std::to_string(std::random_device{}()));
        std::string error;
        std::vector<std::vector<float>> before;
        {
            Session s;
            prepared(s);
            REQUIRE(s.freezeTrack("keys", 0.5, 0.0, error));
            waitRendered(s);
            before = render(s, 3.0);
            REQUIRE_MESSAGE(s.save(dir.string(), error), error);
            const auto st = s.state();
            const TrackInfo* k = find(st, "keys");
            CHECK(fs::path(k->frozenClip->file).parent_path() == dir / "audio");
        }
        Session again;
        again.prepare(kRate, kBlock, 0, 2);
        REQUIRE_MESSAGE(again.open(dir.string(), error), error);
        for (int i = 0; i < 50; ++i) again.idle();
        const auto st = again.state();
        const TrackInfo* k = find(st, "keys");
        REQUIRE(k->frozen);
        CHECK_FALSE(k->frozenStale);
        CHECK(maxDiff(before, render(again, 3.0)) < 1e-5f);
        fs::remove_all(dir);
    }

    TEST_CASE("bouncing puts the render on a new audio track after the source and mutes the source") {
        Session s;
        prepared(s);
        const auto live = render(s, 3.5);
        std::string error;
        REQUIRE(s.bounceTrack("keys", 1.0, 0.0, error));
        waitRendered(s);
        const auto st = s.state();
        REQUIRE(st.tracks.size() == 3);
        CHECK(st.tracks[1].id == "keys");
        CHECK(st.tracks[1].muted);
        CHECK_FALSE(st.tracks[1].frozen);
        const TrackInfo& b = st.tracks[2];
        CHECK(b.kind == "audio");
        CHECK(b.name == "Keys bounce");
        CHECK(b.gain == doctest::Approx(0.5f));
        CHECK(b.pan == doctest::Approx(-0.3f));
        REQUIRE(b.clips.size() == 1);
        const auto bounced = render(s, 3.5);
        // The muted source fades out over the first block (no click), so
        // compare from the second block on.
        CHECK(maxDiff(live, bounced, kBlock) < 1e-4f);
        // One undo step takes it all back.
        REQUIRE(s.undo());
        CHECK(s.state().tracks.size() == 2);
        CHECK_FALSE(find(s.state(), "keys")->muted);
    }

    TEST_CASE("freezing asks for something that makes audio") {
        Session s;
        prepared(s);
        std::string error;
        const std::string empty = s.addTrack(TrackKind::Midi, "Empty");
        CHECK_FALSE(s.freezeTrack(empty, 1.0, 0.0, error));
        CHECK(error.find("no clips") != std::string::npos);
        // Given a length, an empty track still renders (an instrument may drone).
        CHECK(s.freezeTrack(empty, 0.0, 1.0, error));
        CHECK(s.cancelFreeze(empty));
        CHECK(find(s.state(), empty)->freezing < 0.0);
        CHECK_FALSE(s.freezeTrack("nope", 1.0, 0.0, error));
        const std::string sig = s.addSignalTrack("");
        if (!sig.empty()) {
            CHECK_FALSE(s.freezeTrack(sig, 1.0, 1.0, error));
            CHECK(error.find("signal") != std::string::npos);
        }
    }
}
