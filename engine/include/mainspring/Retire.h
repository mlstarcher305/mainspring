// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <vector>

namespace mainspring {

// Counts audio callbacks so the message thread knows when the audio thread
// can no longer be holding an object it replaced.
//
// The audio thread calls enter() before it reads any published pointer and
// leave() when it is done with them. After the message thread swaps a
// pointer it takes a ticket(); once passed(ticket) is true every callback
// that could have seen the old pointer has finished, so it can be freed on
// the message thread. This works whether or not audio is running.
class AudioEpoch {
public:
    void enter() { starts_.fetch_add(1, std::memory_order_seq_cst); }
    void leave() { ends_.fetch_add(1, std::memory_order_seq_cst); }

    uint64_t ticket() const { return starts_.load(std::memory_order_seq_cst); }
    bool passed(uint64_t ticket) const { return ends_.load(std::memory_order_seq_cst) >= ticket; }

private:
    std::atomic<uint64_t> starts_{0};
    std::atomic<uint64_t> ends_{0};
};

// Message-thread list of things to free once the audio thread has let go.
class RetireList {
public:
    explicit RetireList(const AudioEpoch& epoch) : epoch_(epoch) {}
    ~RetireList() { freeAll(); }
    RetireList(const RetireList&) = delete;
    RetireList& operator=(const RetireList&) = delete;

    template <typename T>
    void retire(T* p) {
        if (!p) return;
        items_.push_back({epoch_.ticket(), [p] { delete p; }});
    }
    void retire(std::function<void()> deleter) { items_.push_back({epoch_.ticket(), std::move(deleter)}); }

    // Frees whatever is safe to free. Returns how many were freed.
    int collect() {
        int n = 0;
        for (size_t i = 0; i < items_.size();) {
            if (epoch_.passed(items_[i].ticket)) {
                items_[i].deleter();
                items_.erase(items_.begin() + static_cast<long>(i));
                ++n;
            } else {
                ++i;
            }
        }
        return n;
    }

    // Only when the audio thread can no longer run (shutdown).
    void freeAll() {
        for (auto& item : items_) item.deleter();
        items_.clear();
    }

    size_t size() const { return items_.size(); }

private:
    struct Item {
        uint64_t ticket;
        std::function<void()> deleter;
    };
    const AudioEpoch& epoch_;
    std::vector<Item> items_;
};

}  // namespace mainspring
