// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Slot.h"

#include "signalbox/CpuTime.h"

#include <algorithm>
#include <chrono>
#include <cstring>

namespace signalbox {

Slot::Slot() = default;

Slot::~Slot() {
    collectGarbage();
    while (auto r = incoming_.pop()) delete r->processor;
    delete active_;
    delete fadingOut_;
}

void Slot::prepare(double sampleRate, int maxBlockSize, int numChannels) {
    sampleRate_ = sampleRate;
    maxBlock_ = maxBlockSize;
    channels_ = numChannels;
    scratchA_.assign(numChannels, std::vector<float>(maxBlockSize, 0.0f));
    scratchB_.assign(numChannels, std::vector<float>(maxBlockSize, 0.0f));
    scratchDry_.assign(numChannels, std::vector<float>(maxBlockSize, 0.0f));
    ptrA_.resize(numChannels);
    ptrB_.resize(numChannels);
    for (int c = 0; c < numChannels; ++c) {
        ptrA_[c] = scratchA_[c].data();
        ptrB_[c] = scratchB_[c].data();
    }
    // Audio is stopped while preparing, so swaps still waiting can be settled
    // here: the newest becomes active and is prepared at the new settings.
    while (auto r = incoming_.pop()) {
        delete active_;
        active_ = r->processor;
    }
    delete fadingOut_;
    fadingOut_ = nullptr;
    fadePos_ = fadeLen_ = 0;
    fadingFlag_.store(false);
    collectGarbage();
    // Start where bypass and mix say, without a glide (an export starts here).
    wet_ = bypass_.load() ? 0.0f : (active_ && active_->isInstrument()) ? 1.0f : mix_.load();
    if (active_) active_->prepare(sampleRate, maxBlockSize);
}

bool Slot::requestSwap(std::unique_ptr<Processor> next, double fadeMilliseconds) {
    if (next) next->prepare(sampleRate_, maxBlock_);
    Request r;
    r.processor = next.get();
    r.fadeSamples = std::max(0, static_cast<int>(fadeMilliseconds * 0.001 * sampleRate_));
    if (!incoming_.push(r)) return false;
    next.release();
    return true;
}

int Slot::collectGarbage() {
    int n = 0;
    while (auto p = retired_.pop()) {
        delete *p;
        ++n;
    }
    return n;
}

void Slot::retire(Processor* p) {
    if (!p) return;
    // The retire queue is sized well above the number of swaps that can be
    // in flight; if it ever fills, leaking is safer than freeing here.
    retired_.push(p);
}

bool Slot::runsAsInstrument(const Processor* a, const Processor* b) {
    if (a) return a->isInstrument();
    if (b) return b->isInstrument();
    return false;
}

void Slot::process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                   const TimeInfo& time) {
    // Start a pending swap when no crossfade is running.
    if (!fadingOut_ && fadeLen_ == 0) {
        if (auto r = incoming_.pop()) {
            fadingOut_ = active_;
            active_ = r->processor;
            fadePos_ = 0;
            fadeLen_ = r->fadeSamples;
            cpuBypassed_.store(false);
            cpuStrikes_ = 0;
            fadingFlag_.store(true);
            if (fadeLen_ == 0) {
                // Instant swap requested.
                retire(fadingOut_);
                fadingOut_ = nullptr;
                swapsCompleted_.fetch_add(1);
                fadingFlag_.store(false);
            } else if (!fadingOut_ && !active_) {
                fadeLen_ = 0;
                fadingFlag_.store(false);
            }
        }
    }

    const bool instrument = runsAsInstrument(active_, fadingOut_);
    const int ch = std::min(numChannels, channels_);
    const int n = std::min(numFrames, maxBlock_);

    if (cpuBypassed_.load(std::memory_order_relaxed)) {
        // Instrument: contribute nothing. Effect: leave audio untouched.
        return;
    }

    // Bypass and wet/dry. At fully wet (the usual case) the processor works
    // in place as before; otherwise keep the input to blend with.
    const float target = bypass_.load(std::memory_order_relaxed) ? 0.0f
                         : instrument                             ? 1.0f
                                                                  : mix_.load(std::memory_order_relaxed);
    if (wet_ <= 0.0f && target <= 0.0f) {
        // Fully bypassed: nothing runs. Settle a crossfade so swaps still finish.
        if (fadeLen_ > 0) {
            retire(fadingOut_);
            fadingOut_ = nullptr;
            fadeLen_ = 0;
            fadePos_ = 0;
            swapsCompleted_.fetch_add(1);
            fadingFlag_.store(false);
        }
        return;
    }
    const bool blend = wet_ < 1.0f || target < 1.0f;
    if (blend)
        for (int c = 0; c < ch; ++c) std::memcpy(scratchDry_[static_cast<size_t>(c)].data(), audio[c], sizeof(float) * static_cast<size_t>(n));

    const double start = threadCpuSeconds();

    // The sidechain key for this block (see Processor::setSidechain).
    const KeyTap* tap = key_.load(std::memory_order_acquire);
    const float* const* keyAudio = tap && tap->channels > 0 ? tap->audio : nullptr;
    const int keyChannels = keyAudio ? tap->channels : 0;
    if (active_) active_->setSidechain(keyAudio, keyChannels);
    if (fadingOut_) fadingOut_->setSidechain(keyAudio, keyChannels);

    if (fadeLen_ == 0) {
        if (active_) active_->process(audio, ch, n, midi, time);
    } else {
        // Render old and new into scratch buffers, then mix with a linear ramp.
        for (int c = 0; c < ch; ++c) {
            if (instrument) {
                std::memset(ptrA_[c], 0, sizeof(float) * n);
                std::memset(ptrB_[c], 0, sizeof(float) * n);
            } else {
                std::memcpy(ptrA_[c], audio[c], sizeof(float) * n);
                std::memcpy(ptrB_[c], audio[c], sizeof(float) * n);
            }
        }
        if (fadingOut_) fadingOut_->process(ptrA_.data(), ch, n, midi, time);
        if (active_) active_->process(ptrB_.data(), ch, n, midi, time);

        for (int i = 0; i < n; ++i) {
            const float g = std::min(1.0f, static_cast<float>(fadePos_ + i) / static_cast<float>(fadeLen_));
            for (int c = 0; c < ch; ++c) {
                const float mixed = ptrA_[c][i] * (1.0f - g) + ptrB_[c][i] * g;
                audio[c][i] = instrument ? audio[c][i] + mixed : mixed;
            }
        }
        fadePos_ += n;
        if (fadePos_ >= fadeLen_) {
            retire(fadingOut_);
            fadingOut_ = nullptr;
            fadeLen_ = 0;
            fadePos_ = 0;
            swapsCompleted_.fetch_add(1);
            fadingFlag_.store(false);
        }
    }

    if (blend) {
        const float step = static_cast<float>(1.0 / (0.010 * sampleRate_));
        float w = wet_;
        for (int i = 0; i < n; ++i) {
            w = w < target ? std::min(target, w + step) : std::max(target, w - step);
            for (int c = 0; c < ch; ++c) {
                const float dry = scratchDry_[static_cast<size_t>(c)][static_cast<size_t>(i)];
                audio[c][i] = dry + (audio[c][i] - dry) * w;
            }
        }
        wet_ = w;
    }

    const double elapsed = threadCpuSeconds() - start;
    lastBlockSeconds_.store(elapsed, std::memory_order_relaxed);
    const double budget = cpuBudget_.load(std::memory_order_relaxed);
    if (budget > 0.0 && n > 0) {
        const double blockSeconds = static_cast<double>(n) / sampleRate_;
        // CPU time, not wall time: the OS pausing this thread isn't the
        // module's doing. A block over twice the budget means the module
        // can't keep up: bypass at once. A block a little over can be a cache
        // miss or a page fault, so that only counts after three in a row.
        const double limit = budget * blockSeconds;
        if (elapsed > limit) ++cpuStrikes_;
        else cpuStrikes_ = 0;
        if (elapsed > 2.0 * limit || cpuStrikes_ >= 3) {
            cpuStrikes_ = 0;
            cpuBypassed_.store(true);
            cpuBypassCount_.fetch_add(1);
            // Finish any crossfade now so the old processor is released.
            if (fadingOut_) {
                retire(fadingOut_);
                fadingOut_ = nullptr;
                fadeLen_ = 0;
                fadePos_ = 0;
                swapsCompleted_.fetch_add(1);
                fadingFlag_.store(false);
            }
        }
    }
}

}  // namespace signalbox

// ------------------------------------------------------------------ SlotChain

namespace signalbox {

SlotChain::SlotChain(int initial) {
    for (int i = 0; i < initial; ++i) owned_.push_back(makeSlot());
    publish();
}

SlotChain::~SlotChain() {
    delete view_.load();
    for (auto& r : retired_) delete r.view;
}

std::unique_ptr<Slot> SlotChain::makeSlot() const {
    auto s = std::make_unique<Slot>();
    if (prepared_) s->prepare(sampleRate_, maxBlock_, channels_);
    return s;
}

void SlotChain::prepare(double sampleRate, int maxBlockSize, int numChannels) {
    sampleRate_ = sampleRate;
    maxBlock_ = maxBlockSize;
    channels_ = numChannels;
    prepared_ = true;
    for (auto& s : owned_) s->prepare(sampleRate, maxBlockSize, numChannels);
}

void SlotChain::publish(std::vector<std::unique_ptr<Slot>> removed) {
    auto* v = new View;
    v->slots.reserve(owned_.size());
    for (auto& s : owned_) v->slots.push_back(s.get());
    View* old = view_.exchange(v, std::memory_order_acq_rel);
    if (!old) return;
    retired_.push_back({epoch_ ? epoch_->ticket() : 0, old, std::move(removed)});
    collectGarbage();
}

void SlotChain::resize(int n) {
    n = std::max(0, n);
    if (n == size()) return;
    std::vector<std::unique_ptr<Slot>> removed;
    while (size() > n) {
        removed.push_back(std::move(owned_.back()));
        owned_.pop_back();
    }
    while (size() < n) owned_.push_back(makeSlot());
    publish(std::move(removed));
}

void SlotChain::erase(int i) {
    if (i < 0 || i >= size()) return;
    std::vector<std::unique_ptr<Slot>> removed;
    removed.push_back(std::move(owned_[static_cast<size_t>(i)]));
    owned_.erase(owned_.begin() + i);
    publish(std::move(removed));
}

void SlotChain::insert(int i) {
    i = std::clamp(i, 0, size());
    owned_.insert(owned_.begin() + i, makeSlot());
    publish();
}

int SlotChain::collectGarbage() {
    int n = 0;
    for (auto& s : owned_) n += s->collectGarbage();
    auto it = retired_.begin();
    while (it != retired_.end()) {
        if (epoch_ && !epoch_->passed(it->ticket)) {
            ++it;
            continue;
        }
        delete it->view;
        n += static_cast<int>(it->slots.size());
        it = retired_.erase(it);
    }
    return n;
}

}  // namespace signalbox
