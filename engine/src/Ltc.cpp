// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "signalbox/Ltc.h"

#include <algorithm>
#include <cmath>

namespace signalbox {

namespace {

// Bits 64 to 79 of every frame, in the order they are sent.
const uint8_t kSync[16] = {0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1};
const int kRates[] = {24, 25, 30};
const double kStartHours[] = {0.0, 1.0, 10.0};

void put(std::array<uint8_t, 80>& bits, int at, int count, int value) {
    for (int i = 0; i < count; ++i) bits[static_cast<size_t>(at + i)] = static_cast<uint8_t>((value >> i) & 1);
}

int take(const std::vector<uint8_t>& bits, size_t at, int count) {
    int v = 0;
    for (int i = 0; i < count; ++i) v |= bits[at + static_cast<size_t>(i)] << i;
    return v;
}

}  // namespace

std::array<uint8_t, 80> ltcFrameBits(const Timecode& tc, int fps) {
    std::array<uint8_t, 80> bits{};
    put(bits, 0, 4, tc.frames % 10);
    put(bits, 8, 2, tc.frames / 10);
    put(bits, 16, 4, tc.seconds % 10);
    put(bits, 24, 3, tc.seconds / 10);
    put(bits, 32, 4, tc.minutes % 10);
    put(bits, 40, 3, tc.minutes / 10);
    put(bits, 48, 4, tc.hours % 10);
    put(bits, 56, 2, tc.hours / 10);
    for (int i = 0; i < 16; ++i) bits[static_cast<size_t>(64 + i)] = kSync[i];
    int ones = 0;
    for (uint8_t b : bits) ones += b;
    // The polarity correction bit: 59 at 25 frames a second, 27 otherwise.
    if (ones % 2) bits[fps == 25 ? 59 : 27] = 1;
    return bits;
}

std::vector<LtcFrame> ltcDecode(const float* audio, int64_t numSamples, double sampleRate) {
    // Where the level changes sign.
    std::vector<int64_t> edges;
    bool high = false;
    bool known = false;
    for (int64_t i = 0; i < numSamples; ++i) {
        if (std::abs(audio[i]) < 0.02f) continue;
        const bool h = audio[i] > 0;
        if (known && h != high) edges.push_back(i);
        high = h;
        known = true;
    }
    std::vector<LtcFrame> out;
    if (edges.size() < 200) return out;
    // A bit lasts between 1/2400 s (30 fps) and 1/1920 s (24 fps); a gap
    // under three quarters of the shortest whole bit is half of a one.
    std::vector<int64_t> gaps;
    for (size_t i = 1; i < edges.size(); ++i) gaps.push_back(edges[i] - edges[i - 1]);
    std::vector<int64_t> sorted = gaps;
    std::sort(sorted.begin(), sorted.end());
    const double whole = static_cast<double>(sorted[sorted.size() * 9 / 10]);  // the long gaps are zeros
    if (whole < sampleRate / 4800.0 || whole > sampleRate / 960.0) return out;
    std::vector<uint8_t> bits;
    std::vector<int64_t> starts;
    for (size_t i = 0; i < gaps.size(); ++i) {
        if (static_cast<double>(gaps[i]) > whole * 1.5) {  // a pause: start over
            bits.clear();
            starts.clear();
            continue;
        }
        if (static_cast<double>(gaps[i]) > whole * 0.75) {
            bits.push_back(0);
            starts.push_back(edges[i]);
        } else if (i + 1 < gaps.size() && static_cast<double>(gaps[i + 1]) <= whole * 0.75) {
            bits.push_back(1);
            starts.push_back(edges[i]);
            ++i;
        }
        if (bits.size() < 80) continue;
        const size_t first = bits.size() - 80;
        if (!std::equal(kSync, kSync + 16, bits.begin() + static_cast<std::ptrdiff_t>(first + 64))) continue;
        LtcFrame f;
        f.sample = starts[first];
        f.time = {take(bits, first + 48, 4) + 10 * take(bits, first + 56, 2), take(bits, first + 32, 4) + 10 * take(bits, first + 40, 3),
                  take(bits, first + 16, 4) + 10 * take(bits, first + 24, 3), take(bits, first, 4) + 10 * take(bits, first + 8, 2)};
        out.push_back(f);
        bits.clear();
        starts.clear();
    }
    return out;
}

void LtcOut::prepare(double sampleRate, int) {
    sampleRate_ = sampleRate > 0 ? sampleRate : 48000.0;
    // Edges take about 40 microseconds, as the standard asks, instead of one sample.
    slope_ = static_cast<float>(std::min(1.0, 1.0 / (sampleRate_ * 0.00004)));
    frame_ = -1;
    smooth_ = 0.0f;
}

std::vector<ParameterInfo> LtcOut::parameters() const {
    auto choices = [](const char* id, const char* name, std::vector<std::string> names, int def) {
        ParameterInfo p;
        p.id = id;
        p.name = name;
        p.max = static_cast<float>(names.size() - 1);
        p.defaultValue = static_cast<float>(def);
        p.choices = std::move(names);
        return p;
    };
    std::vector<ParameterInfo> ps;
    ps.push_back(choices("rate", "Frames", {"24", "25", "30"}, 1));
    ps.push_back(choices("start", "Starts at", {"00h", "01h", "10h"}, 0));
    ps.push_back({"level", "Level", -30.0f, 0.0f, -12.0f, {}});
    return ps;
}

void LtcOut::setParameter(int index, float value) {
    const auto pick = [&](int count) { return std::clamp(static_cast<int>(std::lround(value)), 0, count - 1); };
    switch (index) {
        case kRate:
            fps_ = kRates[pick(3)];
            frame_ = -1;
            break;
        case kStart: startSeconds_ = kStartHours[pick(3)] * 3600.0; break;
        case kLevel: level_ = std::pow(10.0f, std::clamp(value, -30.0f, 0.0f) / 20.0f); break;
        default: break;
    }
}

void LtcOut::process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent>, const TimeInfo& time) {
    if (!time.playing) {
        // Let the last edge settle to silence rather than hold a level.
        for (int i = 0; i < numFrames && smooth_ != 0.0f; ++i) {
            smooth_ *= 0.99f;
            if (std::abs(smooth_) < 1e-5f) smooth_ = 0.0f;
            for (int c = 0; c < numChannels; ++c) audio[c][i] += smooth_;
        }
        return;
    }
    const double perFrame = sampleRate_ / fps_;  // samples in a timecode frame
    const int64_t startFrames = static_cast<int64_t>(std::llround(startSeconds_ * fps_));
    for (int i = 0; i < numFrames; ++i) {
        const double pos = static_cast<double>(time.timelineSample + i) / perFrame;
        const int64_t frame = static_cast<int64_t>(std::floor(pos));
        if (frame != frame_) {
            frame_ = frame;
            bits_ = ltcFrameBits(timecodeOfFrame(frame + startFrames, fps_), fps_);
            uint8_t flips = 0;
            for (size_t b = 0; b < 80; ++b) {
                flipsBefore_[b] = flips;
                flips = static_cast<uint8_t>((flips + 1 + bits_[b]) & 1);
            }
        }
        const double inFrame = (pos - static_cast<double>(frame)) * 80.0;
        const auto bit = static_cast<size_t>(std::min(79.0, inFrame));
        // One flip at the start of the bit, one more in the middle of a one.
        const int flips = flipsBefore_[bit] + 1 + ((bits_[bit] && inFrame - static_cast<double>(bit) >= 0.5) ? 1 : 0);
        const float target = (flips & 1) ? level_ : -level_;
        const float step = slope_ * 2.0f * level_;
        smooth_ += std::clamp(target - smooth_, -step, step);
        for (int c = 0; c < numChannels; ++c) audio[c][i] += smooth_;
    }
}

}  // namespace signalbox
