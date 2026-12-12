// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Mixer.h"

#include <algorithm>
#include <limits>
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

float automationValueAt(const std::vector<AutomationPoint>& points, double quarter) {
    if (points.empty()) return 0.0f;
    if (quarter <= points.front().quarter) return points.front().value;
    if (quarter >= points.back().quarter) return points.back().value;
    auto it = std::upper_bound(points.begin(), points.end(), quarter,
                               [](double q, const AutomationPoint& p) { return q < p.quarter; });
    const AutomationPoint& b = *it;
    const AutomationPoint& a = *(it - 1);
    if (a.step || b.quarter <= a.quarter) return a.value;
    const double t = automationCurve((quarter - a.quarter) / (b.quarter - a.quarter), a.curve);
    return static_cast<float>(a.value + (b.value - a.value) * t);
}

float AutomationLane::valueAt(double quarter) const { return automationValueAt(points, quarter); }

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
    lastSlots = nullptr;
    lastParameters = nullptr;
}

StripMix::~StripMix() {
    delete automation.load();
    delete parameters.load();
    delete modulation.load();
}

Bus::Bus(int key, std::string id) : key_(key), id_(std::move(id)) {}

Bus::~Bus() = default;

void Bus::prepare(double sampleRate, int maxBlock, int channels) {
    (void)channels;  // buses are stereo
    inserts_.prepare(sampleRate, maxBlock, 2);
    in_.assign(2, std::vector<float>(static_cast<size_t>(maxBlock), 0.0f));
    inPtrs_ = {in_[0].data(), in_[1].data()};
    keyBuf_.assign(2, std::vector<float>(static_cast<size_t>(maxBlock), 0.0f));
    keyPtrs_ = {keyBuf_[0].data(), keyBuf_[1].data()};
    keyTap_ = {keyPtrs_.data(), 2};
    mix.prepare(2, maxBlock);
    loudness.prepare(sampleRate);
    spectrum.prepare(sampleRate);
}

void Bus::keepKey(int numFrames) {
    for (size_t c = 0; c < keyBuf_.size(); ++c) {
        const int n = std::min(numFrames, static_cast<int>(keyBuf_[c].size()));
        std::copy_n(in_[c].data(), n, keyBuf_[c].data());
        // A shorter block than the last one: nothing old stays behind it.
        std::fill(keyBuf_[c].begin() + n, keyBuf_[c].end(), 0.0f);
    }
}

int Bus::collectGarbage() {
    int n = 0;
    n += inserts_.collectGarbage();
    return n;
}

// ------------------------------------------------------------------ mixer

Mixer::Mixer(AudioEpoch& epoch) : epoch_(epoch), retired_(epoch) { publish(); }

Mixer::~Mixer() {
    delete live_.exchange(nullptr);
    retired_.freeAll();
}

void Mixer::prepare(double sampleRate, int maxBlock, int channels) {
    sampleRate_ = sampleRate;
    maxBlock_ = maxBlock;
    channels_ = channels;
    loudness_.prepare(sampleRate);
    spectrum_.prepare(sampleRate);
    pairs_.assign(static_cast<size_t>(kMaxOutputPairs) * 2, std::vector<float>(static_cast<size_t>(maxBlock), 0.0f));
    pairPtrs_.clear();
    for (auto& p : pairs_) pairPtrs_.push_back(p.data());
    for (auto& b : owned_) b->prepare(sampleRate, maxBlock, channels);
    prepared_ = true;
}

void Mixer::publish() {
    auto* list = new BusList;
    for (auto& b : owned_) list->buses.push_back(b.get());
    BusList* old = live_.exchange(list, std::memory_order_acq_rel);
    retired_.retire(old);
}

int Mixer::addBus(const std::string& id) {
    if (static_cast<int>(owned_.size()) >= kMaxBuses) return -1;
    auto b = std::make_unique<Bus>(nextKey_++, id);
    b->inserts().setEpoch(&epoch_);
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
    for (auto& b : owned_)
        if (b->key() == key) return b.get();
    return nullptr;
}

int Mixer::findBus(const std::string& id) const {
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

void Mixer::setModulation(StripMix& strip, std::unique_ptr<ModulationSet> set) {
    ModulationSet* old = strip.modulation.exchange(set.release(), std::memory_order_acq_rel);
    retired_.retire(old);
}

void Mixer::collectGarbage() {
    retired_.collect();
    for (auto& b : owned_) b->collectGarbage();
}

Bus* Mixer::findLive(const BusList& list, int key) const {
    for (Bus* b : list.buses)
        if (b->key() == key) return b;
    return nullptr;
}

// Applies hand-set parameter values (when they or the processors change)
// and automated parameter values to a strip's slots.
void Mixer::runSlots(StripMix& strip, Slot* first, std::span<Slot* const> rest, const AutomationSet* autos, double q0,
                     double q1) {
    (void)q1;
    // Slot numbers count the instrument (`first`) as 0 when there is one.
    const int offset = first ? 1 : 0;
    const int numSlots = offset + static_cast<int>(rest.size());
    auto slotAt = [&](int i) -> Slot* { return i < offset ? first : rest[static_cast<size_t>(i - offset)]; };
    const ParameterSet* params = strip.parameters.load(std::memory_order_acquire);
    bool changed = params != strip.lastParameters || rest.data() != strip.lastSlots;
    strip.lastSlots = rest.data();
    for (int s = 0; s < numSlots; ++s)
        if (slotAt(s)->noticeNewProcessor()) changed = true;
    if (changed && params) {
        for (const auto& v : params->values) {
            if (v.slot < 0 || v.slot >= numSlots) continue;
            if (Processor* p = slotAt(v.slot)->activeProcessor()) p->setParameter(v.param, v.value);
        }
    }
    strip.lastParameters = params;
    const ModulationSet* mods = strip.modulation.load(std::memory_order_acquire);
    const size_t numMod = mods ? std::min<size_t>(mods->params.size(), StripMix::kMaxModParams) : 0;
    // A parameter that is modulated is sent once, with its modulation, below.
    auto modulated = [&](int slot, int param) {
        for (size_t i = 0; i < numMod; ++i)
            if (mods->params[i].slot == slot && mods->params[i].param == param) return true;
        return false;
    };
    if (autos) {
        for (const auto& lane : autos->lanes) {
            if (lane.target != AutomationTarget::Param || lane.points.empty()) continue;
            if (lane.index < 0 || lane.index >= numSlots) continue;
            if (numMod > 0 && modulated(lane.index, lane.param)) continue;
            if (Processor* p = slotAt(lane.index)->activeProcessor()) p->setParameter(lane.param, lane.valueAt(q0));
        }
    }
    for (size_t i = 0; i < numMod; ++i) {
        const auto& mp = mods->params[i];
        if (mp.slot < 0 || mp.slot >= numSlots) continue;
        float base = mp.base;
        if (autos)
            for (const auto& lane : autos->lanes)
                if (lane.target == AutomationTarget::Param && lane.index == mp.slot && lane.param == mp.param && !lane.points.empty())
                    base = lane.valueAt(q0);
        const float lo = std::min(mp.min, mp.max), hi = std::max(mp.min, mp.max);
        const float v = std::clamp(base + strip.modParam[i] * (hi - lo), lo, hi);
        if (!changed && v == strip.modParamSent[i]) continue;
        strip.modParamSent[i] = v;
        if (Processor* p = slotAt(mp.slot)->activeProcessor()) p->setParameter(mp.param, v);
    }
}

void Mixer::runModulation(StripMix& strip, const Clock* clocks, int activeClocks, int clockIndex, int64_t start,
                          int numFrames, bool playing) {
    const ModulationSet* set = strip.modulation.load(std::memory_order_acquire);
    strip.modGain = strip.modPan = 0.0f;
    strip.modSend.fill(0.0f);
    const uint32_t ons = strip.noteOns.load(std::memory_order_relaxed), offs = strip.noteOffs.load(std::memory_order_relaxed);
    const uint32_t newOns = ons - strip.seenNoteOns, newOffs = offs - strip.seenNoteOffs;
    strip.seenNoteOns = ons;
    strip.seenNoteOffs = offs;
    if (set != strip.lastModulation) {
        // A new set: its parameters are sent afresh.
        strip.lastModulation = set;
        strip.modParamSent.fill(std::numeric_limits<float>::quiet_NaN());
    }
    if (!set || set->mods.empty() || clockIndex < 0 || clockIndex >= activeClocks) return;
    strip.modParam.fill(0.0f);
    const Clock& clk = clocks[clockIndex];
    ModTime t;
    t.seconds = static_cast<double>(numFrames) / std::max(1.0, clk.sampleRate());
    t.quarterPosition = clk.quarterAt(start);
    t.quarters = clk.quarterAt(start + numFrames) - t.quarterPosition;
    t.playing = playing;
    t.meter = clk.meterAt(t.quarterPosition);
    const size_t n = std::min<size_t>(set->mods.size(), kMaxStripMods);
    for (size_t i = 0; i < n; ++i) {
        const auto& m = set->mods[i];
        ModState& st = strip.modState[i];
        float out = 0.0f;
        if (m.type == ModType::Envelope) {
            // Notes of the block before (the track renders after this).
            // Ends first: a stop sends an end for every pitch before new notes start.
            for (uint32_t k = 0; k < std::min<uint32_t>(newOffs, 128u); ++k) st.noteOff();
            for (uint32_t k = 0; k < std::min<uint32_t>(newOns, 128u); ++k) st.noteOn();
        }
        if (m.type == ModType::Signal && !m.curve.empty() && m.curveClock >= 0 && m.curveClock < activeClocks) {
            // Follows a lane: the lane's value at its own clock's position.
            double q = clocks[m.curveClock].quarterAt(start);
            if (m.curveLoop > 0.0) q = std::fmod(std::max(0.0, q), m.curveLoop);
            const float span = m.curveMax - m.curveMin;
            ModValues v = m.values;
            v.value = span != 0.0f ? (automationValueAt(m.curve, q) - m.curveMin) / span : 0.0f;
            out = runModulator(m.type, v, st, t);
        } else {
            t.level = m.type == ModType::Follower && m.level ? m.level->load(std::memory_order_relaxed) : 0.0f;
            out = runModulator(m.type, m.values, st, t);
        }
        strip.modNow[i].store(out, std::memory_order_relaxed);
        if (!m.on) continue;
        const float scaled = out * std::clamp(m.depth, 0.0f, 1.0f);
        for (const auto& tg : m.targets) {
            const float add = scaled * tg.amount;
            switch (tg.target) {
                case AutomationTarget::Gain: strip.modGain += add; break;
                case AutomationTarget::Pan: strip.modPan += add; break;
                case AutomationTarget::Send:
                    if (tg.index >= 0 && tg.index < kMaxSends) strip.modSend[static_cast<size_t>(tg.index)] += add;
                    break;
                case AutomationTarget::Param:
                    if (tg.index >= 0 && tg.index < StripMix::kMaxModParams) strip.modParam[static_cast<size_t>(tg.index)] += add;
                    break;
                case AutomationTarget::Mute: break;
            }
        }
    }
}

namespace {
// The strip's level before its fader, for followers, when one listens.
void measureLevel(StripMix& m, float* const* audio, int numFrames) {
    if (m.level.use_count() <= 1) return;
    float peak = 0.0f;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < numFrames; ++i) peak = std::max(peak, std::abs(audio[c][i]));
    m.level->store(peak, std::memory_order_relaxed);
}
}  // namespace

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
    if (!list || numFrames <= 0 || pairPtrs_.empty()) return;
    MixTap* tap = tap_.load(std::memory_order_acquire);
    const int numBuses = std::min(static_cast<int>(list->buses.size()), kMaxBuses);
    std::array<int, kMaxBuses> inputLat{};  // when the latest input of a bus arrives
    std::array<int, kMaxBuses> slotLat{};
    std::array<int, kMaxBuses> parent{};    // index of the bus a bus feeds, or -1
    std::array<int, kMaxBuses> depth{};     // hops from a bus up to the last bus in its chain
    std::array<int, kMaxBuses> order{};     // deepest first: children before the groups they feed
    std::array<bool, kMaxOutputPairs> pairUsed{};

    auto indexOf = [&](int key) {
        if (key < 0) return -1;
        for (int i = 0; i < numBuses; ++i)
            if (list->buses[static_cast<size_t>(i)]->key() == key) return i;
        return -1;
    };
    auto pairOf = [&](const StripMix& m) {
        const int p = m.hwOut.load(std::memory_order_relaxed);
        return p >= 0 && p < kMaxOutputPairs ? p : -1;
    };

    for (int b = 0; b < numBuses; ++b) {
        Bus* bus = list->buses[static_cast<size_t>(b)];
        for (int c = 0; c < 2; ++c) std::fill_n(bus->input()[c], numFrames, 0.0f);
        int l = 0;
        for (Slot* s : bus->inserts().live()) l += s->latencySamples();
        slotLat[static_cast<size_t>(b)] = l;
        bus->mix.latency.store(l, std::memory_order_relaxed);
        parent[static_cast<size_t>(b)] = indexOf(bus->mix.output.load(std::memory_order_relaxed));
    }
    // Depth of each bus; a chain that never ends (a loop, which the Session
    // refuses) is cut so it feeds nothing.
    for (int b = 0; b < numBuses; ++b) {
        int d = 0, at = b;
        while (parent[static_cast<size_t>(at)] >= 0 && d <= numBuses) {
            at = parent[static_cast<size_t>(at)];
            ++d;
        }
        if (d > numBuses) {
            parent[static_cast<size_t>(b)] = -2;  // cut
            d = 0;
        }
        depth[static_cast<size_t>(b)] = d;
        order[static_cast<size_t>(b)] = b;
    }
    for (int i = 1; i < numBuses; ++i) {  // insertion sort, deepest first, stable
        const int v = order[static_cast<size_t>(i)];
        int j = i - 1;
        while (j >= 0 && depth[static_cast<size_t>(order[static_cast<size_t>(j)])] < depth[static_cast<size_t>(v)]) {
            order[static_cast<size_t>(j + 1)] = order[static_cast<size_t>(j)];
            --j;
        }
        order[static_cast<size_t>(j + 1)] = v;
    }

    // Path latencies: how late each strip's signal arrives where it goes.
    // Everything that reaches a hardware output is lined up to the latest.
    int outLatency = 0;
    bool anySolo = false;
    for (Track* t : tracks) {
        anySolo = anySolo || t->solo.load(std::memory_order_relaxed);
        int l = 0;
        if (!t->frozen.load(std::memory_order_relaxed)) {
            l = t->instrument().latencySamples();
            for (Slot* s : t->inserts().live()) l += s->latencySamples();
        }
        t->mix.latency.store(l, std::memory_order_relaxed);
        const int dest = indexOf(t->mix.output.load(std::memory_order_relaxed));
        if (dest >= 0) inputLat[static_cast<size_t>(dest)] = std::max(inputLat[static_cast<size_t>(dest)], l);
        else if (pairOf(t->mix) >= 0) outLatency = std::max(outLatency, l);
        for (const auto& s : t->mix.sends) {
            const int idx = indexOf(s.bus.load(std::memory_order_relaxed));
            if (idx >= 0) inputLat[static_cast<size_t>(idx)] = std::max(inputLat[static_cast<size_t>(idx)], l);
        }
    }
    for (int i = 0; i < numBuses; ++i) {
        const auto b = static_cast<size_t>(order[static_cast<size_t>(i)]);
        const int outLat = inputLat[b] + slotLat[b];
        if (parent[b] >= 0) inputLat[static_cast<size_t>(parent[b])] = std::max(inputLat[static_cast<size_t>(parent[b])], outLat);
        else if (parent[b] == -1 && pairOf(list->buses[b]->mix) >= 0) outLatency = std::max(outLatency, outLat);
    }
    latency_.store(outLatency, std::memory_order_relaxed);

    auto toPair = [&](int pair, float* const* audio) {
        pairUsed[static_cast<size_t>(pair)] = true;
        for (int c = 0; c < 2; ++c) {
            float* dst = pairPtrs_[static_cast<size_t>(pair * 2 + c)];
            for (int i = 0; i < numFrames; ++i) dst[i] += audio[c][i];
        }
    };
    for (auto* p : pairPtrs_) std::fill_n(p, numFrames, 0.0f);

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
        const float g1 = silent ? 0.0f
                                : automationValue(au, AutomationTarget::Gain, 0, q1, gain) * std::max(0.0f, 1.0f + m.modGain);
        const float p1 = std::clamp(automationValue(au, AutomationTarget::Pan, 0, q1, pan) + m.modPan, -1.0f, 1.0f);

        float* const* buf = t->buffer();
        float* pre[2] = {buf[0], channels_ > 1 ? buf[1] : buf[0]};
        measureLevel(m, pre, numFrames);
        float peak = 0.0f;
        if (tap) tap->strip(3, trackIndex, pre, 2, numFrames, m.latency.load(std::memory_order_relaxed));
        applyFader(m, pre, numFrames, g1, g1, p1, p1, &peak);
        t->peak.store(std::max(peak, t->peak.load(std::memory_order_relaxed) * 0.97f), std::memory_order_relaxed);
        const int lat = m.latency.load(std::memory_order_relaxed);
        if (tap) tap->strip(0, trackIndex, m.postPtrs.data(), 2, numFrames, lat);

        // Sends: before the direct path delays the post-fader signal.
        for (int s = 0; s < kMaxSends; ++s) {
            const SendState& send = m.sends[static_cast<size_t>(s)];
            const int idx = indexOf(send.bus.load(std::memory_order_relaxed));
            float& last = m.lastSend[static_cast<size_t>(s)];
            if (idx < 0) {
                last = 0.0f;
                continue;
            }
            const float target =
                silent ? 0.0f
                       : automationValue(au, AutomationTarget::Send, s, q1, send.level.load(std::memory_order_relaxed)) *
                             std::max(0.0f, 1.0f + m.modSend[static_cast<size_t>(s)]);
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

        const int dest = indexOf(m.output.load(std::memory_order_relaxed));
        if (dest >= 0) {
            m.direct.process(m.postPtrs.data(), 2, numFrames, inputLat[static_cast<size_t>(dest)] - lat);
            Bus* to = list->buses[static_cast<size_t>(dest)];
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < numFrames; ++i) to->input()[c][i] += m.postPtrs[static_cast<size_t>(c)][i];
        } else if (const int pair = pairOf(m); pair >= 0) {
            m.direct.process(m.postPtrs.data(), 2, numFrames, outLatency - lat);
            toPair(pair, m.postPtrs.data());
        }
    }

    // Buses, children before the groups they feed.
    for (int i = 0; i < numBuses; ++i) {
        const int b = order[static_cast<size_t>(i)];
        Bus* bus = list->buses[static_cast<size_t>(b)];
        StripMix& m = bus->mix;
        const int ci = std::clamp(bus->clockIndex.load(std::memory_order_relaxed), 0, std::max(0, activeClocks - 1));
        const Clock& clk = clocks[ci];
        const double q0 = clk.quarterAt(start);
        const double q1 = clk.quarterAt(start + numFrames);
        const AutomationSet* au = m.automationOn.load(std::memory_order_relaxed)
                                      ? m.automation.load(std::memory_order_acquire)
                                      : nullptr;
        const auto inserts = bus->inserts().live();
        runModulation(m, clocks, activeClocks, ci, start, numFrames, playing);
        runSlots(m, nullptr, inserts, au, q0, q1);
        const TimeInfo time = TimeInfo::fromClock(clk, start, playing);
        for (Slot* s : inserts) s->process(bus->input(), 2, numFrames, {}, time);
        bus->keepKey(numFrames);
        const bool silent = bus->muted.load(std::memory_order_relaxed) ||
                            automationValue(au, AutomationTarget::Mute, 0, q1, 0.0f) > 0.5f;
        const float g1 = silent ? 0.0f
                                : automationValue(au, AutomationTarget::Gain, 0, q1, bus->gain.load(std::memory_order_relaxed)) *
                                      std::max(0.0f, 1.0f + m.modGain);
        const float p1 =
            std::clamp(automationValue(au, AutomationTarget::Pan, 0, q1, bus->pan.load(std::memory_order_relaxed)) + m.modPan, -1.0f, 1.0f);
        measureLevel(m, bus->input(), numFrames);
        float peak = 0.0f;
        applyFader(m, bus->input(), numFrames, g1, g1, p1, p1, &peak);
        bus->peak.store(std::max(peak, bus->peak.load(std::memory_order_relaxed) * 0.97f), std::memory_order_relaxed);
        bus->loudness.process(m.postPtrs[0], m.postPtrs[1], numFrames);
        bus->spectrum.process(m.postPtrs[0], m.postPtrs[1], numFrames);
        const int outLat = inputLat[static_cast<size_t>(b)] + slotLat[static_cast<size_t>(b)];
        if (tap) tap->strip(1, bus->key(), m.postPtrs.data(), 2, numFrames, outLat);
        const int p = parent[static_cast<size_t>(b)];
        if (p >= 0) {
            m.direct.process(m.postPtrs.data(), 2, numFrames, inputLat[static_cast<size_t>(p)] - outLat);
            Bus* to = list->buses[static_cast<size_t>(p)];
            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < numFrames; ++k) to->input()[c][k] += m.postPtrs[static_cast<size_t>(c)][k];
        } else if (const int pair = pairOf(m); p == -1 && pair >= 0) {
            m.direct.process(m.postPtrs.data(), 2, numFrames, outLatency - outLat);
            toPair(pair, m.postPtrs.data());
        }
    }

    // Output pairs.
    const int mixPair = mixPair_.load(std::memory_order_relaxed);
    float* const* mp = pairPtrs_.data() + mixPair * 2;
    loudness_.process(mp[0], mp[1], numFrames);
    spectrum_.process(mp[0], mp[1], numFrames);
    for (int pair = 0; pair < kMaxOutputPairs; ++pair) {
        if (!pairUsed[static_cast<size_t>(pair)] && pair != mixPair) continue;
        float* const* pp = pairPtrs_.data() + pair * 2;
        if (tap) tap->strip(2, pair, pp, 2, numFrames, outLatency);
        if (!pairUsed[static_cast<size_t>(pair)]) continue;
        if (numChannels == 1) {
            if (pair == 0)
                for (int i = 0; i < numFrames; ++i) out[0][i] += 0.5f * (pp[0][i] + pp[1][i]);
            continue;
        }
        for (int c = 0; c < 2; ++c) {
            const int ch = pair * 2 + c;
            if (ch >= numChannels) break;
            for (int i = 0; i < numFrames; ++i) out[ch][i] += pp[c][i];
        }
    }
}

void Mixer::beforeRender(std::span<Track* const> tracks, const Clock* clocks, int activeClocks, int64_t start,
                         int numFrames, bool playing) {
    for (Track* t : tracks) {
        const int ci = t->clockIndex();
        if (ci < 0 || ci >= activeClocks) continue;
        StripMix& m = t->mix;
        runModulation(m, clocks, activeClocks, ci, start, numFrames, playing);
        const AutomationSet* au = m.automationOn.load(std::memory_order_relaxed)
                                      ? m.automation.load(std::memory_order_acquire)
                                      : nullptr;
        const Clock& clk = clocks[ci];
        runSlots(m, &t->instrument(), t->inserts().live(), au, clk.quarterAt(start), clk.quarterAt(start + numFrames));
    }
}

}  // namespace signalbox
