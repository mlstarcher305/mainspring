// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <vector>

namespace mainspring {

// Single-producer single-consumer ring of interleaved audio frames. The audio
// thread writes recorded input into it; the message thread drains it to the
// take on disk. Never allocates after construction.
class AudioRing {
public:
    AudioRing(int channels, size_t capacityFrames)
        : channels_(channels), capacity_(capacityFrames + 1), data_((capacityFrames + 1) * static_cast<size_t>(channels)) {}

    int channels() const { return channels_; }

    // Audio thread. Writes `frames` frames from `numSources` channel pointers
    // (missing channels are written as silence). Returns false and writes
    // nothing if the ring has no room; the caller counts the overflow.
    bool write(const float* const* src, int numSources, int frames) {
        const size_t w = write_.load(std::memory_order_relaxed);
        const size_t r = read_.load(std::memory_order_acquire);
        const size_t used = (w + capacity_ - r) % capacity_;
        if (used + static_cast<size_t>(frames) >= capacity_) return false;
        size_t pos = w;
        for (int i = 0; i < frames; ++i) {
            float* frame = &data_[pos * static_cast<size_t>(channels_)];
            for (int c = 0; c < channels_; ++c) frame[c] = (c < numSources && src[c]) ? src[c][i] : 0.0f;
            pos = (pos + 1) % capacity_;
        }
        write_.store(pos, std::memory_order_release);
        return true;
    }

    // Message thread. Appends everything available to `out` (one vector per
    // channel). Returns the number of frames read.
    size_t drain(std::vector<std::vector<float>>& out) {
        if (out.size() < static_cast<size_t>(channels_)) out.resize(static_cast<size_t>(channels_));
        const size_t w = write_.load(std::memory_order_acquire);
        size_t r = read_.load(std::memory_order_relaxed);
        size_t n = 0;
        while (r != w) {
            const float* frame = &data_[r * static_cast<size_t>(channels_)];
            for (int c = 0; c < channels_; ++c) out[static_cast<size_t>(c)].push_back(frame[c]);
            r = (r + 1) % capacity_;
            ++n;
        }
        read_.store(r, std::memory_order_release);
        return n;
    }

private:
    int channels_;
    size_t capacity_;
    std::vector<float> data_;
    std::atomic<size_t> write_{0};
    std::atomic<size_t> read_{0};
};

}  // namespace mainspring
