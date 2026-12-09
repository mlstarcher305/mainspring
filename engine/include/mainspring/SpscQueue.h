// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <atomic>
#include <cstddef>
#include <optional>
#include <vector>

namespace mainspring {

// Single-producer single-consumer lock-free queue with a fixed capacity.
// Used to pass commands to the audio thread and to hand objects back from it
// without locks or allocation on the audio side.
template <typename T>
class SpscQueue {
public:
    explicit SpscQueue(size_t capacity) : buffer_(capacity + 1) {}

    bool push(T value) {
        const size_t head = head_.load(std::memory_order_relaxed);
        const size_t next = (head + 1) % buffer_.size();
        if (next == tail_.load(std::memory_order_acquire)) return false;
        buffer_[head] = std::move(value);
        head_.store(next, std::memory_order_release);
        return true;
    }

    std::optional<T> pop() {
        const size_t tail = tail_.load(std::memory_order_relaxed);
        if (tail == head_.load(std::memory_order_acquire)) return std::nullopt;
        T value = std::move(buffer_[tail]);
        tail_.store((tail + 1) % buffer_.size(), std::memory_order_release);
        return value;
    }

    bool empty() const { return tail_.load(std::memory_order_acquire) == head_.load(std::memory_order_acquire); }

private:
    std::vector<T> buffer_;
    std::atomic<size_t> head_{0};
    std::atomic<size_t> tail_{0};
};

}  // namespace mainspring
