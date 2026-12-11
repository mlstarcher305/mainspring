// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The synthesized drum voices. Each model is a few lines in start() (what to
// set up) and next() (one sample). Characters change the starting numbers so
// one model can sound like the kick of several different classic machines.

#include "signalbox/DrumSynth.h"

#include <algorithm>
#include <cmath>

namespace signalbox {

namespace {
constexpr double kTwoPi = 6.283185307179586;
// Ratios of the six square waves of a classic analog metal (hats, cymbals).
constexpr float kHatRatios[6] = {1.0f, 1.4826f, 1.8004f, 2.546f, 2.6303f, 3.8968f};
constexpr float kRideRatios[6] = {1.0f, 1.342f, 1.837f, 2.172f, 2.698f, 3.214f};

float clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
}  // namespace

const std::vector<DrumModelInfo>& drumModels() {
    static const std::vector<DrumModelInfo> models = {
        {DrumModel::Kick, "kick", "Kick", 36, "#e11d48"},
        {DrumModel::Snare, "snare", "Snare", 38, "#f97316"},
        {DrumModel::Rim, "rim", "Rim", 37, "#f59e0b"},
        {DrumModel::Clap, "clap", "Clap", 39, "#eab308"},
        {DrumModel::ClosedHat, "closed-hat", "Closed hat", 42, "#22c55e"},
        {DrumModel::PedalHat, "pedal-hat", "Pedal hat", 44, "#16a34a"},
        {DrumModel::OpenHat, "open-hat", "Open hat", 46, "#10b981"},
        {DrumModel::LowTom, "low-tom", "Low tom", 45, "#0ea5e9"},
        {DrumModel::MidTom, "mid-tom", "Mid tom", 47, "#3b82f6"},
        {DrumModel::HighTom, "high-tom", "High tom", 50, "#6366f1"},
        {DrumModel::Cowbell, "cowbell", "Cowbell", 56, "#a855f7"},
        {DrumModel::Shaker, "shaker", "Shaker", 70, "#84cc16"},
        {DrumModel::Crash, "crash", "Crash", 49, "#14b8a6"},
        {DrumModel::Ride, "ride", "Ride", 51, "#06b6d4"},
        {DrumModel::Clave, "clave", "Clave", 75, "#d946ef"},
        {DrumModel::Conga, "conga", "Conga", 63, "#ec4899"},
        {DrumModel::Tambourine, "tambourine", "Tambourine", 54, "#facc15"},
        {DrumModel::Zap, "zap", "Zap", 52, "#f43f5e"},
    };
    return models;
}

const DrumModelInfo* drumModel(const std::string& id) {
    for (const auto& m : drumModels())
        if (id == m.id) return &m;
    return nullptr;
}

const std::vector<std::string>& drumCharacters() {
    static const std::vector<std::string> c = {"analog", "punch", "tight", "digital", "vintage"};
    return c;
}

void DrumSynthVoice::Env::set(float v, float seconds, double sr) {
    value = v;
    mul = static_cast<float>(std::exp(-1.0 / (std::max(0.0005f, seconds) * sr)));
}

void DrumSynthVoice::Svf::set(float hz, float q, double sr) {
    hz = std::clamp(hz, 20.0f, static_cast<float>(sr * 0.45));
    g = static_cast<float>(std::tan(3.141592653589793 * hz / sr));
    k = 1.0f / std::max(0.1f, q);
}

void DrumSynthVoice::Svf::run(float x, float& lp, float& bp, float& hp) {
    const float a1 = 1.0f / (1.0f + g * (g + k));
    const float a2 = g * a1;
    const float a3 = g * a2;
    const float v3 = x - ic2;
    const float v1 = a1 * ic1 + a2 * v3;
    const float v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.0f * v1 - ic1;
    ic2 = 2.0f * v2 - ic2;
    lp = v2;
    bp = v1;
    hp = x - k * v1 - v2;
}

float DrumSynthVoice::noise() {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return static_cast<float>(static_cast<int32_t>(rng_)) * (1.0f / 2147483648.0f);
}

// Six square waves at fixed ratios: the metallic sound of analog hats.
float DrumSynthVoice::metal(const float* ratios, int n, float base) {
    float sum = 0.0f;
    for (int i = 0; i < n; ++i) {
        ph_[i] += base * ratios[i] / sr_;
        ph_[i] -= std::floor(ph_[i]);
        sum += ph_[i] < 0.5 ? 1.0f : -1.0f;
    }
    return sum / static_cast<float>(n);
}

void DrumSynthVoice::start(const DrumSound& sound, float velocity, double sampleRate, uint32_t seed) {
    s_ = sound;
    sr_ = sampleRate;
    active_ = true;
    releasing_ = false;
    fade_ = 1.0f;
    fadeStep_ = static_cast<float>(1.0 / (0.005 * sampleRate));
    vel_ = clamp01(velocity);
    rng_ = seed ? seed : 0x9e3779b9u;
    age_ = 0;
    for (auto& p : ph_) p = 0.0;
    f1_ = {};
    f2_ = {};
    amp_ = body_ = pitch_ = click_ = noiseEnv_ = aux_ = Env{};
    held_ = 0.0f;
    tail_ = 0.0f;
    shape_ = 0.0f;
    clapBursts_ = 0;

    const int c = std::clamp(s_.character, 0, static_cast<int>(drumCharacters().size()) - 1);
    const float tr = std::pow(2.0f, std::clamp(s_.tune, -24.0f, 24.0f) / 12.0f);
    const float ds = std::pow(4.0f, (clamp01(s_.decay) - 0.5f) * 2.0f);  // 0.25 .. 4
    const float tone = clamp01(s_.tone);
    const float snap = clamp01(s_.snap) * (0.6f + 0.4f * vel_);
    auto pick = [c](float analog, float punch, float tight, float digital, float vintage) {
        const float v[5] = {analog, punch, tight, digital, vintage};
        return v[c];
    };

    switch (s_.model) {
        case DrumModel::Kick:
            base_ = pick(47, 54, 66, 58, 72) * tr;
            sweep_ = (0.4f + tone * 5.0f) * pick(1.0f, 2.2f, 1.4f, 1.6f, 0.5f);
            pitch_.set(1.0f, pick(0.045f, 0.026f, 0.02f, 0.03f, 0.016f), sr_);
            amp_.set(1.0f, pick(0.45f, 0.3f, 0.17f, 0.26f, 0.2f) * ds, sr_);
            click_.set(snap * pick(0.45f, 1.0f, 0.6f, 0.7f, 0.15f), 0.0035f, sr_);
            noiseEnv_.set(s_.noise * 0.5f, 0.05f * ds, sr_);
            f1_.set(3500.0f, 0.7f, sr_);
            f2_.set(260.0f, 0.7f, sr_);
            break;
        case DrumModel::Snare:
            base_ = pick(185, 195, 240, 205, 225) * tr;
            sweep_ = 0.3f + snap * 0.6f;
            pitch_.set(1.0f, 0.012f, sr_);
            body_.set(1.0f, pick(0.11f, 0.08f, 0.055f, 0.075f, 0.065f) * ds, sr_);
            noiseEnv_.set(1.0f, pick(0.2f, 0.19f, 0.12f, 0.16f, 0.11f) * ds, sr_);
            click_.set(snap * 0.8f, 0.005f, sr_);
            f1_.set((pick(900, 1400, 1800, 1200, 2200) + tone * 5000.0f) * tr, 0.7f, sr_);
            f2_.set(pick(7000, 9000, 8000, 6000, 5000) + tone * 4000.0f, 0.7f, sr_);
            break;
        case DrumModel::Rim:
            base_ = pick(455, 500, 520, 480, 560) * tr;
            amp_.set(1.0f, pick(0.014f, 0.012f, 0.01f, 0.012f, 0.02f) * ds, sr_);
            noiseEnv_.set(s_.noise, 0.008f * ds, sr_);
            click_.set(snap, 0.002f, sr_);
            f1_.set(1700.0f * tr + tone * 1500.0f, 5.0f, sr_);
            break;
        case DrumModel::Clap:
            amp_.set(1.0f, 0.009f, sr_);
            noiseEnv_.set(0.0f, pick(0.16f, 0.2f, 0.12f, 0.14f, 0.1f) * ds, sr_);
            shape_ = pick(0.0105f, 0.009f, 0.008f, 0.0115f, 0.013f);  // seconds between bursts
            clapBursts_ = c == 2 ? 3 : 4;
            f1_.set((1000.0f + tone * 1600.0f) * tr, 1.2f + snap * 3.0f, sr_);
            f2_.set(600.0f, 0.7f, sr_);
            break;
        case DrumModel::ClosedHat:
        case DrumModel::PedalHat:
        case DrumModel::OpenHat: {
            base_ = pick(205, 225, 240, 260, 330) * tr;
            const float len = s_.model == DrumModel::ClosedHat ? pick(0.045f, 0.05f, 0.035f, 0.04f, 0.03f)
                              : s_.model == DrumModel::PedalHat ? 0.11f
                                                                 : pick(0.42f, 0.38f, 0.3f, 0.32f, 0.25f);
            amp_.set(1.0f, len * ds, sr_);
            click_.set(snap * 0.6f, 0.003f, sr_);
            f1_.set(std::min(16000.0f, 9500.0f * tr), 1.0f, sr_);
            f2_.set((5000.0f + tone * 5000.0f) * std::sqrt(tr), 0.8f, sr_);
            shape_ = pick(0.15f, 0.6f, 0.25f, 0.55f, 0.1f);  // noise mixed into the metal
            break;
        }
        case DrumModel::LowTom:
        case DrumModel::MidTom:
        case DrumModel::HighTom: {
            const float m = s_.model == DrumModel::LowTom ? 1.0f : s_.model == DrumModel::MidTom ? 1.38f : 1.85f;
            base_ = pick(82, 95, 120, 105, 140) * m * tr;
            sweep_ = 0.15f + tone * pick(0.9f, 1.1f, 0.8f, 0.6f, 0.4f);
            pitch_.set(1.0f, 0.08f, sr_);
            amp_.set(1.0f, pick(0.42f, 0.32f, 0.2f, 0.3f, 0.18f) * ds, sr_);
            click_.set(snap * 0.6f, 0.004f, sr_);
            noiseEnv_.set(s_.noise * 0.6f, 0.06f * ds, sr_);
            f1_.set(base_ * 6.0f, 0.7f, sr_);
            break;
        }
        case DrumModel::Cowbell:
            base_ = 540.0f * tr;
            amp_.set(1.0f, 0.03f * ds, sr_);
            aux_.set(0.55f, pick(0.3f, 0.25f, 0.18f, 0.22f, 0.15f) * ds, sr_);
            f1_.set((800.0f + tone * 1800.0f) * tr, 2.5f, sr_);
            click_.set(snap * 0.5f, 0.002f, sr_);
            break;
        case DrumModel::Shaker:
            amp_.set(1.0f, pick(0.07f, 0.06f, 0.05f, 0.06f, 0.09f) * ds, sr_);
            shape_ = 1.0f / static_cast<float>((0.002 + 0.02 * (1.0 - snap)) * sr_);  // attack step
            f1_.set((4500.0f + tone * 5000.0f) * std::sqrt(tr), 0.8f, sr_);
            break;
        case DrumModel::Crash:
            base_ = pick(240, 280, 300, 330, 360) * tr;
            amp_.set(1.0f, pick(0.5f, 0.45f, 0.35f, 0.4f, 0.3f) * ds, sr_);
            click_.set(0.6f + snap * 0.6f, 0.04f, sr_);
            f1_.set(std::min(16000.0f, 8000.0f * tr), 0.9f, sr_);
            f2_.set((3500.0f + tone * 4000.0f) * std::sqrt(tr), 0.7f, sr_);
            shape_ = 0.6f;
            break;
        case DrumModel::Ride:
            base_ = pick(310, 330, 360, 380, 400) * tr;
            amp_.set(1.0f, pick(0.45f, 0.4f, 0.3f, 0.35f, 0.28f) * ds, sr_);
            aux_.set(0.2f + tone * 0.6f, 0.5f * ds, sr_);  // the bell
            click_.set(snap * 0.5f, 0.004f, sr_);
            f1_.set(std::min(15000.0f, 7000.0f * tr), 1.2f, sr_);
            f2_.set(4500.0f * std::sqrt(tr), 0.7f, sr_);
            shape_ = 0.25f;
            break;
        case DrumModel::Clave:
            base_ = pick(2500, 2400, 2700, 2300, 2500) * tr;
            amp_.set(1.0f, 0.035f * ds, sr_);
            click_.set(snap * 0.5f, 0.0015f, sr_);
            f1_.set(base_, 8.0f, sr_);
            break;
        case DrumModel::Conga:
            base_ = pick(240, 260, 300, 270, 330) * tr;
            sweep_ = 0.08f + tone * 0.3f;
            pitch_.set(1.0f, 0.03f, sr_);
            amp_.set(1.0f, pick(0.22f, 0.18f, 0.14f, 0.16f, 0.17f) * ds, sr_);
            click_.set(snap * 0.7f, 0.003f, sr_);
            noiseEnv_.set(s_.noise * 0.5f, 0.02f * ds, sr_);
            f1_.set(2500.0f, 1.0f, sr_);
            break;
        case DrumModel::Tambourine:
            base_ = 520.0f * tr;
            amp_.set(1.0f, pick(0.25f, 0.22f, 0.16f, 0.2f, 0.2f) * ds, sr_);
            shape_ = 1.0f / static_cast<float>((0.001 + 0.01 * (1.0 - snap)) * sr_);
            f1_.set((6500.0f + tone * 4000.0f) * std::sqrt(tr), 1.2f, sr_);
            break;
        case DrumModel::Zap:
            base_ = 70.0f * tr;
            sweep_ = 10.0f + tone * 50.0f;
            pitch_.set(1.0f, 0.02f + 0.03f * (1.0f - snap), sr_);
            amp_.set(1.0f, 0.15f * ds, sr_);
            break;
    }
    if (s_.model == DrumModel::Shaker || s_.model == DrumModel::Tambourine) aux_.value = 0.0f;  // attack ramp
}

float DrumSynthVoice::next() {
    if (!active_) return 0.0f;
    const float sr = static_cast<float>(sr_);
    float out = 0.0f;
    float lp = 0, bp = 0, hp = 0;
    switch (s_.model) {
        case DrumModel::Kick: {
            const float f = base_ * (1.0f + sweep_ * pitch_.tick());
            ph_[0] += f / sr;
            ph_[0] -= std::floor(ph_[0]);
            float body = static_cast<float>(std::sin(kTwoPi * ph_[0]));
            body = body * amp_.tick();
            const float n = noise();
            f1_.run(n, lp, bp, hp);
            const float c = click_.tick();
            ph_[1] += 1800.0 / sr_;
            const float clickTone = static_cast<float>(std::sin(kTwoPi * ph_[1]));
            float nlp, nbp, nhp;
            f2_.run(n, nlp, nbp, nhp);
            out = body + c * (hp * 0.8f + clickTone * 0.5f) + nlp * noiseEnv_.tick() * 2.0f;
            if (amp_.value < 0.0004f) active_ = false;
            break;
        }
        case DrumModel::Snare: {
            const float f = base_ * (1.0f + sweep_ * pitch_.tick());
            ph_[0] += f / sr;
            ph_[0] -= std::floor(ph_[0]);
            ph_[1] += f * 1.75f / sr;
            ph_[1] -= std::floor(ph_[1]);
            const float b = body_.tick();
            const float body = (static_cast<float>(std::sin(kTwoPi * ph_[0])) +
                                0.6f * static_cast<float>(std::sin(kTwoPi * ph_[1]))) *
                               0.6f * b;
            const float n = noise();
            f1_.run(n, lp, bp, hp);
            float l2, b2, h2;
            f2_.run(hp, l2, b2, h2);
            const float ne = noiseEnv_.tick();
            const float mixN = std::clamp(s_.noise, 0.0f, 1.0f);
            out = body * (1.0f - 0.7f * mixN) + l2 * ne * (0.3f + 1.2f * mixN) + n * click_.tick() * 0.6f;
            if (ne < 0.0004f && b < 0.0004f) active_ = false;
            break;
        }
        case DrumModel::Rim: {
            ph_[0] += base_ / sr;
            ph_[1] += base_ * 3.66f / sr;
            const float a = amp_.tick();
            const float tones = static_cast<float>(std::sin(kTwoPi * ph_[0]) * 0.5 + std::sin(kTwoPi * ph_[1]));
            f1_.run(noise() * 3.0f, lp, bp, hp);
            out = tones * a * 0.8f + bp * (noiseEnv_.tick() + click_.tick());
            if (a < 0.0004f) active_ = false;
            break;
        }
        case DrumModel::Clap: {
            const float t = static_cast<float>(age_) / sr;
            const int burst = static_cast<int>(t / shape_);
            if (burst < clapBursts_ && t - burst * shape_ < 1.0f / sr) amp_.value = 1.0f;
            if (burst == clapBursts_ - 1 && noiseEnv_.value == 0.0f && t - burst * shape_ < 1.0f / sr)
                noiseEnv_.value = 0.55f + s_.noise * 0.5f;
            const float n = noise();
            f1_.run(n, lp, bp, hp);
            const float e = amp_.tick() + noiseEnv_.tick();
            out = bp * e * 2.2f;
            if (burst >= clapBursts_ && e < 0.0004f) active_ = false;
            break;
        }
        case DrumModel::ClosedHat:
        case DrumModel::PedalHat:
        case DrumModel::OpenHat: {
            const float mixN = std::clamp(shape_ + s_.noise * 0.6f, 0.0f, 1.0f);
            const float x = metal(kHatRatios, 6, base_) * (1.0f - mixN) + noise() * mixN;
            f1_.run(x, lp, bp, hp);
            float l2, b2, h2;
            f2_.run(bp, l2, b2, h2);
            const float a = amp_.tick();
            out = h2 * (a + click_.tick()) * 1.4f;
            if (a < 0.0004f) active_ = false;
            break;
        }
        case DrumModel::LowTom:
        case DrumModel::MidTom:
        case DrumModel::HighTom:
        case DrumModel::Conga: {
            const float f = base_ * (1.0f + sweep_ * pitch_.tick());
            ph_[0] += f / sr;
            ph_[0] -= std::floor(ph_[0]);
            const float a = amp_.tick();
            const float n = noise();
            f1_.run(n, lp, bp, hp);
            out = static_cast<float>(std::sin(kTwoPi * ph_[0])) * a + lp * noiseEnv_.tick() + hp * click_.tick() * 0.6f;
            if (a < 0.0004f) active_ = false;
            break;
        }
        case DrumModel::Cowbell: {
            ph_[0] += base_ / sr;
            ph_[0] -= std::floor(ph_[0]);
            ph_[1] += base_ * 1.4815f / sr;
            ph_[1] -= std::floor(ph_[1]);
            const float sq = (ph_[0] < 0.5 ? 1.0f : -1.0f) + (ph_[1] < 0.5 ? 1.0f : -1.0f);
            f1_.run(sq, lp, bp, hp);
            const float e = amp_.tick() + aux_.tick();
            out = bp * e * 0.9f + hp * click_.tick() * 0.2f;
            if (e < 0.0004f) active_ = false;
            break;
        }
        case DrumModel::Shaker:
        case DrumModel::Tambourine: {
            aux_.value = std::min(1.0f, aux_.value + shape_);  // attack ramp
            float x = noise();
            if (s_.model == DrumModel::Tambourine) {
                // Jingles: metal at a high pitch, flickering.
                const float jingle = metal(kRideRatios, 6, base_ * 4.0f);
                x = x * (0.4f + s_.noise * 0.4f) + jingle * (0.6f + 0.4f * std::fabs(noise()));
            }
            f1_.run(x, lp, bp, hp);
            const float a = amp_.tick();
            out = hp * a * aux_.value * 0.9f;
            if (a < 0.0004f) active_ = false;
            break;
        }
        case DrumModel::Crash:
        case DrumModel::Ride: {
            const bool ride = s_.model == DrumModel::Ride;
            const float mixN = std::clamp(shape_ + s_.noise * 0.5f, 0.0f, 1.0f);
            const float x = metal(ride ? kRideRatios : kHatRatios, 6, base_) * (1.0f - mixN) + noise() * mixN;
            f1_.run(x, lp, bp, hp);
            float l2, b2, h2;
            f2_.run(bp, l2, b2, h2);
            const float a = amp_.tick();
            float bell = 0.0f;
            if (ride) {
                ph_[5] += base_ * 8.0 / sr_;
                bell = static_cast<float>(std::sin(kTwoPi * ph_[5])) * aux_.tick();
            }
            out = h2 * (a * 0.8f + click_.tick() * 0.5f) + bell * 0.35f;
            if (a < 0.0004f) active_ = false;
            break;
        }
        case DrumModel::Clave: {
            ph_[0] += base_ / sr;
            const float a = amp_.tick();
            f1_.run(noise() * click_.tick(), lp, bp, hp);
            out = static_cast<float>(std::sin(kTwoPi * ph_[0])) * a + bp * 2.0f;
            if (a < 0.0004f) active_ = false;
            break;
        }
        case DrumModel::Zap: {
            const float f = base_ * (1.0f + sweep_ * pitch_.tick());
            ph_[0] += f / sr;
            ph_[0] -= std::floor(ph_[0]);
            const float a = amp_.tick();
            out = static_cast<float>(std::sin(kTwoPi * ph_[0])) * a;
            if (a < 0.0004f) active_ = false;
            break;
        }
    }
    // Drive: soft clipping, louder input as it goes up, level kept close.
    if (s_.drive > 0.001f) {
        const float d = 1.0f + s_.drive * 9.0f;
        out = std::tanh(out * d) / std::tanh(d) * (1.0f + s_.drive * 0.3f);
    }
    // The early digital character: 8-bit steps held at about 28 kHz.
    if (s_.character == 3) {
        const int hold = std::max(1, static_cast<int>(sr_ / 28000.0 + 0.5));
        if (age_ % static_cast<uint32_t>(hold) == 0) held_ = std::round(out * 127.0f) / 127.0f;
        out = held_;
    }
    ++age_;
    if (releasing_) {
        fade_ -= fadeStep_;
        if (fade_ <= 0.0f) {
            active_ = false;
            return 0.0f;
        }
        out *= fade_;
    }
    // Ten seconds is the longest any voice may ring.
    if (age_ > static_cast<uint32_t>(sr_ * 10.0)) active_ = false;
    return out;
}

}  // namespace signalbox
