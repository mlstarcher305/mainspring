// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The spectrum analyzer: the transform, the bands, and the tap on the mix
// and on sum groups.
#include <doctest/doctest.h>

#include <cmath>
#include <complex>
#include <vector>

#include "signalbox/Session.h"
#include "signalbox/Spectrum.h"

using namespace signalbox;

namespace {

constexpr double kTwoPi = 6.283185307179586;

// An instrument that plays a steady 1 kHz sine at half scale, notes or not.
struct Sine final : Processor {
    void prepare(double sampleRate, int) override { rate = sampleRate; }
    void process(float* const* audio, int channels, int frames, std::span<const MidiEvent>, const TimeInfo&) override {
        for (int i = 0; i < frames; ++i) {
            const auto v = static_cast<float>(0.5 * std::sin(phase));
            phase += kTwoPi * 1000.0 / rate;
            for (int c = 0; c < channels; ++c) audio[c][i] += v;
        }
    }
    bool isInstrument() const override { return true; }
    const char* name() const override { return "sine"; }
    double rate = 48000.0, phase = 0.0;
};

size_t loudest(const std::vector<float>& levels) {
    size_t best = 0;
    for (size_t i = 1; i < levels.size(); ++i)
        if (levels[i] > levels[best]) best = i;
    return best;
}

}  // namespace

TEST_SUITE("spectrum") {

TEST_CASE("the transform finds a sine in its bin") {
    std::vector<std::complex<float>> data(64);
    for (size_t i = 0; i < data.size(); ++i) data[i] = {static_cast<float>(std::cos(kTwoPi * 5.0 * static_cast<double>(i) / 64.0)), 0.0f};
    fft(data);
    for (size_t k = 0; k < 32; ++k) {
        if (k == 5) CHECK(std::abs(data[k]) == doctest::Approx(32.0f).epsilon(0.001));
        else CHECK(std::abs(data[k]) < 0.001f);
    }
    // A size that is not a power of two is left alone.
    std::vector<std::complex<float>> odd(6, {1.0f, 0.0f});
    fft(odd);
    CHECK(odd[3].real() == doctest::Approx(1.0f));
}

TEST_CASE("bands read a full-scale sine as 0 dB at its frequency, and silence as the floor") {
    std::vector<float> samples(static_cast<size_t>(Spectrum::kSize));
    for (size_t i = 0; i < samples.size(); ++i) samples[i] = static_cast<float>(std::sin(kTwoPi * 440.0 * static_cast<double>(i) / 48000.0));
    const auto b = spectrumBands(samples, 48000.0, 60, 20.0, 20000.0);
    REQUIRE(b.levels.size() == 60);
    REQUIRE(b.frequencies.size() == 60);
    const size_t top = loudest(b.levels);
    CHECK(b.levels[top] < 0.1f);
    CHECK(b.levels[top] > -1.5f);  // the tone may sit between two bins
    CHECK(b.frequencies[top] > 440.0f / 1.13f);
    CHECK(b.frequencies[top] < 440.0f * 1.13f);
    // Bands climb in pitch from 20 Hz to 20 kHz, and far from the tone there is next to nothing.
    CHECK(b.frequencies.front() > 20.0f);
    CHECK(b.frequencies.back() < 20000.0f);
    for (size_t i = 1; i < b.frequencies.size(); ++i) CHECK(b.frequencies[i] > b.frequencies[i - 1]);
    CHECK(b.levels[55] < -80.0f);
    CHECK(b.levels[2] < -60.0f);

    const std::vector<float> silent(static_cast<size_t>(Spectrum::kSize), 0.0f);
    for (float v : spectrumBands(silent, 48000.0, 16, 20.0, 20000.0).levels) CHECK(v == doctest::Approx(Spectrum::kFloor));
    // The wrong number of samples gives the floor, not a crash.
    CHECK(spectrumBands({1.0f, 2.0f}, 48000.0, 8, 20.0, 20000.0).levels.size() == 8);
}

TEST_CASE("the tap keeps the newest samples whatever the block size") {
    Spectrum s;
    s.prepare(48000.0);
    std::vector<float> block(300);
    double phase = 0.0;
    for (int n = 0; n < 40; ++n) {  // 12000 samples: the ring wraps
        for (auto& v : block) {
            v = static_cast<float>(0.25 * std::sin(phase));
            phase += kTwoPi * 2000.0 / 48000.0;
        }
        s.process(block.data(), block.data(), static_cast<int>(block.size()));
    }
    const auto b = s.read(40);
    const size_t top = loudest(b.levels);
    CHECK(b.levels[top] == doctest::Approx(-12.04f).epsilon(0.1));
    CHECK(std::abs(b.frequencies[top] - 2000.0f) < 250.0f);
}

TEST_CASE("the mix, a sum group and a track have a spectrum; a vca group does not") {
    Session s;
    s.registerSlotLoader("sine", [](const SlotSpec&, double, int) {
        SlotLoadResult r;
        r.processor = std::make_unique<Sine>();
        return r;
    }, true);
    s.prepare(48000.0, 256, 0, 2);
    std::string error;
    const std::string t = s.state().tracks.empty() ? s.addTrack("midi") : s.state().tracks.back().id;
    REQUIRE(s.setSlot(t, 0, {"sine", "", "", "", ""}));
    REQUIRE(s.setControl(t, "gain", 1.0f, error));
    std::vector<float> a(256), b(256);
    float* out[2] = {a.data(), b.data()};
    for (int i = 0; i < 60; ++i) {
        s.process(nullptr, 0, out, 2, 256);
        s.idle();
    }
    Session::SpectrumInfo mix;
    REQUIRE(s.spectrum("mix", 64, mix));
    REQUIRE(mix.levels.size() == 64);
    CHECK(mix.sampleRate == doctest::Approx(48000.0));
    const size_t top = loudest(mix.levels);
    CHECK(std::abs(mix.frequencies[top] - 1000.0f) < 80.0f);
    CHECK(mix.levels[top] > -30.0f);
    CHECK(mix.levels[5] < mix.levels[top] - 40.0f);

    const std::string group = s.groups().front().id;  // the Main sum group
    Session::SpectrumInfo g;
    REQUIRE(s.spectrum(group, 8, g));
    CHECK(g.levels.size() == 8);
    REQUIRE(s.spectrum(group, 1000, g));
    CHECK(g.levels.size() == 256);  // kept within 8 to 256
    // A track's is taken before its fader: the same picture with the fader down.
    Session::SpectrumInfo tr;
    REQUIRE(s.spectrum(t, 64, tr));
    const size_t trTop = loudest(tr.levels);
    CHECK(std::abs(tr.frequencies[trTop] - 1000.0f) < 80.0f);
    const float before = tr.levels[trTop];
    REQUIRE(s.setControl(t, "gain", 0.0f, error));
    for (int i = 0; i < 60; ++i) {
        s.process(nullptr, 0, out, 2, 256);
        s.idle();
    }
    REQUIRE(s.spectrum(t, 64, tr));
    CHECK(tr.levels[trTop] == doctest::Approx(before).epsilon(0.05));
    REQUIRE(s.spectrum("mix", 64, mix));
    CHECK(mix.levels[trTop] < -80.0f);
    const std::string vca = s.addGroup("V", "vca", {}, error);
    CHECK_FALSE(s.spectrum(vca, 64, g));
    CHECK_FALSE(s.spectrum("nope", 64, g));
}

}
