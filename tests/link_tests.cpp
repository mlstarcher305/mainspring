// SPDX-License-Identifier: AGPL-3.0-or-later
// Ableton Link as the engine's external clock, alone on the network.
#include <doctest/doctest.h>

#include <chrono>
#include <cmath>
#include <thread>
#include <vector>

#include "signalbox/Engine.h"
#include "signalbox/LinkClock.h"
#include "signalbox/Session.h"

using namespace signalbox;

TEST_SUITE("link") {
    TEST_CASE("alone on the network, Link takes the clock's tempo and the clock follows Link") {
        LinkClock link;
        Session s;
        s.prepare(48000.0, 256, 0, 2);
        s.registerExternalClock(&link);
        const std::string clock = s.state().clocks[0].id;
        REQUIRE(s.setTempo(clock, 133.0));
        REQUIRE(s.setExternalClock(clock));
        // Link passes a tempo between its threads in its own time: give it up to two seconds.
        ExternalTime t = link.read(256, 48000.0);
        for (int i = 0; i < 400 && t.bpm != doctest::Approx(133.0); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            t = link.read(256, 48000.0);
        }
        CHECK(t.valid);
        CHECK(t.bpm == doctest::Approx(133.0));
        // A tempo set here goes to the Link session, and back to the clock.
        REQUIRE(s.setTempo(clock, 101.0));
        std::vector<float> l(256), r(256);
        float* o[2] = {l.data(), r.data()};
        double bpm = 0;
        for (int i = 0; i < 400 && bpm != doctest::Approx(101.0); ++i) {
            s.process(nullptr, 0, o, 2, 256);
            bpm = link.read(256, 48000.0).bpm;
            if (bpm != doctest::Approx(101.0)) std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        CHECK(bpm == doctest::Approx(101.0));
        CHECK(s.syncInfo().externalClock == clock);
        REQUIRE(s.setExternalClock(""));
        CHECK_FALSE(link.read(256, 48000.0).valid);
        s.registerExternalClock(nullptr);
    }
}
