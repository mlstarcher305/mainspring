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

void LtcReader::bit(uint8_t b) {
    bits_[static_cast<size_t>(at_)] = b;
    at_ = (at_ + 1) % 80;
    if (count_ < 80) ++count_;
}

int LtcReader::feed(const float* audio, int numFrames, double sampleRate, std::array<Frame, 8>& out) {
    int found = 0;
    // A bit lasts between 1/2400 s (30 frames a second) and 1/1920 s (24);
    // half of one is always shorter than 1/3000 s, a whole one never is.
    const double shortest = sampleRate / 6000.0, split = sampleRate / 3000.0, longest = sampleRate / 1500.0;
    const float decay = static_cast<float>(std::exp(-1.0 / (sampleRate * 0.05)));
    for (int i = 0; i < numFrames; ++i, ++now_) {
        const float v = audio[i];
        const float mag = std::abs(v);
        peak_ = std::max(mag, peak_ * decay);
        if (mag < std::max(0.002f, peak_ * 0.2f)) continue;  // inside the edge, or silence
        const bool h = v > 0;
        if (!known_) {
            known_ = true;
            high_ = h;
            continue;
        }
        if (h == high_) continue;
        high_ = h;
        const double gap = lastEdge_ < 0 ? 0.0 : static_cast<double>(now_ - lastEdge_);
        lastEdge_ = now_;
        if (gap < shortest || gap > longest) {  // not timecode, or a pause: start over
            count_ = 0;
            half_ = false;
            lastFrameEnd_ = -1;
            continue;
        }
        if (gap >= split) {
            half_ = false;
            bit(0);
        } else if (half_) {
            half_ = false;
            bit(1);
        } else {
            half_ = true;
            continue;
        }
        if (count_ < 80) continue;
        // at_ is the oldest bit, so the frame's bit k is bits_[(at_ + k) % 80].
        auto b = [&](int k) { return bits_[static_cast<size_t>((at_ + k) % 80)]; };
        bool sync = true;
        for (int k = 0; k < 16 && sync; ++k) sync = b(64 + k) == kSync[k];
        if (!sync) continue;
        auto num = [&](int from, int n) {
            int value = 0;
            for (int k = 0; k < n; ++k) value |= b(from + k) << k;
            return value;
        };
        Frame f;
        f.offset = i;
        f.time = {num(48, 4) + 10 * num(56, 2), num(32, 4) + 10 * num(40, 3), num(16, 4) + 10 * num(24, 3), num(0, 4) + 10 * num(8, 2)};
        if (lastFrameEnd_ >= 0) {
            const double fps = sampleRate / static_cast<double>(now_ - lastFrameEnd_);
            f.rate = fps < 24.5 ? 0 : fps < 27.0 ? 1 : b(10) ? 2 : 3;
        }
        lastFrameEnd_ = now_;
        count_ = 0;  // the next frame needs its own 80 bits
        if (f.time.hours < 24 && f.time.minutes < 60 && f.time.seconds < 60 && f.time.frames < 30 && found < static_cast<int>(out.size()))
            out[static_cast<size_t>(found++)] = f;
    }
    return found;
}

LtcFollower::Action LtcFollower::frame(const Timecode& time, int rate, int64_t deviceSample, double offsetSeconds,
                                       double positionSeconds, bool playing) {
    Action a;
    lastFrame_ = deviceSample;
    if (rate < 0) {  // the first frame after a pause: the speed is not known yet
        lastSeconds_ = -1.0;
        return a;
    }
    const double frameSeconds = timecodeFrameSeconds(rate);
    const double seconds = timecodeSeconds(time, rate);
    const bool inARow = lastSeconds_ >= 0 && rate == rate_ && std::abs(seconds - (lastSeconds_ + frameSeconds)) < frameSeconds * 0.5;
    lastSeconds_ = seconds;
    last_ = time;
    rate_ = rate;
    heard_ = true;
    if (!inARow) return a;  // one frame alone could be noise, or the sender jumping
    // The frame that just ended was `time`; now it is one frame later.
    const double target = seconds + frameSeconds - offsetSeconds;
    if (target < 0) return a;  // before the start of the timeline
    running_ = true;
    if (!playing) {
        a.kind = Action::Kind::PlayFrom;
        a.seconds = target;
    } else if (std::abs(positionSeconds - target) > 2.0 * frameSeconds) {
        a.kind = Action::Kind::Locate;
        a.seconds = target;
    }
    return a;
}

LtcFollower::Action LtcFollower::idle(int64_t deviceSample, double sampleRate, bool playing) {
    Action a;
    // A frame takes at most 1/24 s; a tenth of a second without one means the sender stopped.
    if (!running_ || lastFrame_ < 0 || deviceSample - lastFrame_ < static_cast<int64_t>(sampleRate * 0.1)) return a;
    running_ = false;
    lastSeconds_ = -1.0;
    if (playing) a.kind = Action::Kind::Pause;
    return a;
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
    ps.push_back(inUnit({"level", "Level", -30.0f, 0.0f, -12.0f, {}}, "dB"));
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
