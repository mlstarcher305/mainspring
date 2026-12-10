// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Mixer.h"

#include <algorithm>
#include <cmath>

#include "signalbox/Engine.h"

namespace signalbox {

namespace {
constexpr int kMaxBuses = 128;
constexpr int kDelaySize = kMaxCompensation * 2;  // power of two, longer than any delay
static_assert((kDelaySize & (kDelaySize - 1)) == 0);

void panGains(float pan, float& l, float& r) {
    const float p = std::clamp(pan, -1.0f, 1.0f);
    const float angle = (p + 1.0f) * 0.25f * 3.14159265f;
    l = std::cos(angle) * 1.41421356f;
    r = std::sin(angle) * 1.41421356f;
}
}  // namespace

// ------------------------------------------------------------------ automation

float AutomationLane::valueAt(double quarter) const {
    if (points.empty()) return 0.0f;
    if (quarter <= points.front().quarter) return points.front().value;
    if (quarter >= points.back().quarter) return points.back().value;
    auto it = std::upper_bound(points.begin(), points.end(), quarter,
                               [](double q, const AutomationPoint& p) { return q < p.quarter; });
    const AutomationPoint& b = *it;
    const AutomationPoint& a = *(it - 1);
    if (a.step || b.quarter <= a.quarter) return a.value;
    const double t = (quarter - a.quarter) / (b.quarter - a.quarter);
    return static_cast<float>(a.value + (b.value - a.value) * t);
}

float automationValue(const AutomationSet* set, AutomationTarget target, int index, double quarter, float fallback) {
    if (!set) return fallback;
    for (const auto& lane : set->lanes)
        if (lane.target == target && lane.index == index && !lane.points.empty()) return lane.valueAt(quarter);
    return fallback;
}

// ------------------------------------------------------------------ delay line

void DelayLine::prepare(int channels) {
    buf_.assign(static_cast<size_t>(channels), std::vector<float>(kDelaySize, 0.0f));
    pos_ = 0;
}

void DelayLine::clear() {
    for (auto& b : buf_) std::fill(b.begin(), b.end(), 0.0f);
}

void DelayLine::process(float* const* audio, int channels, int n, int delay) {
    delay = std::clamp(delay, 0, kMaxCompensation);
    const int mask = kDelaySize - 1;
    const int chans = std::min(channels, static_cast<int>(buf_.size()));
    for (int c = 0; c < chans; ++c) {
        float* b = buf_[static_cast<size_t>(c)].data();
        float* x = audio[c];
        for (int i = 0; i < n; ++i) {
            b[(pos_ + i) & mask] = x[i];
            x[i] = b[(pos_ + i - delay) & mask];
        }
    }
    pos_ = (pos_ + n) & mask;
}

// ------------------------------------------------------------------ strips

void StripMix::prepare(int channels, int maxBlock) {
    post.assign(static_cast<size_t>(channels), std::vector<float>(static_cast<size_t>(maxBlock), 0.0f));
    scratch.assign(static_cast<size_t>(channels), std::vector<float>(static_cast<size_t>(maxBlock), 0.0f));
    postPtrs.clear();
    scratchPtrs.clear();
    for (auto& b : post) postPtrs.push_back(b.data());
    for (auto& b : scratch) scratchPtrs.push_back(b.data());
    direct.prepare(channels);
    for (auto& d : sendDelay) d.prepare(channels);
    lastGain = -1.0f;
    lastSend.fill(0.0f);
    lastProcessors.fill(nullptr);
    lastParameters = nullptr;
}

StripMix::~StripMix() {
    delete automation.load();
    delete parameters.load();
}

Bus::Bus(int key, std::string id) : key_(key), id_(std::move(id)) {
    for (auto& s : inserts_) s = std::make_unique<Slot>();
}

Bus::~Bus() = default;

void Bus::prepare(double sampleRate, int maxBlock, int channels) {
    (void)channels;  // buses are stereo
    for (auto& s : inserts_) s->prepare(sampleRate, maxBlock, 2);
    in_.assign(2, std::vector<float>(static_cast<size_t>(maxBlock), 0.0f));
    inPtrs_ = {in_[0].data(), in_[1].data()};
    mix.prepare(2, maxBlock);
}

int Bus::collectGarbage() {
    int n = 0;
    for (auto& s : inserts_) n += s->collectGarbage();
    return n;
}

// ------------------------------------------------------------------ mixer

Mixer::Mixer(AudioEpoch& epoch) : epoch_(epoch), retired_(epoch) {
    master_ = std::make_unique<Bus>(kMasterBus, "master");
    publish();
}

Mixer::~Mixer() {
    delete live_.exchange(nullptr);
    retired_.freeAll();
}

void Mixer::prepare(double sampleRate, int maxBlock, int channels) {
    sampleRate_ = sampleRate;
    maxBlock_ = maxBlock;
    channels_ = channels;
    master_->prepare(sampleRate, maxBlock, channels);
    loudness_.prepare(sampleRate);
    for (auto& b : owned_) b->prepare(sampleRate, maxBlock, channels);
    prepared_ = true;
}

void Mixer::publish() {
    auto* list = new BusList;
    list->buses.push_back(master_.get());
    for (auto& b : owned_) list->buses.push_back(b.get());
    BusList* old = live_.exchange(list, std::memory_order_acq_rel);
    retired_.retire(old);
}

int Mixer::addBus(const std::string& id) {
    if (static_cast<int>(owned_.size()) >= kMaxBuses - 1) return -1;
    auto b = std::make_unique<Bus>(nextKey_++, id);
    if (prepared_) b->prepare(sampleRate_, maxBlock_, channels_);
    const int key = b->key();
    owned_.push_back(std::move(b));
    publish();
    return key;
}

void Mixer::removeBus(int key) {
    auto it = std::find_if(owned_.begin(), owned_.end(), [&](const auto& b) { return b->key() == key; });
    if (it == owned_.end()) return;
    Bus* raw = it->release();
    owned_.erase(it);
    publish();
    retired_.retire(raw);
}

Bus* Mixer::bus(int key) {
    if (key == kMasterBus) return master_.get();
    for (auto& b : owned_)
        if (b->key() == key) return b.get();
    return nullptr;
}

int Mixer::findBus(const std::string& id) const {
    if (id == "master") return kMasterBus;
    for (const auto& b : owned_)
        if (b->id() == id) return b->key();
    return -1;
}

std::vector<Bus*> Mixer::buses() {
    std::vector<Bus*> out;
    for (auto& b : owned_) out.push_back(b.get());
    return out;
}

void Mixer::setAutomation(StripMix& strip, std::unique_ptr<AutomationSet> set) {
    AutomationSet* old = strip.automation.exchange(set.release(), std::memory_order_acq_rel);
    retired_.retire(old);
}

void Mixer::setParameters(StripMix& strip, std::unique_ptr<ParameterSet> set) {
    ParameterSet* old = strip.parameters.exchange(set.release(), std::memory_order_acq_rel);
    retired_.retire(old);
}

void Mixer::collectGarbage() {
    retired_.collect();
    master_->collectGarbage();
    for (auto& b : owned_) b->collectGarbage();
}

Bus* Mixer::findLive(const BusList& list, int key) const {
    for (Bus* b : list.buses)
        if (b->key() == key) return b;
    return nullptr;
}

// Applies hand-set parameter values (when they or the processors change)
// and automated parameter values to a strip's slots.
void Mixer::runSlots(StripMix& strip, Slot* const* slots, int numSlots, const AutomationSet* autos, double q0,
                     double q1) {
    (void)q1;
    const ParameterSet* params = strip.parameters.load(std::memory_order_acquire);
    bool changed = params != strip.lastParameters;
    for (int s = 0; s < numSlots && s < static_cast<int>(strip.lastProcessors.size()); ++s) {
        const void* p = slots[s] ? slots[s]->activeProcessor() : nullptr;
        if (p != strip.lastProcessors[static_cast<size_t>(s)]) {
            strip.lastProcessors[static_cast<size_t>(s)] = p;
            changed = true;
        }
    }
    if (changed && params) {
        for (const auto& v : params->values) {
            if (v.slot < 0 || v.slot >= numSlots || !slots[v.slot]) continue;
            if (Processor* p = slots[v.slot]->activeProcessor()) p->setParameter(v.param, v.value);
        }
    }
    strip.lastParameters = params;
    if (!autos) return;
    for (const auto& lane : autos->lanes) {
        if (lane.target != AutomationTarget::Param || lane.points.empty()) continue;
        if (lane.index < 0 || lane.index >= numSlots || !slots[lane.index]) continue;
        if (Processor* p = slots[lane.index]->activeProcessor()) p->setParameter(lane.param, lane.valueAt(q0));
    }
}

void Mixer::applyFader(StripMix& strip, float* const* in, int numFrames, float g0, float g1, float p0, float p1,
                       float* peak) {
    (void)g0;
    (void)p0;
    if (strip.lastGain < 0.0f) {
        strip.lastGain = g1 * strip.vcaGain.load(std::memory_order_relaxed);
        strip.lastPan = p1;
    }
    float l0, r0, l1, r1;
    panGains(strip.lastPan, l0, r0);
    panGains(p1, l1, r1);
    const float vca = strip.vcaGain.load(std::memory_order_relaxed);
    const float ga = strip.lastGain, gb = g1 * vca;
    const float inv = numFrames > 0 ? 1.0f / static_cast<float>(numFrames) : 0.0f;
    float pk = 0.0f, pkL = 0.0f, pkR = 0.0f;
    double sqL = 0.0, sqR = 0.0;
    float* L = strip.postPtrs[0];
    float* R = strip.postPtrs[1];
    for (int i = 0; i < numFrames; ++i) {
        const float t = static_cast<float>(i + 1) * inv;
        const float g = ga + (gb - ga) * t;
        const float gl = g * (l0 + (l1 - l0) * t);
        const float gr = g * (r0 + (r1 - r0) * t);
        L[i] = in[0][i] * gl;
        R[i] = in[1][i] * gr;
        pkL = std::max(pkL, std::abs(L[i]));
        pkR = std::max(pkR, std::abs(R[i]));
        sqL += static_cast<double>(L[i]) * L[i];
        sqR += static_cast<double>(R[i]) * R[i];
    }
    pk = std::max(pkL, pkR);
    if (numFrames > 0) {
        // Peak falls about 20 dB a second; RMS follows a 300 ms average.
        const float fall = std::pow(0.1f, static_cast<float>(numFrames) / static_cast<float>(sampleRate_));
        const double a = 1.0 - std::exp(-static_cast<double>(numFrames) / (0.3 * sampleRate_));
        const float peaks[2] = {pkL, pkR};
        const double squares[2] = {sqL, sqR};
        for (size_t c = 0; c < 2; ++c) {
            const float held = strip.meterPeak[c].load(std::memory_order_relaxed) * fall;
            strip.meterPeak[c].store(std::max(held, peaks[c]), std::memory_order_relaxed);
            strip.meanSquare[c] += a * (squares[c] / numFrames - strip.meanSquare[c]);
            strip.meterRms[c].store(static_cast<float>(std::sqrt(strip.meanSquare[c])), std::memory_order_relaxed);
        }
        if (pk > 1.0f) strip.clipped.store(true, std::memory_order_relaxed);
    }
    strip.lastGain = gb;
    strip.lastPan = p1;
    strip.gainNow.store(g1, std::memory_order_relaxed);
    strip.panNow.store(p1, std::memory_order_relaxed);
    *peak = pk;
}

void Mixer::mix(std::span<Track* const> tracks, const Clock* clocks, int activeClocks, float* const* out,
                int numChannels, int numFrames, int64_t start, bool playing) {
    const BusList* list = live_.load(std::memory_order_acquire);
    if (!list || numFrames <= 0) return;
    MixTap* tap = tap_.load(std::memory_order_acquire);
    const int numBuses = std::min(static_cast<int>(list->buses.size()), kMaxBuses);
    std::array<int, kMaxBuses> inputLat{};
    std::array<int, kMaxBuses> slotLat{};

    auto indexOf = [&](int key) {
        for (int i = 0; i < numBuses; ++i)
            if (list->buses[static_cast<size_t>(i)]->key() == key) return i;
        return -1;
    };

    for (int b = 0; b < numBuses; ++b) {
        Bus* bus = list->buses[static_cast<size_t>(b)];
        for (int c = 0; c < 2; ++c) std::fill_n(bus->input()[c], numFrames, 0.0f);
        int l = 0;
        for (int i = 0; i < Bus::kInsertSlots; ++i) l += bus->insert(i).latencySamples();
        slotLat[static_cast<size_t>(b)] = l;
        bus->mix.latency.store(l, std::memory_order_relaxed);
    }

    // Path latencies: how late each strip's signal arrives where it goes.
    bool anySolo = false;
    for (Track* t : tracks) {
        anySolo = anySolo || t->solo.load(std::memory_order_relaxed);
        int l = t->instrument().latencySamples();
        for (int i = 0; i < Track::kInsertSlots; ++i) l += t->insert(i).latencySamples();
        t->mix.latency.store(l, std::memory_order_relaxed);
        const int dest = std::max(0, indexOf(t->mix.output.load(std::memory_order_relaxed)));
        inputLat[static_cast<size_t>(dest)] = std::max(inputLat[static_cast<size_t>(dest)], l);
        for (const auto& s : t->mix.sends) {
            const int key = s.bus.load(std::memory_order_relaxed);
            const int idx = key > 0 ? indexOf(key) : -1;
            if (idx > 0) inputLat[static_cast<size_t>(idx)] = std::max(inputLat[static_cast<size_t>(idx)], l);
        }
    }
    for (int b = 1; b < numBuses; ++b)
        inputLat[0] = std::max(inputLat[0], inputLat[static_cast<size_t>(b)] + slotLat[static_cast<size_t>(b)]);
    latency_.store(inputLat[0] + slotLat[0], std::memory_order_relaxed);

    // Tracks.
    int trackIndex = -1;
    for (Track* t : tracks) {
        ++trackIndex;
        const int ci = t->clockIndex();
        if (ci < 0 || ci >= activeClocks) continue;
        const Clock& clk = clocks[ci];
        StripMix& m = t->mix;
        const double q1 = clk.quarterAt(start + numFrames);
        const AutomationSet* au = m.automationOn.load(std::memory_order_relaxed)
                                      ? m.automation.load(std::memory_order_acquire)
                                      : nullptr;
        const bool silent = t->muted.load(std::memory_order_relaxed) ||
                            automationValue(au, AutomationTarget::Mute, 0, q1, 0.0f) > 0.5f ||
                            (anySolo && !t->solo.load(std::memory_order_relaxed));
        const float gain = t->gain.load(std::memory_order_relaxed);
        const float pan = t->pan.load(std::memory_order_relaxed);
        const float g1 = silent ? 0.0f : automationValue(au, AutomationTarget::Gain, 0, q1, gain);
        const float p1 = automationValue(au, AutomationTarget::Pan, 0, q1, pan);

        float* const* buf = t->buffer();
        float* pre[2] = {buf[0], channels_ > 1 ? buf[1] : buf[0]};
        float peak = 0.0f;
        applyFader(m, pre, numFrames, g1, g1, p1, p1, &peak);
        t->peak.store(std::max(peak, t->peak.load(std::memory_order_relaxed) * 0.97f), std::memory_order_relaxed);
        const int lat = m.latency.load(std::memory_order_relaxed);
        if (tap) tap->strip(0, trackIndex, m.postPtrs.data(), 2, numFrames, lat);

        // Sends: before the direct path delays the post-fader signal.
        for (int s = 0; s < kMaxSends; ++s) {
            const SendState& send = m.sends[static_cast<size_t>(s)];
            const int key = send.bus.load(std::memory_order_relaxed);
            const int idx = key > 0 ? indexOf(key) : -1;
            float& last = m.lastSend[static_cast<size_t>(s)];
            if (idx <= 0) {
                last = 0.0f;
                continue;
            }
            const float target =
                silent ? 0.0f
                       : automationValue(au, AutomationTarget::Send, s, q1, send.level.load(std::memory_order_relaxed));
            if (target == 0.0f && last == 0.0f) continue;
            const bool preFader = send.preFader.load(std::memory_order_relaxed);
            float* const* src = preFader ? pre : m.postPtrs.data();
            const float inv = 1.0f / static_cast<float>(numFrames);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < numFrames; ++i) {
                    const float lv = last + (target - last) * static_cast<float>(i + 1) * inv;
                    m.scratchPtrs[static_cast<size_t>(c)][i] = src[c][i] * lv;
                }
            last = target;
            m.sendDelay[static_cast<size_t>(s)].process(m.scratchPtrs.data(), 2, numFrames,
                                                        inputLat[static_cast<size_t>(idx)] - lat);
            Bus* bus = list->buses[static_cast<size_t>(idx)];
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < numFrames; ++i) bus->input()[c][i] += m.scratchPtrs[static_cast<size_t>(c)][i];
        }

        const int dest = std::max(0, indexOf(m.output.load(std::memory_order_relaxed)));
        m.direct.process(m.postPtrs.data(), 2, numFrames, inputLat[static_cast<size_t>(dest)] - lat);
        Bus* to = list->buses[static_cast<size_t>(dest)];
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < numFrames; ++i) to->input()[c][i] += m.postPtrs[static_cast<size_t>(c)][i];
    }

    // Buses, then the master bus.
    auto runBus = [&](int b) {
        Bus* bus = list->buses[static_cast<size_t>(b)];
        StripMix& m = bus->mix;
        const int ci = std::clamp(bus->clockIndex.load(std::memory_order_relaxed), 0, std::max(0, activeClocks - 1));
        const Clock& clk = clocks[ci];
        const double q0 = clk.quarterAt(start);
        const double q1 = clk.quarterAt(start + numFrames);
        const AutomationSet* au = m.automationOn.load(std::memory_order_relaxed)
                                      ? m.automation.load(std::memory_order_acquire)
                                      : nullptr;
        Slot* slots[Bus::kInsertSlots];
        for (int i = 0; i < Bus::kInsertSlots; ++i) slots[i] = &bus->insert(i);
        runSlots(m, slots, Bus::kInsertSlots, au, q0, q1);
        const TimeInfo time = TimeInfo::fromClock(clk, start, playing);
        for (int i = 0; i < Bus::kInsertSlots; ++i) bus->insert(i).process(bus->input(), 2, numFrames, {}, time);
        const bool silent = bus->muted.load(std::memory_order_relaxed) ||
                            automationValue(au, AutomationTarget::Mute, 0, q1, 0.0f) > 0.5f;
        const float g1 =
            silent ? 0.0f : automationValue(au, AutomationTarget::Gain, 0, q1, bus->gain.load(std::memory_order_relaxed));
        const float p1 = automationValue(au, AutomationTarget::Pan, 0, q1, bus->pan.load(std::memory_order_relaxed));
        float peak = 0.0f;
        applyFader(m, bus->input(), numFrames, g1, g1, p1, p1, &peak);
        bus->peak.store(std::max(peak, bus->peak.load(std::memory_order_relaxed) * 0.97f), std::memory_order_relaxed);
        return bus;
    };

    for (int b = 1; b < numBuses; ++b) {
        Bus* bus = runBus(b);
        const int outLat = inputLat[static_cast<size_t>(b)] + slotLat[static_cast<size_t>(b)];
        if (tap) tap->strip(1, bus->key(), bus->mix.postPtrs.data(), 2, numFrames, outLat);
        bus->mix.direct.process(bus->mix.postPtrs.data(), 2, numFrames, inputLat[0] - outLat);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < numFrames; ++i) list->buses[0]->input()[c][i] += bus->mix.postPtrs[static_cast<size_t>(c)][i];
    }
    Bus* master = runBus(0);
    float* const* mp = master->mix.postPtrs.data();
    if (tap) tap->strip(2, 0, mp, 2, numFrames, inputLat[0] + slotLat[0]);
    loudness_.process(mp[0], mp[1], numFrames);
    if (numChannels >= 2) {
        for (int i = 0; i < numFrames; ++i) {
            out[0][i] += mp[0][i];
            out[1][i] += mp[1][i];
        }
    } else if (numChannels == 1) {
        for (int i = 0; i < numFrames; ++i) out[0][i] += 0.5f * (mp[0][i] + mp[1][i]);
    }
}

void Mixer::beforeRender(std::span<Track* const> tracks, const Clock* clocks, int activeClocks, int64_t start,
                         int numFrames) {
    for (Track* t : tracks) {
        const int ci = t->clockIndex();
        if (ci < 0 || ci >= activeClocks) continue;
        StripMix& m = t->mix;
        const AutomationSet* au = m.automationOn.load(std::memory_order_relaxed)
                                      ? m.automation.load(std::memory_order_acquire)
                                      : nullptr;
        Slot* slots[1 + Track::kInsertSlots];
        slots[0] = &t->instrument();
        for (int i = 0; i < Track::kInsertSlots; ++i) slots[1 + i] = &t->insert(i);
        const Clock& clk = clocks[ci];
        runSlots(m, slots, 1 + Track::kInsertSlots, au, clk.quarterAt(start), clk.quarterAt(start + numFrames));
    }
}

}  // namespace signalbox
