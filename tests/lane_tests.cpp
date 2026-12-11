// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Clips on one lane never overlap: an edit that would make them pushes the
// clip that starts later (and the ones after it) later, in one undo step.

#include <doctest/doctest.h>

#include <map>
#include <string>

#include "signalbox/Session.h"

using namespace signalbox;

namespace {

// Three 4-quarter MIDI clips on lane 0 at 0, 4 and 8, a gap, one at 20,
// and a take on lane 1 over the first two.
const char* kProject = R"({
  "format": "signalbox-project", "version": 1,
  "clocks": [{"id": "A", "bpm": 120, "meter": [4, 4]}],
  "tracks": [
    {"id": "keys", "name": "Keys", "kind": "midi", "clock": "A",
     "clips": [{"id": "a", "type": "midi", "start": 0, "length": 4},
               {"id": "b", "type": "midi", "start": 4, "length": 4},
               {"id": "c", "type": "midi", "start": 8, "length": 4},
               {"id": "d", "type": "midi", "start": 20, "length": 4},
               {"id": "t", "type": "midi", "start": 2, "length": 4, "lane": 1}]}]
})";

void open(Session& s) {
    std::string error;
    REQUIRE(s.loadJson(kProject, ".", error));
}

std::map<std::string, double> starts(const Session& s) {
    std::map<std::string, double> out;
    for (const auto& t : s.state().tracks)
        if (t.id == "keys")
            for (const auto& c : t.clips) out[c.id] = c.start;
    return out;
}

double lengthOf(const Session& s, const std::string& id) {
    for (const auto& t : s.state().tracks)
        for (const auto& c : t.clips)
            if (c.id == id) return c.length;
    return 0.0;
}

}  // namespace

TEST_SUITE("lanes") {
    TEST_CASE("lengthening a clip pushes the clips after it later, as one undo step") {
        Session s;
        open(s);
        REQUIRE(s.trimClip("keys", "a", 0, 6));
        auto st = starts(s);
        CHECK(st["a"] == 0);
        CHECK(st["b"] == 6);
        CHECK(st["c"] == 10);
        CHECK(st["d"] == 20);  // the gap took up the rest
        CHECK(st["t"] == 2);   // other lanes may overlap
        REQUIRE(s.undo());
        st = starts(s);
        CHECK(st["b"] == 4);
        CHECK(st["c"] == 8);
        CHECK(lengthOf(s, "a") == 4);
    }

    TEST_CASE("setClipLength pushes too") {
        Session s;
        open(s);
        REQUIRE(s.setClipLength("keys", "c", 14));
        CHECK(starts(s)["d"] == 22);
    }

    TEST_CASE("a clip moved onto the start of another pushes it later") {
        Session s;
        open(s);
        REQUIRE(s.moveClip("keys", "d", 4));
        auto st = starts(s);
        CHECK(st["d"] == 4);
        CHECK(st["b"] == 8);
        CHECK(st["c"] == 12);
    }

    TEST_CASE("a clip dropped inside an earlier clip lands at its end") {
        Session s;
        open(s);
        REQUIRE(s.moveClip("keys", "d", 5));
        auto st = starts(s);
        CHECK(st["b"] == 4);
        CHECK(st["d"] == 8);
        CHECK(st["c"] == 12);
    }

    TEST_CASE("a start dragged earlier stops at the clip before it") {
        Session s;
        open(s);
        REQUIRE(s.trimClip("keys", "d", 10, 24));
        auto st = starts(s);
        CHECK(st["d"] == 12);
        CHECK(lengthOf(s, "d") == 12);
        CHECK(st["c"] == 8);
    }

    TEST_CASE("during a drag, pushed clips come back when the room is free again") {
        Session s;
        open(s);
        s.beginEdit("Trim clip");
        REQUIRE(s.trimClip("keys", "a", 0, 7));
        CHECK(starts(s)["b"] == 7);
        CHECK(starts(s)["c"] == 11);
        REQUIRE(s.trimClip("keys", "a", 0, 5));
        CHECK(starts(s)["b"] == 5);
        CHECK(starts(s)["c"] == 9);
        REQUIRE(s.trimClip("keys", "a", 0, 3));
        CHECK(starts(s)["b"] == 4);
        CHECK(starts(s)["c"] == 8);
        s.endEdit();
        REQUIRE(s.undo());
        CHECK(lengthOf(s, "a") == 4);
    }

    TEST_CASE("added, pasted and duplicated clips make room after them") {
        Session s;
        open(s);
        const std::string n = s.addMidiClip("keys", 4, 2);
        REQUIRE(!n.empty());
        auto st = starts(s);
        CHECK(st[n] == 4);
        CHECK(st["b"] == 6);
        CHECK(st["c"] == 10);
        const std::string dup = s.duplicateClip("keys", "a", 2);  // inside a: lands at a's end
        st = starts(s);
        CHECK(st[dup] == 4);
        CHECK(st[n] == 8);
        CHECK(st["b"] == 10);
        CHECK(st["c"] == 14);
        CHECK(st["d"] == 20);
    }

    TEST_CASE("moving a clip to a lane makes room there") {
        Session s;
        open(s);
        REQUIRE(s.setClipLane("keys", "t", 0));  // starts inside a: goes after a, pushes b and c
        auto st = starts(s);
        CHECK(st["t"] == 4);
        CHECK(st["b"] == 8);
        CHECK(st["c"] == 12);
    }

    TEST_CASE("joining clips pushes a clip in the way on the lane") {
        Session s;
        open(s);
        std::string error;
        const std::string j = s.joinClips("keys", {"a", "c"}, error);  // spans 0..12, over b
        REQUIRE_MESSAGE(!j.empty(), error);
        auto st = starts(s);
        CHECK(st[j] == 0);
        CHECK(st["b"] == 12);
        CHECK(st["d"] == 20);
    }

    TEST_CASE("no lane is left with overlaps after a run of edits") {
        Session s;
        open(s);
        s.moveClip("keys", "a", 9);
        s.trimClip("keys", "b", 4, 15);
        s.duplicateClip("keys", "c", 1);
        s.addMidiClip("keys", 3, 9);
        for (const auto& t : s.state().tracks)
            for (const auto& x : t.clips)
                for (const auto& y : t.clips) {
                    if (x.id >= y.id || x.lane != y.lane) continue;
                    const bool apart = x.start + x.length <= y.start + 1e-9 || y.start + y.length <= x.start + 1e-9;
                    CHECK_MESSAGE(apart, x.id << " and " << y.id << " overlap");
                }
    }
}
