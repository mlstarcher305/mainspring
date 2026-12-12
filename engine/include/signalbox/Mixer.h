// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "signalbox/Clock.h"
#include "signalbox/Loudness.h"
#include "signalbox/Spectrum.h"
#include "signalbox/Modulator.h"
#include "signalbox/Retire.h"
#include "signalbox/Slot.h"
#include "signalbox/SpscQueue.h"

namespace signalbox {

class Track;

constexpr int kMaxSends = 4;
// Longest delay used to line up paths with different latencies (plugin
// delay compensation), in samples. About 170 ms at 48 kHz.
constexpr int kMaxCompensation = 8192;
// Hardware outputs are addressed in pairs: pair 0 is outputs 1-2, pair 1 is 3-4.
constexpr int kMaxOutputPairs = 16;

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
    // Bend of the ramp to the next point, -1..1: 0 is a straight line,
    // above 0 starts slowly and speeds up, below 0 starts fast and eases in.
    float curve = 0.0f;
};

// The shape of a ramp: where a ramp with `curve` is at `t` (0..1) of the way.
inline double automationCurve(double t, float curve) {
    if (curve == 0.0f) return t;
    const double e = 1.0 + 4.0 * std::abs(static_cast<double>(curve));
    return curve > 0.0f ? std::pow(t, e) : 1.0 - std::pow(1.0 - t, e);
}

// How a strip uses its automation (the mode buttons of other DAWs).
//   Off    lanes are kept but ignored.
//   Read   lanes play. Moving an automated control by hand overrides its lane
//          (it holds the hand-set value) until automation is re-enabled.
//   Touch  lanes play; while playing, a control held or moved records over
//          its lane until it is let go, then glides back to the lane.
//   Latch  like touch, but keeps recording the last value until stop.
//   Write  records every automated control from play to stop, then becomes latch.
enum class AutomationMode : uint8_t { Off, Read, Touch, Latch, Write };

inline const char* automationModeName(AutomationMode m) {
    switch (m) {
        case AutomationMode::Off: return "off";
        case AutomationMode::Read: return "read";
        case AutomationMode::Touch: return "touch";
        case AutomationMode::Latch: return "latch";
        case AutomationMode::Write: return "write";
    }
    return "read";
}

inline bool automationModeFrom(const std::string& name, AutomationMode& out) {
    for (auto m : {AutomationMode::Off, AutomationMode::Read, AutomationMode::Touch, AutomationMode::Latch,
                   AutomationMode::Write})
        if (name == automationModeName(m)) {
            out = m;
            return true;
        }
    return false;
}

struct AutomationLane {
    AutomationTarget target = AutomationTarget::Gain;
    int index = 0;  // send number, or slot number for Param
    int param = 0;  // parameter index for Param
    std::vector<AutomationPoint> points;  // sorted by quarter

    float valueAt(double quarter) const;
};

// The value of a list of points (sorted by quarter) at a quarter: the first
// value before the first point, the last after the last. 0 when empty.
float automationValueAt(const std::vector<AutomationPoint>& points, double quarter);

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

// ------------------------------------------------------------------ modulation

// The most modulators one strip may have.
constexpr int kMaxStripMods = 16;

// The modulators of one strip and what they move (see Modulator.h for the
// types). They run once per block. Each adds its output times its depth and
// the target's amount (-1..1) to what it targets, on top of the hand-set or
// automated value:
//   gain and sends   scaled: the level times (1 + sum), never below 0
//   pan              shifted: pan + sum, kept within -1..1
//   a parameter      shifted by sum times the parameter's range, kept in range
// Swapped in whole; the audio thread keeps each modulator's running state in
// the strip, by position, so an edit does not restart them.
struct ModulationSet {
    struct Target {
        AutomationTarget target = AutomationTarget::Gain;  // Gain, Pan, Send or Param
        int index = 0;     // send number, or (Param) an entry of `params`
        float amount = 0.0f;
    };
    // A parameter some modulator moves: where it sits without modulation
    // when no lane automates it, and its range.
    struct Param {
        int slot = 0, param = 0;
        float base = 0.0f, min = 0.0f, max = 1.0f;
    };
    struct Mod {
        ModType type = ModType::Lfo;
        bool on = true;
        float depth = 1.0f;
        ModValues values;
        std::vector<Target> targets;
        // Follower: the level it listens to (a strip's StripMix::level).
        std::shared_ptr<std::atomic<float>> level;
        // Signal: a curve to follow in place of the value setting, with its
        // clock, loop length in quarters (0: none) and the range that maps to 0..1.
        std::vector<AutomationPoint> curve;
        int curveClock = -1;
        double curveLoop = 0.0;
        float curveMin = 0.0f, curveMax = 1.0f;
    };
    std::vector<Mod> mods;  // at most kMaxStripMods
    std::vector<Param> params;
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

    // Where this strip goes: a bus key (a group that sums its children), or,
    // when that is -1 or the bus is gone, a hardware output pair (-1: nowhere).
    std::atomic<int> output{-1};
    std::atomic<int> hwOut{0};
    std::array<SendState, kMaxSends> sends;
    std::atomic<bool> automationOn{true};
    std::atomic<AutomationSet*> automation{nullptr};
    std::atomic<ParameterSet*> parameters{nullptr};
    std::atomic<ModulationSet*> modulation{nullptr};
    // The peak level of this strip's signal before its fader, last block,
    // measured only while a follower somewhere listens (it holds a reference).
    std::shared_ptr<std::atomic<float>> level = std::make_shared<std::atomic<float>>(0.0f);
    // Notes started and ended on this strip so far (tracks; for envelopes).
    std::atomic<uint32_t> noteOns{0}, noteOffs{0};
    // Each modulator's output now (lfo and random -1..1, the others 0..1).
    std::array<std::atomic<float>, kMaxStripMods> modNow{};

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
    // Modulation, audio thread: running state, this block's sums and what
    // each modulated parameter was last sent.
    std::array<ModState, kMaxStripMods> modState{};
    float modGain = 0.0f, modPan = 0.0f;
    std::array<float, kMaxSends> modSend{};
    static constexpr int kMaxModParams = 64;
    std::array<float, kMaxModParams> modParam{};
    std::array<float, kMaxModParams> modParamSent{};
    const ModulationSet* lastModulation = nullptr;
    uint32_t seenNoteOns = 0, seenNoteOffs = 0;
    std::array<double, 2> meanSquare{};  // RMS meter state
    std::array<float, kMaxSends> lastSend{};
    const void* lastSlots = nullptr;  // the slot list last seen, to notice a change
    const ParameterSet* lastParameters = nullptr;
};

// A bus: the audio of a group. Track outputs, sends and other buses sum into
// it, it runs its own effects and fader, and it feeds another bus or a pair
// of hardware outputs. No bus is special: there is no built-in master.
class Bus {
public:
    // Insert slots a new bus starts with; any number can be added.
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
    // Loudness, true peak and stereo image of the group's post-fader signal
    // (what it sends on), since its last reset.
    Loudness loudness;
    // The newest stretch of the same signal, for a spectrum analyzer.
    Spectrum spectrum;

    Slot& insert(int i) { return inserts_.at(i); }
    SlotChain& inserts() { return inserts_; }
    StripMix mix;

    // Engine internals.
    void prepare(double sampleRate, int maxBlock, int channels);
    float* const* input() { return inPtrs_.data(); }
    int collectGarbage();
    // The group's signal after its effects and before its fader: what it
    // offers as a sidechain key. It holds the block the mixer made last, so a
    // track (tracks render before groups are mixed) hears it one block late,
    // and so does a group that is mixed before this one. Good from prepare()
    // for as long as the bus lives.
    const KeyTap* keyTap() const { return &keyTap_; }
    void keepKey(int numFrames);

private:
    int key_;
    std::string id_;
    SlotChain inserts_{kInsertSlots};
    std::vector<std::vector<float>> in_;
    std::vector<float*> inPtrs_;
    std::vector<std::vector<float>> keyBuf_;
    std::vector<const float*> keyPtrs_;
    KeyTap keyTap_;
};

// Receives each strip's post-fader signal during offline rendering (stems).
class MixTap {
public:
    virtual ~MixTap() = default;
    // kind: 0 track (index into the track list), 1 bus (key), 2 hardware
    // output pair (0 is outputs 1-2), 3 a track before its fader and pan
    // (what freezing records).
    // `latency` is the delay the signal already carries.
    virtual void strip(int kind, int index, const float* const* audio, int channels, int n, int latency) = 0;
};

// The mixer: sums tracks into buses, buses into buses (nested groups) and
// everything into pairs of hardware outputs, with sends, automation and delay
// compensation. Every output pair is lined up with the others, so a click on
// outputs 3-4 stays in time with the tracks on 1-2. Owned by the Engine.
class Mixer {
public:
    explicit Mixer(AudioEpoch& epoch);
    ~Mixer();

    // ---- message thread
    void prepare(double sampleRate, int maxBlock, int channels);
    // Adds a bus and returns its key (never reused, from 1). Prepared if the mixer is.
    int addBus(const std::string& id);
    void removeBus(int key);
    Bus* bus(int key);  // null if there is no such bus
    int findBus(const std::string& id) const;
    std::vector<Bus*> buses();  // in creation order
    // The output pair that is "the mix": loudness is measured there.
    void setMixPair(int pair) { mixPair_.store(std::clamp(pair, 0, kMaxOutputPairs - 1)); }
    int mixPair() const { return mixPair_.load(std::memory_order_relaxed); }
    void setAutomation(StripMix& strip, std::unique_ptr<AutomationSet> set);
    void setParameters(StripMix& strip, std::unique_ptr<ParameterSet> set);
    void setModulation(StripMix& strip, std::unique_ptr<ModulationSet> set);
    void collectGarbage();
    // Loudness of the mix pair (LUFS) since the last reset.
    Loudness& loudness() { return loudness_; }
    // The newest stretch of the mix pair, for a spectrum analyzer.
    Spectrum& spectrum() { return spectrum_; }
    // Samples between the timeline and the outputs (largest path).
    int latency() const { return latency_.load(std::memory_order_relaxed); }
    // Offline rendering only: set before rendering, cleared after.
    void setTap(MixTap* tap) { tap_.store(tap, std::memory_order_release); }

    // ---- audio thread
    // Before the tracks render: hand-set and automated parameter values.
    void beforeRender(std::span<Track* const> tracks, const Clock* clocks, int activeClocks, int64_t start,
                      int numFrames, bool playing);
    // Mixes the tracks' rendered buffers into `out` (numChannels pointers,
    // already offset). `clocks` and `activeClocks` give each strip's time.
    void mix(std::span<Track* const> tracks, const Clock* clocks, int activeClocks, float* const* out,
             int numChannels, int numFrames, int64_t start, bool playing);

private:
    struct BusList {
        std::vector<Bus*> buses;
    };
    void publish();
    Bus* findLive(const BusList& list, int key) const;
    void runSlots(StripMix& strip, Slot* first, std::span<Slot* const> rest, const AutomationSet* autos,
                  double q0, double q1);
    // Runs the strip's modulators for this block (before runSlots).
    void runModulation(StripMix& strip, const Clock* clocks, int activeClocks, int clockIndex, int64_t start,
                       int numFrames, bool playing);
    void applyFader(StripMix& strip, float* const* in, int numFrames, float g0, float g1, float p0, float p1,
                    float* peak);

    AudioEpoch& epoch_;
    RetireList retired_;
    std::vector<std::unique_ptr<Bus>> owned_;
    std::atomic<BusList*> live_{nullptr};
    int nextKey_ = 1;
    bool prepared_ = false;
    double sampleRate_ = 48000.0;
    int maxBlock_ = 512;
    int channels_ = 2;
    std::atomic<int> latency_{0};
    std::atomic<int> mixPair_{0};
    std::vector<std::vector<float>> pairs_;  // kMaxOutputPairs * 2 channels, summed per block
    std::vector<float*> pairPtrs_;
    std::atomic<MixTap*> tap_{nullptr};
    Loudness loudness_;
    Spectrum spectrum_;
};

// The value of `target` from a set, or `fallback` when no lane covers it.
float automationValue(const AutomationSet* set, AutomationTarget target, int index, double quarter, float fallback);

}  // namespace signalbox
