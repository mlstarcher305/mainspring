// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "signalbox/Looper.h"

#include "signalbox/Ltc.h"

#include <algorithm>
#include <cmath>

namespace signalbox {

namespace {

const int kBars[] = {0, 1, 2, 4, 8, 16};

int choice(float value, int count) { return std::clamp(static_cast<int>(std::lround(value)), 0, count - 1); }

ParameterInfo choices(const char* id, const char* name, std::vector<std::string> names, int def) {
    ParameterInfo p;
    p.id = id;
    p.name = name;
    p.min = 0.0f;
    p.max = static_cast<float>(names.size() - 1);
    p.defaultValue = static_cast<float>(def);
    p.choices = std::move(names);
    return p;
}

}  // namespace

void Looper::prepare(double sampleRate, int) {
    sampleRate_ = sampleRate > 0 ? sampleRate : 48000.0;
    capacity_ = static_cast<int64_t>(sampleRate_ * kMaxSeconds);
    for (auto& ch : loop_) ch.assign(static_cast<size_t>(capacity_), 0.0f);
    fade_ = std::max<int64_t>(1, static_cast<int64_t>(sampleRate_ * 0.003));
    mode_ = applied_ = Stop;
    length_ = filled_ = position_ = 0;
    fixed_ = false;
}

bool Looper::copyLoop(std::vector<float>& left, std::vector<float>& right) const {
    const int64_t n = length_;
    if (n <= 0 || mode_ == Record || n > capacity_) return false;
    left.assign(loop_[0].begin(), loop_[0].begin() + n);
    right.assign(loop_[1].begin(), loop_[1].begin() + n);
    return true;
}

void Looper::reset() {
    // Transport stops and locates leave the loop alone: it is a live thing.
}

std::vector<ParameterInfo> Looper::parameters() const {
    std::vector<ParameterInfo> ps;
    ps.push_back(choices("mode", "Mode", {"Stop", "Rec", "Play", "Dub"}, Stop));
    ps.push_back(choices("length", "Bars", {"Free", "1", "2", "4", "8", "16"}, 0));
    ps.push_back(choices("sync", "Sync", {"Off", "Bar"}, 1));
    ps.push_back({"feedback", "Feedback", 0.0f, 1.0f, 1.0f, {}});
    ps.push_back({"level", "Loop level", -60.0f, 6.0f, 0.0f, {}});
    ps.push_back(choices("input", "Input", {"Off", "On"}, 1));
    ps.push_back(choices("clear", "Clear", {"Keep", "Clear"}, 0));
    return ps;
}

std::vector<ReadoutInfo> Looper::readouts() const {
    return {{"position", "Position", 0.0f, 1.0f, ""}, {"length", "Length", 0.0f, static_cast<float>(kMaxSeconds), "s"}};
}

float Looper::readout(int index) const {
    const int64_t length = length_, position = position_;
    if (index == 0) return length > 0 ? std::clamp(static_cast<float>(position) / static_cast<float>(length), 0.0f, 1.0f) : 0.0f;
    if (index == 1) return static_cast<float>(static_cast<double>(length) / sampleRate_);
    return 0.0f;
}

void Looper::setParameter(int index, float value) {
    switch (index) {
        case kMode: wanted_ = static_cast<Mode>(choice(value, 4)); break;
        case kLength: bars_ = kBars[choice(value, 6)]; break;
        case kSync: sync_ = choice(value, 2) == 1; break;
        case kFeedback: feedback_ = std::clamp(value, 0.0f, 1.0f); break;
        case kLevel: level_ = value <= -60.0f ? 0.0f : std::pow(10.0f, std::clamp(value, -60.0f, 6.0f) / 20.0f); break;
        case kInput: input_ = choice(value, 2) == 1; break;
        case kClear:
            // Clearing happens once, on the way from Keep to Clear.
            if (choice(value, 2) == 1) clear_ = true;
            break;
        default: break;
    }
}

void Looper::enter(Mode next, const TimeInfo& time) {
    // Overdubbing onto nothing is recording.
    if (next == Overdub && length_ == 0) next = Record;
    if (mode_ == Record && next != Record) {
        if (!fixed_) {
            // The recording ends here, and this is the loop.
            length_ = filled_ = position_;
            position_ = 0;
        }
    }
    if (next == Record && mode_ != Record) {
        position_ = 0;
        filled_ = 0;
        fixed_ = bars_ > 0;
        if (fixed_) {
            const double seconds = bars_ * time.meter.quartersPerBar() * 60.0 / std::max(1.0, time.bpm);
            length_ = std::clamp<int64_t>(static_cast<int64_t>(std::llround(seconds * sampleRate_)), 1, capacity_);
        } else {
            length_ = 0;
        }
    }
    if (next == Stop || (mode_ == Stop && next != Record)) position_ = 0;
    mode_ = next;
}

void Looper::run(float* const* audio, int channels, int from, int to) {
    const float dry = input_ ? 1.0f : 0.0f;
    for (int i = from; i < to; ++i) {
        if (mode_ == Record) {
            if (position_ >= capacity_ || (fixed_ && length_ <= 0)) {
                // Out of room: what was recorded becomes the loop.
                if (!fixed_) length_ = filled_ = capacity_;
                position_ = 0;
                mode_ = Play;
            }
        }
        if (mode_ == Record) {
            for (int c = 0; c < 2; ++c) {
                const float in = audio[std::min(c, channels - 1)][i];
                loop_[c][static_cast<size_t>(position_)] = in;
            }
            for (int c = 0; c < channels; ++c) audio[c][i] *= dry;
            ++position_;
            if (fixed_) {
                filled_ = std::max(filled_, position_);
                if (position_ >= length_) position_ = 0;
            } else {
                filled_ = position_;
            }
        } else if ((mode_ == Play || mode_ == Overdub) && length_ > 0) {
            // A short fade at both ends keeps the loop point from clicking.
            const int64_t edge = std::min(position_, length_ - 1 - position_);
            const float window = edge >= fade_ ? 1.0f : static_cast<float>(edge) / static_cast<float>(fade_);
            const bool has = position_ < filled_;
            for (int c = 0; c < 2; ++c) {
                float& cell = loop_[c][static_cast<size_t>(position_)];
                const float was = has ? cell : 0.0f;
                if (mode_ == Overdub) cell = was * feedback_ + audio[std::min(c, channels - 1)][i];
                if (c < channels) audio[c][i] = audio[c][i] * dry + was * window * level_;
            }
            if (mode_ == Overdub && !has) filled_ = position_ + 1;
            for (int c = 2; c < channels; ++c) audio[c][i] *= dry;
            if (++position_ >= length_) position_ = 0;
        } else {
            for (int c = 0; c < channels; ++c) audio[c][i] *= dry;
        }
    }
}

void Looper::process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent>, const TimeInfo& time) {
    if (numChannels <= 0 || numFrames <= 0 || capacity_ <= 0) return;
    if (clear_) {
        // Everything goes, and the mode asked for starts again from nothing.
        clear_ = false;
        length_ = filled_ = position_ = 0;
        fixed_ = false;
        mode_ = Stop;
        applied_ = Stop;
    }
    int from = 0;
    if (wanted_ != applied_) {
        int at = 0;
        if (sync_ && time.playing && time.bpm > 0) {
            // Wait for the next bar line of the track's clock (now, when the block starts on one).
            const double perQuarter = 60.0 / time.bpm * sampleRate_;
            const double bar = time.meter.quartersPerBar();
            const double into = std::fmod(std::max(0.0, time.quarterPosition - time.barStartQuarter), bar);
            if (into * perQuarter >= 0.5) {
                const double frames = (bar - into) * perQuarter;
                at = frames >= numFrames ? -1 : static_cast<int>(std::llround(frames));
                if (at >= numFrames) at = -1;
            }
        }
        if (at >= 0) {
            run(audio, numChannels, 0, at);
            enter(wanted_, time);
            applied_ = wanted_;
            from = at;
        }
    }
    run(audio, numChannels, from, numFrames);
}

std::unique_ptr<Processor> makeBuiltinEffect(const std::string& name) {
    if (name == "looper") return std::make_unique<Looper>();
    if (name == "ltc") return std::make_unique<LtcOut>();
    return nullptr;
}

const std::vector<BuiltinEffectInfo>& builtinEffects() {
    static const std::vector<BuiltinEffectInfo> list = {
        {"looper", "Looper", "Records what passes through into a loop, plays it and layers more on top, in time with the track's clock."},
        {"ltc", "Timecode (LTC)", "Sends the timeline's time as an audio timecode signal while playing, for a lighting desk, video player or recorder."},
    };
    return list;
}

}  // namespace signalbox
