// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Capture: what was just played into a track that was not recording can
// still become a clip. Every track remembers the MIDI it heard (its input
// while it is monitored, and notes played into it from the screen or the
// API); captureMidi turns the last phrase into a clip, as a take would be.
//
// Played while the transport ran, the notes land where they sounded. Played
// with it stopped, the first note starts the clip at the bar the playhead is
// in and the rest follow at the clock's tempo.
#include <algorithm>
#include <cmath>

#include "signalbox/Session.h"

namespace signalbox {

namespace {
constexpr double kKeepSeconds = 300.0;  // how far back a track remembers
constexpr size_t kKeepEvents = 16384;
constexpr double kPhraseGapSeconds = 10.0;  // a silence this long starts a new phrase
}  // namespace

void Session::drainHeard() {
    const bool recording = engine_->isRecording();
    for (auto& m : tracks_) {
        const int idx = engineTrack(m.id);
        if (idx < 0) continue;
        Track& t = engine_->track(idx);
        if (t.midiHeardQueue().empty()) continue;
        auto& list = heard_[m.id];
        while (auto ev = t.midiHeardQueue().pop()) {
            // Never behind a note played from the screen a moment ago.
            if (!list.empty()) ev->wall = std::max(ev->wall, list.back().wall);
            list.push_back(*ev);
        }
        // What is being recorded is in the take; nothing before it can be captured afterwards.
        if (recording && t.armed.load()) list.clear();
        if (list.empty()) continue;
        const int64_t oldest = list.back().wall - static_cast<int64_t>(kKeepSeconds * sampleRate_);
        while (!list.empty() && (list.front().wall < oldest || list.size() > kKeepEvents)) list.pop_front();
    }
}

// The last phrase a track heard: everything after the last long silence,
// locate or start/stop of the transport, from its first note-on.
std::vector<HeardMidi> Session::heardPhrase(const std::string& trackId) const {
    std::vector<HeardMidi> out;
    const auto it = heard_.find(trackId);
    if (it == heard_.end()) return out;
    const auto& list = it->second;
    const auto gap = static_cast<int64_t>(kPhraseGapSeconds * sampleRate_);
    size_t from = 0;
    int held = 0;
    for (size_t i = 0; i < list.size(); ++i) {
        const HeardMidi& e = list[i];
        if (i > 0) {
            const HeardMidi& p = list[i - 1];
            const bool moved = (e.timeline < 0) != (p.timeline < 0) ||
                               (e.timeline >= 0 && std::llabs((e.timeline - p.timeline) - (e.wall - p.wall)) > static_cast<int64_t>(sampleRate_ * 0.05));
            if (moved || (held <= 0 && e.wall - p.wall > gap)) {
                from = i;
                held = 0;
            }
        }
        const int type = e.status & 0xF0;
        if (type == 0x90 && e.data2 > 0) ++held;
        else if (type == 0x80 || type == 0x90) held = std::max(0, held - 1);
    }
    while (from < list.size() && !((list[from].status & 0xF0) == 0x90 && list[from].data2 > 0)) ++from;
    out.assign(list.begin() + static_cast<std::ptrdiff_t>(from), list.end());
    return out;
}

bool Session::canCaptureMidi(const std::string& trackId) const {
    for (const auto& m : tracks_)
        if ((trackId.empty() || m.id == trackId) && !heardPhrase(m.id).empty()) return true;
    return false;
}

std::vector<Session::ClipRef> Session::captureMidi(const std::string& trackId, std::string& error) {
    drainHeard();
    std::vector<ClipRef> made;
    if (!trackId.empty() && !findModel(trackId)) {
        error = "No track with id '" + trackId + "'";
        return made;
    }
    EditScope editScope(*this, canCaptureMidi(trackId) ? "Capture" : "");
    for (auto& m : tracks_) {
        if (!trackId.empty() && m.id != trackId) continue;
        const std::vector<HeardMidi> phrase = heardPhrase(m.id);
        if (phrase.empty()) continue;
        const ClockModel* clock = findClockModel(m.clock);
        if (!clock || !clock->map) continue;
        const bool played = phrase.front().timeline >= 0;  // while the transport ran
        std::vector<RecordedMidi> midi;
        midi.reserve(phrase.size());
        double qs = 0.0;
        int latency = 0;
        if (played) {
            latency = engine_->midiRecordLatency.load();
            for (const auto& e : phrase) midi.push_back({e.timeline, e.status, e.data1, e.data2});
            qs = clock->map->barStartAtOrBefore(quarterAt(m.clock, samplesToSeconds(midi.front().sample - latency)) + 1e-6);
        } else {
            // The first note starts the clip, at the bar the playhead is in.
            qs = clock->map->barStartAtOrBefore(quarterAt(m.clock, samplesToSeconds(engine_->position())) + 1e-6);
            const auto base = static_cast<int64_t>(std::llround(secondsAt(m.clock, qs) * sampleRate_));
            for (const auto& e : phrase) midi.push_back({base + (e.wall - phrase.front().wall), e.status, e.data1, e.data2});
        }
        // It ends on the bar line after the last thing heard, at least one bar on.
        const double last = quarterAt(m.clock, samplesToSeconds(midi.back().sample - latency));
        double qe = clock->map->nextBarAtOrAfter(last + 1e-3);
        if (qe <= qs + 1e-6) qe = clock->map->nextBarAtOrAfter(qs + 1e-3);
        std::vector<ClipNote> notes;
        std::vector<ClipControl> controls;
        notesFromPlayedMidi(midi, latency, m.clock, qs, qe, false, notes, controls, static_cast<float>(m.mpeBendRange));
        heard_.erase(m.id);
        if (notes.empty()) continue;
        Clip c;
        c.type = Clip::Type::Midi;
        c.id = newClipId();
        c.name = m.name;
        c.start = qs;
        c.length = qe - qs;
        c.notes = std::move(notes);
        c.controls = std::move(controls);
        const std::string id = c.id;
        m.clips.push_back(std::move(c));
        placeTake(m, id);
        pushClips(m);
        notify(SessionEvent::Kind::Clips, m.id);
        dirty_ = true;
        made.push_back({m.id, id});
    }
    if (made.empty() && error.empty()) error = "Nothing was played to capture";
    return made;
}

bool Session::playMidi(const std::string& trackId, uint8_t status, uint8_t data1, uint8_t data2) {
    const TrackModel* m = findModel(trackId);
    const int idx = m ? engineTrack(m->id) : -1;
    const int type = status & 0xF0;
    if (idx < 0 || type < 0x80 || type > 0xE0 || data1 > 127 || data2 > 127) return false;
    Track& t = engine_->track(idx);
    if (!t.midiPlayedQueue().push({0, status, data1, data2})) return false;
    // Remembered here, where it is known at once (the audio thread only plays it and puts it in a take).
    if (!(engine_->isRecording() && t.armed.load())) {
        drainHeard();
        auto& list = heard_[m->id];
        // Stamped no earlier than the last thing heard, so the order played is the order kept.
        const int64_t wall = std::max(t.heardSamples(), list.empty() ? int64_t{0} : list.back().wall);
        int64_t timeline = engine_->isPlaying() ? engine_->position() : int64_t{-1};
        if (timeline >= 0 && !list.empty() && list.back().timeline >= 0) timeline = std::max(timeline, list.back().timeline + (wall - list.back().wall));
        list.push_back({wall, timeline, status, data1, data2});
    }
    return true;
}

}  // namespace signalbox
