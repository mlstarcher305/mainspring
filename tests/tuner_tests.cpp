// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include <doctest/doctest.h>

#include <cmath>
#include <vector>

#include "signalbox/Looper.h"
#include "signalbox/Tuner.h"

using namespace signalbox;

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

struct Rig {
    Tuner tuner;
    TimeInfo time;
    double phase = 0.0;
    float lastOut = 0.0f;

    Rig() {
        tuner.prepare(kRate, kBlock);
        const auto ps = tuner.parameters();
        for (size_t i = 0; i < ps.size(); ++i) tuner.setParameter(static_cast<int>(i), ps[i].defaultValue);
    }
    // A tone with a few harmonics, as a string has, for `seconds`.
    void play(double hz, double seconds, float level = 0.3f) {
        std::vector<float> l(kBlock), r(kBlock);
        const int blocks = static_cast<int>(seconds * kRate / kBlock);
        for (int b = 0; b < blocks; ++b) {
            for (int i = 0; i < kBlock; ++i) {
                const double p = phase * 2.0 * 3.14159265358979323846;
                l[static_cast<size_t>(i)] = r[static_cast<size_t>(i)] =
                    level * static_cast<float>(std::sin(p) + 0.5 * std::sin(2 * p) + 0.25 * std::sin(3 * p));
                phase += hz / kRate;
            }
            float* chans[2] = {l.data(), r.data()};
            tuner.process(chans, 2, kBlock, {}, time);
            lastOut = l[kBlock / 2];
        }
    }
    std::string note() {
        const auto infos = tuner.readouts();
        const auto at = static_cast<size_t>(std::lround(tuner.readout(Tuner::kNote) - infos[0].min));
        return infos[0].names.at(at);
    }
};

}  // namespace

TEST_SUITE("tuner") {
    TEST_CASE("it names the note it hears and says how far off it is") {
        Rig rig;
        CHECK(rig.note() == "-");
        rig.play(440.0, 0.5);
        CHECK(rig.note() == "A4");
        CHECK(std::abs(rig.tuner.readout(Tuner::kCents)) < 2.0f);
        CHECK(rig.tuner.readout(Tuner::kFrequency) == doctest::Approx(440.0f).epsilon(0.002));
        CHECK(rig.lastOut != 0.0f);  // the audio passes through
        rig.play(445.0, 0.5);        // 19.6 cents sharp
        CHECK(rig.note() == "A4");
        CHECK(rig.tuner.readout(Tuner::kCents) == doctest::Approx(19.6f).epsilon(0.1));
        rig.play(82.41, 0.6);  // a guitar's low E
        CHECK(rig.note() == "E2");
        CHECK(std::abs(rig.tuner.readout(Tuner::kCents)) < 3.0f);
        rig.play(30.87, 0.8);  // a five-string bass's low B
        CHECK(rig.note() == "B0");
        rig.play(1046.5, 0.5);
        CHECK(rig.note() == "C6");
        CHECK(std::abs(rig.tuner.readout(Tuner::kCents)) < 4.0f);
    }

    TEST_CASE("silence clears the reading after a moment, and the reference pitch moves the notes") {
        Rig rig;
        rig.play(440.0, 0.5);
        rig.play(440.0, 0.2, 0.0f);
        CHECK(rig.note() == "A4");  // held through a short gap
        rig.play(440.0, 0.6, 0.0f);
        CHECK(rig.note() == "-");
        CHECK(rig.tuner.readout(Tuner::kFrequency) == 0.0f);
        rig.tuner.setParameter(Tuner::kReference, 432.0f);
        rig.play(432.0, 0.5);
        CHECK(rig.note() == "A4");
        CHECK(std::abs(rig.tuner.readout(Tuner::kCents)) < 2.0f);
        rig.play(440.0, 0.5);  // 31.8 cents above A at 432
        CHECK(rig.tuner.readout(Tuner::kCents) == doctest::Approx(31.8f).epsilon(0.1));
    }

    TEST_CASE("a clock tuned away from 440 sets the reference; at 440 the tuner's own setting counts") {
        Rig rig;
        rig.time.a4 = 432.0f;
        rig.play(432.0, 0.5);
        CHECK(rig.note() == "A4");
        CHECK(std::abs(rig.tuner.readout(Tuner::kCents)) < 2.0f);
        // The clock wins over the tuner's own A4.
        rig.tuner.setParameter(Tuner::kReference, 445.0f);
        rig.play(432.0, 0.5);
        CHECK(std::abs(rig.tuner.readout(Tuner::kCents)) < 2.0f);
        rig.time.a4 = 440.0f;
        rig.play(445.0, 0.5);
        CHECK(rig.note() == "A4");
        CHECK(std::abs(rig.tuner.readout(Tuner::kCents)) < 2.0f);
    }

    TEST_CASE("mute silences the track while it listens, and it loads as a built-in effect") {
        Rig rig;
        rig.tuner.setParameter(Tuner::kMute, 1.0f);
        rig.play(220.0, 0.5);
        CHECK(rig.lastOut == 0.0f);
        CHECK(rig.note() == "A3");
        auto made = makeBuiltinEffect("tuner");
        REQUIRE(made);
        CHECK(std::string(made->name()) == "Tuner");
        CHECK_FALSE(made->isInstrument());
        CHECK(made->readouts().size() == 3);
    }
}
