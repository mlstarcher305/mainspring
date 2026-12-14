// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Cue list tests: follow actions (next, stop, wait, loop), Go, and jumps land
// where they should, on the sample, with audio running offline block by block.
#include <doctest/doctest.h>

#include <nlohmann/json.hpp>
#include <vector>

#include "signalbox/Session.h"

using namespace signalbox;

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 256;
constexpr int64_t kSec = 48000;

void run(Session& s, int64_t frames) {
    std::vector<float> o0(kBlock), o1(kBlock);
    float* o[2] = {o0.data(), o1.data()};
    for (int64_t done = 0; done < frames; done += kBlock) {
        const int n = static_cast<int>(std::min<int64_t>(kBlock, frames - done));
        s.process(nullptr, 0, o, 2, n);
        s.idle();
    }
}

int64_t pos(Session& s) { return s.engine().position(); }

// Markers A..E at 1, 2, 3, 4 and 5 seconds; the clock runs at 120 in 4/4, so
// bars fall every 2 seconds.
struct Rig {
    Session s;
    std::vector<std::string> m;
    Rig() {
        s.prepare(kRate, kBlock, 0, 2);
        for (int i = 1; i <= 5; ++i) m.push_back(s.addMarker(static_cast<double>(i)));
        // Each marker brought its own cue; skip those so each test builds the
        // list it plays from cue() alone (the auto cues stay, skipped, first).
        for (auto q : s.cues()) {
            q.skip = true;
            std::string error;
            REQUIRE_MESSAGE(s.updateCue(q, error), error);
        }
        run(s, kBlock);
    }
    std::string cue(int marker, CueFollow follow = CueFollow::Next, double wait = 0.0, int endMarker = -1) {
        CueInfo q;
        q.marker = m[static_cast<size_t>(marker)];
        q.follow = follow;
        q.wait = wait;
        if (endMarker >= 0) q.endMarker = m[static_cast<size_t>(endMarker)];
        std::string error;
        const std::string id = s.addCue(q, -1, error);
        REQUIRE_MESSAGE(!id.empty(), error);
        return id;
    }
    void go() {
        std::string error;
        REQUIRE_MESSAGE(s.cueGo(error), error);
        run(s, kBlock);  // the command lands at the start of this block
    }
};

}  // namespace

TEST_SUITE("cues") {
    TEST_CASE("cues back to back play straight through") {
        Rig r;
        r.cue(0);
        const auto b = r.cue(1);
        r.go();
        CHECK(r.s.engine().isPlaying());
        CHECK(pos(r.s) == 1 * kSec + kBlock);
        run(r.s, kSec + kSec / 2 - kBlock);
        CHECK(pos(r.s) == 2 * kSec + kSec / 2);
        CHECK(r.s.cueState().current == b);
        CHECK(r.s.cueState().playing);
    }

    TEST_CASE("the list's order is the play order, and jumps land on the sample") {
        Rig r;
        r.cue(2);  // 3..4
        r.cue(0);  // 1..2
        r.go();
        CHECK(pos(r.s) == 3 * kSec + kBlock);
        run(r.s, kSec + kSec / 4 - kBlock);  // past 4, which jumps to 1
        CHECK(pos(r.s) == 1 * kSec + kSec / 4);
        run(r.s, kSec);                       // the last cue ends: stop
        CHECK_FALSE(r.s.engine().isPlaying());
        CHECK(pos(r.s) == 2 * kSec);
        CHECK(r.s.cueState().current.empty());
    }

    TEST_CASE("stop parks at the next cue and Go plays it") {
        Rig r;
        r.cue(0, CueFollow::Stop);
        const auto b = r.cue(1);
        r.go();
        run(r.s, 2 * kSec);
        CHECK_FALSE(r.s.engine().isPlaying());
        CHECK(pos(r.s) == 2 * kSec);
        CHECK(r.s.cueState().current == b);
        r.go();
        CHECK(r.s.engine().isPlaying());
        CHECK(pos(r.s) == 2 * kSec + kBlock);
    }

    TEST_CASE("wait stops, then plays the next cue by itself") {
        Rig r;
        r.cue(0, CueFollow::Wait, 0.5);
        r.cue(1);
        r.go();
        run(r.s, kSec - kBlock + kSec / 4);  // 1.25 s past the end... first reach 2.0 and wait
        CHECK_FALSE(r.s.engine().isPlaying());
        CHECK(pos(r.s) == 2 * kSec);
        const auto st = r.s.cueState();
        CHECK(st.waitLeft > 0.2);
        CHECK(st.waitLeft <= 0.25 + 0.01);
        run(r.s, kSec / 2);  // the wait ends a quarter second in
        CHECK(r.s.engine().isPlaying());
        CHECK(pos(r.s) >= 2 * kSec + kSec / 4 - kBlock);
        CHECK(pos(r.s) <= 2 * kSec + kSec / 4 + kBlock);
        CHECK(r.s.cueState().waitLeft < 0);
    }

    TEST_CASE("Stop during a wait cancels the wait and stays put") {
        Rig r;
        r.cue(0, CueFollow::Wait, 1.0);
        r.cue(1);
        r.go();
        run(r.s, kSec);
        CHECK(r.s.cueState().waitLeft > 0);
        r.s.stop();
        run(r.s, 2 * kSec);
        CHECK_FALSE(r.s.engine().isPlaying());
        CHECK(pos(r.s) == 2 * kSec);
        CHECK(r.s.cueState().waitLeft < 0);
    }

    TEST_CASE("a loop vamps until Go, then goes on at the end of the pass") {
        Rig r;
        const auto a = r.cue(0, CueFollow::Loop);
        const auto b = r.cue(1);
        r.go();
        run(r.s, 2 * kSec + kSec / 2 - kBlock);  // round twice and half way again
        CHECK(pos(r.s) == 1 * kSec + kSec / 2);
        CHECK(r.s.cueState().current == a);
        r.go();  // release
        CHECK(r.s.cueState().queued == b);
        CHECK(r.s.cueState().queuedWhen == "end");
        run(r.s, kSec / 2 + kSec / 4 - kBlock);
        CHECK(pos(r.s) == 2 * kSec + kSec / 4);  // straight on into B
        CHECK(r.s.cueState().current == b);
        CHECK(r.s.cueState().queued.empty());
    }

    TEST_CASE("jumps: now, at the next bar, at the end of the cue") {
        Rig r;
        r.cue(0);  // 1..2
        r.cue(1);  // 2..3
        const auto d = r.cue(3);  // 4..5
        std::string error;
        // Stopped: "bar" goes there now, and parks unless asked to play.
        REQUIRE(r.s.cueJump(d, "bar", false, error));
        run(r.s, kBlock);
        CHECK_FALSE(r.s.engine().isPlaying());
        CHECK(pos(r.s) == 4 * kSec);
        CHECK(r.s.cueState().current == d);

        r.s.locateSeconds(1.0);
        r.s.play();
        run(r.s, kSec / 4);  // at 1.25
        REQUIRE(r.s.cueJump(d, "bar", true, error));
        run(r.s, kBlock);
        CHECK(r.s.cueState().queued == d);
        CHECK(r.s.cueState().queuedWhen == "bar");
        run(r.s, kSec);  // the bar line at 2.0 jumps to 4.0
        CHECK(pos(r.s) == 4 * kSec + kSec / 4 + kBlock);
        CHECK(r.s.cueState().current == d);

        r.s.locateSeconds(1.0);
        run(r.s, kBlock);
        REQUIRE(r.s.cueJump(d, "now", true, error));
        run(r.s, kBlock);
        CHECK(pos(r.s) == 4 * kSec + kBlock);

        CHECK_FALSE(r.s.cueJump(d, "later", true, error));
        CHECK_FALSE(r.s.cueJump("q99", "now", true, error));
    }

    TEST_CASE("an explicit end marker and the end of the list") {
        Rig r;
        r.cue(0, CueFollow::Next, 0.0, 2);  // 1..3 (skips the marker at 2)
        r.go();
        run(r.s, kSec + kSec / 2);
        CHECK(r.s.engine().isPlaying());
        run(r.s, kSec);
        CHECK_FALSE(r.s.engine().isPlaying());
        CHECK(pos(r.s) == 3 * kSec);
    }

    TEST_CASE("the cue list is saved, undone, and follows its markers") {
        Rig r;
        const auto a = r.cue(0, CueFollow::Wait, 2.5);
        const auto b = r.cue(1, CueFollow::Loop);
        CHECK(r.s.undoLabel() == "Add cue");
        REQUIRE(r.s.moveCue(b, 0));
        CHECK(r.s.cues()[0].id == b);

        std::string error;
        Session again;
        again.prepare(kRate, kBlock, 0, 2);
        REQUIRE_MESSAGE(again.loadJson(r.s.toJson(), {}, error), error);
        REQUIRE(again.cues().size() == 7);
        CHECK(again.cues()[0].id == b);
        CHECK(again.cues()[0].follow == CueFollow::Loop);
        CHECK(again.cues()[1].skip);
        CHECK(again.cues()[6].follow == CueFollow::Wait);
        CHECK(again.cues()[6].wait == 2.5);

        REQUIRE(r.s.undo());  // the move
        CHECK(r.s.cues()[5].id == a);

        // Removing a marker takes its cues with it, in one undo step.
        REQUIRE(r.s.removeMarker(r.m[0]));
        REQUIRE(r.s.cues().size() == 5);
        CHECK(r.s.cues()[4].id == b);
        REQUIRE(r.s.undo());
        CHECK(r.s.cues().size() == 7);

        CueInfo bad;
        bad.marker = "m99";
        CHECK(r.s.addCue(bad, -1, error).empty());

        r.s.cuesFromMarkers();
        CHECK(r.s.cues().size() == 5);
        CHECK(r.s.cues()[0].skip);  // each marker keeps its first cue's settings
        for (auto q : r.s.cues()) {
            q.skip = false;
            REQUIRE(r.s.updateCue(q, error));
        }
        const auto spans = r.s.cueSpans();
        CHECK(spans[0].start == 1.0);
        CHECK(spans[0].end == 2.0);
        CHECK(spans[4].end == -1.0);
    }

    TEST_CASE("moving a marker while playing moves the cue's end") {
        Rig r;
        r.cue(0, CueFollow::Stop);
        r.cue(1);
        r.go();
        MarkerInfo m = r.s.markers()[1];
        m.seconds = 1.5;
        std::string error;
        REQUIRE(r.s.updateMarker(m, error));
        run(r.s, kSec);
        CHECK_FALSE(r.s.engine().isPlaying());
        CHECK(pos(r.s) == kSec + kSec / 2);
    }
}

TEST_SUITE("cues") {
    TEST_CASE("launch quantize: a locate while playing waits for the bar and lands on a bar") {
        Rig r;  // 120 bpm 4/4: a bar is 2 seconds
        REQUIRE(r.s.setLaunchQuantize("1bar"));
        CHECK_FALSE(r.s.setLaunchQuantize("3bars"));
        r.s.play();
        run(r.s, kSec / 2);  // at 0.5
        r.s.locateSeconds(5.3);  // inside the bar 4..6
        run(r.s, kBlock);
        auto p = r.s.pendingTransport();
        CHECK(p.kind == "locate");
        CHECK(p.atSeconds == doctest::Approx(2.0));
        CHECK(p.targetSeconds == doctest::Approx(4.0));
        run(r.s, kSec + kSec / 2 - kBlock);  // reaches 2.0 then 0... it jumps to 4.0
        CHECK(pos(r.s) == 4 * kSec);
        CHECK(r.s.pendingTransport().kind.empty());
        // Stopped, a locate is immediate.
        r.s.stop();
        run(r.s, kBlock);
        r.s.locateSeconds(5.3);
        run(r.s, kBlock);
        CHECK(pos(r.s) == static_cast<int64_t>(5.3 * kSec));
    }

    TEST_CASE("launch quantize: stop waits for the beat; a second stop stops now") {
        Rig r;
        REQUIRE(r.s.setLaunchQuantize("1/4"));  // a quarter is half a second
        r.s.play();
        run(r.s, kSec / 5);
        r.s.stop();
        run(r.s, kBlock);
        CHECK(r.s.engine().isPlaying());
        CHECK(r.s.pendingTransport().kind == "stop");
        run(r.s, kSec / 2);
        CHECK_FALSE(r.s.engine().isPlaying());

        r.s.play();
        run(r.s, kSec / 5);
        r.s.stop();
        run(r.s, kBlock);
        r.s.stop();
        run(r.s, kBlock);
        CHECK_FALSE(r.s.engine().isPlaying());
    }

    TEST_CASE("launch quantize: a cue jump now waits for the boundary; saved with the project") {
        Rig r;
        const auto a = r.cue(0, CueFollow::Loop);  // 1..2, a 2-beat vamp
        r.cue(1);                                  // 2..3
        const auto d = r.cue(3);                   // 4..5
        REQUIRE(r.s.setLaunchQuantize("1/2"));     // every second
        r.go();  // stopped: Go is immediate, at 1.0
        CHECK(pos(r.s) == kSec + kBlock);
        run(r.s, kSec / 4);  // 1.25 + a block
        std::string error;
        REQUIRE(r.s.cueJump(d, "now", true, error));
        run(r.s, kBlock);
        CHECK(r.s.cueState().queued == d);
        CHECK(r.s.cueState().current == a);
        const int64_t before = pos(r.s);   // about 1.26
        run(r.s, kSec);                    // the half note line at 2.0 (also the vamp's end) jumps to D
        CHECK(r.s.cueState().current == d);
        CHECK(pos(r.s) == 4 * kSec + (before + kSec - 2 * kSec));

        // A 4-bar grid line is far past a short vamp's end: the vamp's end counts.
        REQUIRE(r.s.setLaunchQuantize("4bars"));
        REQUIRE(r.s.cueJump(a, "now", true, error));
        run(r.s, kBlock);
        REQUIRE(r.s.cueJump(d, "now", true, error));  // still in A at ~1.0 (queued for 2.0)
        run(r.s, kBlock);
        CHECK(r.s.cueState().queued == d);
        run(r.s, kSec);
        CHECK(r.s.cueState().current == d);

        Session again;
        again.prepare(kRate, kBlock, 0, 2);
        REQUIRE_MESSAGE(again.loadJson(r.s.toJson(), {}, error), error);
        CHECK(again.launchQuantize() == "4bars");
    }

    TEST_CASE("markers and cues are one thing") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        // Adding a marker adds its cue, in time order, even out of order.
        const auto c = s.addMarker(3.0, "C");
        const auto a = s.addMarker(1.0, "A");
        const auto b = s.addMarker(2.0, "B");
        REQUIRE(s.cues().size() == 3);
        CHECK(s.cues()[0].marker == a);
        CHECK(s.cues()[1].marker == b);
        CHECK(s.cues()[2].marker == c);
        CHECK(s.cueForMarker(b) == s.cues()[1].id);
        REQUIRE(s.undo());  // one step takes the marker and its cue
        CHECK(s.markers().size() == 2);
        CHECK(s.cues().size() == 2);
        REQUIRE(s.redo());
        REQUIRE(s.cues().size() == 3);

        // A repeat of A, after C; removing it leaves A's own cue.
        CueInfo again;
        again.marker = a;
        std::string error;
        const auto repeat = s.addCue(again, -1, error);
        REQUIRE(s.cues().size() == 4);
        REQUIRE(s.removeCue(repeat));
        CHECK(s.markers().size() == 3);
        // Removing a marker's only cue removes the marker.
        REQUIRE(s.removeCue(s.cueForMarker(b)));
        CHECK(s.markers().size() == 2);
        CHECK(s.cues().size() == 2);
        REQUIRE(s.undo());
        CHECK(s.markers().size() == 3);
        CHECK(s.cues().size() == 3);

        // Pointing a marker's only cue at another marker gives the first one a fresh cue.
        CueInfo moved = s.cues()[0];  // A's
        moved.marker = c;
        REQUIRE(s.updateCue(moved, error));
        CHECK_FALSE(s.cueForMarker(a).empty());
        CHECK(s.cues().size() == 4);

        // A project saved with markers and no cues gets one per marker on load.
        auto j = nlohmann::json::parse(s.toJson());
        j.erase("cues");
        Session old;
        old.prepare(kRate, kBlock, 0, 2);
        REQUIRE_MESSAGE(old.loadJson(j.dump(), {}, error), error);
        REQUIRE(old.cues().size() == 3);
        CHECK(old.cues()[0].marker == a);
        CHECK(old.cues()[2].marker == c);
    }

    TEST_CASE("Go plays from a marker's cue and passes over skipped ones") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        s.addMarker(1.0);
        s.addMarker(2.0);
        s.addMarker(3.0);
        run(s, kBlock);
        CueInfo b = s.cues()[1];
        b.skip = true;
        std::string error;
        REQUIRE(s.updateCue(b, error));
        CHECK(s.cueSpans()[1].start < 0);
        CHECK_FALSE(s.cueJump(b.id, "now", false, error));
        CHECK(error.find("skipped") != std::string::npos);

        // Standing ready at A moves the playhead there; Go plays from A.
        REQUIRE(s.cueJump(s.cues()[0].id, "now", false, error));
        run(s, kBlock);
        CHECK(pos(s) == 1 * kSec);
        REQUIRE(s.cueGo(error));
        run(s, kBlock);
        CHECK(s.engine().isPlaying());
        // A ends at B (the next marker in time), then C plays: B is skipped.
        run(s, kSec + kSec / 2);
        CHECK(s.cueState().current == s.cues()[2].id);
        CHECK(pos(s) > 3 * kSec);
    }

    TEST_CASE("Loop bars vamps a few bars of a cue until Go") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        // 120 in 4/4: a bar is 2 seconds, so A is bars 1 to 4.
        s.addMarker(0.0, "A");
        s.addMarker(8.0, "B");
        CueInfo a = s.cues()[0];
        CHECK(s.cueBars(a.id) == 4);
        std::string error;
        a.follow = CueFollow::Loop;
        a.loopFrom = 4;
        a.loopTo = 3;
        CHECK_FALSE(s.updateCue(a, error));
        a.loopTo = 4;
        REQUIRE_MESSAGE(s.updateCue(a, error), error);
        const auto span = s.cueSpans()[0];
        CHECK(span.loopStart == doctest::Approx(6.0));
        CHECK(span.loopEnd == doctest::Approx(8.0));
        CHECK(span.end == 8.0);

        run(s, kBlock);
        REQUIRE(s.cueJump(a.id, "now", true, error));
        run(s, kBlock);
        run(s, 9 * kSec - kBlock);  // 0 to 8, then bar 4 again from 6
        CHECK(s.engine().isPlaying());
        CHECK(pos(s) == 7 * kSec);
        CHECK(s.cueState().current == a.id);
        // Go lets the pass finish, then B plays.
        REQUIRE(s.cueGo(error));
        run(s, kSec + kSec / 2);
        CHECK(s.cueState().current == s.cues()[1].id);
        CHECK(pos(s) == 8 * kSec + kSec / 2);

        // Saved and read back.
        Session again;
        again.prepare(kRate, kBlock, 0, 2);
        REQUIRE_MESSAGE(again.loadJson(s.toJson(), {}, error), error);
        CHECK(again.cues()[0].loopFrom == 4);
        CHECK(again.cues()[0].loopTo == 4);
    }

    TEST_CASE("a marker's end marker closes its cue and section") {
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        const auto a = s.addMarker(1.0, "A");
        const auto b = s.addMarker(4.0, "B");
        std::string error;
        MarkerInfo ma = s.markers()[0];
        ma.end = 0.5;
        CHECK_FALSE(s.updateMarker(ma, error, true));  // an end before the marker
        ma.end = 2.0;
        REQUIRE_MESSAGE(s.updateMarker(ma, error, true), error);
        CHECK(s.cueSpans()[0].end == 2.0);  // not B's 4.0
        double from = 0, to = 0;
        REQUIRE(s.sectionRange(a, from, to));
        CHECK(to == 2.0);

        // Moving the marker moves its end; saved and read back.
        ma = s.markers()[0];
        ma.seconds = 1.5;
        REQUIRE(s.updateMarker(ma, error));
        CHECK(s.markers()[0].end == 2.5);
        Session again;
        again.prepare(kRate, kBlock, 0, 2);
        REQUIRE_MESSAGE(again.loadJson(s.toJson(), {}, error), error);
        CHECK(again.markers()[0].end == 2.5);
        CHECK(again.markers()[1].end < 0);

        // A gap: A plays 1.5 to 2.5, then B plays from 4.
        run(s, kBlock);
        REQUIRE(s.cueJump(s.cues()[0].id, "now", true, error));
        run(s, kBlock);
        run(s, kSec + kSec / 2 - kBlock);
        CHECK(s.cueState().current == s.cues()[1].id);
        CHECK(pos(s) == 4 * kSec + kSec / 2);

        // Without its end it is a classic marker again.
        s.stop();
        ma = s.markers()[0];
        ma.end = -1.0;
        REQUIRE(s.updateMarker(ma, error, true));
        CHECK(s.cueSpans()[0].end == 4.0);
        (void)b;
    }
}
