// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Instruments.h"
#include "signalbox/Sampler.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace signalbox {

namespace {
constexpr double kTwoPi = 2.0 * std::numbers::pi;
}

// ---------------------------------------------------------------- Click

void ClickInstrument::prepare(double sampleRate, int) {
    sampleRate_ = sampleRate;
    lengthSamples_ = static_cast<int>(0.025 * sampleRate);  // 25 ms
    remaining_ = 0;
}

void ClickInstrument::process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                              const TimeInfo&) {
    size_t next = 0;
    for (int i = 0; i < numFrames; ++i) {
        while (next < midi.size() && midi[next].offset <= i) {
            const auto& e = midi[next++];
            if (e.isNoteOn()) {
                const bool accent = e.data1 >= 72;
                frequency_ = accent ? 1760.0 : 1100.0;
                level_ = (accent ? 0.9f : 0.6f) * (static_cast<float>(e.data2) / 127.0f);
                remaining_ = lengthSamples_;
                position_ = 0;
            }
        }
        if (remaining_ > 0) {
            const double t = static_cast<double>(position_) / sampleRate_;
            const double decay = std::exp(-t * 180.0);
            // cos starts at 1, so the first sample of a click is never zero.
            const float s = level_ * static_cast<float>(std::cos(kTwoPi * frequency_ * t) * decay);
            for (int c = 0; c < numChannels; ++c) audio[c][i] += s;
            ++position_;
            --remaining_;
        }
    }
}

// ---------------------------------------------------------------- Synth

void SimpleSynth::prepare(double sampleRate, int) {
    sampleRate_ = sampleRate;
    attackStep_ = static_cast<float>(1.0 / (0.004 * sampleRate));
    decayStep_ = static_cast<float>((1.0 - sustain_) / (0.15 * sampleRate));
    releaseStep_ = static_cast<float>(1.0 / (releaseSeconds_ * sampleRate));
    reset();
}

std::vector<ParameterInfo> SimpleSynth::parameters() const {
    return {{"tone", "Tone", 0.0f, 1.0f, 0.25f, {}}, {"release", "Release (s)", 0.01f, 2.0f, 0.12f, {}}};
}

void SimpleSynth::setParameter(int index, float value) {
    if (index == 0) {
        tone_ = std::clamp(value, 0.01f, 1.0f);  // the low-pass coefficient
    } else if (index == 1) {
        releaseSeconds_ = std::clamp(value, 0.01f, 2.0f);
        releaseStep_ = static_cast<float>(1.0 / (releaseSeconds_ * sampleRate_));
    }
}

void SimpleSynth::reset() {
    for (auto& v : voices_) v = Voice{};
}

void SimpleSynth::noteOn(int note, float velocity) {
    Voice* target = nullptr;
    for (auto& v : voices_)
        if (v.stage == 0) { target = &v; break; }
    if (!target) {
        target = &voices_[0];
        for (auto& v : voices_)
            if (v.age < target->age) target = &v;
    }
    const double freq = 440.0 * std::pow(2.0, (note - 69) / 12.0);
    *target = Voice{};
    target->note = note;
    target->increment = freq / sampleRate_;
    target->velocity = velocity;
    target->stage = 1;
    target->age = ++ageCounter_;
}

void SimpleSynth::noteOff(int note) {
    for (auto& v : voices_)
        if (v.note == note && v.stage != 0 && v.stage != 4) v.stage = 4;
}

void SimpleSynth::renderVoices(float* const* audio, int numChannels, int start, int end) {
    for (auto& v : voices_) {
        if (v.stage == 0) continue;
        for (int i = start; i < end; ++i) {
            switch (v.stage) {
                case 1: v.env += attackStep_; if (v.env >= 1.0f) { v.env = 1.0f; v.stage = 2; } break;
                case 2: v.env -= decayStep_; if (v.env <= sustain_) { v.env = sustain_; v.stage = 3; } break;
                case 3: break;
                case 4: v.env -= releaseStep_; if (v.env <= 0.0f) { v.env = 0.0f; v.stage = 0; } break;
            }
            if (v.stage == 0) break;
            const double p = v.phase;
            const float saw = static_cast<float>(2.0 * p - 1.0);
            const float tri = static_cast<float>(1.0 - 4.0 * std::abs(p - 0.5));
            const float raw = 0.35f * saw + 0.65f * tri;
            v.lp += tone_ * (raw - v.lp);
            const float s = v.lp * v.env * v.velocity * 0.25f;
            for (int c = 0; c < numChannels; ++c) audio[c][i] += s;
            v.phase += v.increment;
            if (v.phase >= 1.0) v.phase -= 1.0;
        }
    }
}

void SimpleSynth::process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                          const TimeInfo&) {
    int cursor = 0;
    for (const auto& e : midi) {
        const int at = std::clamp(e.offset, 0, numFrames);
        renderVoices(audio, numChannels, cursor, at);
        cursor = at;
        if (e.isNoteOn()) noteOn(e.data1, static_cast<float>(e.data2) / 127.0f);
        else if (e.isNoteOff()) noteOff(e.data1);
    }
    renderVoices(audio, numChannels, cursor, numFrames);
}

// ---------------------------------------------------------------- Tone

void TestTone::process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent>,
                       const TimeInfo&) {
    const double inc = frequency_ / sampleRate_;
    for (int i = 0; i < numFrames; ++i) {
        const float s = level_ * static_cast<float>(std::sin(kTwoPi * phase_));
        for (int c = 0; c < numChannels; ++c) audio[c][i] += s;
        phase_ += inc;
        if (phase_ >= 1.0) phase_ -= 1.0;
    }
}

std::unique_ptr<Processor> makeBuiltinInstrument(const std::string& name) {
    if (name == "click") return std::make_unique<ClickInstrument>();
    if (name == "synth") return std::make_unique<SimpleSynth>();
    if (name == "tone") return std::make_unique<TestTone>();
    if (name == "sampler") return std::make_unique<Sampler>(std::vector<Sampler::Zone>{}, false);  // silent until given a path
    return nullptr;
}

}  // namespace signalbox
