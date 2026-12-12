// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <atomic>
#include <memory>
#include <span>
#include <vector>

#include "signalbox/Processor.h"
#include "signalbox/Retire.h"
#include "signalbox/SpscQueue.h"

namespace signalbox {

// A place on a track that holds one processor and can replace it while audio
// is running.
//
// The message thread prepares a new processor and hands it over with
// requestSwap(). The audio thread picks it up at the next block, runs old and
// new side by side for a short crossfade, and hands the old one back through
// a queue so it is deleted on the message thread, never on the audio thread.
//
// The slot also enforces a CPU budget: if one block of processing takes longer
// than the budget (a fraction of the block's real-time duration), the slot is
// bypassed from the next block on until a new processor is swapped in.
class Slot {
public:
    Slot();
    ~Slot();
    Slot(const Slot&) = delete;
    Slot& operator=(const Slot&) = delete;

    // Message thread. Must be called before audio starts.
    void prepare(double sampleRate, int maxBlockSize, int numChannels);

    // Message thread. Prepares `next` and queues it. Passing nullptr empties
    // the slot. Returns false if too many swaps are already waiting.
    bool requestSwap(std::unique_ptr<Processor> next, double fadeMilliseconds = 20.0);

    // Message thread. Deletes processors the audio thread has finished with.
    // Returns the number deleted.
    int collectGarbage();

    // Fraction of a block's duration one block may take, for example 0.5.
    // Zero turns the budget off.
    void setCpuBudget(double fraction) { cpuBudget_.store(fraction); }

    // Message thread. Bypass: an effect passes its input through untouched
    // (and is not run), an instrument goes silent. Mix: how much of an
    // effect's output to use, 0 (dry) to 1 (wet, the default). Changes glide
    // over about 10 ms. Neither applies while a slot is bypassed for CPU.
    void setBypass(bool bypass) { bypass_.store(bypass, std::memory_order_relaxed); }
    void setMix(float mix) { mix_.store(mix < 0.0f ? 0.0f : mix > 1.0f ? 1.0f : mix, std::memory_order_relaxed); }
    bool bypassed() const { return bypass_.load(std::memory_order_relaxed); }
    float mix() const { return mix_.load(std::memory_order_relaxed); }

    // Message thread. The key (sidechain) signal handed to the processor
    // before each block, nullptr for none. The tap must outlive its use: clear
    // it here before the track it belongs to is removed.
    void setKey(const KeyTap* tap) { key_.store(tap, std::memory_order_release); }
    const KeyTap* key() const { return key_.load(std::memory_order_acquire); }

    bool bypassedForCpu() const { return cpuBypassed_.load(); }
    int cpuBypassCount() const { return cpuBypassCount_.load(); }
    int swapsCompleted() const { return swapsCompleted_.load(); }
    bool isFading() const { return fadingFlag_.load(); }
    double lastBlockSeconds() const { return lastBlockSeconds_.load(); }

    // Audio thread: the processor now playing (null when empty) and the
    // delay it adds.
    Processor* activeProcessor() const { return active_; }
    // Audio thread: true once after the processor playing has changed (for
    // the mixer to give a new processor its parameter values).
    bool noticeNewProcessor() {
        if (active_ == noticed_) return false;
        noticed_ = active_;
        return true;
    }
    int latencySamples() const { return active_ ? active_->latencySamples() : 0; }

    // Audio thread.
    void process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                 const TimeInfo& time);

private:
    struct Request {
        Processor* processor = nullptr;
        int fadeSamples = 0;
    };

    void retire(Processor* p);
    static bool runsAsInstrument(const Processor* a, const Processor* b);

    double sampleRate_ = 48000.0;
    int maxBlock_ = 0;
    int channels_ = 2;

    Processor* active_ = nullptr;
    const Processor* noticed_ = nullptr;
    Processor* fadingOut_ = nullptr;
    int fadePos_ = 0;
    int fadeLen_ = 0;

    std::vector<std::vector<float>> scratchA_;
    std::vector<std::vector<float>> scratchB_;
    std::vector<float*> ptrA_;
    std::vector<float*> ptrB_;
    std::vector<std::vector<float>> scratchDry_;  // the input, for bypass and mix
    std::atomic<bool> bypass_{false};
    std::atomic<float> mix_{1.0f};
    std::atomic<const KeyTap*> key_{nullptr};
    float wet_ = 1.0f;  // audio thread: how wet the output is now, gliding to the target

    SpscQueue<Request> incoming_{32};
    SpscQueue<Processor*> retired_{64};

    std::atomic<double> cpuBudget_{0.0};
    std::atomic<bool> cpuBypassed_{false};
    std::atomic<int> cpuBypassCount_{0};
    int cpuStrikes_ = 0;  // over-budget blocks in a row (audio thread)
    std::atomic<int> swapsCompleted_{0};
    std::atomic<bool> fadingFlag_{false};
    std::atomic<double> lastBlockSeconds_{0.0};
};

// A list of slots of any length that the audio thread walks without locks.
//
// The message thread owns the Slot objects and changes the list (adding,
// removing); each change publishes a new immutable view, swapped in between
// audio blocks. Old views, and slots taken out with whatever they hold, are
// freed on the message thread once the audio thread can no longer be using
// them (tracked with the engine's AudioEpoch; with none, freed at once).
class SlotChain {
public:
    explicit SlotChain(int initial = 0);
    ~SlotChain();
    SlotChain(const SlotChain&) = delete;
    SlotChain& operator=(const SlotChain&) = delete;

    // Message thread.
    void setEpoch(const AudioEpoch* epoch) { epoch_ = epoch; }
    void prepare(double sampleRate, int maxBlockSize, int numChannels);
    int size() const { return static_cast<int>(owned_.size()); }
    Slot& at(int i) { return *owned_[static_cast<size_t>(i)]; }
    // Adds empty slots at the end, or takes slots off the end.
    void resize(int n);
    // Takes out slot `i`; the ones after it move up one.
    void erase(int i);
    // Puts an empty slot at `i`; the ones from `i` move down one.
    void insert(int i);
    int collectGarbage();

    // Audio thread: the slots, in order.
    std::span<Slot* const> live() const {
        const View* v = view_.load(std::memory_order_acquire);
        return {v->slots.data(), v->slots.size()};
    }

private:
    struct View {
        std::vector<Slot*> slots;
    };
    struct Retired {
        uint64_t ticket;
        View* view;
        std::vector<std::unique_ptr<Slot>> slots;
    };
    std::unique_ptr<Slot> makeSlot() const;
    void publish(std::vector<std::unique_ptr<Slot>> removed = {});

    const AudioEpoch* epoch_ = nullptr;
    bool prepared_ = false;
    double sampleRate_ = 48000.0;
    int maxBlock_ = 512;
    int channels_ = 2;
    std::vector<std::unique_ptr<Slot>> owned_;
    std::atomic<View*> view_{nullptr};
    std::vector<Retired> retired_;
};

}  // namespace signalbox
