// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/MidiEffects.h"
#include "signalbox/Scales.h"

#include <algorithm>
#include <climits>
#include <cmath>

namespace signalbox {
namespace {

constexpr size_t kMidiCapacity = 1024;

int toChoice(float value, int count) {
    const int v = static_cast<int>(std::lround(value));
    return std::clamp(v, 0, count - 1);
}

ParameterInfo choiceParam(const char* id, const char* name, std::vector<std::string> choices, int defaultIndex) {
    ParameterInfo p;
    p.id = id;
    p.name = name;
    p.min = 0.0f;
    p.max = static_cast<float>(choices.size() - 1);
    p.defaultValue = static_cast<float>(defaultIndex);
    p.choices = std::move(choices);
    return p;
}

// Sample offset in the block where quarter `q` falls (the first sample at
// or after it), given the block's start quarter and quarters per sample.
int offsetOf(double q, double q0, double perSample) {
    if (q <= q0) return 0;
    const double s = std::ceil((q - q0) / perSample - 1e-6);
    return s > 1e9 ? INT_MAX : static_cast<int>(s);
}

void sortByOffset(std::vector<MidiEvent>& v) {
    std::stable_sort(v.begin(), v.end(), [](const MidiEvent& a, const MidiEvent& b) { return a.offset < b.offset; });
}

}  // namespace

// ------------------------------------------------------------------ chain

MidiChain::MidiChain() {
    scratch_.reserve(kMidiCapacity);
    publish();
}

MidiChain::~MidiChain() {
    delete live_.exchange(nullptr);
    retired_.freeAll();
    for (Entry* e : entries_) delete e;
}

void MidiChain::prepare(double sampleRate, int maxBlockSize) {
    sampleRate_ = sampleRate;
    maxBlock_ = maxBlockSize;
    scratch_.reserve(kMidiCapacity);
    for (Entry* e : entries_)
        if (e->processor) e->processor->prepare(sampleRate, maxBlockSize);
}

void MidiChain::publish() {
    auto* v = new View;
    v->entries = entries_;
    v->version = ++version_;
    retired_.retire(live_.exchange(v, std::memory_order_acq_rel));
}

void MidiChain::insert(int index, std::unique_ptr<Processor> p) {
    index = std::clamp(index, 0, size());
    auto* e = new Entry;
    if (p) p->prepare(sampleRate_, maxBlock_);
    e->processor = std::move(p);
    entries_.insert(entries_.begin() + index, e);
    publish();
}

void MidiChain::replace(int index, std::unique_ptr<Processor> p) {
    if (index < 0 || index >= size()) return;
    auto* e = new Entry;
    if (p) p->prepare(sampleRate_, maxBlock_);
    e->processor = std::move(p);
    Entry* old = entries_[static_cast<size_t>(index)];
    e->bypass.store(old->bypass.load());
    e->heardBypass = e->bypass.load();
    entries_[static_cast<size_t>(index)] = e;
    publish();
    retired_.retire(old);
}

void MidiChain::remove(int index) {
    if (index < 0 || index >= size()) return;
    Entry* old = entries_[static_cast<size_t>(index)];
    entries_.erase(entries_.begin() + index);
    publish();
    retired_.retire(old);
}

void MidiChain::move(int from, int to) {
    if (from < 0 || from >= size()) return;
    to = std::clamp(to, 0, size() - 1);
    if (from == to) return;
    Entry* e = entries_[static_cast<size_t>(from)];
    entries_.erase(entries_.begin() + from);
    entries_.insert(entries_.begin() + to, e);
    publish();
}

void MidiChain::clear() {
    if (entries_.empty()) return;
    auto old = entries_;
    entries_.clear();
    publish();
    for (Entry* e : old) retired_.retire(e);
}

void MidiChain::setBypass(int index, bool bypass) {
    if (index >= 0 && index < size()) entries_[static_cast<size_t>(index)]->bypass.store(bypass);
}

bool MidiChain::bypassed(int index) const {
    return index >= 0 && index < size() && entries_[static_cast<size_t>(index)]->bypass.load();
}

Processor* MidiChain::processor(int index) const {
    return index >= 0 && index < size() ? entries_[static_cast<size_t>(index)]->processor.get() : nullptr;
}

bool MidiChain::setParameter(int index, int param, float value) {
    Processor* p = processor(index);
    return p && params_.push({p, param, value});
}

int MidiChain::collectGarbage() { return retired_.collect(); }

void MidiChain::process(std::vector<MidiEvent>& midi, int numFrames, const TimeInfo& time, bool stopNotes) {
    epoch_.enter();
    const View* view = live_.load(std::memory_order_acquire);
    while (auto next = params_.pop()) {
        const ParamChange& change = *next;
        // Only for an effect still in the chain (it may have just left).
        for (Entry* e : view->entries)
            if (e->processor.get() == change.processor) {
                change.processor->setParameter(change.index, change.value);
                break;
            }
    }
    bool panic = false;
    if (view->version != heardVersion_) {
        // The chain changed: an effect that left may have notes sounding.
        panic = heardVersion_ != 0 || !view->entries.empty();
        heardVersion_ = view->version;
    }
    bool ran = false;
    for (Entry* e : view->entries) {
        const bool bypass = e->bypass.load(std::memory_order_relaxed);
        if (bypass != e->heardBypass) {
            e->heardBypass = bypass;
            panic = true;
        }
        Processor* p = e->processor.get();
        if (bypass || !p || !p->isMidiEffect()) continue;
        ran = true;
        scratch_.clear();
        MidiSink sink(scratch_);
        p->processMidi(midi, sink, numFrames, time);
        sortByOffset(scratch_);
        // Offsets outside the block would play at the wrong time: keep them in.
        for (auto& ev : scratch_) ev.offset = std::clamp(ev.offset, 0, std::max(0, numFrames - 1));
        midi.swap(scratch_);
    }
    if (panic || (stopNotes && ran)) {
        // Note-offs for everything, ahead of whatever the effects play now.
        scratch_.clear();
        for (int note = 0; note < 128 && scratch_.size() < scratch_.capacity(); ++note)
            scratch_.push_back({0, 0x80, static_cast<uint8_t>(note), 0});
        for (const auto& ev : midi) {
            if (scratch_.size() >= scratch_.capacity()) break;
            scratch_.push_back(ev);
        }
        midi.swap(scratch_);
    }
    epoch_.leave();
}

// ------------------------------------------------------------------ catalogue

const std::vector<BuiltinMidiEffectInfo>& builtinMidiEffects() {
    static const std::vector<BuiltinMidiEffectInfo> list = {
        {"arpeggiator", "Arpeggiator", "Plays held notes one at a time in a pattern, synced to the track's clock."},
        {"chord", "Chord", "Turns each note into a chord."},
        {"scale", "Scale", "Moves every note to the nearest note of a scale."},
        {"note-length", "Note length", "Gives every note the same length, synced to the track's clock."},
    };
    return list;
}

std::unique_ptr<Processor> makeBuiltinMidiEffect(const std::string& name) {
    if (name == "arpeggiator" || name == "arp") return std::make_unique<Arpeggiator>();
    if (name == "chord") return std::make_unique<ChordEffect>();
    if (name == "scale") return std::make_unique<ScaleEffect>();
    if (name == "note-length") return std::make_unique<NoteLengthEffect>();
    return nullptr;
}

void EffectBeat::begin(const TimeInfo& t, double& q0, double& perSample) const {
    const double bpm = t.bpm > 1e-6 ? t.bpm : 120.0;
    perSample = bpm / 60.0 / (t.sampleRate > 0 ? t.sampleRate : 48000.0);
    q0 = t.playing ? t.quarterPosition : freeQuarter;
}

// ------------------------------------------------------------------ arpeggiator

double Arpeggiator::rateQuarters(int rateIndex) {
    // New rates go at the end: the parameter is the index.
    static constexpr double rates[] = {1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 2.0, 0.75, 0.375, 1.0 / 12.0};
    return rates[std::clamp(rateIndex, 0, kNumRates - 1)];
}

std::vector<ParameterInfo> Arpeggiator::parameters() const {
    std::vector<ParameterInfo> ps;
    ps.push_back(choiceParam("pattern", "Pattern", {"Up", "Down", "Up and down", "Random", "As played", "Converge", "Diverge", "Thumb", "Chord"}, Up));
    ps.push_back(choiceParam("rate", "Rate", {"1/4", "1/8", "1/8 triplet", "1/16", "1/16 triplet", "1/32", "1/2", "1/8 dotted", "1/16 dotted", "1/32 triplet"}, 3));
    ParameterInfo oct;
    oct.id = "octaves";
    oct.name = "Octaves";
    oct.min = 1.0f;
    oct.max = 4.0f;
    oct.defaultValue = 1.0f;
    ps.push_back(oct);
    ParameterInfo gate;
    gate.id = "gate";
    gate.name = "Gate";
    gate.min = 0.05f;
    gate.max = 1.0f;
    gate.defaultValue = 0.5f;
    ps.push_back(gate);
    ps.push_back(choiceParam("latch", "Latch", {"Off", "On"}, 0));
    ParameterInfo swing;
    swing.id = "swing";
    swing.name = "Swing";
    swing.min = 0.0f;
    swing.max = 0.75f;
    swing.defaultValue = 0.0f;
    ps.push_back(swing);
    return ps;
}

void Arpeggiator::setParameter(int index, float value) {
    switch (index) {
        case 0: pattern_ = toChoice(value, kNumPatterns); break;
        case 1: {
            const int r = toChoice(value, kNumRates);
            if (r != rate_) gridValid_ = false;
            rate_ = r;
            break;
        }
        case 2: octaves_ = std::clamp(static_cast<int>(std::lround(value)), 1, 4); break;
        case 3: gate_ = std::clamp(value, 0.05f, 1.0f); break;
        case 4: {
            const bool latch = value >= 0.5f;
            if (latch_ && !latch) {
                // Letting go of the latch: play only what is still held.
                play_ = down_;
                playCount_ = downCount_;
            }
            latch_ = latch;
            break;
        }
        case 5: swing_ = std::clamp(value, 0.0f, 0.75f); break;
        default: break;
    }
}

void Arpeggiator::reset() {
    downCount_ = playCount_ = 0;
    sounding_ = -1;
    alsoCount_ = 0;
    gridValid_ = false;
    step_ = 0;
    lastIndex_ = -1;
}

void Arpeggiator::add(HeldList& list, int& count, const Held& h) {
    erase(list, count, h.pitch, h.channel);
    if (count < kMaxHeld) list[static_cast<size_t>(count++)] = h;
}

void Arpeggiator::erase(HeldList& list, int& count, uint8_t pitch, uint8_t channel) {
    for (int i = 0; i < count; ++i)
        if (list[static_cast<size_t>(i)].pitch == pitch && list[static_cast<size_t>(i)].channel == channel) {
            for (int j = i + 1; j < count; ++j) list[static_cast<size_t>(j - 1)] = list[static_cast<size_t>(j)];
            --count;
            return;
        }
}

void Arpeggiator::noteOn(const MidiEvent& e) {
    const Held h{e.data1, e.data2, static_cast<uint8_t>(e.status & 0x0F)};
    const bool wasEmpty = playCount_ == 0;
    if (latch_ && downCount_ == 0) playCount_ = 0;  // a new chord replaces the latched one
    add(down_, downCount_, h);
    add(play_, playCount_, h);
    if (wasEmpty || (latch_ && downCount_ == 1)) {
        step_ = 0;
        lastIndex_ = -1;
        freshPress_ = true;
    }
}

void Arpeggiator::noteOff(const MidiEvent& e) {
    const auto ch = static_cast<uint8_t>(e.status & 0x0F);
    erase(down_, downCount_, e.data1, ch);
    if (!latch_) erase(play_, playCount_, e.data1, ch);
}

void Arpeggiator::endSounding(MidiSink& out, int offset) {
    if (sounding_ < 0) return;
    out.push(offset, static_cast<uint8_t>(0x80 | soundingChannel_), static_cast<uint8_t>(sounding_), 0);
    for (int i = 0; i < alsoCount_; ++i)
        out.push(offset, static_cast<uint8_t>(0x80 | also_[static_cast<size_t>(i)].channel), also_[static_cast<size_t>(i)].pitch, 0);
    sounding_ = -1;
    alsoCount_ = 0;
}

void Arpeggiator::fireStep(MidiSink& out, int offset, double quarter, double stepQ) {
    if (playCount_ == 0) return;
    // The notes the pattern walks: the held keys, sorted or in the order
    // played, repeated up the octaves.
    std::array<Held, kMaxHeld> base{};
    for (int i = 0; i < playCount_; ++i) base[static_cast<size_t>(i)] = play_[static_cast<size_t>(i)];
    if (pattern_ != AsPlayed)
        std::sort(base.begin(), base.begin() + playCount_, [](const Held& a, const Held& b) { return a.pitch < b.pitch; });
    std::array<Held, kMaxHeld * 4> seq{};
    int n = 0;
    for (int o = 0; o < octaves_; ++o)
        for (int i = 0; i < playCount_; ++i) {
            Held h = base[static_cast<size_t>(i)];
            const int p = h.pitch + 12 * o;
            if (p > 127) continue;
            h.pitch = static_cast<uint8_t>(p);
            seq[static_cast<size_t>(n++)] = h;
        }
    if (n == 0) return;
    if (pattern_ == Chord) {
        // Every held note at once, in the octave this step has come to.
        const int octave = step_ % octaves_;
        ++step_;
        endSounding(out, offset);
        for (int i = 0; i < playCount_; ++i) {
            Held h = base[static_cast<size_t>(i)];
            const int p = h.pitch + 12 * octave;
            if (p > 127) continue;
            h.pitch = static_cast<uint8_t>(p);
            out.push(offset, static_cast<uint8_t>(0x90 | h.channel), h.pitch, std::max<uint8_t>(1, h.velocity));
            if (sounding_ < 0) {
                sounding_ = h.pitch;
                soundingChannel_ = h.channel;
            } else {
                also_[static_cast<size_t>(alsoCount_++)] = h;
            }
        }
        soundingOffQ_ = quarter + std::max(0.02, static_cast<double>(gate_)) * stepQ;
        return;
    }
    int index = 0;
    switch (pattern_) {
        case Down: index = n - 1 - step_ % n; break;
        case UpDown: {
            const int period = n > 1 ? 2 * n - 2 : 1;
            const int k = step_ % period;
            index = k < n ? k : period - k;
            break;
        }
        case Random:
            random_ ^= random_ << 13;
            random_ ^= random_ >> 17;
            random_ ^= random_ << 5;
            index = static_cast<int>(random_ % static_cast<uint32_t>(n));
            if (n > 1 && index == lastIndex_) index = (index + 1) % n;
            break;
        case Converge:
        case Diverge: {
            // From the outside in: lowest, highest, next lowest, next highest. Diverge is that backwards.
            const int k = pattern_ == Converge ? step_ % n : n - 1 - step_ % n;
            index = k % 2 == 0 ? k / 2 : n - 1 - k / 2;
            break;
        }
        case Thumb: {
            // The lowest note between each of the others: 0 1 0 2 0 3.
            const int period = n > 1 ? 2 * (n - 1) : 1;
            const int k = step_ % period;
            index = k % 2 == 0 ? 0 : 1 + k / 2;
            break;
        }
        default: index = step_ % n; break;
    }
    lastIndex_ = index;
    ++step_;
    const Held& h = seq[static_cast<size_t>(index)];
    endSounding(out, offset);
    out.push(offset, static_cast<uint8_t>(0x90 | h.channel), h.pitch, std::max<uint8_t>(1, h.velocity));
    sounding_ = h.pitch;
    soundingChannel_ = h.channel;
    soundingOffQ_ = quarter + std::max(0.02, static_cast<double>(gate_)) * stepQ;
}

double Arpeggiator::due(double q, double stepQ, bool playing) const {
    if (swing_ <= 0.0f) return q;
    // With the transport running the late steps are the off-beats of the clock's grid; stopped, every
    // second note from the key press.
    const bool late = playing ? (std::llround(q / stepQ) & 1) != 0 : (step_ & 1) != 0;
    return late ? q + static_cast<double>(swing_) * 0.5 * stepQ : q;
}

void Arpeggiator::processMidi(std::span<const MidiEvent> in, MidiSink& out, int numFrames, const TimeInfo& time) {
    double q0 = 0.0, perSample = 0.0;
    beat_.begin(time, q0, perSample);
    const double stepQ = rateQuarters(rate_);
    const double q1 = q0 + perSample * numFrames;
    // Keep the grid on the clock: after a locate, a loop jump or a rate
    // change, the next step is the next grid line.
    if (!gridValid_ || due(nextStepQ_, stepQ, time.playing) < q0 - 1e-9 || nextStepQ_ > q0 + stepQ + 1e-9) {
        nextStepQ_ = std::ceil(q0 / stepQ - 1e-9) * stepQ;
        gridValid_ = true;
    }
    if (sounding_ >= 0 && (soundingOffQ_ < q0 - 2.0 * stepQ || soundingOffQ_ > q1 + 2.0 * stepQ))
        soundingOffQ_ = q0;  // time jumped: end it now

    size_t ei = 0;
    for (;;) {
        const int tOff = sounding_ >= 0 ? offsetOf(soundingOffQ_, q0, perSample) : INT_MAX;
        const int tStep = playCount_ > 0 ? offsetOf(due(nextStepQ_, stepQ, time.playing), q0, perSample) : INT_MAX;
        const int tEv = ei < in.size() ? std::clamp(in[ei].offset, 0, numFrames - 1) : INT_MAX;
        const int t = std::min({tOff, tStep, tEv});
        if (t >= numFrames) break;
        if (tOff == t) {  // a note's gate ends before anything else at the same moment
            endSounding(out, t);
            continue;
        }
        if (tEv == t) {
            const MidiEvent& e = in[ei++];
            if (e.isNoteOn()) {
                noteOn(e);
                if (freshPress_) {
                    freshPress_ = false;
                    if (!time.playing) {
                        // Stopped: start the pattern on the key, not on the grid.
                        nextStepQ_ = q0 + perSample * t;
                    }
                }
            } else if (e.isNoteOff()) {
                noteOff(e);
            } else {
                out.push(e);  // controllers, pitch bend and the rest pass through
            }
            continue;
        }
        fireStep(out, t, q0 + perSample * t, stepQ);
        nextStepQ_ += stepQ;
    }
    if (playCount_ == 0) gridValid_ = false;
    beat_.end(q0, perSample, numFrames);
}

// ------------------------------------------------------------------ chord

namespace {
struct ChordShape {
    const char* name;
    std::array<int8_t, 4> intervals;  // added above the played note; 0 ends the list
};
constexpr ChordShape kChordShapes[] = {
    {"Octave", {12, 0, 0, 0}},     {"Fifth", {7, 0, 0, 0}},       {"Major", {4, 7, 0, 0}},
    {"Minor", {3, 7, 0, 0}},       {"Sus2", {2, 7, 0, 0}},        {"Sus4", {5, 7, 0, 0}},
    {"Major 7", {4, 7, 11, 0}},    {"Minor 7", {3, 7, 10, 0}},    {"Dominant 7", {4, 7, 10, 0}},
    {"Diminished", {3, 6, 0, 0}},  {"Augmented", {4, 8, 0, 0}},   {"Fifth and octave", {7, 12, 0, 0}},
};
constexpr int kNumFixedShapes = static_cast<int>(sizeof(kChordShapes) / sizeof(kChordShapes[0]));
// After the fixed shapes: chords built from the clock's key, every other note of its scale.
constexpr int kTriadInKey = kNumFixedShapes, kSeventhInKey = kNumFixedShapes + 1, kNumChordShapes = kNumFixedShapes + 2;

size_t key(uint8_t status, uint8_t pitch) { return static_cast<size_t>((status & 0x0F) * 128 + (pitch & 0x7F)); }
}  // namespace

std::vector<ParameterInfo> ChordEffect::parameters() const {
    std::vector<std::string> names;
    for (const auto& s : kChordShapes) names.emplace_back(s.name);
    names.emplace_back("Triad in the key");
    names.emplace_back("Seventh in the key");
    return {choiceParam("shape", "Shape", std::move(names), 2),
            choiceParam("inversion", "Inversion", {"Root position", "First", "Second", "Third"}, 0)};
}

void ChordEffect::setParameter(int index, float value) {
    if (index == 0) shape_ = toChoice(value, kNumChordShapes);
    if (index == 1) inversion_ = toChoice(value, 4);
}

void ChordEffect::reset() {
    sent_.fill(Sent{});
    sounding_.fill(0);
}

void ChordEffect::processMidi(std::span<const MidiEvent> in, MidiSink& out, int, const TimeInfo& time) {
    for (const auto& e : in) {
        const bool on = e.isNoteOn();
        const bool off = e.isNoteOff();
        if (!on && !off) {
            out.push(e);
            continue;
        }
        const uint8_t chBits = e.status & 0x0F;
        Sent& sent = sent_[key(e.status, e.data1)];
        if (on) {
            // A key struck again before it came up: end what it became first, so nothing is left hanging.
            if (sent.count > 0)
                for (int i = 0; i < sent.count; ++i) {
                    const int p = e.data1 + sent.offsets[static_cast<size_t>(i)];
                    if (p < 0 || p > 127) continue;
                    uint8_t& count = sounding_[key(e.status, static_cast<uint8_t>(p))];
                    if (count > 0 && --count == 0) out.push(e.offset, static_cast<uint8_t>(0x80 | chBits), static_cast<uint8_t>(p), 0);
                }
            sent = Sent{};
            sent.count = 1;  // the played note itself, offset 0
            auto add = [&](int offset) {
                if (sent.count < 5) sent.offsets[sent.count++] = static_cast<int8_t>(offset);
            };
            if (shape_ < kNumFixedShapes) {
                for (int i = 0; i < 4 && kChordShapes[shape_].intervals[static_cast<size_t>(i)] != 0; ++i)
                    add(kChordShapes[shape_].intervals[static_cast<size_t>(i)]);
            } else {
                // Every other note of the key's scale above the played one. Without a key: C major.
                int root = 0;
                uint16_t mask = 0;
                if (!time.keyAtOffset(e.offset, root, mask)) {
                    root = 0;
                    mask = 0b101010110101;
                }
                const int wanted = shape_ == kSeventhInKey ? 3 : 2;
                int steps = 0;
                for (int up = 1; up <= 24 && sent.count - 1 < wanted; ++up) {
                    const int degree = (((e.data1 + up - root) % 12) + 12) % 12;
                    if (!(mask & (1u << degree))) continue;
                    if (++steps % 2 == 0) add(up);
                }
            }
            // An inversion lifts the lowest notes an octave, one for each step.
            for (int k = 0; k < std::min(inversion_, sent.count - 1); ++k) sent.offsets[static_cast<size_t>(k)] += 12;
        } else if (sent.count == 0) {  // not one of ours: pass it on
            out.push(e);
            continue;
        }
        for (int i = 0; i < sent.count; ++i) {
            const int p = e.data1 + sent.offsets[static_cast<size_t>(i)];
            if (p < 0 || p > 127) continue;
            uint8_t& count = sounding_[key(e.status, static_cast<uint8_t>(p))];
            if (on) {
                if (count < 255) ++count;
                out.push(e.offset, static_cast<uint8_t>(0x90 | chBits), static_cast<uint8_t>(p), e.data2);
            } else if (count > 0 && --count == 0) {
                out.push(e.offset, static_cast<uint8_t>(0x80 | chBits), static_cast<uint8_t>(p), e.data2);
            }
        }
        if (off) sent = Sent{};
    }
}

// ------------------------------------------------------------------ scale

constexpr int kNumScales = static_cast<int>(kScales.size());

std::vector<ParameterInfo> ScaleEffect::parameters() const {
    std::vector<std::string> names;
    for (const auto& s : kScales) names.emplace_back(s.name);
    return {choiceParam("root", "Root", {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}, 0),
            choiceParam("scale", "Scale", std::move(names), 0),
            choiceParam("key", "Key", {"Own", "Clock", "Chord"}, 0),
            choiceParam("outside", "Notes outside", {"Move to the nearest", "Leave out"}, 0)};
}

void ScaleEffect::setParameter(int index, float value) {
    if (index == 0) root_ = toChoice(value, 12);
    if (index == 1) scale_ = toChoice(value, kNumScales);
    if (index == 2) follow_ = toChoice(value, 3);
    if (index == 3) leaveOut_ = toChoice(value, 2) == 1;
}

void ScaleEffect::reset() {
    mapped_.fill(0);
    sounding_.fill(0);
}

int ScaleEffect::quantize(int pitch) const {
    return toScale(pitch, root_, kScales[static_cast<size_t>(scale_)].mask);
}

void ScaleEffect::processMidi(std::span<const MidiEvent> in, MidiSink& out, int, const TimeInfo& time) {
    // Following the clock: the chord playing at the note (Chord), else the
    // clock's key, else this effect's own root and scale.
    const int ownRoot = root_;
    const uint16_t ownMask = kScales[static_cast<size_t>(scale_)].mask;
    for (const auto& e : in) {
        const uint8_t type = e.status & 0xF0;
        if (e.isNoteOn()) {
            int root = ownRoot;
            uint16_t mask = ownMask;
            if (follow_ >= 1) time.keyAtOffset(e.offset, root, mask);
            if (follow_ == 2) time.chordAtOffset(e.offset, root, mask);
            const int q = toScale(e.data1, root, mask);
            if (leaveOut_ && q != e.data1) {
                // Not a note of the scale: it does not play, and its note-off goes with it.
                mapped_[key(e.status, e.data1)] = kLeftOut;
                continue;
            }
            mapped_[key(e.status, e.data1)] = static_cast<uint8_t>(q + 1);
            uint8_t& count = sounding_[key(e.status, static_cast<uint8_t>(q))];
            if (count < 255) ++count;
            out.push(e.offset, e.status, static_cast<uint8_t>(q), e.data2);
        } else if (e.isNoteOff()) {
            const uint8_t m = mapped_[key(e.status, e.data1)];
            if (m == 0) {
                out.push(e);
                continue;
            }
            mapped_[key(e.status, e.data1)] = 0;
            if (m == kLeftOut) continue;
            const auto q = static_cast<uint8_t>(m - 1);
            uint8_t& count = sounding_[key(e.status, q)];
            if (count > 0 && --count == 0) out.push(e.offset, e.status, q, e.data2);
        } else if (type == 0xA0) {
            const uint8_t m = mapped_[key(e.status, e.data1)];
            out.push(e.offset, e.status, m ? static_cast<uint8_t>(m - 1) : e.data1, e.data2);
        } else {
            out.push(e);
        }
    }
}

// ------------------------------------------------------------------ note length

std::vector<ParameterInfo> NoteLengthEffect::parameters() const {
    return {choiceParam("length", "Length", {"1/32", "1/16", "1/8", "1/4", "1/2", "1 bar (4 quarters)", "1/16 triplet", "1/8 triplet", "1/8 dotted", "1/4 dotted", "2 bars (8 quarters)"}, 2)};
}

void NoteLengthEffect::setParameter(int index, float value) {
    if (index == 0) length_ = toChoice(value, 11);
}

void NoteLengthEffect::flush(MidiSink& out, int upTo, double q0, double perSample, int numFrames) {
    // Ends every pending note due at or before offset `upTo`, earliest first.
    for (;;) {
        int best = -1;
        int bestT = INT_MAX;
        for (int i = 0; i < count_; ++i) {
            const int t = offsetOf(pending_[static_cast<size_t>(i)].offQ, q0, perSample);
            if (t <= upTo && t < bestT) {
                bestT = t;
                best = i;
            }
        }
        if (best < 0) return;
        const Pending p = pending_[static_cast<size_t>(best)];
        out.push(std::min(bestT, numFrames - 1), static_cast<uint8_t>(0x80 | p.channel), p.pitch, 0);
        pending_[static_cast<size_t>(best)] = pending_[static_cast<size_t>(--count_)];
    }
}

void NoteLengthEffect::processMidi(std::span<const MidiEvent> in, MidiSink& out, int numFrames, const TimeInfo& time) {
    // New lengths go at the end: the parameter is the index.
    static constexpr double lengths[] = {0.125, 0.25, 0.5, 1.0, 2.0, 4.0, 1.0 / 6.0, 1.0 / 3.0, 0.75, 1.5, 8.0};
    double q0 = 0.0, perSample = 0.0;
    beat_.begin(time, q0, perSample);
    const double q1 = q0 + perSample * numFrames;
    // After a jump in time (locate, loop, start or stop) end what is pending now.
    for (int i = 0; i < count_; ++i) {
        auto& p = pending_[static_cast<size_t>(i)];
        if (p.offQ < q0 - 8.0 || p.offQ > q1 + 8.0) p.offQ = q0;
    }
    for (const auto& e : in) {
        flush(out, e.offset, q0, perSample, numFrames);
        if (e.isNoteOn()) {
            const auto ch = static_cast<uint8_t>(e.status & 0x0F);
            for (int i = 0; i < count_; ++i)
                if (pending_[static_cast<size_t>(i)].pitch == e.data1 && pending_[static_cast<size_t>(i)].channel == ch) {
                    out.push(e.offset, static_cast<uint8_t>(0x80 | ch), e.data1, 0);  // retrigger: end the old one
                    pending_[static_cast<size_t>(i)] = pending_[static_cast<size_t>(--count_)];
                    break;
                }
            if (count_ >= kMaxPending) continue;
            out.push(e);
            pending_[static_cast<size_t>(count_++)] = {e.data1, ch, q0 + perSample * e.offset + lengths[length_]};
        } else if (e.isNoteOff()) {
            // Ours end on time; a note-off for something we never started passes.
            const auto ch = static_cast<uint8_t>(e.status & 0x0F);
            bool ours = false;
            for (int i = 0; i < count_; ++i)
                ours = ours || (pending_[static_cast<size_t>(i)].pitch == e.data1 && pending_[static_cast<size_t>(i)].channel == ch);
            if (!ours) out.push(e);
        } else {
            out.push(e);
        }
    }
    flush(out, numFrames - 1, q0, perSample, numFrames);
    beat_.end(q0, perSample, numFrames);
}

}  // namespace signalbox
