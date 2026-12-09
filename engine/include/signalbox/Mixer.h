// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "signalbox/Clock.h"
#include "signalbox/Loudness.h"
#include "signalbox/Retire.h"
#include "signalbox/Slot.h"
#include "signalbox/SpscQueue.h"

namespace signalbox {

class Track;

constexpr int kMaxSends = 4;
// Longest delay used to line up paths with different latencies (plugin
// delay compensation), in samples. About 170 ms at 48 kHz.
constexpr int kMaxCompensation = 8192;
constexpr int kMasterBus = 0;

// ------------------------------------------------------------------ automation

enum class AutomationTarget : uint8_t {
    Gain,   // 0..4, linear
    Pan,    // -1..1
    Mute,   // 0 or 1
    Send,   // send `index` level, 0..4
    Param,  // parameter `param` of slot `index`, in the parameter's own range
};

struct AutomationPoint {
    double quarter = 0.0;  // on the strip's clock
    float value = 0.0f;
    bool step = false;  // hold this value until the next point instead of ramping to it
};

struct AutomationLane {
    AutomationTarget target = AutomationTarget::Gain;
    int index = 0;  // send number, or slot number for Param
    int param = 0;  // parameter index for Param
    std::vector<AutomationPoint> points;  // sorted by quarter

    float valueAt(double quarter) const;
};

// Every lane of one strip. Swapped in whole; never edited while live.
struct AutomationSet {
    std::vector<AutomationLane> lanes;
};

// Parameter values set by hand (not automated). Applied whenever they change
// and whenever a slot gets a new processor.
struct ParameterSet {
    struct Value {
        int slot = 0;
        int param = 0;
        float value = 0.0f;
    };
    std::vector<Value> values;
};

// ------------------------------------------------------------------ strips

class DelayLine {
public:
    void prepare(int channels);
    void clear();
    // Delays `n` samples of each channel in place by `delay` samples.
    void process(float* const* audio, int channels, int n, int delay);

private:
    std::vector<std::vector<float>> buf_;
    int pos_ = 0;
};

struct SendState {
    std::atomic<int> bus{-1};  // bus key, -1 for none
    std::atomic<float> level{0.0f};
    std::atomic<bool> preFader{false};
};

// Routing, sends and automation of one strip (a track or a bus). Track and
// Bus each own one. Atomics may be set from the message thread at any time.
class StripMix {
public:
    StripMix() = default;
    ~StripMix();
    StripMix(const StripMix&) = delete;
    StripMix& operator=(const StripMix&) = delete;

    std::atomic<int> output{kMasterBus};  // bus key this strip feeds
    std::array<SendState, kMaxSends> sends;
    std::atomic<bool> automationOn{true};
    std::atomic<AutomationSet*> automation{nullptr};
    std::atomic<ParameterSet*> parameters{nullptr};

    // Read back for meters and the UI: values in effect after automation.
    std::atomic<float> gainNow{0.0f};
    std::atomic<float> panNow{0.0f};
    std::atomic<int> latency{0};  // samples this strip's own slots add
    // Meters of the post-fader signal, per channel: peak (falls back about
    // 20 dB a second) and RMS over about 300 ms, both linear; and whether it
    // went over 0 dBFS since the light was last cleared.
    std::array<std::atomic<float>, 2> meterPeak{};
    std::array<std::atomic<float>, 2> meterRms{};
    std::atomic<bool> clipped{false};
    // Gain from VCA faders and groups this strip belongs to (0 mutes it).
    std::atomic<float> vcaGain{1.0f};

    // Engine internals.
    void prepare(int channels, int maxBlock);
    std::vector<std::vector<float>> post;  // post-fader signal of the current span
    std::vector<float*> postPtrs;
    std::vector<std::vector<float>> scratch;  // a send's signal before it is delayed
    std::vector<float*> scratchPtrs;
    DelayLine direct;
    std::array<DelayLine, kMaxSends> sendDelay;
    float lastGain = -1.0f, lastPan = 0.0f;
    std::array<double, 2> meanSquare{};  // RMS meter state
    std::array<float, kMaxSends> lastSend{};
    std::array<const void*, 5> lastProcessors{};  // to notice a slot's new processor
    const ParameterSet* lastParameters = nullptr;
};

// A bus: sends and track outputs sum into it, it runs its own effects, and
// it feeds the master bus. The master bus is a Bus too (key 0).
class Bus {
public:
    static constexpr int kInsertSlots = 4;

    Bus(int key, std::string id);
    ~Bus();
    int key() const { return key_; }
    const std::string& id() const { return id_; }

    std::atomic<float> gain{1.0f};
    std::atomic<float> pan{0.0f};
    std::atomic<bool> muted{false};
    std::atomic<int> clockIndex{0};  // the clock its automation and effects follow
    std::atomic<float> peak{0.0f};

    Slot& insert(int i) { return *inserts_[static_cast<size_t>(i)]; }
    StripMix mix;

    // Engine internals.
    void prepare(double sampleRate, int maxBlock, int channels);
    float* const* input() { return inPtrs_.data(); }
    int collectGarbage();

private:
    int key_;
    std::string id_;
    std::array<std::unique_ptr<Slot>, kInsertSlots> inserts_;
    std::vector<std::vector<float>> in_;
    std::vector<float*> inPtrs_;
};

// Receives each strip's post-fader signal during offline rendering (stems).
class MixTap {
public:
    virtual ~MixTap() = default;
    // kind: 0 track (index into the track list), 1 bus (key), 2 master.
    // `latency` is the delay the signal already carries.
    virtual void strip(int kind, int index, const float* const* audio, int channels, int n, int latency) = 0;
};

// The mixer: sums tracks into buses and the master bus, with sends,
// automation and delay compensation. Owned by the Engine.
class Mixer {
public:
    explicit Mixer(AudioEpoch& epoch);
    ~Mixer();

    // ---- message thread
    void prepare(double sampleRate, int maxBlock, int channels);
    Bus& master() { return *master_; }
    // Adds a bus and returns its key (never reused). Prepared if the mixer is.
    int addBus(const std::string& id);
    void removeBus(int key);
    Bus* bus(int key);  // key 0 is the master bus; null if there is no such bus
    int findBus(const std::string& id) const;
    std::vector<Bus*> buses();  // without the master bus, in creation order
    void setAutomation(StripMix& strip, std::unique_ptr<AutomationSet> set);
    void setParameters(StripMix& strip, std::unique_ptr<ParameterSet> set);
    void collectGarbage();
    // Loudness of the master output (LUFS) since the last reset.
    Loudness& loudness() { return loudness_; }
    // Samples between the timeline and the master output (largest path).
    int latency() const { return latency_.load(std::memory_order_relaxed); }
    // Offline rendering only: set before rendering, cleared after.
    void setTap(MixTap* tap) { tap_.store(tap, std::memory_order_release); }

    // ---- audio thread
    // Before the tracks render: hand-set and automated parameter values.
    void beforeRender(std::span<Track* const> tracks, const Clock* clocks, int activeClocks, int64_t start,
                      int numFrames);
    // Mixes the tracks' rendered buffers into `out` (numChannels pointers,
    // already offset). `clocks` and `activeClocks` give each strip's time.
    void mix(std::span<Track* const> tracks, const Clock* clocks, int activeClocks, float* const* out,
             int numChannels, int numFrames, int64_t start, bool playing);

private:
    struct BusList {
        std::vector<Bus*> buses;  // master first
    };
    void publish();
    Bus* findLive(const BusList& list, int key) const;
    void runSlots(StripMix& strip, Slot* const* slots, int numSlots, const AutomationSet* autos,
                  double q0, double q1);
    void applyFader(StripMix& strip, float* const* in, int numFrames, float g0, float g1, float p0, float p1,
                    float* peak);

    AudioEpoch& epoch_;
    RetireList retired_;
    std::unique_ptr<Bus> master_;
    std::vector<std::unique_ptr<Bus>> owned_;
    std::atomic<BusList*> live_{nullptr};
    int nextKey_ = 1;
    bool prepared_ = false;
    double sampleRate_ = 48000.0;
    int maxBlock_ = 512;
    int channels_ = 2;
    std::atomic<int> latency_{0};
    std::atomic<MixTap*> tap_{nullptr};
    Loudness loudness_;
};

// The value of `target` from a set, or `fallback` when no lane covers it.
float automationValue(const AutomationSet* set, AutomationTarget target, int index, double quarter, float fallback);

}  // namespace signalbox
