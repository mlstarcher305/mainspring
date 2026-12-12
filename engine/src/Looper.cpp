// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "signalbox/Looper.h"

#include "signalbox/Ltc.h"
#include "signalbox/Tuner.h"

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
    for (auto& copy : loop_)
        for (auto& ch : copy) ch.assign(static_cast<size_t>(capacity_), 0.0f);
    moved_.assign(static_cast<size_t>(capacity_ / kChunk + 1), 0);
    cur_ = 0;
    forgetTakes();
    undoAsk_ = 0;
    fade_ = std::max<int64_t>(1, static_cast<int64_t>(sampleRate_ * 0.003));
    mode_ = applied_ = Stop;
    length_ = filled_ = position_ = 0;
    fixed_ = false;
}

bool Looper::copyLoop(std::vector<float>& left, std::vector<float>& right) const {
    const int64_t n = length_;
    if (n <= 0 || mode_ == Record || n > capacity_) return false;
    // Only what was recorded: a set-length loop can be shorter than its length.
    const int64_t have = std::min(n, filled_);
    left.assign(static_cast<size_t>(n), 0.0f);
    right.assign(static_cast<size_t>(n), 0.0f);
    const bool moving = moving_;
    for (int64_t at = 0; at < have; at += kChunk) {
        // While a dub's first round is under way, moved chunks are in the other copy.
        const int from = moving && moved_[static_cast<size_t>(at / kChunk)] ? 1 - cur_ : cur_;
        const auto count = static_cast<size_t>(std::min(kChunk, have - at));
        std::copy_n(loop_[from][0].begin() + at, count, left.begin() + at);
        std::copy_n(loop_[from][1].begin() + at, count, right.begin() + at);
    }
    return true;
}

void Looper::forgetTakes() {
    moving_ = false;
    undoable_ = false;
    undone_ = false;
    movedCount_ = moveCursor_ = moveTotal_ = 0;
}

// A dub starts: from here on the loop is moved, chunk by chunk, into the
// other copy and changed there, so this copy stays as the loop before the dub.
void Looper::beginTake() {
    if (moving_ || length_ <= 0) return;
    moveTotal_ = (length_ + kChunk - 1) / kChunk;
    std::fill(moved_.begin(), moved_.begin() + moveTotal_, uint8_t{0});
    movedCount_ = moveCursor_ = 0;
    filledOther_ = filled_;
    undoable_ = false;
    undone_ = false;
    moving_ = true;
}

void Looper::moveChunk(int64_t chunk) {
    if (!moving_ || chunk < 0 || chunk >= moveTotal_ || moved_[static_cast<size_t>(chunk)]) return;
    const int64_t at = chunk * kChunk;
    const auto count = static_cast<size_t>(std::min(kChunk, capacity_ - at));
    for (int c = 0; c < 2; ++c) std::copy_n(loop_[cur_][c].begin() + at, count, loop_[1 - cur_][c].begin() + at);
    moved_[static_cast<size_t>(chunk)] = 1;
    if (++movedCount_ >= moveTotal_) {
        // All of it is over there now: that copy plays, this one is the undo.
        moving_ = false;
        cur_ = 1 - cur_;
        undoable_ = true;
        undone_ = false;
    }
}

void Looper::applyUndo(int ask) {
    bool changed = false;
    if (ask > 0 && moving_) {
        // The dub had not gone all the way round: this copy was never touched.
        moving_ = false;
        filled_ = filledOther_;
        changed = true;
    } else if ((ask > 0 && undoable_ && !undone_) || (ask < 0 && !moving_ && undoable_ && undone_)) {
        cur_ = 1 - cur_;
        std::swap(filled_, filledOther_);
        undone_ = ask > 0;
        changed = true;
    }
    // Still dubbing: what comes next is a new dub on top of what plays now.
    if (changed && mode_ == Overdub) beginTake();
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
    ps.push_back(inUnit({"level", "Loop level", -60.0f, 6.0f, 0.0f, {}}, "dB"));
    ps.push_back(choices("input", "Input", {"Off", "On"}, 1));
    ps.push_back(choices("clear", "Clear", {"Keep", "Clear"}, 0));
    ps.push_back(choices("undo", "Last dub", {"Keep", "Undo"}, 0));
    ps.push_back(choices("direction", "Direction", {"Forward", "Reverse"}, 0));
    ps.push_back(choices("speed", "Speed", {"Normal", "Half"}, 0));
    return ps;
}

std::vector<ReadoutInfo> Looper::readouts() const {
    return {{"position", "Position", 0.0f, 1.0f, "", {}},
            {"length", "Length", 0.0f, static_cast<float>(kMaxSeconds), "s", {}},
            // Whether the Last dub control has something to do.
            {"dub", "Dub", 0.0f, 2.0f, "", {"-", "Can undo", "Undone"}}};
}

float Looper::readout(int index) const {
    const int64_t length = length_, position = position_;
    if (index == 0) return length > 0 ? std::clamp(static_cast<float>(position) / static_cast<float>(length), 0.0f, 1.0f) : 0.0f;
    if (index == 1) return static_cast<float>(static_cast<double>(length) / sampleRate_);
    if (index == 2) return canUndo() ? 1.0f : canRedo() ? 2.0f : 0.0f;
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
        case kUndo: {
            // To Undo takes the last dub out; back to Keep puts it in again.
            const int v = choice(value, 2);
            if (v != undoParam_) undoAsk_ = v == 1 ? 1 : -1;
            undoParam_ = v;
            break;
        }
        case kDirection: reverse_ = choice(value, 2) == 1; break;
        case kSpeed: half_ = choice(value, 2) == 1; break;
        default: break;
    }
}

void Looper::enter(Mode next, const TimeInfo& time) {
    if (mode_ == Record && next != Record) {
        if (!fixed_) {
            // The recording ends here, and this is the loop.
            length_ = filled_ = position_;
            position_ = 0;
        }
    }
    // Overdubbing onto nothing is recording. (Asked after a recording closes, so
    // going from Rec straight to Dub closes the loop and dubs onto it.)
    if (next == Overdub && length_ == 0) next = Record;
    if (next == Record && mode_ != Record) {
        forgetTakes();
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
    const bool startsDub = next == Overdub && mode_ != Overdub;
    phase_ = 0;
    mode_ = next;
    if (startsDub) beginTake();
}

void Looper::run(float* const* audio, int channels, int from, int to) {
    const float dry = input_ ? 1.0f : 0.0f;
    for (int i = from; i < to; ++i) {
        // The rest of a dubbed loop follows its playing part over to the
        // other copy, 16 times faster than it plays.
        if (moving_ && (i & 3) == 0) {
            while (moveCursor_ < moveTotal_ && moved_[static_cast<size_t>(moveCursor_)]) ++moveCursor_;
            moveChunk(moveCursor_);
        }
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
                loop_[cur_][c][static_cast<size_t>(position_)] = in;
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
            const auto window = [this](int64_t p) {
                const int64_t edge = std::min(p, length_ - 1 - p);
                return edge >= fade_ ? 1.0f : static_cast<float>(edge) / static_cast<float>(fade_);
            };
            if (!half_) phase_ = 0;
            // At half speed every sample of the loop lasts two: the second is
            // halfway to the next one, and that is when a dub is written and
            // the place moves on.
            const bool between = phase_ == 1;
            const bool last = !half_ || between;
            int64_t beyond = position_ + (reverse_ ? -1 : 1);
            if (beyond >= length_) beyond = 0;
            if (beyond < 0) beyond = length_ - 1;
            if (moving_) {
                moveChunk(position_ / kChunk);
                if (between) moveChunk(beyond / kChunk);
            }
            const int live = moving_ ? 1 - cur_ : cur_;
            const bool has = position_ < filled_;
            // The part of a set-length loop that was never recorded: going
            // forwards it is filled as it is passed (with silence, or the dub).
            const bool fills = !has && !reverse_ && position_ == filled_ && last;
            const float here = window(position_);
            for (int c = 0; c < 2; ++c) {
                float& cell = loop_[live][c][static_cast<size_t>(position_)];
                const float was = has ? cell : 0.0f;
                float out = was * here;
                if (between) {
                    const float then = beyond < filled_ ? loop_[live][c][static_cast<size_t>(beyond)] : 0.0f;
                    out = 0.5f * (out + then * window(beyond));
                }
                const float in = audio[std::min(c, channels - 1)][i];
                if (mode_ == Overdub && last && (has || fills)) cell = was * feedback_ + (between ? 0.5f * (held_[c] + in) : in);
                else if (fills) cell = 0.0f;
                held_[c] = in;
                if (c < channels) audio[c][i] = audio[c][i] * dry + out * level_;
            }
            if (fills) filled_ = position_ + 1;
            for (int c = 2; c < channels; ++c) audio[c][i] *= dry;
            if (half_) phase_ = 1 - phase_;
            if (last) position_ = beyond;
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
        forgetTakes();
    }
    if (undoAsk_ != 0) {
        applyUndo(undoAsk_);
        undoAsk_ = 0;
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
    if (name == "tuner") return std::make_unique<Tuner>();
    return nullptr;
}

const std::vector<BuiltinEffectInfo>& builtinEffects() {
    static const std::vector<BuiltinEffectInfo> list = {
        {"looper", "Looper", "Records what passes through into a loop, plays it and layers more on top, in time with the track's clock."},
        {"tuner", "Tuner", "Shows the note it hears and how many cents off it is. Mute silences the track while you tune."},
        {"ltc", "Timecode (LTC)", "Sends the timeline's time as an audio timecode signal while playing, for a lighting desk, video player or recorder."},
    };
    return list;
}

}  // namespace signalbox
