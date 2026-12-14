// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Engine.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <stdexcept>

#include "signalbox/Instruments.h"
#include "Stretch.h"

namespace signalbox {

namespace {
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

Track::~Track() {
    delete clips_.load();
    delete audioRing_.load();
}

void Track::prepare(double sampleRate, int maxBlockSize, int numChannels) {
    sampleRate_ = sampleRate;
    maxBlock_ = maxBlockSize;
    if (stretchOwned_) {
        // Audio isn't running during prepare: rebuild for the new device.
        stretch_.store(nullptr);
        stretchOwned_.reset();
        ensureStretch();
    }
    buffers_.assign(numChannels, std::vector<float>(maxBlockSize, 0.0f));
    bufferPtrs_.resize(numChannels);
    for (int c = 0; c < numChannels; ++c) bufferPtrs_[c] = buffers_[c].data();
    keyTap_ = {bufferPtrs_.data(), numChannels};
    spectrum.prepare(sampleRate);
    midi_.clear();
    midi_.reserve(1024);
    retuned_.reserve(4096);
    instrument_.prepare(sampleRate, maxBlockSize, numChannels);
    midiFx_.prepare(sampleRate, maxBlockSize);
    inserts_.prepare(sampleRate, maxBlockSize, numChannels);
    mix.prepare(2, maxBlockSize);
    if (initialInstrument_) instrument_.requestSwap(std::move(initialInstrument_), 0.0);
    resetPosition();
}

void Track::resetPosition() {
    lastQuarter_ = -1e300;
    lastIndex_ = -1;
    clipCursorValid_ = false;
}

int Track::collectGarbage() {
    int n = instrument_.collectGarbage();
    n += midiFx_.collectGarbage();
    n += inserts_.collectGarbage();
    return n;
}

void Track::emit(int64_t sample, int64_t startSample, uint8_t status, uint8_t pitch, uint8_t velocity) {
    if (midi_.size() >= midi_.capacity()) return;
    midi_.push_back({static_cast<int>(sample - startSample), status, pitch, velocity});
    if ((status & 0xF0) == 0x90) notesFired_.fetch_add(1, std::memory_order_relaxed);
}

void Track::gatherMetronome(const Clock& clock, int64_t startSample, int numFrames) {
    const int64_t endSample = startSample + numFrames;
    const double qa = clock.quarterAt(startSample) - kQuarterEpsilon;
    const double qb = clock.quarterAt(endSample) + kQuarterEpsilon;
    bool barLine = false;
    // One click per meter beat of whatever meter is in force, bar lines accented.
    for (double q = clock.nextBeat(qa, barLine); q <= qb; q = clock.nextBeat(q + 1e-6, barLine)) {
        if (q <= lastQuarter_) continue;
#ifdef SIGNALBOX_BREAK_ENGINE_FOR_TEST
        const int64_t s = clock.sampleAt(q) + 1;
#else
        const int64_t s = clock.sampleAt(q);
#endif
        if (s < startSample || s >= endSample) continue;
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
#ifdef SIGNALBOX_BREAK_ENGINE_FOR_TEST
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

void Track::gatherClips(const ClipSet& clips, const Clock& clock, int64_t startSample, int numFrames) {
    const auto& ev = clips.events;
    if (ev.empty()) return;
    const int64_t endSample = startSample + numFrames;
    if (&clips != lastClips_ || !clipCursorValid_) {
        // New clip set or a jump: start from the first event not yet due.
        const double q = clock.quarterAt(startSample) - kQuarterEpsilon;
        clipCursor_ = static_cast<size_t>(
            std::lower_bound(ev.begin(), ev.end(), q, [](const ClipSet::Event& e, double v) { return e.quarter < v; }) -
            ev.begin());
        lastClips_ = &clips;
        clipCursorValid_ = true;
    }
    while (clipCursor_ < ev.size()) {
        const auto& e = ev[clipCursor_];
        const int64_t s = clock.sampleAt(e.quarter);
        if (s >= endSample) break;
        // Notes with a chance roll the dice each time; the note off of one
        // that didn't play is dropped too.
        bool play = true;
        if ((e.status & 0xF0) == 0x90 && e.chance < 255) {
            rng_ ^= rng_ << 13;
            rng_ ^= rng_ >> 17;
            rng_ ^= rng_ << 5;
            play = (rng_ % 255u) < e.chance;
            skipped_[e.pitch & 0x7F] = !play;
        } else if ((e.status & 0xF0) == 0x80 && skipped_[e.pitch & 0x7F]) {
            skipped_[e.pitch & 0x7F] = false;
            play = false;
        }
        // Anything already behind (for example after a tempo jump) fires now.
        if (play) emit(std::max(s, startSample), startSample, e.status, e.pitch, e.velocity);
        ++clipCursor_;
    }
}

namespace {
// Equal-power fade: 0 at x = 0, 1 at x = 1.
inline float fadeCurve(float x) {
    x = std::clamp(x, 0.0f, 1.0f);
    return std::sin(x * 1.5707963f);
}
}  // namespace

namespace {

// 4-point, 3rd-order Hermite interpolation of a source channel at a
// fractional frame; silence outside the source.
inline float hermite(const std::vector<float>& x, double pos) {
    const auto n = static_cast<int64_t>(x.size());
    const double fl = std::floor(pos);
    const auto i = static_cast<int64_t>(fl);
    const auto f = static_cast<float>(pos - fl);
    auto at = [&](int64_t k) { return k < 0 || k >= n ? 0.0f : x[static_cast<size_t>(k)]; };
    const float xm1 = at(i - 1), x0 = at(i), x1 = at(i + 1), x2 = at(i + 2);
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}

}  // namespace

void Track::renderAudioClips(const ClipSet& clips, const Clock& clock, int64_t startSample, int numFrames) {
    const int ch = static_cast<int>(bufferPtrs_.size());
    StretchPool* pool = stretch_.load(std::memory_order_acquire);
    if (pool) pool->beginBlock();
    const int64_t blockEnd = startSample + numFrames;
    // Adds `src` (or one sample of each source channel) into the track
    // buffers over [a, b), with the clip's gain and fades.
    // `sourceFrame` says which source frame plays at t, for the envelope.
    auto mix = [&](const ClipSet::AudioRegion& r, int64_t clipStart, int64_t clipEnd, int64_t a, int64_t b,
                   auto&& sample, auto&& sourceFrame) {
        const auto fadeIn = static_cast<int64_t>(r.fadeIn * sampleRate_);
        const auto fadeOut = static_cast<int64_t>(r.fadeOut * sampleRate_);
        const double perFrame = 1.0 / r.audio->sampleRate;
        size_t cursor = 0;
        for (int64_t t = a; t < b; ++t) {
            const int64_t pos = t - clipStart;
            float g = r.gain;
            if (!r.envelope.empty()) g *= envelopeGain(r.envelope, sourceFrame(t) * perFrame, cursor);
            if (pos < fadeIn) g *= fadeCurve(static_cast<float>(pos) / static_cast<float>(fadeIn));
            const int64_t left = clipEnd - t;
            if (left <= fadeOut) g *= fadeCurve(static_cast<float>(left - 1) / static_cast<float>(fadeOut));
            for (int c = 0; c < ch; ++c) bufferPtrs_[static_cast<size_t>(c)][t - startSample] += sample(c, t) * g;
        }
    };
    for (const auto& r : clips.regions) {
        const auto& src = r.audio->channels;
        if (src.empty()) continue;
        if (!r.stretch && r.audio->sampleRate != sampleRate_) {
            // A file at another sample rate plays at its own speed: read it
            // at the ratio of the rates (pitch and length as recorded).
            const double ratio = r.audio->sampleRate / sampleRate_;
            const int64_t clipStart = clock.sampleAt(r.startQuarter);
            const auto outFrames = static_cast<int64_t>(std::ceil(static_cast<double>(r.frames) / ratio));
            const int64_t a = std::max(clipStart, startSample);
            const int64_t b = std::min(clipStart + outFrames, blockEnd);
            if (a >= b) continue;
            const int sc = static_cast<int>(src.size());
            auto pos = [&](int64_t t) { return static_cast<double>(r.sourceOffset) + static_cast<double>(t - clipStart) * ratio; };
            mix(r, clipStart, clipStart + outFrames, a, b, [&](int c, int64_t t) {
                return hermite(src[static_cast<size_t>(std::min(c, sc - 1))], pos(t));
            }, pos);
            continue;
        }
        if (!r.stretch) {
            const int64_t clipStart = clock.sampleAt(r.startQuarter);
            const int64_t a = std::max(clipStart, startSample);
            const int64_t b = std::min(clipStart + r.frames, blockEnd);
            if (a >= b) continue;
            const auto n = static_cast<int64_t>(src[0].size());
            mix(r, clipStart, clipStart + r.frames, a, b, [&](int c, int64_t t) {
                const int64_t i = r.sourceOffset + (t - clipStart);
                if (i < 0 || i >= n) return 0.0f;
                return src[static_cast<size_t>(std::min(c, static_cast<int>(src.size()) - 1))][static_cast<size_t>(i)];
            }, [&](int64_t t) { return static_cast<double>(r.sourceOffset + (t - clipStart)); });
            continue;
        }
        const bool varispeed = player.load(std::memory_order_relaxed) == static_cast<int>(ClipPlayer::Varispeed);
        if (!pool && !varispeed) continue;
        const int64_t clipStart = clock.sampleAt(r.startQuarter);
        const int64_t clipEnd = clock.sampleAt(r.startQuarter + r.lengthQuarters);
        int64_t t = std::max(clipStart, startSample);
        const int64_t b = std::min(clipEnd, blockEnd);
        while (t < b) {
            // Content position at t, and the next loop restart if there is one.
            const double T = clock.quarterAt(t) - r.startQuarter;
            double cq = r.offsetQuarters + T;
            int64_t pieceEnd = b;
            if (r.loopQuarters > 0) {
                const double k = std::floor((cq + 1e-9) / r.loopQuarters);
                const int64_t wrap = clock.sampleAt(r.startQuarter + (k + 1.0) * r.loopQuarters - r.offsetQuarters);
                if (wrap > t && wrap < pieceEnd) pieceEnd = wrap;
                cq -= k * r.loopQuarters;
            }
            if (!r.warp.empty()) {
                // The stretch changes at each warp marker: a piece ends there.
                const auto next = std::upper_bound(r.warp.begin(), r.warp.end(), cq + 1e-9,
                                                   [](double q, const WarpPoint& p) { return q < p.quarter; });
                if (next != r.warp.end()) {
                    const int64_t at = clock.sampleAt(r.startQuarter + T + (next->quarter - cq));
                    if (at > t && at < pieceEnd) pieceEnd = at;
                }
            }
            const double cqEnd = cq + (clock.quarterAt(pieceEnd) - r.startQuarter - T);
            const double sr = r.audio->sampleRate, f0 = static_cast<double>(r.sourceOffset);
            const double s0 = warpFrameAt(r.warp, sr, f0, r.framesPerQuarter, cq);
            const double s1 = warpFrameAt(r.warp, sr, f0, r.framesPerQuarter, cqEnd);
            const auto n = static_cast<int>(pieceEnd - t);
            if (varispeed) {
                renderVarispeed(r, s0, s1, t, pieceEnd, clipStart, clipEnd, startSample);
            } else if (const float* const* out = pool->render(r.key, *r.audio, s0, s1, n)) {
                const int pc = pool->numChannels();
                const int64_t base = t;
                const double step = (s1 - s0) / static_cast<double>(n);
                mix(r, clipStart, clipEnd, t, pieceEnd,
                    [&](int c, int64_t at) { return out[std::min(c, pc - 1)][at - base]; },
                    [&](int64_t at) { return s0 + static_cast<double>(at - base) * step; });
            }
            t = pieceEnd;
        }
    }
    if (pool) pool->endBlock();
}


// Varispeed: reads the source straight through at the speed the clock asks
// for, so the pitch moves with the tempo. Nothing is kept between blocks:
// where a sample lands in the source comes from the clock alone, so a
// locate or a loop lands cleanly with no state to reset.
void Track::renderVarispeed(const ClipSet::AudioRegion& r, double s0, double s1, int64_t t, int64_t pieceEnd,
                            int64_t clipStart, int64_t clipEnd, int64_t startSample) {
    const auto& src = r.audio->channels;
    const int ch = static_cast<int>(bufferPtrs_.size());
    const int sc = static_cast<int>(src.size());
    const auto n = static_cast<double>(pieceEnd - t);
    const double step = (s1 - s0) / n;
    const auto fadeIn = static_cast<int64_t>(r.fadeIn * sampleRate_);
    const auto fadeOut = static_cast<int64_t>(r.fadeOut * sampleRate_);
    const double perFrame = 1.0 / r.audio->sampleRate;
    const auto total = static_cast<double>(src[0].size());
    size_t cursor = 0;
    for (int64_t at = t; at < pieceEnd; ++at) {
        const double pos = s0 + static_cast<double>(at - t) * step;
        if (pos < -2.0 || pos > total + 1.0) continue;
        const int64_t rel = at - clipStart;
        float g = r.gain;
        if (!r.envelope.empty()) g *= envelopeGain(r.envelope, pos * perFrame, cursor);
        if (rel < fadeIn) g *= fadeCurve(static_cast<float>(rel) / static_cast<float>(fadeIn));
        const int64_t left = clipEnd - at;
        if (left <= fadeOut) g *= fadeCurve(static_cast<float>(left - 1) / static_cast<float>(fadeOut));
        for (int c = 0; c < ch; ++c)
            bufferPtrs_[static_cast<size_t>(c)][at - startSample] +=
                hermite(src[static_cast<size_t>(std::min(c, sc - 1))], pos) * g;
    }
}

StretchPool* Track::ensureStretch() {
    if (!stretchOwned_) {
        stretchOwned_ = std::make_unique<StretchPool>(sampleRate_, maxBlock_, std::max<int>(1, static_cast<int>(buffers_.size())));
        stretch_.store(stretchOwned_.get(), std::memory_order_release);
    }
    return stretchOwned_.get();
}

void Track::collectOutgoing(int offset, std::vector<OutgoingMidi>& out) {
    const int port = midiOut.load(std::memory_order_relaxed);
    if (port != outPort_) {
        // Moved to another output (or none): end the notes left on the old one.
        if (outPort_ >= 0)
            for (int pitch = 0; pitch < 128; ++pitch)
                for (int ch = 0; ch < 16; ++ch)
                    if ((outHeld_[static_cast<size_t>(pitch)] >> ch & 1) && out.size() < out.capacity())
                        out.push_back({outPort_, {offset, static_cast<uint8_t>(0x80 | ch), static_cast<uint8_t>(pitch), 0}});
        outHeld_.fill(0);
        outPort_ = port;
    }
    if (port < 0) return;
    const int channel = midiOutChannel.load(std::memory_order_relaxed);
    for (MidiEvent e : midi_) {
        if (e.status >= 0xF0 || out.size() >= out.capacity()) continue;
        if (channel >= 1 && channel <= 16) e.status = static_cast<uint8_t>((e.status & 0xF0) | (channel - 1));
        const uint16_t bit = static_cast<uint16_t>(1u << (e.status & 0x0F));
        uint16_t& held = outHeld_[e.data1 & 0x7F];
        if (e.isNoteOn()) {
            held |= bit;
        } else if (e.isNoteOff()) {
            if (!(held & bit)) continue;
            held &= static_cast<uint16_t>(~bit);
        }
        e.offset += offset;
        out.push_back({port, e});
    }
}

void Track::render(const Clock& clock, int64_t startSample, int numFrames, bool playing, bool stopNotes,
                   const EngineInput& input, bool recording) {
    for (auto& b : buffers_) std::fill_n(b.data(), numFrames, 0.0f);
    midi_.clear();
    const int ci = clockIndex();
    if (ci != lastClock_) {
        // Moved to another clock: everything is found again on the new one.
        if (lastClock_ >= 0) stopNotes = true;
        lastClock_ = ci;
        resetPosition();
    }
    if (stopNotes) {
        for (int note = 0; note < 128; ++note) midi_.push_back({0, 0x80, static_cast<uint8_t>(note), 0});
    }
    const ClipSet* clips = clips_.load(std::memory_order_acquire);
    if (clips && clips->mpe) mpeUsed_ = true;
    if (stopNotes && mpeUsed_) {
        // Notes with their own expression sound on channels 2 to 16: end
        // those too and straighten each channel's bend.
        for (uint8_t ch = 1; ch < 16; ++ch) {
            midi_.push_back({0, static_cast<uint8_t>(0xB0 | ch), 123, 0});
            midi_.push_back({0, static_cast<uint8_t>(0xE0 | ch), 0, 64});
        }
        mpeUsed_ = clips && clips->mpe;
    }
    // The bend range of the channels notes with their own expression play
    // on: told to the instrument (RPN 0 on channels 2 to 16) when it changes
    // and whenever play starts on clips that use it.
    const int bendRange = std::clamp(mpeBendRange.load(std::memory_order_relaxed), 1, 96);
    // An MPE instrument is first told the layout: the MPE Configuration Message (RPN 6 on channel 1, the
    // manager channel) says channels 2 to 16 each carry one note. Sent when expressive notes first appear
    // on the track and whenever play starts on them; it resets the receiver's bend range, so that follows.
    const bool mpeNow = clips && clips->mpe;
    const bool announce = mpeNow && (!mpeAnnounced_ || (playing && !wasPlaying_));
    mpeAnnounced_ = mpeNow;
    if (announce) {
        midi_.push_back({0, 0xB0, 101, 0});
        midi_.push_back({0, 0xB0, 100, 6});
        midi_.push_back({0, 0xB0, 6, 15});
    }
    if (bendRange != bendRangeSent_ || announce) {
        bendRangeSent_ = bendRange;
        for (uint8_t ch = 1; ch < 16; ++ch) {
            midi_.push_back({0, static_cast<uint8_t>(0xB0 | ch), 101, 0});
            midi_.push_back({0, static_cast<uint8_t>(0xB0 | ch), 100, 0});
            midi_.push_back({0, static_cast<uint8_t>(0xB0 | ch), 6, static_cast<uint8_t>(bendRange)});
        }
    }
    wasPlaying_ = playing;
    if (frozen.load(std::memory_order_relaxed)) {
        // The frozen render is plain audio: nothing else runs.
        wasFrozen_ = true;
        inputPeak.store(0.0f, std::memory_order_relaxed);
        if (playing && clips) renderAudioClips(*clips, clock, startSample, numFrames);
        else if (StretchPool* pool = stretch_.load(std::memory_order_acquire)) pool->releaseAll();
        return;
    }
    if (wasFrozen_) {
        // Back from frozen: the instrument may still hold notes from before.
        wasFrozen_ = false;
        if (!stopNotes)
            for (int note = 0; note < 128; ++note) midi_.push_back({0, 0x80, static_cast<uint8_t>(note), 0});
    }
    if (playing) {
        gatherEvents(clock, startSample, numFrames);
        if (clips) gatherClips(*clips, clock, startSample, numFrames);
    }
    const bool monitor = monitoring();
    const bool takesMidi = midiInput.load(std::memory_order_relaxed);
    if (takesMidi && (monitor || recording)) {
        for (const auto& m : input.midi) {
            // System messages (MIDI clock and transport) are for sync, not instruments.
            if (monitor && m.status < 0xF0 && midi_.size() < midi_.capacity()) midi_.push_back(m);
            const bool voice = (m.status & 0xF0) >= 0x80 && (m.status & 0xF0) <= 0xE0;
            if (recording && voice) midiRecord_.push({startSample + m.offset, m.status, m.data1, m.data2});
            // Not recording: remembered, so it can be captured afterwards.
            else if (monitor && voice)
                midiHeard_.push({heardSamples_.load(std::memory_order_relaxed) + m.offset, playing ? startSample + m.offset : -1, m.status, m.data1, m.data2});
        }
    }
    // Notes played into the track from the message thread sound whether or not it is armed.
    while (auto played = midiPlayed_.pop()) {
        const MidiEvent m{0, played->status, played->data1, played->data2};
        if (midi_.size() < midi_.capacity()) midi_.push_back(m);
        if (recording) midiRecord_.push({startSample, m.status, m.data1, m.data2});
    }
    heardSamples_.store(heardSamples_.load(std::memory_order_relaxed) + numFrames, std::memory_order_relaxed);
    std::stable_sort(midi_.begin(), midi_.end(),
                     [](const MidiEvent& a, const MidiEvent& b) { return a.offset < b.offset; });

    const TimeInfo time = TimeInfo::fromClock(clock, startSample, playing);
    // MIDI effects change the notes before anything plays them.
    midiFx_.process(midi_, numFrames, time, stopNotes);
    // A tuning comes last, so the effects above work on the notes as written: each note then plays the
    // key nearest to where the tuning puts it, on a channel of its own, bent the rest of the way.
    {
        const bool tuned = clips && clips->tuned;
        const bool changed = tuned != tuned_ || (tuned && clips->tunedPitch != tunedPitch_);
        if (changed) {
            tuned_ = tuned;
            if (tuned) tunedPitch_ = clips->tunedPitch;
        }
        if (stopNotes || changed) retuner_.reset();
        if (tuned || changed) {
            retuned_.clear();
            // Another tuning (or none): what sounds was started in the old one, so it ends here.
            if (changed) Retuner::allNotesOff(retuned_);
            if (tuned) retuner_.process(midi_, retuned_, tunedPitch_, static_cast<float>(bendRange));
            else retuned_.insert(retuned_.end(), midi_.begin(), midi_.end());
            midi_.swap(retuned_);
        }
    }
    // For envelope modulators on this strip: how many notes started and ended.
    if (mix.modulation.load(std::memory_order_relaxed)) {
        uint32_t ons = 0, offs = 0;
        for (const auto& e : midi_) {
            if (e.isNoteOn()) ++ons;
            else if (e.isNoteOff()) ++offs;
        }
        if (ons) mix.noteOns.fetch_add(ons, std::memory_order_relaxed);
        if (offs) mix.noteOffs.fetch_add(offs, std::memory_order_relaxed);
    }
    const int ch = static_cast<int>(bufferPtrs_.size());
    instrument_.process(bufferPtrs_.data(), ch, numFrames, midi_, time);
    if (playing && clips) renderAudioClips(*clips, clock, startSample, numFrames);
    else if (StretchPool* pool = stretch_.load(std::memory_order_acquire)) pool->releaseAll();

    // Live input: recorded dry, heard through the inserts when monitoring.
    const int inL = inputLeft.load(std::memory_order_relaxed);
    const int inR = inputRight.load(std::memory_order_relaxed);
    const bool hasInput = input.audio && inL >= 0 && inL < input.numChannels;
    if (hasInput) {
        const float* l = input.audio[inL];
        const float* r = (inR >= 0 && inR < input.numChannels) ? input.audio[inR] : l;
        float inPeak = 0.0f;
        for (int i = 0; i < numFrames; ++i) inPeak = std::max({inPeak, std::abs(l[i]), std::abs(r[i])});
        // Falls slowly, like the track meters (Mixer.cpp).
        inputPeak.store(std::max(inPeak, inputPeak.load(std::memory_order_relaxed) * 0.97f), std::memory_order_relaxed);
        if (recording) {
            if (AudioRing* ring = audioRing_.load(std::memory_order_acquire)) {
                const float* src[2] = {l, r};
                if (!ring->write(src, 2, numFrames)) recordOverflows.fetch_add(numFrames, std::memory_order_relaxed);
            }
        }
        if (monitor) {
            for (int i = 0; i < numFrames; ++i) {
                bufferPtrs_[0][i] += l[i];
                if (ch > 1) bufferPtrs_[1][i] += r[i];
            }
        }
    }
    else {
        inputPeak.store(0.0f, std::memory_order_relaxed);
    }
    for (Slot* s : inserts_.live()) s->process(bufferPtrs_.data(), ch, numFrames, midi_, time);
    if (ch > 0) spectrum.process(bufferPtrs_[0], ch > 1 ? bufferPtrs_[1] : nullptr, numFrames);
}
// ------------------------------------------------------------------ ClipSet

void tidyExpression(std::vector<NoteExpression>& points) {
    points.erase(std::remove_if(points.begin(), points.end(),
                                [](const NoteExpression& p) {
                                    return !std::isfinite(p.at) || !std::isfinite(p.value) || p.kind < 0 || p.kind > 2;
                                }),
                 points.end());
    for (auto& p : points) {
        p.at = std::max(0.0, p.at);
        p.value = p.kind == NoteExpression::Bend ? std::clamp(p.value, -NoteExpression::kBendRange, NoteExpression::kBendRange)
                                                 : std::clamp(p.value, 0.0f, 1.0f);
    }
    std::stable_sort(points.begin(), points.end(), [](const NoteExpression& a, const NoteExpression& b) {
        return a.at != b.at ? a.at < b.at : a.kind < b.kind;
    });
    if (points.size() > 4096) points.resize(4096);
}

void ClipSet::midiEvents(const Clip& c, std::vector<Event>& out, size_t maxEvents, float bendRange) {
    if (!(bendRange >= 1.0f)) bendRange = NoteExpression::kBendRange;
    if (!(c.length > 0) || !std::isfinite(c.length)) return;
    auto full = [&] { return out.size() + 2 > maxEvents; };
    // Note expression (MPE): when any note of the clip has some, every note
    // plays on a member channel of its own (2 to 16) with its bend, pressure
    // and timbre sent on that channel. The channel free the longest is taken.
    bool mpe = false;
    for (const auto& n : c.notes) mpe = mpe || !n.expression.empty();
    std::array<double, 15> freeAt;
    freeAt.fill(-1e18);
    auto bendBytes = [bendRange](float semitones, uint8_t& lsb, uint8_t& msb) {
        const float x = std::clamp(semitones / bendRange, -1.0f, 1.0f);
        const int v = std::clamp(static_cast<int>(std::lround(8192.0f + x * 8191.0f)), 0, 16383);
        lsb = static_cast<uint8_t>(v & 0x7F);
        msb = static_cast<uint8_t>(v >> 7);
    };
    auto expression = [&](const ClipNote& n, uint8_t ch, int kind, double on, double off) {
        auto send = [&](double at, float value) {
            if (full()) return;
            if (kind == NoteExpression::Bend) {
                uint8_t lsb = 0, msb = 0;
                bendBytes(value, lsb, msb);
                out.push_back({at, static_cast<uint8_t>(0xE0 | ch), lsb, msb});
            } else {
                const auto v = static_cast<uint8_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 127.0f));
                if (kind == NoteExpression::Pressure) out.push_back({at, static_cast<uint8_t>(0xD0 | ch), v, 0});
                else out.push_back({at, static_cast<uint8_t>(0xB0 | ch), 74, v});
            }
        };
        // Where the note starts, so nothing is left over from the note before on this channel.
        const float rest = kind == NoteExpression::Timbre ? 0.5f : 0.0f;
        float last = expressionAt(n.expression, kind, 0.0, rest);
        send(on, last);
        // Then along its curve, in steps of a 64th of a quarter wherever the value moves.
        const NoteExpression* prev = nullptr;
        for (const auto& p : n.expression) {
            if (p.kind != kind) continue;
            const double from = prev ? prev->at : 0.0;
            if (p.at > from && p.at > 0.0) {
                const int steps = std::clamp(static_cast<int>(std::ceil((p.at - from) * 64.0)), 1, 4096);
                for (int i = 1; i <= steps; ++i) {
                    const double t = from + (p.at - from) * i / steps;
                    if (on + t >= off) break;
                    const float v = expressionAt(n.expression, kind, t, rest);
                    if (std::fabs(v - last) < 1e-4f) continue;
                    last = v;
                    send(on + t, v);
                }
            }
            prev = &p;
        }
    };
    auto add = [&](const ClipNote& n, double on, double limit) {
        if (!(on >= 0 && on < c.length) || full()) return;
        const double off = std::min({on + std::max(n.length, 1e-6), limit, c.length});
        const auto vel = static_cast<uint8_t>(std::clamp(static_cast<int>(n.velocity * 127.0f + 0.5f), 1, 127));
        const auto pitch = static_cast<uint8_t>(std::clamp(n.pitch, 0, 127));
        const auto chance = static_cast<uint8_t>(std::clamp(static_cast<int>(n.chance * 255.0f + 0.5f), 0, 255));
        uint8_t ch = 0;
        if (mpe) {
            size_t pick = 0;
            for (size_t i = 1; i < freeAt.size(); ++i)
                if (freeAt[i] < freeAt[pick]) pick = i;
            freeAt[pick] = off;
            ch = static_cast<uint8_t>(pick + 1);
            for (int kind : {NoteExpression::Bend, NoteExpression::Pressure, NoteExpression::Timbre}) expression(n, ch, kind, on, off);
        }
        out.push_back({on, static_cast<uint8_t>(0x90 | ch), pitch, vel, chance});
        out.push_back({off, static_cast<uint8_t>(0x80 | ch), pitch, 0, 255});
    };
    auto addControl = [&](const ClipControl& k, double at) {
        if (!(at >= 0 && at < c.length) || full()) return;
        const float v = std::clamp(k.value, 0.0f, 1.0f);
        if (k.cc == ClipControl::kPitchBend) {
            const int bend = std::clamp(static_cast<int>(std::lround(v * 16383.0f)), 0, 16383);
            out.push_back({at, 0xE0, static_cast<uint8_t>(bend & 0x7F), static_cast<uint8_t>(bend >> 7)});
        } else if (k.cc == ClipControl::kPressure) {
            out.push_back({at, 0xD0, static_cast<uint8_t>(std::lround(v * 127.0f)), 0});
        } else if (k.cc >= 0 && k.cc < 128) {
            out.push_back({at, 0xB0, static_cast<uint8_t>(k.cc), static_cast<uint8_t>(std::lround(v * 127.0f))});
        }
    };
    // Channels are handed out in the order notes start.
    std::vector<const ClipNote*> notes;
    notes.reserve(c.notes.size());
    for (const auto& n : c.notes) notes.push_back(&n);
    if (mpe) std::stable_sort(notes.begin(), notes.end(), [](const ClipNote* a, const ClipNote* b) { return a->start < b->start; });
    if (c.loopLength <= 0) {
        for (const ClipNote* n : notes)
            if (n->start >= c.offset) add(*n, n->start - c.offset, c.length);
        for (const auto& k : c.controls)
            if (k.quarter >= c.offset) addControl(k, k.quarter - c.offset);
        return;
    }
    const double L = std::max(c.loopLength, 1.0 / 64.0);
    double phase = std::fmod(c.offset, L);
    if (phase < 0) phase += L;
    // Repetition k starts at clip time k*L - phase.
    if (!std::isfinite(phase)) return;
    for (double repStart = -phase; repStart < c.length && !full(); repStart += L) {
        for (const ClipNote* n : notes) {
            if (n->start < 0 || n->start >= L) continue;
            add(*n, repStart + n->start, repStart + L);
        }
        for (const auto& k : c.controls)
            if (k.quarter >= 0 && k.quarter < L) addControl(k, repStart + k.quarter);
    }
}

double Groove::warp(double q) const {
    if (!active()) return q;
    const double pair = 2.0 * grid;
    const double base = std::floor(q / pair) * pair;
    const double p = q - base;
    const double late = grid * (1.0 + std::clamp(swing, 0.0, kMaxSwing));
    return p < grid ? base + p * (late / grid) : base + late + (p - grid) * ((pair - late) / grid);
}

double warpFrameAt(const std::vector<WarpPoint>& warp, double sampleRate, double frame0, double framesPerQuarter, double cq) {
    if (warp.empty()) return frame0 + cq * framesPerQuarter;
    if (cq <= warp.front().quarter) return warp.front().time * sampleRate + (cq - warp.front().quarter) * framesPerQuarter;
    if (cq >= warp.back().quarter) return warp.back().time * sampleRate + (cq - warp.back().quarter) * framesPerQuarter;
    const auto hi = std::upper_bound(warp.begin(), warp.end(), cq, [](double q, const WarpPoint& p) { return q < p.quarter; });
    const auto lo = hi - 1;
    const double span = hi->quarter - lo->quarter;
    const double x = span > 0 ? (cq - lo->quarter) / span : 0.0;
    return (lo->time + x * (hi->time - lo->time)) * sampleRate;
}

double warpQuarterAt(const std::vector<WarpPoint>& warp, double sampleRate, double frame0, double framesPerQuarter,
                     double frame) {
    if (framesPerQuarter <= 0) return 0.0;
    if (warp.empty()) return (frame - frame0) / framesPerQuarter;
    const double time = frame / sampleRate;
    if (time <= warp.front().time) return warp.front().quarter + (frame - warp.front().time * sampleRate) / framesPerQuarter;
    if (time >= warp.back().time) return warp.back().quarter + (frame - warp.back().time * sampleRate) / framesPerQuarter;
    const auto hi = std::upper_bound(warp.begin(), warp.end(), time, [](double t, const WarpPoint& p) { return t < p.time; });
    const auto lo = hi - 1;
    const double span = hi->time - lo->time;
    const double x = span > 0 ? (time - lo->time) / span : 0.0;
    return lo->quarter + x * (hi->quarter - lo->quarter);
}

std::unique_ptr<ClipSet> ClipSet::build(const std::vector<Clip>& clips, const Groove& groove, float bendRange, const Tuning* tuning) {
    auto set = std::make_unique<ClipSet>();
    if (tuning && tuning->active()) {
        // The track retunes what it plays (clips, MIDI effects and live notes alike) from this table.
        set->tuned = true;
        set->mpe = true;
        for (int key = 0; key < 128; ++key) set->tunedPitch[static_cast<size_t>(key)] = tuning->sounds(key) ? static_cast<float>(tuning->pitch(key)) : -1.0f;  // under 0: silent
    }
    std::vector<Event> local;
    for (const auto& c : clips) {
        if (c.muted) continue;
        if (c.type == Clip::Type::Midi) {
            local.clear();
            if (set->events.size() >= kMaxEvents) continue;
            midiEvents(c, local, kMaxEvents - set->events.size(), bendRange);
            for (const auto& n : c.notes) set->mpe = set->mpe || !n.expression.empty();
            for (auto e : local) {
                e.quarter = groove.warp(e.quarter + c.start);
                set->events.push_back(e);
            }
        } else if (c.audio && c.stretch) {
            if (c.length <= 0 || c.sourceBpm <= 0) continue;
            AudioRegion r{c.start, c.audio.get(), c.sourceOffset, 0, c.gain, c.fadeIn, c.fadeOut};
            r.stretch = true;
            r.lengthQuarters = c.length;
            r.offsetQuarters = c.offset;
            r.loopQuarters = c.loopLength;
            r.framesPerQuarter = 60.0 / c.sourceBpm * c.audio->sampleRate;
            r.warp = c.warp;
            // The key: which source, where the clip sits, and where in the source it starts.
            uint64_t h = reinterpret_cast<uintptr_t>(c.audio.get());
            for (double v : {c.start, static_cast<double>(c.sourceOffset)}) {
                uint64_t bits;
                std::memcpy(&bits, &v, sizeof bits);
                h = (h ^ bits) * 0x100000001b3ull;
            }
            r.key = h;
            r.envelope = c.envelope;
            set->regions.push_back(std::move(r));
            set->sources.push_back(c.audio);
        } else if (c.audio) {
            int64_t frames = c.sourceFrames;
            if (frames <= 0) frames = static_cast<int64_t>(c.audio->numFrames()) - c.sourceOffset;
            if (frames <= 0) continue;
            AudioRegion r{c.start, c.audio.get(), c.sourceOffset, frames, c.gain, c.fadeIn, c.fadeOut};
            if (c.crossfade > 0.0) {
                // The tail under the next clip: more of the source, fading out over all of it.
                const int64_t rest = static_cast<int64_t>(c.audio->numFrames()) - c.sourceOffset - frames;
                const int64_t tail = std::min(rest, static_cast<int64_t>(c.crossfade * c.audio->sampleRate));
                if (tail > 0) {
                    r.frames += tail;
                    r.fadeOut = static_cast<double>(tail) / c.audio->sampleRate;
                }
            }
            r.envelope = c.envelope;
            set->regions.push_back(std::move(r));
            set->sources.push_back(c.audio);
        }
    }
    // At the same moment: note-offs, then controllers (so a new note starts
    // with the bend or CC set for it), then note-ons.
    auto order = [](uint8_t status) { return (status & 0xF0) == 0x80 ? 0 : (status & 0xF0) == 0x90 ? 2 : 1; };
    std::stable_sort(set->events.begin(), set->events.end(), [&](const Event& a, const Event& b) {
        if (a.quarter != b.quarter) return a.quarter < b.quarter;
        return order(a.status) < order(b.status);
    });
    return set;
}

// ------------------------------------------------------------------ Engine

Engine::Engine() {
    pending_.reserve(1024);
    spanMidi_.reserve(1024);
    midiOut_.reserve(4096);
    clockIds_.reserve(kMaxClocks);
    live_.store(new TrackList());
}

Engine::~Engine() {
    retired_.freeAll();
    delete cuePlan_.load();
    delete live_.load();
}

int Engine::addClock(const std::string& id, Clock clock) {
    std::lock_guard<std::mutex> lock(setupMutex_);
    if (numClocks() >= kMaxClocks) throw std::runtime_error("too many clocks");
    const int index = numClocks();
    clock.resetForSampleRate(sampleRate_);
    clocks_[static_cast<size_t>(index)] = clock;
    clockIds_.push_back(id);
    auto& v = views_[static_cast<size_t>(index)];
    v.bpm.store(clock.bpm());
    v.numerator.store(clock.meterAt(0.0).numerator);
    v.denominator.store(clock.meterAt(0.0).denominator);
    v.parent.store(-1);
    v.ratio.store(1.0);
    v.quarter.store(0.0);
    if (!prepared_) {
        activeClocks_.store(numClocks());
    } else {
        // Running: the audio thread places the new clock on the timeline.
        Command c;
        c.type = CommandType::ActivateClock;
        c.clock = index;
        send(c);
    }
    return index;
}

void Engine::publishTracks() {
    auto* next = new TrackList();
    next->tracks.reserve(owned_.size());
    for (auto& t : owned_) next->tracks.push_back(t.get());
    TrackList* old = live_.exchange(next, std::memory_order_acq_rel);
    retired_.retire(old);
}

int Engine::addTrack(std::unique_ptr<Track> track) {
    std::lock_guard<std::mutex> lock(setupMutex_);
    if (track->clockIndex() < 0 || track->clockIndex() >= numClocks())
        throw std::invalid_argument("track refers to a missing clock");
    track->inserts().setEpoch(&epoch_);
    if (prepared_) track->prepare(sampleRate_, maxBlock_, channels_);
    owned_.push_back(std::move(track));
    publishTracks();
    return numTracks() - 1;
}

void Engine::removeTrack(int index) {
    std::lock_guard<std::mutex> lock(setupMutex_);
    if (index < 0 || index >= numTracks()) return;
    Track* t = owned_[static_cast<size_t>(index)].release();
    owned_.erase(owned_.begin() + index);
    publishTracks();
    retired_.retire(t);
}

void Engine::moveTrack(int from, int to) {
    std::lock_guard<std::mutex> lock(setupMutex_);
    if (from < 0 || from >= numTracks() || to < 0 || to >= numTracks() || from == to) return;
    auto t = std::move(owned_[static_cast<size_t>(from)]);
    owned_.erase(owned_.begin() + from);
    owned_.insert(owned_.begin() + to, std::move(t));
    publishTracks();
}

void Engine::setTrackClips(int index, const std::vector<Clip>& clips, const Groove& groove, const Tuning* tuning) {
    if (index < 0 || index >= numTracks()) return;
    auto set = ClipSet::build(clips, groove, static_cast<float>(track(index).mpeBendRange.load(std::memory_order_relaxed)), tuning);
    for (const auto& r : set->regions)
        if (r.stretch) {
            track(index).ensureStretch();
            break;
        }
    ClipSet* old = track(index).clipsPointer().exchange(set.release(), std::memory_order_acq_rel);
    retired_.retire(old);
}

void Engine::setTrackArmed(int index, bool armed) {
    if (index < 0 || index >= numTracks()) return;
    Track& t = track(index);
    if (armed && !t.audioRecordRing().load()) {
        // Room for 20 seconds of stereo, drained every few tens of milliseconds.
        const auto frames = static_cast<size_t>(std::max(48000.0, sampleRate_) * 20.0);
        t.audioRecordRing().store(new AudioRing(2, frames), std::memory_order_release);
    }
    t.armed.store(armed);
}

int Engine::findClock(const std::string& id) const {
    for (size_t i = 0; i < clockIds_.size(); ++i)
        if (clockIds_[i] == id) return static_cast<int>(i);
    return -1;
}

int Engine::findTrack(const std::string& id) const {
    for (size_t i = 0; i < owned_.size(); ++i)
        if (owned_[i]->id() == id) return static_cast<int>(i);
    return -1;
}

void Engine::prepare(double sampleRate, int maxBlockSize, int numChannels) {
    std::lock_guard<std::mutex> lock(setupMutex_);
    sampleRate_ = sampleRate;
    maxBlock_ = maxBlockSize;
    channels_ = numChannels;
    // Preparing always happens while audio is stopped: start again from the top.
    playing_.store(false);
    recording_.store(false);
    position_.store(0);
    playStart_ = 0;
    cueSeen_ = nullptr;
    cueCur_ = cueQueued_ = -1;
    cueQueuedAt_ = cueWaitUntil_ = -1;
    pendLocate_ = pendLocateAt_ = pendStopAt_ = -1;
    const int n = numClocks();
    for (int i = 0; i < n; ++i)
        if (!clocks_[static_cast<size_t>(i)].isLinked()) clocks_[static_cast<size_t>(i)].resetForSampleRate(sampleRate);
    for (int i = 0; i < n; ++i)
        if (clocks_[static_cast<size_t>(i)].isLinked()) clocks_[static_cast<size_t>(i)].resetForSampleRate(sampleRate);
    activeClocks_.store(n);
    silence_.assign(static_cast<size_t>(std::max(1, maxBlockSize)), 0.0f);
    for (size_t i = 0; i < inKeyPtrs_.size(); ++i) {
        inKeyPtrs_[i] = {silence_.data(), silence_.data()};
        inKeyTaps_[i] = {inKeyPtrs_[i].data(), 2};
    }
    for (auto& t : owned_) t->prepare(sampleRate, maxBlockSize, numChannels);
    mixer_.prepare(sampleRate, maxBlockSize, numChannels);
    publishClockViews();
    tone_ = std::make_unique<TestTone>(440.0, 0.2f);
    tone_->prepare(sampleRate, maxBlockSize);
    toneBuf_.assign(numChannels, std::vector<float>(maxBlockSize, 0.0f));
    tonePtrs_.resize(numChannels);
    for (int c = 0; c < numChannels; ++c) tonePtrs_[c] = toneBuf_[c].data();
    prepared_ = true;
}

void Engine::setTempo(int clock, double bpm, int64_t atSample) {
    Command c;
    c.type = CommandType::SetTempo;
    c.clock = clock;
    c.value = bpm;
    c.atSample = atSample;
    send(c);
}

void Engine::setClockMap(int clock, std::unique_ptr<TimeMap> map) {
    if (clock < 0 || clock >= kMaxClocks || !map) return;
    Command c;
    c.type = CommandType::SetMap;
    c.clock = clock;
    c.map = map.get();
    maps_.push_back(std::move(map));
    if (!send(c)) maps_.pop_back();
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

void Engine::setKey(int clock, int root, int mask) {
    Command c;
    c.type = CommandType::SetKey;
    c.clock = clock;
    c.a = root;
    c.b = mask;
    send(c);
}

void Engine::setConcertPitch(int clock, double hz) {
    Command c;
    c.type = CommandType::SetConcertPitch;
    c.clock = clock;
    c.value = hz;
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

void Engine::locate(int64_t sample) {
    Command c;
    c.type = CommandType::Locate;
    c.s0 = std::max<int64_t>(0, sample);
    send(c);
}

void Engine::setLoop(bool enabled, int64_t startSample, int64_t endSample) {
    Command c;
    c.type = CommandType::SetLoop;
    c.a = enabled ? 1 : 0;
    c.s0 = std::max<int64_t>(0, startSample);
    c.s1 = std::max<int64_t>(c.s0, endSample);
    send(c);
}

void Engine::setCuePlan(std::unique_ptr<CuePlan> plan) {
    const CuePlan* old = cuePlan_.exchange(plan.release(), std::memory_order_acq_rel);
    if (old) retired_.retire(const_cast<CuePlan*>(old));
}

void Engine::cueJump(int step, CueWhen when, bool play) {
    Command c;
    c.type = CommandType::CueJump;
    c.a = step;
    c.b = static_cast<int>(when);
    c.other = play ? 1 : 0;
    send(c);
}

Engine::CueView Engine::cueView() const {
    CueView v;
    v.current = cueCurOut_.load(std::memory_order_relaxed);
    v.queued = cueQueuedOut_.load(std::memory_order_relaxed);
    v.queuedAt = cueQueuedAtOut_.load(std::memory_order_relaxed);
    v.waitLeft = cueWaitLeftOut_.load(std::memory_order_relaxed);
    return v;
}

// The step the playhead is in: the current one if it still is, else the
// first in play order that holds `sample`, else none.
int Engine::cueFind(int64_t sample) const {
    const CuePlan* plan = cuePlan_.load(std::memory_order_acquire);
    if (!plan) return -1;
    auto holds = [&](int i) {
        if (i < 0 || i >= static_cast<int>(plan->steps.size())) return false;
        const CueStep& st = plan->steps[static_cast<size_t>(i)];
        return st.start >= 0 && st.start <= sample && (st.end < 0 || sample < st.end);
    };
    if (holds(cueCur_)) return cueCur_;
    for (int i = 0; i < static_cast<int>(plan->steps.size()); ++i)
        if (holds(i)) return i;
    return -1;
}

void Engine::cueGoNow(int step, bool play) {
    const CuePlan* plan = cuePlan_.load(std::memory_order_acquire);
    if (!plan || step < 0 || step >= static_cast<int>(plan->steps.size())) return;
    const CueStep& st = plan->steps[static_cast<size_t>(step)];
    if (st.start < 0) return;
    cueWaitUntil_ = -1;
    cueQueued_ = -1;
    cueQueuedAt_ = -1;
    relocate(st.start);
    cueCur_ = step;
    if (!playing_.load()) {
        playStart_ = st.start;
        if (play) playing_.store(true);
    }
}

// The playhead reached the end of the current cue, or a queued jump's moment.
void Engine::cueArrive(int64_t at, int frameOffset) {
    const CuePlan* plan = cuePlan_.load(std::memory_order_acquire);
    if (!plan || !playing_.load()) return;
    if (cueQueued_ >= 0 && (cueQueuedAt_ < 0 || cueQueuedAt_ <= at)) {
        const int q = cueQueued_;
        cueGoNow(q, true);
        return;
    }
    if (cueCur_ < 0 || cueCur_ >= static_cast<int>(plan->steps.size())) return;
    const CueStep& st = plan->steps[static_cast<size_t>(cueCur_)];
    const int n = st.next >= 0 && st.next < static_cast<int>(plan->steps.size()) ? st.next : -1;
    switch (st.follow) {
        case CueFollow::Loop:
            relocate(st.loopStart >= 0 ? st.loopStart : st.start);
            return;
        case CueFollow::Next:
            if (n < 0) {
                pauseInPlace();
                cueCur_ = -1;
                return;
            }
            // Back to back on the timeline: play straight on, nothing to reset.
            if (plan->steps[static_cast<size_t>(n)].start != at) relocate(plan->steps[static_cast<size_t>(n)].start);
            cueCur_ = n;
            return;
        case CueFollow::Stop:
        case CueFollow::Wait:
            pauseInPlace();
            if (n < 0) {
                cueCur_ = -1;
                return;
            }
            relocate(plan->steps[static_cast<size_t>(n)].start);
            playStart_ = plan->steps[static_cast<size_t>(n)].start;
            cueCur_ = n;
            if (st.follow == CueFollow::Wait) cueWaitUntil_ = deviceSamples_ + frameOffset + std::max<int64_t>(0, st.wait);
            return;
    }
}

// Record was pressed with the playhead at `at` (playing): record from here,
// or wait for the punch-in point when it is still ahead.
void Engine::beginRecording(int64_t at) {
    const bool punch = punchOn_.load(std::memory_order_relaxed);
    if (punch && at < punchIn_.load(std::memory_order_relaxed)) {
        recordWaiting_.store(true, std::memory_order_release);
        return;
    }
    recordWaiting_.store(false, std::memory_order_release);
    punchActive_ = punch && at < punchOut_.load(std::memory_order_relaxed);
    recordStart_.store(at);
    recordWraps_.store(0, std::memory_order_relaxed);
    recording_.store(true, std::memory_order_release);
}

void Engine::endRecording(int64_t at) {
    recordEnd_.store(at);
    recording_.store(false, std::memory_order_release);
    recordPasses_.fetch_add(1);
    punchActive_ = false;
}

void Engine::cancelRecordWait() {
    recordWaiting_.store(false, std::memory_order_release);
    countInLeft_ = 0;
    countInLeftOut_.store(0, std::memory_order_relaxed);
}

// The count-in and the metronome: short sine clicks added to an output pair (outputs 1-2 unless setClick says otherwise).
void Engine::renderClicks(float* const* out, int numChannels, int numFrames, int64_t start, bool playing) {
    // Where in this span a click starts (-1: none), and whether it is a bar line.
    int hits[8];
    bool accents[8];
    int numHits = 0;
    auto hit = [&](int64_t offset, bool accent) {
        if (offset >= 0 && offset < numFrames && numHits < 8) {
            hits[numHits] = static_cast<int>(offset);
            accents[numHits++] = accent;
        }
    };
    if (!playing && countInLeft_ > 0 && countInBeat_ > 0) {
        const int64_t done = countInTotal_ - countInLeft_;
        auto beat = static_cast<int64_t>(std::ceil(static_cast<double>(done) / countInBeat_ - 1e-9));
        for (;; ++beat) {
            const auto at = static_cast<int64_t>(std::llround(static_cast<double>(beat) * countInBeat_));
            if (at >= countInTotal_ || at - done >= numFrames) break;
            hit(at - done, beat % countInBeatsPerBar_ == 0);
        }
    } else if (playing && metronome_.load(std::memory_order_relaxed) && !offlineRenderThread &&
               activeClocks_.load(std::memory_order_relaxed) > 0) {
        const Clock& clk = clocks_[static_cast<size_t>(std::min(clickClock_.load(std::memory_order_relaxed), activeClocks_.load(std::memory_order_relaxed) - 1))];
        // Every beat of the metronome's clock that starts in this span (meter changes included).
        // A beat belongs to the span its sample falls in, so none is lost or
        // played twice where a beat sits on a span boundary.
        double q = clk.quarterAt(start) - 1e-6;
        for (int guard = 0; guard < 8; ++guard) {
            bool barLine = false;
            const double beat = clk.nextBeat(q, barLine);
            const int64_t at = clk.sampleAt(beat) - start;
            if (at >= numFrames) break;
            hit(at, barLine);
            q = beat + 1e-6;
        }
    }
    if (numHits == 0 && clickEnv_ < 1e-4f) return;
    const float decay = std::exp(-1.0f / static_cast<float>(0.012 * sampleRate_));
    int next = 0;
    const int clickFirst = clickChannel_.load(std::memory_order_relaxed);
    const float clickLevel = clickLevel_.load(std::memory_order_relaxed);
    for (int i = 0; i < numFrames; ++i) {
        if (next < numHits && hits[next] == i) {
            clickStep_ = 2.0 * 3.14159265358979323846 * (accents[next] ? 1760.0 : 1175.0) / sampleRate_;
            clickGain_ = accents[next] ? 0.5f : 0.35f;
            clickPhase_ = 0.0;
            clickEnv_ = 1.0f;
            ++next;
        }
        if (clickEnv_ < 1e-4f) continue;
        const float v = static_cast<float>(std::cos(clickPhase_)) * clickEnv_ * clickGain_;
        clickPhase_ += clickStep_;
        clickEnv_ *= decay;
        for (int c = clickFirst; c < std::min(numChannels, clickFirst + 2); ++c) out[c][i] += v * clickLevel;
    }
}

void Engine::doStop() {
    pendStopAt_ = -1;
    cancelRecordWait();
    if (recording_.load()) endRecording(position_.load(std::memory_order_relaxed));
    if (playing_.load()) {
        playing_.store(false);
        relocate(playStart_);
    } else {
        playStart_ = 0;
        relocate(0);
    }
    stopNotes_ = true;
    cueCur_ = cueFind(position_.load(std::memory_order_relaxed));
}

// After the playhead jumped (a loop or a cue's follow action), timed jumps
// and quantized actions wait for the next boundary from the new place.
void Engine::requantize() {
    const int64_t pos = position_.load(std::memory_order_relaxed);
    if (pendStopAt_ >= 0) pendStopAt_ = nextQuantum(pos);
    if (pendLocateAt_ >= 0) pendLocateAt_ = nextQuantum(pos);
    if (cueQueued_ >= 0 && cueQueuedAt_ >= 0)
        cueQueuedAt_ = cueQueuedBar_ && activeClocks_.load(std::memory_order_relaxed) > 0 ? clocks_[0].nextBarSample(pos)
                                                                                          : nextQuantum(pos);
}

// When a quantized action waiting at `sample` happens: the next grid boundary,
// or the end of the cue or the loop pass playing, whichever is first (a short
// vamp may never reach a 4-bar line on the timeline, but its end is musical).
int64_t Engine::nextQuantum(int64_t sample) const {
    int64_t at = gridQuantum(sample);
    if (const CuePlan* plan = cuePlan_.load(std::memory_order_acquire);
        plan && cueCur_ >= 0 && cueCur_ < static_cast<int>(plan->steps.size())) {
        const int64_t end = plan->steps[static_cast<size_t>(cueCur_)].end;
        if (end > sample) at = std::min(at, end);
    }
    if (loopOn_.load(std::memory_order_relaxed) && loopEnd_.load(std::memory_order_relaxed) > sample &&
        loopStart_.load(std::memory_order_relaxed) <= sample)
        at = std::min(at, loopEnd_.load(std::memory_order_relaxed));
    return at;
}

// The next launch-quantize grid line at or after `sample`, on the first clock.
int64_t Engine::gridQuantum(int64_t sample) const {
    const int mode = quantize_.load(std::memory_order_relaxed);
    if (mode <= 0 || activeClocks_.load(std::memory_order_relaxed) <= 0) return sample;
    const Clock& c = clocks_[0];
    const double q = c.quarterAt(sample);
    if (mode <= 2) {
        const double step = mode == 1 ? 1.0 : 2.0;
        return c.sampleAt(std::ceil(q / step - 1e-9) * step);
    }
    const int bars = 1 << (mode - 3);  // 1, 2, 4, 8
    double b = c.nextBarAtOrAfter(q);
    for (int i = 0; i < 16; ++i) {
        const int index = c.map() ? c.map()->barAt(b)
                                  : static_cast<int>(std::floor(b / c.meter().quartersPerBar() + 1e-9));
        if (index % bars == 0) break;
        b = c.nextBarAtOrAfter(b + 1e-6);
    }
    return c.sampleAt(b);
}

// A timeline sample pulled back to the start of its quantize step (its bar,
// or its group of bars, or its note) on the first clock, so a quantized jump
// lands in time. Linked first clocks are left alone.
int64_t Engine::snapToQuantum(int64_t sample) const {
    const int mode = quantize_.load(std::memory_order_relaxed);
    if (mode <= 0 || activeClocks_.load(std::memory_order_relaxed) <= 0) return sample;
    const Clock& c = clocks_[0];
    if (c.isLinked()) return sample;
    const double q = c.timelineQuarter(sample);
    double snapped;
    if (mode <= 2) {
        const double step = mode == 1 ? 1.0 : 2.0;
        snapped = std::floor(q / step + 1e-9) * step;
    } else {
        const int bars = 1 << (mode - 3);
        snapped = c.barStartAtOrBefore(q);
        for (int i = 0; i < 16 && snapped > 0; ++i) {
            const int index = c.map() ? c.map()->barAt(snapped)
                                      : static_cast<int>(std::floor(snapped / c.meter().quartersPerBar() + 1e-9));
            if (index % bars == 0) break;
            snapped = c.barStartAtOrBefore(snapped - 1e-6);
        }
    }
    const double seconds = c.map() && !c.map()->constantTempo() ? c.map()->secondsAt(snapped) : snapped * 60.0 / c.bpm();
    return std::max<int64_t>(0, static_cast<int64_t>(std::llround(seconds * sampleRate_)));
}

Engine::PendingView Engine::pending() const {
    PendingView v;
    v.kind = pendKindOut_.load(std::memory_order_relaxed);
    v.at = pendAtOut_.load(std::memory_order_relaxed);
    v.target = pendTargetOut_.load(std::memory_order_relaxed);
    return v;
}

void Engine::publishCues() {
    pendKindOut_.store(pendStopAt_ >= 0 ? 2 : (pendLocateAt_ >= 0 ? 1 : 0), std::memory_order_relaxed);
    pendAtOut_.store(pendStopAt_ >= 0 ? pendStopAt_ : pendLocateAt_, std::memory_order_relaxed);
    pendTargetOut_.store(pendLocate_, std::memory_order_relaxed);
    cueCurOut_.store(cueCur_, std::memory_order_relaxed);
    cueQueuedOut_.store(cueQueued_, std::memory_order_relaxed);
    cueQueuedAtOut_.store(cueQueued_ >= 0 ? cueQueuedAt_ : -1, std::memory_order_relaxed);
    cueWaitLeftOut_.store(cueWaitUntil_ >= 0 ? std::max<int64_t>(0, cueWaitUntil_ - deviceSamples_) : -1,
                          std::memory_order_relaxed);
}

void Engine::record(bool on) {
    Command c;
    c.type = CommandType::Record;
    c.a = on ? 1 : 0;
    send(c);
}

void Engine::collectGarbage() {
    for (auto& t : owned_) t->collectGarbage();
    while (auto m = retiredMaps_.pop())
        std::erase_if(maps_, [p = *m](const std::unique_ptr<TimeMap>& x) { return x.get() == p; });
    retired_.collect();
    mixer_.collectGarbage();
}

Engine::ClockView Engine::clockView(int i) const {
    ClockView v;
    if (i < 0 || i >= kMaxClocks) return v;
    const auto& a = views_[static_cast<size_t>(i)];
    v.quarter = a.quarter.load(std::memory_order_relaxed);
    v.bpm = a.bpm.load(std::memory_order_relaxed);
    v.numerator = a.numerator.load(std::memory_order_relaxed);
    v.denominator = a.denominator.load(std::memory_order_relaxed);
    v.parent = a.parent.load(std::memory_order_relaxed);
    v.ratio = a.ratio.load(std::memory_order_relaxed);
    return v;
}

void Engine::publishClockViews() {
    const int n = activeClocks_.load(std::memory_order_relaxed);
    const int64_t pos = position_.load(std::memory_order_relaxed);
    for (int i = 0; i < n; ++i) {
        const Clock& c = clocks_[static_cast<size_t>(i)];
        auto& v = views_[static_cast<size_t>(i)];
        const double q = c.quarterAt(pos);
        const Meter m = c.meterAt(q);
        v.quarter.store(q, std::memory_order_relaxed);
        v.bpm.store(c.bpmAt(pos), std::memory_order_relaxed);
        v.numerator.store(m.numerator, std::memory_order_relaxed);
        v.denominator.store(m.denominator, std::memory_order_relaxed);
        v.parent.store(c.parent() ? static_cast<int>(c.parent() - clocks_.data()) : -1, std::memory_order_relaxed);
        v.ratio.store(c.linkRatio(), std::memory_order_relaxed);
    }
}

// Puts every clock at a timeline sample as if it had run at its current
// tempo from the start: free clocks from quarter 0 at sample 0, linked clocks
// at their parent's position times the ratio.
void Engine::relocate(int64_t sample) {
    // Commands still waiting were meant for the timeline being left: apply
    // them now rather than at a sample that no longer means the same thing.
    const int64_t here = position_.load(std::memory_order_relaxed);
    for (const auto& cmd : pending_) applyCommand(cmd, here);
    pending_.clear();
    const int n = activeClocks_.load(std::memory_order_relaxed);
    for (int i = 0; i < n; ++i) {
        Clock& c = clocks_[static_cast<size_t>(i)];
        if (!c.isLinked()) c.locate(c.timelineQuarter(sample), sample);
    }
    // Parents before children: repeat until every chain is settled.
    for (int pass = 0; pass < n; ++pass)
        for (int i = 0; i < n; ++i) {
            Clock& c = clocks_[static_cast<size_t>(i)];
            if (c.isLinked()) c.locate(c.parent()->quarterAt(sample) * c.linkRatio(), sample);
        }
    position_.store(sample, std::memory_order_relaxed);
    if (TrackList* list = live_.load(std::memory_order_acquire))
        for (Track* t : list->tracks) t->resetPosition();
    stopNotes_ = true;
}

void Engine::applyCommand(const Command& c, int64_t at) {
    const bool validClock = c.clock >= 0 && c.clock < activeClocks_.load(std::memory_order_relaxed);
    switch (c.type) {
        case CommandType::Play:
            if (countInLeft_ > 0) cancelRecordWait();  // Play during a count-in: just play
            if (!playing_.load()) {
                playStart_ = position_.load(std::memory_order_relaxed);
                playing_.store(true);
                cueWaitUntil_ = -1;
                cueCur_ = cueFind(playStart_);
            } else {
                pendStopAt_ = -1;  // Play while a quantized stop waits: keep playing
            }
            break;
        case CommandType::Stop:
            cueQueued_ = -1;
            cueQueuedAt_ = -1;
            pendLocate_ = pendLocateAt_ = -1;
            if (cueWaitUntil_ >= 0 && !playing_.load()) {
                // Stopping during a cue's wait only cancels the wait.
                cueWaitUntil_ = -1;
                break;
            }
            cueWaitUntil_ = -1;
            if (c.b == 0 && playing_.load() && quantize_.load(std::memory_order_relaxed) > 0 && pendStopAt_ < 0) {
                // Launch quantize: stop on the next boundary (a second Stop stops now).
                pendStopAt_ = nextQuantum(position_.load(std::memory_order_relaxed));
                break;
            }
            doStop();
            break;
        case CommandType::Locate:
            if (playing_.load() && quantize_.load(std::memory_order_relaxed) > 0) {
                pendLocate_ = snapToQuantum(c.s0);
                pendLocateAt_ = nextQuantum(position_.load(std::memory_order_relaxed));
                cueQueued_ = -1;
                cueQueuedAt_ = -1;
                break;
            }
            relocate(c.s0);
            if (!playing_.load()) playStart_ = c.s0;
            pendLocate_ = pendLocateAt_ = -1;
            cueQueued_ = -1;
            cueQueuedAt_ = -1;
            cueWaitUntil_ = -1;
            cueCur_ = cueFind(c.s0);
            break;
        case CommandType::CueJump: {
            const auto when = static_cast<CueWhen>(c.b);
            const CuePlan* plan = cuePlan_.load(std::memory_order_acquire);
            if (!plan || c.a < 0 || c.a >= static_cast<int>(plan->steps.size())) break;
            if (playing_.load() && when == CueWhen::Now && quantize_.load(std::memory_order_relaxed) > 0) {
                cueQueued_ = c.a;  // launch quantize: on the next boundary
                cueQueuedAt_ = nextQuantum(position_.load(std::memory_order_relaxed));
                cueQueuedBar_ = false;
                pendLocate_ = pendLocateAt_ = -1;
            } else if (!playing_.load() || when == CueWhen::Now) {
                cueGoNow(c.a, c.other != 0 || playing_.load());
            } else if (when == CueWhen::Bar && activeClocks_.load(std::memory_order_relaxed) > 0) {
                cueQueued_ = c.a;
                cueQueuedAt_ = clocks_[0].nextBarSample(position_.load(std::memory_order_relaxed));
                cueQueuedBar_ = true;
            } else if (cueCur_ >= 0 && cueCur_ < static_cast<int>(plan->steps.size()) &&
                       plan->steps[static_cast<size_t>(cueCur_)].end >= 0) {
                cueQueued_ = c.a;
                cueQueuedAt_ = -1;
            } else {
                cueGoNow(c.a, true);  // no cue end to wait for
            }
            break;
        }
        case CommandType::CueCancel:
            pendLocate_ = pendLocateAt_ = pendStopAt_ = -1;
            cueQueued_ = -1;
            cueQueuedAt_ = -1;
            cueWaitUntil_ = -1;
            break;
        case CommandType::SetLoop:
            loopStart_.store(c.s0);
            loopEnd_.store(c.s1);
            loopOn_.store(c.a != 0 && c.s1 > c.s0);
            break;
        case CommandType::Record:
            if (c.a && !recording_.load() && !recordWaiting_.load(std::memory_order_relaxed)) {
                const int bars = countInBars_.load(std::memory_order_relaxed);
                if (!playing_.load() && bars > 0 && activeClocks_.load(std::memory_order_relaxed) > 0) {
                    // Count in first: the playhead waits while the bars click by.
                    const Clock& clk = clocks_[static_cast<size_t>(std::min(clickClock_.load(std::memory_order_relaxed), activeClocks_.load(std::memory_order_relaxed) - 1))];
                    const int64_t pos = position_.load(std::memory_order_relaxed);
                    const Meter meter = clk.meterAt(clk.quarterAt(pos));
                    const double beatQuarters = 4.0 / std::max(1, meter.denominator);
                    countInBeat_ = sampleRate_ * 60.0 / std::max(1.0, clk.bpmAt(pos)) * beatQuarters;
                    countInBeatsPerBar_ = std::max(1, meter.numerator);
                    countInTotal_ = static_cast<int64_t>(std::llround(countInBeat_ * countInBeatsPerBar_ * bars));
                    countInLeft_ = countInTotal_;
                    countInTotalOut_.store(countInTotal_, std::memory_order_relaxed);
                    countInLeftOut_.store(countInLeft_, std::memory_order_relaxed);
                    recordWaiting_.store(true, std::memory_order_release);
                } else {
                    if (!playing_.load()) {
                        playStart_ = position_.load(std::memory_order_relaxed);
                        playing_.store(true);
                    }
                    beginRecording(position_.load(std::memory_order_relaxed));
                }
            } else if (!c.a) {
                cancelRecordWait();
                if (recording_.load()) endRecording(at);
            }
            break;
        case CommandType::ActivateClock:
            if (c.clock == activeClocks_.load(std::memory_order_relaxed) && c.clock < kMaxClocks) {
                Clock& clk = clocks_[static_cast<size_t>(c.clock)];
                const int64_t pos = position_.load(std::memory_order_relaxed);
                clk.locate(clk.timelineQuarter(pos), pos);
                activeClocks_.store(c.clock + 1);
            }
            break;
        case CommandType::SetTempo:
            if (validClock && c.value > 0) clocks_[static_cast<size_t>(c.clock)].setTempo(c.value, at);
            break;
        case CommandType::Link:
            if (validClock && c.other >= 0 && c.other < activeClocks_.load(std::memory_order_relaxed) &&
                c.other != c.clock && c.value > 0) {
                // Refuse links that would form a cycle.
                const Clock* p = &clocks_[static_cast<size_t>(c.other)];
                bool cycle = false;
                while (p) {
                    if (p == &clocks_[static_cast<size_t>(c.clock)]) {
                        cycle = true;
                        break;
                    }
                    p = p->parent();
                }
                if (!cycle)
                    clocks_[static_cast<size_t>(c.clock)].linkTo(clocks_[static_cast<size_t>(c.other)], c.value, at);
            }
            break;
        case CommandType::Unlink:
            if (validClock) clocks_[static_cast<size_t>(c.clock)].unlink(at);
            break;
        case CommandType::SetMeter:
            if (validClock && c.a > 0 && c.b > 0) clocks_[static_cast<size_t>(c.clock)].setMeter({c.a, c.b});
            break;
        case CommandType::SetKey:
            if (validClock) clocks_[static_cast<size_t>(c.clock)].setKey(c.a, static_cast<uint16_t>(c.b));
            break;
        case CommandType::SetConcertPitch:
            if (validClock) clocks_[static_cast<size_t>(c.clock)].setA4(c.value);
            break;
        case CommandType::SetMap:
            if (validClock) {
                Clock& clk = clocks_[static_cast<size_t>(c.clock)];
                const TimeMap* old = clk.map();
                clk.setMap(c.map, at);
                if (old && old != c.map) retiredMaps_.push(old);
            } else {
                retiredMaps_.push(c.map);
            }
            break;
    }
}

void Engine::renderSpan(const TrackList& list, float* const* out, int numChannels, int offset, int numFrames,
                        int64_t start, const float* const* in, int numInputs, std::span<const MidiEvent> midiIn,
                        int midiOffset) {
    (void)midiOffset;
    if (numFrames <= 0) return;
    const bool playing = playing_.load(std::memory_order_relaxed);
    const bool recording = recording_.load(std::memory_order_relaxed);
    const bool stopNotes = stopNotes_;
    stopNotes_ = false;

    // Input for this span: audio pointers moved to the span, MIDI rebased.
    const float* inPtrs[32];
    const int nIn = std::min(numInputs, 32);
    for (int c = 0; c < nIn; ++c) inPtrs[c] = in[c] + offset;
    // The same inputs as sidechain keys, for effects that listen to one.
    for (int c = 0; c < kMaxKeyInputs; ++c) {
        const float* p = c < nIn && in[c] ? inPtrs[c] : silence_.data();
        inKeyPtrs_[static_cast<size_t>(c)] = {p, p};
    }
    spanMidi_.clear();
    for (const auto& m : midiIn) {
        const int o = m.offset - offset;
        if (o >= 0 && o < numFrames && spanMidi_.size() < spanMidi_.capacity()) {
            MidiEvent e = m;
            e.offset = o;
            spanMidi_.push_back(e);
        }
    }
    EngineInput input;
    input.audio = nIn > 0 ? inPtrs : nullptr;
    input.numChannels = nIn;
    input.midi = spanMidi_;

    const int activeClocks = activeClocks_.load(std::memory_order_relaxed);
    const int outClock = midiClockOut_.load(std::memory_order_relaxed);
    if (outClock != clockOutFor_) {
        clockOut_.reset();
        clockOutFor_ = outClock;
    }
    if (outClock >= 0 && outClock < activeClocks)
        clockOut_.span(clocks_[static_cast<size_t>(outClock)], start, numFrames, playing, offset);
    const int tcFps = timecodeFps_.load(std::memory_order_relaxed);
    if (tcFps != timecodeFor_) {
        timecodeOut_.reset();
        timecodeFor_ = tcFps;
    }
    if (tcFps > 0 && !offlineRenderThread)
        timecodeOut_.span(clockOut_.buffer(), start, numFrames, playing, sampleRate_, tcFps,
                          timecodeOffset_.load(std::memory_order_relaxed), offset);
    mixer_.beforeRender(list.tracks, clocks_.data(), activeClocks, start, numFrames, playing);
    // Tracks that are a sidechain key for others render first (see
    // Track::renderPass), so every listener hears this same span.
    int lastPass = 0;
    for (Track* t : list.tracks) lastPass = std::max(lastPass, t->renderPass.load(std::memory_order_relaxed));
    lastPass = std::min(lastPass, kMaxRenderPasses - 1);
    for (int pass = 0; pass <= lastPass; ++pass) {
        for (Track* t : list.tracks) {
            if (std::clamp(t->renderPass.load(std::memory_order_relaxed), 0, lastPass) != pass) continue;
            const int ci = t->clockIndex();
            if (ci < 0 || ci >= activeClocks) continue;
            const Clock& clk = clocks_[static_cast<size_t>(ci)];
            const auto began = std::chrono::steady_clock::now();
            t->render(clk, start, numFrames, playing, stopNotes, input, recording && t->armed.load(std::memory_order_relaxed));
            t->addRenderSeconds(std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count());
            t->collectOutgoing(offset, midiOut_);
        }
    }
    // Gain, pan, mute and solo, sends, buses, automation and delay compensation.
    float* outAt[32];
    const int nOut = std::min(numChannels, 32);
    for (int c = 0; c < nOut; ++c) outAt[c] = out[c] + offset;
    mixer_.mix(list.tracks, clocks_.data(), activeClocks, outAt, nOut, numFrames, start, playing);
    renderClicks(outAt, nOut, numFrames, start, playing);
    if (testTone.load(std::memory_order_relaxed)) {
        for (auto& b : toneBuf_) std::fill_n(b.data(), numFrames, 0.0f);
        tone_->process(tonePtrs_.data(), static_cast<int>(tonePtrs_.size()), numFrames, {}, TimeInfo{});
        for (int c = 0; c < std::min(numChannels, channels_); ++c)
            for (int i = 0; i < numFrames; ++i) out[c][offset + i] += tonePtrs_[c][i];
    }
}

void Engine::process(float* const* out, int numChannels, int numFrames) {
    process(nullptr, 0, out, numChannels, numFrames, {});
}

void Engine::process(const float* const* in, int numInputs, float* const* out, int numOutputs, int numFrames,
                     std::span<const MidiEvent> midiIn) {
    epoch_.enter();
    const TrackList* list = live_.load(std::memory_order_acquire);
    for (int c = 0; c < numOutputs; ++c) std::fill_n(out[c], numFrames, 0.0f);
    clockOut_.beginBlock();
    midiOut_.clear();
    followMidiClock(midiIn);
    followMidiTimecode(midiIn, numFrames);
    followLtc(in, numInputs, numFrames);
    followExternalClock(numFrames);

    // A new cue plan: forget what was queued for the old one and find where
    // the playhead is in the new one.
    if (const CuePlan* plan = cuePlan_.load(std::memory_order_acquire); plan != cueSeen_) {
        cueSeen_ = plan;
        cueQueued_ = -1;
        cueQueuedAt_ = -1;
        if (!plan) cueWaitUntil_ = -1;
        cueCur_ = cueFind(position_.load(std::memory_order_relaxed));
    }

    int done = 0;
    while (done < numFrames) {
        const int chunk = std::min(numFrames - done, maxBlock_);

        // A cue's wait is over: play.
        if (cueWaitUntil_ >= 0 && deviceSamples_ + done >= cueWaitUntil_) {
            cueWaitUntil_ = -1;
            if (!playing_.load()) {
                playStart_ = position_.load(std::memory_order_relaxed);
                playing_.store(true);
            }
        }

        // Collect new commands. Transport commands apply at the chunk start;
        // the rest resolve "as soon as possible" and "next bar" to a sample.
        while (auto c = commands_.pop()) {
            Command cmd = *c;
            switch (cmd.type) {
                case CommandType::Play:
                case CommandType::Stop:
                case CommandType::Locate:
                case CommandType::SetLoop:
                case CommandType::Record:
                case CommandType::ActivateClock:
                case CommandType::CueJump:
                case CommandType::CueCancel:
                    applyCommand(cmd, position_.load(std::memory_order_relaxed));
                    continue;
                default:
                    break;
            }
            if (pending_.size() >= pending_.capacity()) continue;
            const int64_t now = position_.load(std::memory_order_relaxed);
            if (cmd.atSample < 0) {
                if (cmd.type == CommandType::Link && cmd.other >= 0 &&
                    cmd.other < activeClocks_.load(std::memory_order_relaxed) && playing_.load(std::memory_order_relaxed))
                    cmd.atSample = clocks_[static_cast<size_t>(cmd.other)].nextBarSample(now);
                else
                    cmd.atSample = now;
            }
            pending_.push_back(cmd);
        }

        // `t` walks the timeline through this chunk. When stopped, rendering
        // stays at the playhead but timed commands still come due.
        bool playing = playing_.load(std::memory_order_relaxed);
        int64_t t = position_.load(std::memory_order_relaxed);
        int off = done;
        const int chunkStart = done;
        int remaining = chunk;
        while (remaining > 0) {
            const int64_t spanEnd = t + remaining;
            int64_t nextAt = spanEnd;
            size_t nextIdx = pending_.size();
            for (size_t i = 0; i < pending_.size(); ++i) {
                const int64_t at = std::max(pending_[i].atSample, t);
                if (at < spanEnd && (nextIdx == pending_.size() || at < nextAt)) {
                    nextAt = at;
                    nextIdx = i;
                }
            }
            const int64_t le = loopEnd_.load(std::memory_order_relaxed);
            // Recording loops too: each pass becomes a take (see Session::finishTakes).
            const bool looping = playing && loopOn_.load(std::memory_order_relaxed) && t < le;
            bool loopHit = false;
            if (looping && le <= nextAt) {
                // A command due exactly at the loop end still applies first.
                if (le < nextAt) nextIdx = pending_.size();
                nextAt = le;
                loopHit = true;
            }
            // The end of the current cue, or a queued cue jump's moment (cues
            // win over the transport loop when both fall on one sample).
            bool cueHit = false;
            if (playing) {
                if (const CuePlan* plan = cuePlan_.load(std::memory_order_acquire)) {
                    // Whichever comes first: a timed jump, or the cue's end
                    // (where its follow action runs, or an "end" jump).
                    int64_t cb = -1;
                    if (cueCur_ >= 0 && cueCur_ < static_cast<int>(plan->steps.size())) {
                        const int64_t end = plan->steps[static_cast<size_t>(cueCur_)].end;
                        if (end >= 0 && t < end) cb = end;
                    }
                    if (cueQueued_ >= 0 && cueQueuedAt_ >= 0) {
                        const int64_t qa = std::max(cueQueuedAt_, t);
                        cb = cb < 0 ? qa : std::min(cb, qa);
                    }
                    if (cb >= 0 && cb <= nextAt) {
                        if (cb < nextAt) nextIdx = pending_.size();
                        nextAt = cb;
                        cueHit = true;
                        loopHit = false;
                    }
                }
            }
            // A quantized stop or locate waiting for its boundary.
            bool quantHit = false;
            if (playing && (pendStopAt_ >= 0 || pendLocateAt_ >= 0)) {
                int64_t qb = pendStopAt_ >= 0 ? pendStopAt_ : pendLocateAt_;
                if (pendStopAt_ >= 0 && pendLocateAt_ >= 0) qb = std::min(pendStopAt_, pendLocateAt_);
                qb = std::max(qb, t);
                if (qb <= nextAt) {
                    cueHit = cueHit && qb == nextAt;
                    if (qb < nextAt) nextIdx = pending_.size();
                    nextAt = qb;
                    quantHit = true;
                    loopHit = false;
                }
            }
            // Punch: drop into record at the punch-in point, out of it at punch-out.
            bool punchInHit = false, punchOutHit = false;
            if (playing && punchOn_.load(std::memory_order_relaxed)) {
                int64_t pb = -1;
                if (recordWaiting_.load(std::memory_order_relaxed)) {
                    pb = punchIn_.load(std::memory_order_relaxed);
                    punchInHit = pb >= t && pb <= nextAt;
                } else if (punchActive_ && recording_.load(std::memory_order_relaxed)) {
                    pb = punchOut_.load(std::memory_order_relaxed);
                    punchOutHit = pb >= t && pb <= nextAt;
                }
                if ((punchInHit || punchOutHit) && pb < nextAt) {
                    nextIdx = pending_.size();
                    nextAt = pb;
                    loopHit = cueHit = quantHit = false;
                }
            }
            // The end of a count-in, while the playhead still stands.
            bool countHit = false;
            if (!playing && countInLeft_ > 0 && t + countInLeft_ <= nextAt) {
                if (t + countInLeft_ < nextAt) nextIdx = pending_.size();
                nextAt = t + countInLeft_;
                countHit = true;
            }
            const int n = static_cast<int>(nextAt - t);
            renderSpan(*list, out, numOutputs, off, n, playing ? t : position_.load(std::memory_order_relaxed), in,
                       numInputs, midiIn, chunkStart);
            off += n;
            remaining -= n;
            t = nextAt;
            if (playing) position_.store(t, std::memory_order_relaxed);
            if (!playing && countInLeft_ > 0) {
                countInLeft_ = std::max<int64_t>(0, countInLeft_ - n);
                countInLeftOut_.store(countInLeft_, std::memory_order_relaxed);
            }
            if (nextIdx != pending_.size()) {
                const Command cmd = pending_[nextIdx];
                pending_.erase(pending_.begin() + static_cast<long>(nextIdx));
                applyCommand(cmd, t);
            }
            if (punchInHit && playing_.load(std::memory_order_relaxed) && recordWaiting_.load(std::memory_order_relaxed))
                beginRecording(t);
            if (punchOutHit && recording_.load(std::memory_order_relaxed)) endRecording(t);
            if (countHit && countInLeft_ == 0 && recordWaiting_.load(std::memory_order_relaxed) &&
                !playing_.load(std::memory_order_relaxed)) {
                // The count-in is over: play from the playhead, recording (or
                // waiting for the punch-in point when that is still ahead).
                t = position_.load(std::memory_order_relaxed);
                playStart_ = t;
                playing_.store(true);
                cueWaitUntil_ = -1;
                cueCur_ = cueFind(t);
                beginRecording(t);
                playing = true;
            }
            if (loopHit && playing_.load(std::memory_order_relaxed)) {
                const int64_t ls = loopStart_.load(std::memory_order_relaxed);
                if (recording_.load(std::memory_order_relaxed)) recordWraps_.fetch_add(1, std::memory_order_relaxed);
                relocate(ls);
                t = ls;
                cueCur_ = cueFind(ls);
                requantize();
            }
            if (quantHit && playing_.load(std::memory_order_relaxed)) {
                if (pendStopAt_ >= 0 && pendStopAt_ <= t) {
                    pendLocate_ = pendLocateAt_ = -1;
                    doStop();
                    cueHit = false;
                } else if (pendLocateAt_ >= 0 && pendLocateAt_ <= t) {
                    const int64_t to = pendLocate_;
                    pendLocate_ = pendLocateAt_ = -1;
                    relocate(to);
                    cueCur_ = cueFind(to);
                    cueHit = false;
                }
                playing = playing_.load(std::memory_order_relaxed);
                t = position_.load(std::memory_order_relaxed);
            }
            if (cueHit) {
                const int64_t before = position_.load(std::memory_order_relaxed);
                cueArrive(t, off);
                if (position_.load(std::memory_order_relaxed) != before) requantize();
                // A cue may have stopped the transport for the rest of the chunk.
                playing = playing_.load(std::memory_order_relaxed);
                t = position_.load(std::memory_order_relaxed);
            }
        }
        done += chunk;
    }

    deviceSamples_ += numFrames;
    publishCues();
    {
        const double wall =
            std::chrono::duration<double, std::milli>(std::chrono::system_clock::now().time_since_epoch()).count();
        timingSeq_.fetch_add(1, std::memory_order_acq_rel);
        timingSample_.store(position_.load(std::memory_order_relaxed), std::memory_order_relaxed);
        timingWall_.store(wall, std::memory_order_relaxed);
        timingPlaying_.store(playing_.load(std::memory_order_relaxed), std::memory_order_relaxed);
        timingSeq_.fetch_add(1, std::memory_order_acq_rel);
    }
    if (ExternalClock* ext = external_.load(std::memory_order_acquire)) {
        const bool now = playing_.load(std::memory_order_relaxed);
        if (now != externalPlaying_) {
            externalPlaying_ = now;
            const int ci = externalClockIndex_.load(std::memory_order_relaxed);
            const double q = ci >= 0 && ci < activeClocks_.load(std::memory_order_relaxed)
                                 ? clocks_[static_cast<size_t>(ci)].quarterAt(position_.load(std::memory_order_relaxed))
                                 : 0.0;
            ext->transportChanged(now, q);
        }
    }
    publishClockViews();
    if (numFrames > 0) {
        const double budget = static_cast<double>(numFrames) / sampleRate_;
        // About a tenth of a second of blocks, whatever the block size.
        const auto smoothing = static_cast<float>(std::exp(-budget / 0.1));
        for (Track* tr : list->tracks) tr->finishLoad(budget, smoothing);
    }
    epoch_.leave();
}

void Track::finishLoad(double budgetSeconds, float smoothing) {
    const auto l = static_cast<float>(renderSeconds_ / budgetSeconds);
    renderSeconds_ = 0.0;
    load.store(load.load(std::memory_order_relaxed) * smoothing + l * (1.0f - smoothing), std::memory_order_relaxed);
    if (l > peakLoad.load(std::memory_order_relaxed)) peakLoad.store(l, std::memory_order_relaxed);
}

Engine::Timing Engine::timing() const {
    Timing t;
    for (int tries = 0; tries < 100; ++tries) {
        const uint32_t a = timingSeq_.load(std::memory_order_acquire);
        if (a & 1u) continue;
        t.sample = timingSample_.load(std::memory_order_relaxed);
        t.wallMs = timingWall_.load(std::memory_order_relaxed);
        t.playing = timingPlaying_.load(std::memory_order_relaxed);
        if (timingSeq_.load(std::memory_order_acquire) == a) break;
    }
    return t;
}

void Engine::pauseInPlace() {
    cancelRecordWait();
    if (recording_.load()) endRecording(position_.load(std::memory_order_relaxed));
    if (playing_.load()) {
        playing_.store(false);
        playStart_ = position_.load(std::memory_order_relaxed);
        stopNotes_ = true;
    }
}

void Engine::followMidiClock(std::span<const MidiEvent> midiIn) {
    const int ci = midiClockIn_.load(std::memory_order_relaxed);
    if (ci != clockInFor_) {
        clockIn_.reset();
        clockInFor_ = ci;
        midiInBpm_.store(0.0, std::memory_order_relaxed);
    }
    if (ci < 0 || ci >= activeClocks_.load(std::memory_order_relaxed)) return;
    Clock& clock = clocks_[static_cast<size_t>(ci)];
    for (const auto& m : midiIn) {
        if (!midisync::isRealtime(m.status) && m.status != midisync::kSongPosition) continue;
        const bool playing = playing_.load(std::memory_order_relaxed);
        const int64_t pos = position_.load(std::memory_order_relaxed);
        const int64_t at = playing ? pos + m.offset : pos;
        const auto a = clockIn_.feed(m.status, m.data1, m.data2, deviceSamples_ + m.offset, sampleRate_,
                                     clock.quarterAt(at), playing);
        using K = MidiClockFollower::Action::Kind;
        switch (a.kind) {
            case K::SetTempo:
                if (pending_.size() < pending_.capacity()) {
                    Command c{CommandType::SetTempo};
                    c.clock = ci;
                    c.value = a.value;
                    c.atSample = at;
                    pending_.push_back(c);
                }
                break;
            case K::Locate: {
                if (followsTimecode()) break;  // timecode says where
                // The timeline sample where this clock reaches the quarter.
                const TimeMap* map = clock.map();
                const double secs = map ? map->secondsAt(a.value) : a.value * 60.0 / clock.bpm();
                Command c{CommandType::Locate};
                c.s0 = static_cast<int64_t>(std::llround(secs * sampleRate_));
                applyCommand(c, pos);
                break;
            }
            case K::Play:
                if (!followsTimecode()) applyCommand(Command{CommandType::Play}, pos);
                break;
            case K::Pause:
                if (!followsTimecode()) pauseInPlace();
                break;
            case K::None:
                break;
        }
    }
    midiInBpm_.store(clockIn_.receiving() ? clockIn_.estimatedBpm() : 0.0, std::memory_order_relaxed);
}

void Engine::followMidiTimecode(std::span<const MidiEvent> midiIn, int numFrames) {
    const bool on = timecodeIn_.load(std::memory_order_relaxed);
    if (on != timecodeInWas_) {
        timecodeFollower_.reset();
        timecodeInWas_ = on;
        if (ltcIn_.load(std::memory_order_relaxed) <= 0) timecodeHeard_.store(-1, std::memory_order_relaxed);
    }
    if (!on) return;
    const double offset = timecodeOffset_.load(std::memory_order_relaxed);
    auto act = [&](const MidiTimecodeFollower::Action& a, int at) { applyTimecodeAction(a, at); };
    for (const auto& m : midiIn) {
        if (m.status != 0xF1 && m.status != 0xF0 && m.status != 0xF7) continue;
        const bool playing = playing_.load(std::memory_order_relaxed);
        const int64_t pos = position_.load(std::memory_order_relaxed);
        const double seconds = static_cast<double>(playing ? pos + m.offset : pos) / sampleRate_;
        act(timecodeFollower_.feed(m.status, m.data1, m.data2, deviceSamples_ + m.offset, sampleRate_, offset, seconds, playing),
            m.offset);
    }
    act(timecodeFollower_.idle(deviceSamples_ + numFrames, sampleRate_, playing_.load(std::memory_order_relaxed)), 0);
    if (timecodeFollower_.receiving()) {
        const Timecode t = timecodeFollower_.heard();
        timecodeHeard_.store((timecodeFollower_.rateCode() << 24) | (t.hours << 18) | (t.minutes << 12) | (t.seconds << 6) | t.frames,
                             std::memory_order_relaxed);
    }
}

void Engine::applyTimecodeAction(const MidiTimecodeFollower::Action& a, int at) {
    using K = MidiTimecodeFollower::Action::Kind;
    if (a.kind == K::None) return;
    const int64_t pos = position_.load(std::memory_order_relaxed);
    if (a.kind == K::Pause || a.kind == K::PauseAt) pauseInPlace();
    if (a.kind != K::Pause) {
        // The block starts `at` samples before the message, so it starts that much earlier on the timeline.
        const bool moving = a.kind == K::PlayFrom || (a.kind == K::Locate && playing_.load(std::memory_order_relaxed));
        Command c{CommandType::Locate};
        c.s0 = std::max<int64_t>(0, static_cast<int64_t>(std::llround(a.seconds * sampleRate_)) - (moving ? at : 0));
        applyCommand(c, pos);
    }
    if (a.kind == K::PlayFrom) applyCommand(Command{CommandType::Play}, position_.load(std::memory_order_relaxed));
}

void Engine::followLtc(const float* const* in, int numInputs, int numFrames) {
    const int input = ltcIn_.load(std::memory_order_relaxed);
    if (input != ltcInWas_) {
        ltcReader_.reset();
        ltcFollower_.reset();
        ltcInWas_ = input;
        if (!timecodeIn_.load(std::memory_order_relaxed)) timecodeHeard_.store(-1, std::memory_order_relaxed);
    }
    if (input <= 0) return;
    if (in && input <= numInputs && in[input - 1]) {
        const double offset = timecodeOffset_.load(std::memory_order_relaxed);
        std::array<LtcReader::Frame, 8> frames;
        const int n = ltcReader_.feed(in[input - 1], numFrames, sampleRate_, frames);
        for (int i = 0; i < n; ++i) {
            const auto& f = frames[static_cast<size_t>(i)];
            const bool playing = playing_.load(std::memory_order_relaxed);
            const int64_t pos = position_.load(std::memory_order_relaxed);
            const double seconds = static_cast<double>(playing ? pos + f.offset : pos) / sampleRate_;
            applyTimecodeAction(ltcFollower_.frame(f.time, f.rate, deviceSamples_ + f.offset, offset, seconds, playing), f.offset);
        }
    }
    applyTimecodeAction(ltcFollower_.idle(deviceSamples_ + numFrames, sampleRate_, playing_.load(std::memory_order_relaxed)), 0);
    if (ltcFollower_.receiving()) {
        const Timecode t = ltcFollower_.heard();
        timecodeHeard_.store((ltcFollower_.rateCode() << 24) | (t.hours << 18) | (t.minutes << 12) | (t.seconds << 6) | t.frames,
                             std::memory_order_relaxed);
    }
}

void Engine::followExternalClock(int numFrames) {
    ExternalClock* ext = external_.load(std::memory_order_acquire);
    const int ci = externalClockIndex_.load(std::memory_order_relaxed);
    if (!ext || ci < 0 || ci >= activeClocks_.load(std::memory_order_relaxed)) return;
    const ExternalTime r = ext->read(numFrames, sampleRate_);
    if (!r.valid || !(r.bpm > 0)) return;
    if (r.sharesTransport && r.playing != playing_.load(std::memory_order_relaxed)) {
        externalPlaying_ = r.playing;  // the source started this; do not echo it back
        if (r.playing)
            applyCommand(Command{CommandType::Play}, position_.load(std::memory_order_relaxed));
        else
            pauseInPlace();
    }
    Clock& clock = clocks_[static_cast<size_t>(ci)];
    if (clock.isLinked()) return;
    const int64_t pos = position_.load(std::memory_order_relaxed);
    double target = r.bpm;
    if (playing_.load(std::memory_order_relaxed)) {
        const double q = clock.quarterAt(pos);
        const double quantum = r.quantum > 0 ? r.quantum : 4.0;
        double err = std::fmod(q - r.beat, quantum);
        if (err >= quantum / 2) err -= quantum;
        if (err < -quantum / 2) err += quantum;
        if (std::abs(err) > 0.1) {
            clock.locate(q - err, pos);  // too far to bend: jump into phase
        } else {
            target = phaseCorrectedBpm(r.bpm, err, 1.0, 0.05);
        }
    }
    if (std::abs(clock.bpmAt(pos) - target) > 1e-9) clock.setTempo(target, pos);
}

}  // namespace signalbox
