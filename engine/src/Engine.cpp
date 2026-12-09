// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "mainspring/Engine.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

#include "mainspring/Instruments.h"

namespace mainspring {

namespace {
constexpr int kMaxClocks = 64;
constexpr double kQuarterEpsilon = 1e-9;
}  // namespace

// ------------------------------------------------------------------ Pattern

Pattern Pattern::metronome(const Meter& meter) {
    Pattern p;
    p.lengthQuarters = meter.quartersPerBar();
    p.followsMeter = true;
    return p;
}

// ------------------------------------------------------------------ Track

Track::Track(std::string id, int clockIndex, Pattern pattern)
    : id_(std::move(id)), clockIndex_(clockIndex), pattern_(std::move(pattern)) {
    for (auto& s : inserts_) s = std::make_unique<Slot>();

    const double len = pattern_.lengthQuarters;
    if (len <= 0.0) throw std::invalid_argument("pattern length must be positive");
    for (const auto& n : pattern_.notes) {
        const double on = std::fmod(n.start, len);
        double off = std::fmod(n.start + n.length, len);
        if (off < 0) off += len;
        const auto vel = static_cast<uint8_t>(std::clamp(static_cast<int>(n.velocity * 127.0f + 0.5f), 1, 127));
        events_.push_back({off, 0x80, static_cast<uint8_t>(n.pitch), 0});
        events_.push_back({on, 0x90, static_cast<uint8_t>(n.pitch), vel});
    }
    // Sort by position; at the same position note-offs go first so a note can
    // retrigger cleanly.
    std::stable_sort(events_.begin(), events_.end(), [](const FlatEvent& a, const FlatEvent& b) {
        if (a.quarter != b.quarter) return a.quarter < b.quarter;
        return a.status < b.status;
    });
}

void Track::prepare(double sampleRate, int maxBlockSize, int numChannels) {
    buffers_.assign(numChannels, std::vector<float>(maxBlockSize, 0.0f));
    bufferPtrs_.resize(numChannels);
    for (int c = 0; c < numChannels; ++c) bufferPtrs_[c] = buffers_[c].data();
    midi_.clear();
    midi_.reserve(1024);
    instrument_.prepare(sampleRate, maxBlockSize, numChannels);
    for (auto& s : inserts_) s->prepare(sampleRate, maxBlockSize, numChannels);
    if (initialInstrument_) instrument_.requestSwap(std::move(initialInstrument_), 0.0);
    resetPosition();
}

void Track::resetPosition() {
    lastQuarter_ = -1e300;
    lastIndex_ = -1;
}

int Track::collectGarbage() {
    int n = instrument_.collectGarbage();
    for (auto& s : inserts_) n += s->collectGarbage();
    return n;
}

void Track::emit(int64_t sample, int64_t startSample, uint8_t status, uint8_t pitch, uint8_t velocity) {
    if (midi_.size() >= midi_.capacity()) return;
    midi_.push_back({static_cast<int>(sample - startSample), status, pitch, velocity});
    if (status == 0x90) notesFired_.fetch_add(1, std::memory_order_relaxed);
}

void Track::gatherMetronome(const Clock& clock, int64_t startSample, int numFrames) {
    const Meter meter = clock.meter();
    const double step = meter.quartersPerMeterBeat();
    const double qpb = meter.quartersPerBar();
    const int64_t endSample = startSample + numFrames;
    const double qa = clock.quarterAt(startSample) - kQuarterEpsilon;
    const double qb = clock.quarterAt(endSample) + kQuarterEpsilon;
    for (auto j = static_cast<int64_t>(std::ceil(qa / step)); static_cast<double>(j) * step <= qb; ++j) {
        const double q = static_cast<double>(j) * step;
        if (q <= lastQuarter_) continue;
#ifdef MAINSPRING_BREAK_ENGINE_FOR_TEST
        const int64_t s = clock.sampleAt(q) + 1;
#else
        const int64_t s = clock.sampleAt(q);
#endif
        if (s < startSample || s >= endSample) continue;
        const double inBar = std::fmod(q, qpb);
        const bool barLine = inBar < 1e-6 || qpb - inBar < 1e-6;
        emit(s, startSample, 0x90, barLine ? 76 : 64, 127);
        lastQuarter_ = q;
    }
}

void Track::gatherEvents(const Clock& clock, int64_t startSample, int numFrames) {
    if (pattern_.followsMeter) {
        gatherMetronome(clock, startSample, numFrames);
        return;
    }
    if (events_.empty()) return;
    const double len = pattern_.lengthQuarters;
    const int64_t endSample = startSample + numFrames;
    const double qa = clock.quarterAt(startSample) - kQuarterEpsilon;
    const double qb = clock.quarterAt(endSample) + kQuarterEpsilon;
    const auto kFirst = static_cast<int64_t>(std::floor(qa / len));
    const auto kLast = static_cast<int64_t>(std::floor(qb / len));

    for (int64_t k = kFirst; k <= kLast; ++k) {
        const double base = static_cast<double>(k) * len;
        for (int i = 0; i < static_cast<int>(events_.size()); ++i) {
            const auto& e = events_[static_cast<size_t>(i)];
            const double q = base + e.quarter;
            if (q < qa || q > qb) continue;
            // Never fire an event at or before the last one fired.
            if (q < lastQuarter_ || (q == lastQuarter_ && i <= lastIndex_)) continue;
#ifdef MAINSPRING_BREAK_ENGINE_FOR_TEST
            // Deliberate off-by-one used by CI to prove the render tests
            // catch timing mistakes.
            const int64_t s = clock.sampleAt(q) + 1;
#else
            const int64_t s = clock.sampleAt(q);
#endif
            if (s < startSample || s >= endSample) continue;
            emit(s, startSample, e.status, e.pitch, e.velocity);
            lastQuarter_ = q;
            lastIndex_ = i;
        }
    }
    std::stable_sort(midi_.begin(), midi_.end(),
                     [](const MidiEvent& a, const MidiEvent& b) { return a.offset < b.offset; });
}

void Track::render(const Clock& clock, int64_t startSample, int numFrames, bool playing, bool stopNotes) {
    for (auto& b : buffers_) std::fill_n(b.data(), numFrames, 0.0f);
    midi_.clear();
    if (stopNotes) {
        for (int note = 0; note < 128; ++note) midi_.push_back({0, 0x80, static_cast<uint8_t>(note), 0});
    }
    if (playing) gatherEvents(clock, startSample, numFrames);

    const TimeInfo time = TimeInfo::fromClock(clock, startSample, playing);
    const int ch = static_cast<int>(bufferPtrs_.size());
    instrument_.process(bufferPtrs_.data(), ch, numFrames, midi_, time);
    for (auto& s : inserts_) s->process(bufferPtrs_.data(), ch, numFrames, midi_, time);
}

// ------------------------------------------------------------------ Engine

Engine::Engine() {
    clocks_.reserve(kMaxClocks);
    pending_.reserve(256);
}

Engine::~Engine() = default;

int Engine::addClock(const std::string& id, Clock clock) {
    if (static_cast<int>(clocks_.size()) >= kMaxClocks) throw std::runtime_error("too many clocks");
    clocks_.push_back(clock);
    clockIds_.push_back(id);
    return static_cast<int>(clocks_.size()) - 1;
}

int Engine::addTrack(std::unique_ptr<Track> track) {
    if (track->clockIndex() < 0 || track->clockIndex() >= numClocks())
        throw std::invalid_argument("track refers to a missing clock");
    tracks_.push_back(std::move(track));
    return static_cast<int>(tracks_.size()) - 1;
}

int Engine::findClock(const std::string& id) const {
    for (size_t i = 0; i < clockIds_.size(); ++i)
        if (clockIds_[i] == id) return static_cast<int>(i);
    return -1;
}

int Engine::findTrack(const std::string& id) const {
    for (size_t i = 0; i < tracks_.size(); ++i)
        if (tracks_[i]->id() == id) return static_cast<int>(i);
    return -1;
}

void Engine::prepare(double sampleRate, int maxBlockSize, int numChannels) {
    sampleRate_ = sampleRate;
    maxBlock_ = maxBlockSize;
    channels_ = numChannels;
    // Preparing always happens while stopped: start again from the top.
    playing_.store(false);
    position_.store(0);
    for (auto& c : clocks_)
        if (!c.isLinked()) c.resetForSampleRate(sampleRate);
    for (auto& c : clocks_)
        if (c.isLinked()) c.resetForSampleRate(sampleRate);
    for (auto& t : tracks_) t->prepare(sampleRate, maxBlockSize, numChannels);
    clockQuarters_ = std::make_unique<std::atomic<double>[]>(clocks_.size());
    clockBpms_ = std::make_unique<std::atomic<double>[]>(clocks_.size());
    for (size_t i = 0; i < clocks_.size(); ++i) {
        clockQuarters_[i].store(clocks_[i].quarterAt(position_.load()));
        clockBpms_[i].store(clocks_[i].bpm());
    }
    tone_ = std::make_unique<TestTone>(440.0, 0.2f);
    tone_->prepare(sampleRate, maxBlockSize);
    toneBuf_.assign(numChannels, std::vector<float>(maxBlockSize, 0.0f));
    tonePtrs_.resize(numChannels);
    for (int c = 0; c < numChannels; ++c) tonePtrs_[c] = toneBuf_[c].data();
}

void Engine::setTempo(int clock, double bpm, int64_t atSample) {
    Command c;
    c.type = CommandType::SetTempo;
    c.clock = clock;
    c.value = bpm;
    c.atSample = atSample;
    send(c);
}

void Engine::link(int child, int parent, double ratio, int64_t atSample) {
    Command c;
    c.type = CommandType::Link;
    c.clock = child;
    c.other = parent;
    c.value = ratio;
    c.atSample = atSample;
    send(c);
}

void Engine::unlink(int clock, int64_t atSample) {
    Command c;
    c.type = CommandType::Unlink;
    c.clock = clock;
    c.atSample = atSample;
    send(c);
}

void Engine::setMeter(int clock, int numerator, int denominator) {
    Command c;
    c.type = CommandType::SetMeter;
    c.clock = clock;
    c.a = numerator;
    c.b = denominator;
    send(c);
}

void Engine::collectGarbage() {
    for (auto& t : tracks_) t->collectGarbage();
}

void Engine::applyCommand(const Command& c, int64_t at) {
    const bool validClock = c.clock >= 0 && c.clock < numClocks();
    switch (c.type) {
        case CommandType::Play:
            playing_.store(true);
            break;
        case CommandType::Stop:
            playing_.store(false);
            stopNotes_ = true;
            // Return to the start so the next Play begins at bar 1.
            position_.store(0);
            for (auto& clk : clocks_)
                if (!clk.isLinked()) clk.locate(0.0, 0);
            for (auto& clk : clocks_)
                if (clk.isLinked()) clk.locate(0.0, 0);
            for (auto& t : tracks_) t->resetPosition();
            break;
        case CommandType::SetTempo:
            if (validClock && c.value > 0) clocks_[static_cast<size_t>(c.clock)].setTempo(c.value, at);
            break;
        case CommandType::Link:
            if (validClock && c.other >= 0 && c.other < numClocks() && c.other != c.clock && c.value > 0) {
                // Refuse links that would form a cycle.
                const Clock* p = &clocks_[static_cast<size_t>(c.other)];
                bool cycle = false;
                while (p) {
                    if (p == &clocks_[static_cast<size_t>(c.clock)]) { cycle = true; break; }
                    p = p->parent();
                }
                if (!cycle) clocks_[static_cast<size_t>(c.clock)].linkTo(clocks_[static_cast<size_t>(c.other)], c.value, at);
            }
            break;
        case CommandType::Unlink:
            if (validClock) clocks_[static_cast<size_t>(c.clock)].unlink(at);
            break;
        case CommandType::SetMeter:
            if (validClock && c.a > 0 && c.b > 0) clocks_[static_cast<size_t>(c.clock)].setMeter({c.a, c.b});
            break;
    }
}

void Engine::renderSpan(float* const* out, int numChannels, int offset, int numFrames, int64_t start) {
    if (numFrames <= 0) return;
    const bool playing = playing_.load(std::memory_order_relaxed);
    const bool stopNotes = stopNotes_;
    stopNotes_ = false;
    for (auto& t : tracks_) {
        const Clock& clk = clocks_[static_cast<size_t>(t->clockIndex())];
        t->render(clk, start, numFrames, playing, stopNotes);
        if (t->muted.load(std::memory_order_relaxed)) continue;
        const float g = t->gain.load(std::memory_order_relaxed);
        const float p = std::clamp(t->pan.load(std::memory_order_relaxed), -1.0f, 1.0f);
        const float angle = (p + 1.0f) * 0.25f * 3.14159265f;
        const float gl = g * std::cos(angle) * 1.41421356f;
        const float gr = g * std::sin(angle) * 1.41421356f;
        float* const* buf = t->buffer();
        if (numChannels >= 2) {
            for (int i = 0; i < numFrames; ++i) {
                out[0][offset + i] += buf[0][i] * gl;
                out[1][offset + i] += buf[1][i] * gr;
            }
        } else if (numChannels == 1) {
            for (int i = 0; i < numFrames; ++i) out[0][offset + i] += buf[0][i] * g;
        }
    }
    if (testTone.load(std::memory_order_relaxed)) {
        for (auto& b : toneBuf_) std::fill_n(b.data(), numFrames, 0.0f);
        tone_->process(tonePtrs_.data(), static_cast<int>(tonePtrs_.size()), numFrames, {}, TimeInfo{});
        for (int c = 0; c < std::min(numChannels, channels_); ++c)
            for (int i = 0; i < numFrames; ++i) out[c][offset + i] += tonePtrs_[c][i];
    }
}

void Engine::process(float* const* out, int numChannels, int numFrames) {
    for (int c = 0; c < numChannels; ++c) std::fill_n(out[c], numFrames, 0.0f);

    int done = 0;
    while (done < numFrames) {
        const int chunk = std::min(numFrames - done, maxBlock_);

        // Collect new commands. Transport commands apply at the block start;
        // the rest resolve "as soon as possible" and "next bar" to a sample.
        while (auto c = commands_.pop()) {
            Command cmd = *c;
            if (cmd.type == CommandType::Play || cmd.type == CommandType::Stop) {
                applyCommand(cmd, position_.load(std::memory_order_relaxed));
                continue;
            }
            if (pending_.size() >= pending_.capacity()) continue;
            const int64_t now = position_.load(std::memory_order_relaxed);
            if (cmd.atSample < 0) {
                if (cmd.type == CommandType::Link && cmd.other >= 0 && cmd.other < numClocks() &&
                    playing_.load(std::memory_order_relaxed))
                    cmd.atSample = clocks_[static_cast<size_t>(cmd.other)].nextBarSample(now);
                else
                    cmd.atSample = now;
            }
            pending_.push_back(cmd);
        }

        const int64_t blockStart = position_.load(std::memory_order_relaxed);
        const int64_t blockEnd = blockStart + chunk;

        // Render in spans split exactly at command times.
        int64_t cursor = blockStart;
        while (true) {
            int64_t nextAt = blockEnd;
            size_t nextIdx = pending_.size();
            for (size_t i = 0; i < pending_.size(); ++i) {
                const int64_t at = std::max(pending_[i].atSample, cursor);
                if (at < blockEnd && (nextIdx == pending_.size() || at < nextAt)) {
                    nextAt = at;
                    nextIdx = i;
                }
            }
            renderSpan(out, numChannels, done + static_cast<int>(cursor - blockStart),
                       static_cast<int>(nextAt - cursor), cursor);
            cursor = nextAt;
            if (nextIdx == pending_.size()) break;
            const Command cmd = pending_[nextIdx];
            pending_.erase(pending_.begin() + static_cast<long>(nextIdx));
            applyCommand(cmd, cursor);
        }

        // The timeline only moves while the transport plays.
        if (playing_.load(std::memory_order_relaxed)) position_.store(blockEnd, std::memory_order_relaxed);
        done += chunk;
    }

    for (size_t i = 0; i < clocks_.size(); ++i) {
        clockQuarters_[i].store(clocks_[i].quarterAt(position_.load(std::memory_order_relaxed)),
                                std::memory_order_relaxed);
        clockBpms_[i].store(clocks_[i].bpm(), std::memory_order_relaxed);
    }
}

}  // namespace mainspring
