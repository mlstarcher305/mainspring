// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Preview.h"

#include <algorithm>
#include <cmath>

#include "Stretch.h"

namespace signalbox {

struct Preview::Voice {
    std::shared_ptr<const AudioData> audio;
    std::string name;
    Options options;
    std::atomic<double> speed{1.0};
    double pos = 0.0;                  // source frames; audio thread
    std::atomic<double> shownPos{0.0}; // for state()
    std::atomic<bool> stopping{false};
    std::atomic<bool> ended{false};
    float level = 0.0f;  // fade in and out
    uint64_t key = 0;
};

namespace {
constexpr double kFadeSeconds = 0.006;
}

Preview::Preview() { prepare(sampleRate_, maxBlock_); }

Preview::~Preview() {
    delete current_.exchange(nullptr);
    delete fading_.exchange(nullptr);
    retired_.freeAll();
}

void Preview::prepare(double sampleRate, int maxBlockSize) {
    sampleRate_ = sampleRate > 0 ? sampleRate : 48000.0;
    maxBlock_ = std::max(1, maxBlockSize);
    stretch_ = std::make_unique<StretchPool>(sampleRate_, maxBlock_, 2);
}

void Preview::play(std::shared_ptr<const AudioData> audio, const std::string& name, const Options& options) {
    if (!audio || audio->numFrames() == 0) {
        stop();
        return;
    }
    std::lock_guard lock(mutex_);
    auto* v = new Voice;
    v->audio = std::move(audio);
    v->name = name;
    v->options = options;
    v->options.speed = std::clamp(options.speed, StretchPool::kMinRate, StretchPool::kMaxRate);
    v->speed = v->options.speed;
    v->pos = std::clamp(options.startSeconds * v->audio->sampleRate, 0.0, static_cast<double>(v->audio->numFrames()));
    v->shownPos = v->pos;
    v->key = nextKey_++;
    Voice* old = current_.exchange(v, std::memory_order_acq_rel);
    if (old) old->stopping = true;
    retired_.retire(fading_.exchange(old, std::memory_order_acq_rel));
}

void Preview::stop() {
    std::lock_guard lock(mutex_);
    Voice* old = current_.exchange(nullptr, std::memory_order_acq_rel);
    if (old) old->stopping = true;
    retired_.retire(fading_.exchange(old, std::memory_order_acq_rel));
}

void Preview::setSpeed(double speed) {
    std::lock_guard lock(mutex_);
    if (Voice* v = current_.load(std::memory_order_acquire))
        v->speed = std::clamp(speed, StretchPool::kMinRate, StretchPool::kMaxRate);
}

Preview::State Preview::state() const {
    std::lock_guard lock(mutex_);
    State s;
    Voice* v = current_.load(std::memory_order_acquire);
    if (!v || v->ended.load()) return s;
    s.playing = true;
    s.name = v->name;
    s.seconds = v->shownPos.load() / v->audio->sampleRate;
    s.length = static_cast<double>(v->audio->numFrames()) / v->audio->sampleRate;
    s.speed = v->speed.load();
    s.loop = v->options.loop;
    return s;
}

void Preview::collect() {
    std::lock_guard lock(mutex_);
    // A sound that played to its end goes too.
    Voice* v = current_.load(std::memory_order_acquire);
    if (v && v->ended.load() && current_.compare_exchange_strong(v, nullptr)) retired_.retire(v);
    Voice* f = fading_.load(std::memory_order_acquire);
    if (f && f->ended.load() && fading_.compare_exchange_strong(f, nullptr)) retired_.retire(f);
    retired_.collect();
}

void Preview::process(float* const* out, int numOutputs, int numFrames) {
    if (numOutputs <= 0 || numFrames <= 0) return;
    epoch_.enter();
    stretch_->beginBlock();
    for (int done = 0; done < numFrames;) {
        const int n = std::min(maxBlock_, numFrames - done);
        float* chunk[2] = {out[0] + done, numOutputs > 1 ? out[1] + done : nullptr};
        if (Voice* f = fading_.load(std::memory_order_acquire); f && !f->ended.load(std::memory_order_relaxed))
            renderVoice(*f, chunk, std::min(numOutputs, 2), n, f->key);
        if (Voice* v = current_.load(std::memory_order_acquire); v && !v->ended.load(std::memory_order_relaxed))
            renderVoice(*v, chunk, std::min(numOutputs, 2), n, v->key);
        done += n;
    }
    stretch_->endBlock();
    epoch_.leave();
}

void Preview::renderVoice(Voice& v, float* const* out, int numOutputs, int numFrames, uint64_t key) {
    const AudioData& a = *v.audio;
    const auto total = static_cast<double>(a.numFrames());
    const double step = v.speed.load(std::memory_order_relaxed) * a.sampleRate / sampleRate_;
    const float fadeStep = static_cast<float>(1.0 / (kFadeSeconds * sampleRate_));
    const bool stopping = v.stopping.load(std::memory_order_relaxed);
    const float gain = v.options.gain;
    const int srcCh = static_cast<int>(a.channels.size());
    if (srcCh == 0) {
        v.ended = true;
        return;
    }

    // Stretched (pitch kept) when the speed differs from the source's own.
    const bool stretched = v.options.keepPitch && std::abs(v.speed.load(std::memory_order_relaxed) - 1.0) > 1e-4;
    const float* const* st = nullptr;
    int stFrames = numFrames;
    if (stretched) {
        double end = v.pos + step * numFrames;
        if (!v.options.loop) end = std::min(end, total);
        if (end > v.pos) {
            stFrames = std::max(1, static_cast<int>(std::lround((end - v.pos) / step)));
            stFrames = std::min(stFrames, numFrames);
            st = stretch_->render(key, a, v.pos, v.pos + step * stFrames, stFrames);
        }
    }

    for (int i = 0; i < numFrames; ++i) {
        if (v.pos >= total) {
            if (v.options.loop) v.pos = std::fmod(v.pos, total);
            else {
                v.ended = true;
                break;
            }
        }
        if (stopping) {
            v.level -= fadeStep;
            if (v.level <= 0.0f) {
                v.ended = true;
                break;
            }
        } else if (v.level < 1.0f) {
            v.level = std::min(1.0f, v.level + fadeStep);
        }
        const float g = gain * v.level;
        for (int c = 0; c < numOutputs; ++c) {
            float s;
            if (stretched) {
                s = (st && i < stFrames) ? st[std::min(c, 1)][i] : 0.0f;
            } else {
                const auto& ch = a.channels[static_cast<size_t>(std::min(c, srcCh - 1))];
                const auto i0 = static_cast<size_t>(v.pos);
                const float f = static_cast<float>(v.pos - static_cast<double>(i0));
                const float s0 = ch[i0];
                const float s1 = i0 + 1 < ch.size() ? ch[i0 + 1] : (v.options.loop ? ch[0] : 0.0f);
                s = s0 + (s1 - s0) * f;
            }
            out[c][i] += s * g;
        }
        v.pos += step;
    }
    v.shownPos.store(v.pos, std::memory_order_relaxed);
}

}  // namespace signalbox
