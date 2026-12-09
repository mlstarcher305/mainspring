// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Stretch.h"

#include <algorithm>
#include <cmath>

#include <signalsmith-stretch/signalsmith-stretch.h>

namespace mainspring {

struct StretchPool::Voice {
    // A fixed seed: the same project renders the same samples every time.
    signalsmith::stretch::SignalsmithStretch<float> stretch{0x5eed};
    uint64_t key = 0;
    bool active = false;  // playing a region, with state worth keeping
    bool used = false;    // rendered in the current block
    int64_t cursor = 0;   // next source frame to feed
    double expected = 0;  // source position the next block should start at
};

StretchPool::StretchPool(double sampleRate, int maxBlockSize, int numChannels)
    : channels_(std::max(1, numChannels)), maxBlock_(std::max(1, maxBlockSize)) {
    for (int i = 0; i < kVoices; ++i) {
        auto v = std::make_unique<Voice>();
        v->stretch.presetDefault(channels_, static_cast<float>(sampleRate));
        voices_.push_back(std::move(v));
    }
    auto& s = voices_.front()->stretch;
    // Room for the longest seek (at the fastest rate) plus one block's input.
    maxInput_ = s.outputSeekLength(static_cast<float>(kMaxRate)) + s.seekLength() +
                static_cast<int>(std::ceil(kMaxRate * maxBlock_)) + 64;
    in_.assign(static_cast<size_t>(channels_), std::vector<float>(static_cast<size_t>(maxInput_), 0.0f));
    out_.assign(static_cast<size_t>(channels_), std::vector<float>(static_cast<size_t>(maxBlock_), 0.0f));
    for (auto& c : in_) inPtrs_.push_back(c.data());
    for (auto& c : out_) outPtrs_.push_back(c.data());
    // Run every voice once at the largest sizes, so its internal buffers have
    // their full capacity before the audio thread ever uses it.
    for (auto& v : voices_) {
        v->stretch.outputSeek(inPtrs_, s.outputSeekLength(static_cast<float>(kMaxRate)));
        v->stretch.process(inPtrs_, maxInput_ - s.outputSeekLength(static_cast<float>(kMaxRate)), outPtrs_, maxBlock_);
        v->stretch.reset();
    }
}

StretchPool::~StretchPool() = default;

void StretchPool::beginBlock() {
    for (auto& v : voices_) v->used = false;
}

void StretchPool::endBlock() {
    for (auto& v : voices_)
        if (!v->used) v->active = false;
}

void StretchPool::releaseAll() {
    for (auto& v : voices_) v->active = v->used = false;
}

void StretchPool::fill(const AudioData& source, int64_t start, int count) {
    const auto& src = source.channels;
    const auto total = static_cast<int64_t>(source.numFrames());
    for (int c = 0; c < channels_; ++c) {
        float* dst = inPtrs_[static_cast<size_t>(c)];
        if (src.empty()) {
            std::fill_n(dst, count, 0.0f);
            continue;
        }
        const auto& s = src[static_cast<size_t>(std::min(c, static_cast<int>(src.size()) - 1))];
        for (int i = 0; i < count; ++i) {
            const int64_t f = start + i;
            dst[i] = (f >= 0 && f < total) ? s[static_cast<size_t>(f)] : 0.0f;
        }
    }
}

const float* const* StretchPool::render(uint64_t key, const AudioData& source, double sourceStart, double sourceEnd,
                                         int frames) {
    if (frames <= 0 || frames > maxBlock_) return nullptr;
    Voice* voice = nullptr;
    for (auto& v : voices_)
        if (v->active && v->key == key) voice = v.get();
    if (!voice)
        for (auto& v : voices_)
            if (!v->active && !v->used) {
                voice = v.get();
                break;
            }
    if (!voice) return nullptr;

    const double rate = std::clamp((sourceEnd - sourceStart) / frames, kMinRate, kMaxRate);
    auto& s = voice->stretch;
    if (!voice->active || voice->key != key || std::abs(sourceStart - voice->expected) > 4.0) {
        // A new region, or a jump (locate, loop): start cleanly at sourceStart.
        const int seekLength = std::min(maxInput_, s.outputSeekLength(static_cast<float>(rate)));
        const auto start = static_cast<int64_t>(std::llround(sourceStart));
        fill(source, start, seekLength);
        s.outputSeek(inPtrs_, seekLength);
        voice->cursor = start + seekLength;
        voice->key = key;
        voice->active = true;
    }
    // Keep the stretcher's look-ahead where it should be for this rate; any
    // rounding drift from earlier blocks is taken out here.
    const double target = sourceEnd + s.inputLatency() + rate * s.outputLatency();
    const int count = static_cast<int>(std::clamp<int64_t>(std::llround(target) - voice->cursor, 0, maxInput_));
    fill(source, voice->cursor, count);
    s.process(inPtrs_, count, outPtrs_, frames);
    voice->cursor += count;
    voice->expected = sourceEnd;
    voice->used = true;
    return outPtrs_.data();
}

}  // namespace mainspring
