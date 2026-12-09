// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Sync.h"

#include <algorithm>
#include <cmath>

namespace signalbox {

using namespace midisync;

void MidiClockOut::reset() {
    wasPlaying_ = false;
    expect_ = 0.0;
    nextTick_ = 0;
}

void MidiClockOut::emit(int offset, uint8_t status, uint8_t d1, uint8_t d2) {
    if (out_.size() < out_.capacity()) out_.push_back({offset, status, d1, d2});
}

void MidiClockOut::sendPosition(int offset, double quarter) {
    // Song Position Pointer counts sixteenth notes, 14 bits.
    const int sixteenths = std::clamp(static_cast<int>(std::floor(quarter * 4.0 + 1e-6)), 0, 16383);
    emit(offset, kSongPosition, static_cast<uint8_t>(sixteenths & 0x7F), static_cast<uint8_t>((sixteenths >> 7) & 0x7F));
}

void MidiClockOut::span(const Clock& clock, int64_t start, int numFrames, bool playing, int blockOffset) {
    if (numFrames <= 0) return;
    if (!playing) {
        if (wasPlaying_) emit(blockOffset, kStop);
        wasPlaying_ = false;
        return;
    }
    const double q0 = clock.quarterAt(start);
    auto startFrom = [&](double q) {
        sendPosition(blockOffset, q);
        emit(blockOffset, q <= 1e-9 ? kStart : kContinue);
        // A device continuing from a position plays from the next sixteenth.
        const double from = q <= 1e-9 ? 0.0 : std::ceil(q * 4.0 - 1e-9) / 4.0;
        nextTick_ = static_cast<int64_t>(std::llround(from * kTicksPerQuarter));
    };
    if (!wasPlaying_) {
        startFrom(q0);
    } else if (std::abs(q0 - expect_) > 1e-6) {
        emit(blockOffset, kStop);
        startFrom(q0);
    }
    const double q1 = clock.quarterAt(start + numFrames);
    for (;;) {
        const double q = static_cast<double>(nextTick_) / kTicksPerQuarter;
        if (q >= q1 - 1e-12) break;
        const int64_t s = clock.sampleAt(q);
        if (s >= start + numFrames) break;
        emit(blockOffset + static_cast<int>(std::clamp<int64_t>(s - start, 0, numFrames - 1)), kTick);
        ++nextTick_;
    }
    expect_ = q1;
    wasPlaying_ = true;
}

void MidiClockFollower::reset() { *this = MidiClockFollower{}; }

MidiClockFollower::Action MidiClockFollower::feed(uint8_t status, uint8_t d1, uint8_t d2, int64_t deviceSample,
                                                  double sampleRate, double clockQuarter, bool playing) {
    Action a;
    switch (status) {
        case kStart:
            armed_ = true;
            running_ = false;
            startQuarter_ = 0.0;
            a.kind = Action::Kind::Locate;
            a.value = 0.0;
            return a;
        case kContinue:
            armed_ = true;
            running_ = false;
            return a;
        case kStop:
            armed_ = running_ = false;
            a.kind = Action::Kind::Pause;
            return a;
        case kSongPosition: {
            const int sixteenths = (d1 & 0x7F) | ((d2 & 0x7F) << 7);
            startQuarter_ = sixteenths / 4.0;
            a.kind = Action::Kind::Locate;
            a.value = startQuarter_;
            return a;
        }
        case kTick:
            break;
        default:
            return a;
    }

    // A tick: measure the spacing.
    if (lastTick_ >= 0) {
        const int64_t gap = deviceSample - lastTick_;
        // A gap longer than a second (under 2.5 BPM) means the sender paused.
        if (gap > 0 && gap < static_cast<int64_t>(sampleRate)) {
            intervals_[static_cast<size_t>(head_)] = gap;
            head_ = (head_ + 1) % kWindow;
            count_ = std::min(count_ + 1, kWindow);
        } else {
            count_ = 0;
        }
    }
    lastTick_ = deviceSample;
    if (count_ > 0) {
        int64_t sum = 0;
        for (int i = 0; i < count_; ++i) sum += intervals_[static_cast<size_t>(i)];
        const double avg = static_cast<double>(sum) / count_;
        bpm_ = 60.0 * sampleRate / (avg * kTicksPerQuarter);
    }

    if (armed_) {
        armed_ = false;
        running_ = true;
        ticks_ = 0;
        a.kind = Action::Kind::Play;
        return a;
    }
    if (!running_) {
        // Not playing along: still follow the tempo.
        if (bpm_ > 0 && std::abs(bpm_ - lastSent_) > 0.01) {
            lastSent_ = bpm_;
            a.kind = Action::Kind::SetTempo;
            a.value = bpm_;
        }
        return a;
    }
    ++ticks_;
    if (bpm_ <= 0) return a;
    double target = bpm_;
    if (playing) {
        const double expected = startQuarter_ + static_cast<double>(ticks_) / kTicksPerQuarter;
        target = phaseCorrectedBpm(bpm_, clockQuarter - expected, 1.0, 0.05);
    }
    if (std::abs(target - lastSent_) > 1e-4) {
        lastSent_ = target;
        a.kind = Action::Kind::SetTempo;
        a.value = target;
    }
    return a;
}

}  // namespace signalbox
