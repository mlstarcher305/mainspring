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

Timecode timecodeOfFrame(int64_t frame, int fps) {
    fps = std::max(1, fps);
    frame = std::max<int64_t>(0, frame);
    const int64_t seconds = frame / fps;
    Timecode t;
    t.frames = static_cast<int>(frame % fps);
    t.seconds = static_cast<int>(seconds % 60);
    t.minutes = static_cast<int>((seconds / 60) % 60);
    t.hours = static_cast<int>((seconds / 3600) % 24);
    return t;
}

void MidiTimecodeOut::fullFrame(std::vector<MidiEvent>& out, int offset, int64_t frame, int fps) {
    if (out.size() + 2 > out.capacity()) return;
    const Timecode t = timecodeOfFrame(frame, fps);
    out.push_back({offset, 0xF0, static_cast<uint8_t>((rateCode(fps) << 5) | t.hours), static_cast<uint8_t>(t.minutes)});
    out.push_back({offset, 0xF7, static_cast<uint8_t>(t.seconds), static_cast<uint8_t>(t.frames)});
}

void MidiTimecodeOut::fullFrameBytes(const MidiEvent& first, const MidiEvent& second, uint8_t bytes[10]) {
    const uint8_t b[10] = {0xF0, 0x7F, 0x7F, 0x01, 0x01, first.data1, first.data2, second.data1, second.data2, 0xF7};
    std::copy(b, b + 10, bytes);
}

void MidiTimecodeOut::span(std::vector<MidiEvent>& out, int64_t start, int numFrames, bool playing, double sampleRate,
                           int fps, double offsetSeconds, int blockOffset) {
    if (numFrames <= 0 || sampleRate <= 0 || fps <= 0) return;
    // Time of day in quarter frames: four to a frame.
    const double perSample = fps * 4.0 / sampleRate;
    const double qf0 = (static_cast<double>(start) / sampleRate + offsetSeconds) * fps * 4.0;
    const auto frameNow = static_cast<int64_t>(std::floor(qf0 / 4.0 + 1e-9));
    if (!playing) {
        // Stopped: say where the playhead is whenever that changes.
        if (wasPlaying_ || frameNow != lastFull_) {
            fullFrame(out, blockOffset, frameNow, fps);
            lastFull_ = frameNow;
        }
        wasPlaying_ = false;
        expect_ = -1;
        return;
    }
    if (!wasPlaying_ || start != expect_) fullFrame(out, blockOffset, frameNow, fps);
    const double qf1 = qf0 + numFrames * perSample;
    for (auto k = static_cast<int64_t>(std::ceil(qf0 - 1e-9)); static_cast<double>(k) < qf1 - 1e-9; ++k) {
        if (k < 0) continue;
        const int piece = static_cast<int>(k & 7);
        // The eight pieces spell the frame that began with piece 0.
        const Timecode t = timecodeOfFrame((k - piece) / 4, fps);
        int nibble = 0;
        switch (piece) {
            case 0: nibble = t.frames & 0x0F; break;
            case 1: nibble = (t.frames >> 4) & 0x01; break;
            case 2: nibble = t.seconds & 0x0F; break;
            case 3: nibble = (t.seconds >> 4) & 0x03; break;
            case 4: nibble = t.minutes & 0x0F; break;
            case 5: nibble = (t.minutes >> 4) & 0x03; break;
            case 6: nibble = t.hours & 0x0F; break;
            default: nibble = ((t.hours >> 4) & 0x01) | (rateCode(fps) << 1); break;
        }
        const auto at = static_cast<int>(std::clamp<int64_t>(static_cast<int64_t>(std::llround((static_cast<double>(k) - qf0) / perSample)), 0, numFrames - 1));
        if (out.size() < out.capacity()) out.push_back({blockOffset + at, 0xF1, static_cast<uint8_t>((piece << 4) | nibble), 0});
    }
    expect_ = start + numFrames;
    wasPlaying_ = true;
    lastFull_ = -1;
}

double timecodeFrameSeconds(int rateCode) {
    switch (rateCode) {
        case 0: return 1.0 / 24.0;
        case 1: return 1.0 / 25.0;
        case 2: return 1001.0 / 30000.0;
        default: return 1.0 / 30.0;
    }
}

double timecodeSeconds(const Timecode& tc, int rateCode) {
    if (rateCode == 2) {
        // Drop frame: frame numbers 0 and 1 are skipped at the start of every
        // minute that is not a multiple of ten, so the count keeps up with
        // the clock at 29.97 frames a second.
        const int64_t minutes = tc.hours * 60 + tc.minutes;
        const int64_t frame = (minutes * 60 + tc.seconds) * 30 + tc.frames - 2 * (minutes - minutes / 10);
        return static_cast<double>(frame) * timecodeFrameSeconds(2);
    }
    const double fps = rateCode == 0 ? 24.0 : rateCode == 1 ? 25.0 : 30.0;
    return tc.hours * 3600.0 + tc.minutes * 60.0 + tc.seconds + tc.frames / fps;
}

void MidiTimecodeFollower::reset() { *this = MidiTimecodeFollower{}; }

MidiTimecodeFollower::Action MidiTimecodeFollower::feed(uint8_t status, uint8_t d1, uint8_t d2, int64_t deviceSample,
                                                        double sampleRate, double offsetSeconds, double positionSeconds,
                                                        bool playing) {
    (void)sampleRate;
    Action a;
    if (status == 0xF0) {
        // First half of a full frame: rate and hours, minutes.
        fullPending_ = true;
        fullHours_ = d1;
        fullMinutes_ = d2;
        return a;
    }
    if (status == 0xF7) {
        if (!fullPending_) return a;
        fullPending_ = false;
        rate_ = (fullHours_ >> 5) & 0x03;
        last_ = {fullHours_ & 0x1F, fullMinutes_ & 0x3F, d1 & 0x3F, d2 & 0x1F};
        heard_ = true;
        running_ = inStep_ = false;
        const double target = timecodeSeconds(last_, rate_) - offsetSeconds;
        if (target < 0) return a;
        a.kind = playing ? Action::Kind::PauseAt : Action::Kind::Locate;
        a.seconds = target;
        return a;
    }
    if (status != 0xF1) return a;

    const int piece = (d1 >> 4) & 0x07;
    lastPiece_ = deviceSample;
    if (piece == 0) {
        inStep_ = true;
        expected_ = 0;
    }
    // A piece out of turn (the sender jumped, or runs backwards): wait for the next timecode to begin.
    if (!inStep_ || piece != expected_) {
        inStep_ = false;
        return a;
    }
    nibbles_[static_cast<size_t>(piece)] = d1 & 0x0F;
    expected_ = piece + 1;
    if (piece != 7) return a;

    inStep_ = false;
    const auto& n = nibbles_;
    rate_ = (n[7] >> 1) & 0x03;
    last_ = {n[6] | ((n[7] & 0x01) << 4), n[4] | ((n[5] & 0x03) << 4), n[2] | ((n[3] & 0x03) << 4), n[0] | ((n[1] & 0x01) << 4)};
    heard_ = true;
    // The eight pieces spell the frame that began with the first of them;
    // the last arrives seven quarter frames later.
    const double target = timecodeSeconds(last_, rate_) + 1.75 * timecodeFrameSeconds(rate_) - offsetSeconds;
    if (target < 0) return a;  // before the start of the timeline
    running_ = true;
    if (!playing) {
        a.kind = Action::Kind::PlayFrom;
        a.seconds = target;
    } else if (std::abs(positionSeconds - target) > 2.0 * timecodeFrameSeconds(rate_)) {
        // Playing already: only move when it is more than two frames away.
        a.kind = Action::Kind::Locate;
        a.seconds = target;
    }
    return a;
}

MidiTimecodeFollower::Action MidiTimecodeFollower::idle(int64_t deviceSample, double sampleRate, bool playing) {
    Action a;
    // Quarter frames come at least 96 times a second; a tenth of a second without one means the sender stopped.
    if (!running_ || lastPiece_ < 0 || deviceSample - lastPiece_ < static_cast<int64_t>(sampleRate * 0.1)) return a;
    running_ = inStep_ = false;
    if (playing) a.kind = Action::Kind::Pause;
    return a;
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
