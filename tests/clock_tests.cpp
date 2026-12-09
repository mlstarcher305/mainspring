// SPDX-License-Identifier: AGPL-3.0-or-later
// Unit tests for the clock math.
#include <doctest/doctest.h>

#include <cmath>

#include "mainspring/Clock.h"
#include "mainspring/TimeMap.h"

using namespace mainspring;

TEST_SUITE("clock") {
    TEST_CASE("quarters land on exact samples at simple tempos") {
        Clock a(48000, 120, {4, 4});
        CHECK(a.sampleAt(0) == 0);
        CHECK(a.sampleAt(1) == 24000);
        CHECK(a.sampleAt(4) == 96000);
        Clock b(48000, 90, {7, 8});
        CHECK(b.sampleAt(0.5) == 16000);  // one eighth
        CHECK(b.sampleAt(3.5) == 112000);  // one bar of 7/8
        CHECK(b.meter().quartersPerBar() == doctest::Approx(3.5));
    }

    TEST_CASE("positions round up to the first sample at or after them") {
        Clock c(44100, 93.7, {5, 4});
        for (int i = 1; i < 5000; ++i) {
            const double q = i * 0.25;
            const int64_t s = c.sampleAt(q);
            CHECK(c.quarterAt(s) >= q - 1e-9);
            CHECK(c.quarterAt(s - 1) < q);
        }
    }

    TEST_CASE("no drift after an hour at an awkward tempo") {
        Clock c(48000, 93.7, {7, 8});
        const double quarters = 93.7 * 60.0;  // one hour of quarters
        const long double exact = static_cast<long double>(quarters) * 60.0L * 48000.0L / 93.7L;
        CHECK(std::abs(c.sampleAt(quarters) - static_cast<int64_t>(std::ceil(exact - 1e-6L))) <= 1);
    }

    TEST_CASE("tempo change keeps position continuous") {
        Clock c(48000, 120, {4, 4});
        c.setTempo(60, 100000);
        CHECK(c.quarterAt(100000) == doctest::Approx(100000.0 / 24000.0));
        // Next whole beat after the change (beat 5) at 60 BPM.
        CHECK(c.sampleAt(5) == 140000);
        CHECK(c.sampleAt(6) == 188000);
    }

    TEST_CASE("linked clock follows parent tempo at a fixed ratio") {
        Clock a(48000, 120, {4, 4});
        Clock b(48000, 100, {7, 8});
        b.linkTo(a, 0.75, 288000);
        CHECK(b.bpm() == doctest::Approx(90));
        // B jumped from quarter 10 to its next bar line, 10.5.
        CHECK(b.quarterAt(288000) == doctest::Approx(10.5));
        CHECK(b.sampleAt(11) == 288000 + 16000);
        a.setTempo(100, 480000);
        CHECK(b.bpm() == doctest::Approx(75));
        CHECK(b.sampleAt(b.quarterAt(480000) + 0.5) == 480000 + 19200);
    }

    TEST_CASE("unlinking keeps tempo and position") {
        Clock a(48000, 120, {4, 4});
        Clock b(48000, 100, {3, 4});
        b.linkTo(a, 0.5, 0);
        const double q = b.quarterAt(50000);
        b.unlink(50000);
        CHECK_FALSE(b.isLinked());
        CHECK(b.bpm() == doctest::Approx(60));
        CHECK(b.quarterAt(50000) == doctest::Approx(q));
    }

    TEST_CASE("next bar sample") {
        Clock a(48000, 120, {4, 4});
        CHECK(a.nextBarSample(0) == 0);
        CHECK(a.nextBarSample(1) == 96000);
        CHECK(a.nextBarSample(240000) == 288000);
    }

    TEST_CASE("a time map turns quarters into seconds and back through steps and ramps") {
        // 120 for 8 quarters, then a ramp from 60 up to 120 over 4 quarters, then 120.
        const TimeMap m({{0, 120, false}, {8, 60, true}, {12, 120, false}}, {});
        CHECK(m.secondsAt(8) == doctest::Approx(4.0));
        // A linear ramp in quarters from 60 to 120 over 4 quarters takes
        // 60/k * ln(120/60) seconds with k = 15 bpm per quarter.
        CHECK(m.secondsAt(12) == doctest::Approx(4.0 + 4.0 * std::log(2.0)));
        CHECK(m.secondsAt(14) == doctest::Approx(4.0 + 4.0 * std::log(2.0) + 1.0));
        CHECK(m.bpmAt(10) == doctest::Approx(90.0));
        for (double q : {-2.0, 0.0, 3.3, 8.0, 9.7, 11.99, 12.0, 30.0}) {
            CAPTURE(q);
            CHECK(m.quarterAt(m.secondsAt(q)) == doctest::Approx(q).epsilon(1e-12));
        }
    }

    TEST_CASE("meter changes move the bar lines and the beats") {
        // Two bars of 4/4, then 7/8.
        const TimeMap m({}, {{0, {4, 4}}, {2, {7, 8}}});
        CHECK(m.barQuarter(2) == doctest::Approx(8.0));
        CHECK(m.barQuarter(3) == doctest::Approx(11.5));
        CHECK(m.barAt(11.4) == 2);
        CHECK(m.barAt(11.5) == 3);
        CHECK(m.meterAt(9.0) == Meter{7, 8});
        bool bar = false;
        CHECK(m.nextBeat(8.1, bar) == doctest::Approx(8.5));
        CHECK_FALSE(bar);
        CHECK(m.nextBeat(11.2, bar) == doctest::Approx(11.5));
        CHECK(bar);
        CHECK(m.nextBarAtOrAfter(9.0) == doctest::Approx(11.5));
    }

    TEST_CASE("a clock on a map lands every quarter on the sample the map says") {
        const TimeMap m({{0, 120, true}, {8, 240, false}}, {});
        Clock c(48000.0, 120.0, {4, 4});
        c.setMap(&m, 0);
        for (double q = 0; q < 16; q += 0.25) {
            CAPTURE(q);
            CHECK(c.sampleAt(q) == static_cast<int64_t>(std::ceil(m.secondsAt(q) * 48000.0 - 1e-6)));
            CHECK(c.quarterAt(c.sampleAt(q)) >= q - 1e-9);
        }
        // Locating puts a free clock where the map says for that time.
        c.locate(c.timelineQuarter(96000), 96000);
        CHECK(c.quarterAt(96000) == doctest::Approx(m.quarterAt(2.0)));
        CHECK(c.bpmAt(c.sampleAt(4.0)) == doctest::Approx(180.0));
    }
}
