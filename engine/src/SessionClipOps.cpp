// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Session: split, join and bounce in place for clips.
//
// Split cuts many clips, on many tracks, at times in seconds (tracks run on
// different clocks, so a time is the one position they share).
//
// Join turns clips on one track into one clip that sounds the same. MIDI
// clips merge their notes as they are heard (windows, loops and cut notes
// included); audio clips are rendered, with their gain, envelopes and fades,
// to a new file, and the gaps between them become silence.
//
// Bounce in place renders part of a track (a time range, or some clips) the
// way it sounds, to audio on a new track or on the same track, and mutes,
// keeps or deletes what it was made from.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <map>
#include <set>

#include "SessionInternal.h"

namespace signalbox {

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

constexpr double kEps = 1e-6;
constexpr int kRenderBlock = 1024;
constexpr double kMaxRenderSeconds = 30.0 * 60.0;

Clip* clipIn(std::vector<Clip>& clips, const std::string& id) {
    for (auto& c : clips)
        if (c.id == id) return &c;
    return nullptr;
}

std::string safeName(std::string s) {
    for (char& ch : s)
        if (ch == '/' || ch == '\\' || ch == ':' || ch == '*' || ch == '?' || ch == '"' || ch == '<' || ch == '>' ||
            ch == '|')
            ch = '_';
    return s.empty() ? "clip" : s;
}

// Renders an offline Session (one track, at index 0) from `fromSeconds` for
// `frames` frames and returns the track before its fader. Synchronous: only
// used when nothing in the track needs to load (no slots).
bool renderNow(Session& off, double fromSeconds, int64_t frames, FreezeTap& tap) {
    for (int i = 0; i < 4; ++i) off.idle();
    off.engine().mixer().setTap(&tap);
    off.locateSeconds(fromSeconds);
    off.play();
    std::vector<float> l(kRenderBlock), r(kRenderBlock);
    float* out[2] = {l.data(), r.data()};
    auto have = [&] { return static_cast<int64_t>(tap.left.size()) - std::max(0, tap.latency); };
    while (have() < frames) {
        OfflineRenderScope offline;
        off.process(nullptr, 0, out, 2, kRenderBlock);
        if (tap.left.empty()) break;  // the track never reached the mixer
    }
    off.engine().mixer().setTap(nullptr);
    return !tap.left.empty();
}

}  // namespace

// The notes and controllers of a MIDI clip as they are heard, in quarters
// from the clip start: the window from `offset`, loops unrolled, and notes
// cut at the clip end and at each loop end (as ClipSet::midiEvents plays them).
void heardContent(const Clip& c, std::vector<ClipNote>& notes, std::vector<ClipControl>& controls) {
    if (!(c.length > 0) || !std::isfinite(c.length)) return;
    auto add = [&](const ClipNote& n, double on, double limit) {
        if (!(on >= 0 && on < c.length)) return;
        ClipNote out = n;
        out.start = on;
        out.length = std::min({on + std::max(n.length, 1e-6), limit, c.length}) - on;
        notes.push_back(out);
    };
    auto addControl = [&](const ClipControl& k, double at) {
        if (!(at >= 0 && at < c.length)) return;
        ClipControl out = k;
        out.quarter = at;
        controls.push_back(out);
    };
    if (c.loopLength <= 0) {
        for (const auto& n : c.notes)
            if (n.start >= c.offset) add(n, n.start - c.offset, c.length);
        for (const auto& k : c.controls)
            if (k.quarter >= c.offset) addControl(k, k.quarter - c.offset);
        return;
    }
    const double L = std::max(c.loopLength, 1.0 / 64.0);
    double phase = std::fmod(c.offset, L);
    if (phase < 0) phase += L;
    if (!std::isfinite(phase)) return;
    for (double repStart = -phase; repStart < c.length && notes.size() < ClipSet::kMaxEvents / 2; repStart += L) {
        for (const auto& n : c.notes) {
            if (n.start < 0 || n.start >= L) continue;
            add(n, repStart + n.start, repStart + L);
        }
        for (const auto& k : c.controls) {
            if (k.quarter < 0 || k.quarter >= L) continue;
            addControl(k, repStart + k.quarter);
        }
    }
}

// ------------------------------------------------------------------ split

std::vector<Session::ClipRef> Session::cropClips(const std::vector<ClipRef>& clips, double fromSeconds, double toSeconds) {
    std::vector<ClipRef> done;
    if (!(toSeconds > fromSeconds) || fromSeconds < 0.0) return done;
    // Work out every trim first, so nothing is recorded when there is nothing to do.
    struct Trim {
        ClipRef ref;
        double start, end;
    };
    std::vector<Trim> trims;
    for (const auto& r : clips) {
        const TrackModel* m = findModel(r.track);
        if (!m) continue;
        for (const auto& c : m->clips) {
            if (c.id != r.clip) continue;
            const double end = clipEndQuarter(*m, c);
            const double a = std::max(c.start, quarterAt(m->clock, fromSeconds));
            const double b = std::min(end, quarterAt(m->clock, toSeconds));
            if (b - a < 1.0 / 64.0) continue;                       // wholly outside
            if (a <= c.start + 1e-9 && b >= end - 1e-9) continue;  // wholly inside
            trims.push_back({r, a, b});
        }
    }
    if (trims.empty()) return done;
    EditScope editScope(*this, trims.size() == 1 ? "Crop clip" : "Crop clips");
    for (const auto& t : trims)
        if (trimClip(t.ref.track, t.ref.clip, t.start, t.end)) done.push_back(t.ref);
    return done;
}

int Session::chordsFromClip(const std::string& trackId, const std::string& clipId, std::string& error) {
    const TrackModel* m = findModel(trackId);
    const Clip* clip = nullptr;
    if (m)
        for (const auto& c : m->clips)
            if (c.id == clipId) clip = &c;
    if (!clip || clip->type != Clip::Type::Midi) {
        error = "No MIDI clip '" + clipId + "' on track '" + trackId + "'";
        return 0;
    }
    const ClockModel* clock = findClockModel(m->clock);
    if (!clock) {
        error = "The track follows no clock";
        return 0;
    }
    std::vector<ClipNote> notes;
    std::vector<ClipControl> controls;
    heardContent(*clip, notes, controls);
    std::vector<ChordPoint> read = chordsFromNotes(notes);
    if (read.empty()) {
        error = "No chords in the clip: three or more different notes have to sound together";
        return 0;
    }
    const double from = clip->start, to = clip->start + clip->length;
    std::vector<ChordPoint> all;
    for (const auto& p : clock->chords)
        if (p.quarter < from - 1e-9 || p.quarter >= to - 1e-9) all.push_back(p);
    // The chord that held where the clip ends takes over again there.
    const ChordPoint* held = nullptr;
    for (const auto& p : clock->chords)
        if (p.quarter < to - 1e-9 && (!held || p.quarter >= held->quarter)) held = &p;
    const bool oneThere = std::any_of(clock->chords.begin(), clock->chords.end(),
                                      [&](const ChordPoint& p) { return std::abs(p.quarter - to) <= 1e-9; });
    if (held && held->quarter >= from - 1e-9 && !oneThere) {
        ChordPoint again = *held;
        again.quarter = to;
        all.push_back(again);
    }
    for (auto& p : read) {
        p.quarter += from;
        if (p.quarter < to - 1e-9) all.push_back(p);
    }
    const int written = static_cast<int>(read.size());
    const std::string clockId = m->clock;
    return setChords(clockId, std::move(all), error) ? written : 0;
}

int Session::chordsFromParts(const std::string& clockId, std::string& error) {
    const ClockModel* clock = findClockModel(clockId);
    if (!clock) {
        error = "No clock '" + clockId + "'";
        return 0;
    }
    // Every part's notes, by the clock's quarters.
    std::vector<ClipNote> together;
    double from = 1e18, to = 0.0;
    for (const auto& t : tracks_) {
        if (t.clock != clock->id || !transposesWithSong(t.id)) continue;
        std::vector<ClipNote> own;
        for (const auto& c : t.clips) {
            if (c.type != Clip::Type::Midi || c.muted) continue;
            std::vector<ClipNote> notes;
            std::vector<ClipControl> controls;
            heardContent(c, notes, controls);
            if (notes.empty()) continue;
            for (auto& n : notes) {
                n.start += c.start;
                own.push_back(n);
            }
            from = std::min(from, c.start);
            to = std::max(to, c.start + c.length);
        }
        together.insert(together.end(), own.begin(), own.end());
    }
    if (together.empty()) {
        error = "No part plays notes on this clock";
        return 0;
    }
    // A chart by the bar, so passing notes and a moving bass do not each write a chord.
    std::vector<double> barLines;
    if (clock->map) {
        const int last = clock->map->barAt(to - 1e-6);
        for (int bar = clock->map->barAt(from + 1e-6); bar <= last + 1; ++bar) barLines.push_back(clock->map->barQuarter(bar));
    }
    if (barLines.size() >= 2) {
        from = barLines.front();
        to = barLines.back();
    }
    std::vector<ChordPoint> read = chordsByBar(together, barLines);
    if (read.empty()) {
        error = "No chords in the parts: three or more different notes have to sound in a bar";
        return 0;
    }
    std::vector<ChordPoint> all;
    for (const auto& p : clock->chords)
        if (p.quarter < from - 1e-9 || p.quarter >= to - 1e-9) all.push_back(p);
    int written = 0;
    for (const auto& p : read)
        if (p.quarter >= from - 1e-9 && p.quarter < to - 1e-9) {
            all.push_back(p);
            ++written;
        }
    std::sort(all.begin(), all.end(), [](const ChordPoint& a, const ChordPoint& b) { return a.quarter < b.quarter; });
    EditScope editScope(*this, "Chords from the parts");
    return setChords(clock->id, std::move(all), error) ? written : 0;
}

double Session::tempoFromClip(const std::string& trackId, const std::string& clipId, int bars, std::string& error) {
    const TrackModel* m = findModel(trackId);
    const Clip* clip = nullptr;
    if (m)
        for (const auto& c : m->clips)
            if (c.id == clipId) clip = &c;
    if (!clip || clip->type != Clip::Type::Audio || !clip->audio || clip->sourceFrames <= 0) {
        error = "No audio clip '" + clipId + "' on track '" + trackId + "'";
        return 0.0;
    }
    if (bars < 1 || bars > 256) {
        error = "bars runs from 1 to 256";
        return 0.0;
    }
    const std::string clockId = m->clock;
    double qpb = 4.0;
    bool steady = false, linked = false;
    for (const auto& info : state().clocks)
        if (info.id == clockId) {
            steady = !info.map || info.map->constantTempo();
            linked = !info.linkedTo.empty();
            qpb = (info.map ? info.map->meterAt(clip->start) : Meter{info.numerator, info.denominator}).quartersPerBar();
        }
    if (!steady) {
        error = "The clock has tempo changes: take them out first, or set the tempo by hand";
        return 0.0;
    }
    if (linked) {
        error = "The clock is linked and takes its tempo from another: unlink it first";
        return 0.0;
    }
    const double seconds = static_cast<double>(clip->sourceFrames) / clip->audio->sampleRate;
    const double bpm = std::round(bars * qpb * 60.0 / seconds * 1000.0) / 1000.0;
    if (!(bpm >= 20.0 && bpm <= 400.0)) {
        error = "That would be " + std::to_string(static_cast<int>(std::lround(bpm))) + " BPM: choose a number of bars that gives 20 to 400";
        return 0.0;
    }
    const bool follows = clip->stretch;
    EditScope editScope(*this, "Tempo from clip");
    if (!setTempo(clockId, bpm)) {
        error = "The tempo could not be set";
        return 0.0;
    }
    if (follows) setClipStretch(trackId, clipId, true, bpm);
    return bpm;
}

std::vector<std::string> Session::clipToTracksByPitch(const std::string& trackId, const std::string& clipId, std::string& error) {
    const TrackModel* m = findModel(trackId);
    const Clip* clip = nullptr;
    if (m)
        for (const auto& c : m->clips)
            if (c.id == clipId) clip = &c;
    if (!clip || clip->type != Clip::Type::Midi) {
        error = "No MIDI clip '" + clipId + "' on track '" + trackId + "'";
        return {};
    }
    std::vector<ClipNote> notes;
    std::vector<ClipControl> controls;
    heardContent(*clip, notes, controls);
    std::map<int, std::vector<ClipNote>> byPitch;
    for (const auto& n : notes) byPitch[n.pitch].push_back(n);
    if (byPitch.size() < 2) {
        error = "The clip's notes are all of one pitch, so there is nothing to split";
        return {};
    }
    if (byPitch.size() > 16) {
        error = "The clip has notes of " + std::to_string(byPitch.size()) + " pitches; 16 tracks is the most this makes";
        return {};
    }
    // The track and clip are read before the first copy: the copies replace the models.
    const double start = clip->start, length = clip->length;
    const std::string name = m->name;
    EditScope editScope(*this, "Split by pitch onto tracks");
    std::vector<std::string> made;
    // Each copy lands right below the track, so the lowest goes first and ends up at the bottom.
    for (const auto& [pitch, mine] : byPitch) {
        const std::string id = duplicateTrack(trackId, false);
        if (id.empty()) {
            error = "The track could not be copied";
            break;
        }
        renameTrack(id, name + " " + kNoteNames[static_cast<size_t>(pitch % 12)] + std::to_string(pitch / 12 - 1));
        addMidiClip(id, start, length, mine);
        made.insert(made.begin(), id);
    }
    return made;
}

std::string Session::callAndAnswer(const std::string& trackId, const std::string& clipId, int bars, std::string& answerClip,
                                   std::string& error) {
    const TrackModel* m = findModel(trackId);
    const Clip* clip = nullptr;
    if (m)
        for (const auto& c : m->clips)
            if (c.id == clipId) clip = &c;
    if (!clip || clip->type != Clip::Type::Midi) {
        error = "No MIDI clip '" + clipId + "' on track '" + trackId + "'";
        return {};
    }
    if (bars != 1 && bars != 2 && bars != 4) {
        error = "bars is 1, 2 or 4";
        return {};
    }
    const ClockModel* clock = findClockModel(m->clock);
    const double phrase = bars * (clock && clock->map ? clock->map->meterAt(clip->start).quartersPerBar() : 4.0);
    std::vector<ClipNote> heard, call, answer;
    std::vector<ClipControl> controls;
    heardContent(*clip, heard, controls);
    for (const auto& n : heard)
        (static_cast<long long>(std::floor((n.start + 1e-6) / phrase)) % 2 == 0 ? call : answer).push_back(n);
    if (call.empty() || answer.empty()) {
        error = "The clip plays in only one of every two phrases of " + std::to_string(bars) + (bars == 1 ? " bar" : " bars") +
                ", so there is nothing to trade";
        return {};
    }
    // Read before the copy: it replaces the models.
    const double start = clip->start, length = clip->length;
    const std::string name = m->name;
    const bool linked = !clip->link.empty();
    EditScope editScope(*this, "Call and answer");
    const std::string made = duplicateTrack(trackId, false);
    if (made.empty()) {
        error = "The track could not be copied";
        return {};
    }
    renameTrack(made, name + " answer");
    answerClip = addMidiClip(made, start, length, answer);
    if (linked) unlinkClips({ClipRef{trackId, clipId}});
    TrackModel* mine = findModel(trackId);
    if (mine)
        for (auto& c : mine->clips)
            if (c.id == clipId) {
                c.notes = call;
                c.controls = controls;
                c.offset = 0.0;
                c.loopLength = 0.0;
                c.pattern.clear();
                clipsChanged(*mine);
            }
    return made;
}

bool Session::keyFromClip(const std::string& trackId, const std::string& clipId, std::string& error) {
    const TrackModel* m = findModel(trackId);
    const Clip* clip = nullptr;
    if (m)
        for (const auto& c : m->clips)
            if (c.id == clipId) clip = &c;
    if (!clip || clip->type != Clip::Type::Midi) {
        error = "No MIDI clip '" + clipId + "' on track '" + trackId + "'";
        return false;
    }
    std::vector<ClipNote> notes;
    std::vector<ClipControl> controls;
    heardContent(*clip, notes, controls);
    int root = 0;
    bool minor = false;
    if (!keyFromNotes(notes, root, minor)) {
        error = "Too few notes to tell a key: the clip needs notes of three different names";
        return false;
    }
    const std::string clockId = m->clock;
    return setClockKey(clockId, root, minor ? "minor" : "major", error);
}

bool Session::describeClip(const std::string& trackId, const std::string& clipId, ClipSummary& out, std::string& error) {
    const TrackModel* m = findModel(trackId);
    const Clip* clip = nullptr;
    if (m)
        for (const auto& c : m->clips)
            if (c.id == clipId) clip = &c;
    if (!clip || clip->type != Clip::Type::Midi) {
        error = "No MIDI clip '" + clipId + "' on track '" + trackId + "'";
        return false;
    }
    out = ClipSummary{};
    std::vector<ClipNote> notes;
    std::vector<ClipControl> controls;
    heardContent(*clip, notes, controls);
    const ClockModel* clock = findClockModel(m->clock);
    const double bar = clock && clock->map ? clock->map->meterAt(clip->start).quartersPerBar() : 4.0;
    out.bars = clip->length / bar;
    out.notes = static_cast<int>(notes.size());
    out.drums = !transposesWithSong(trackId);
    const auto noteName = [](int pitch) {
        return std::string(kNoteNames[static_cast<size_t>(((pitch % 12) + 12) % 12)]) + std::to_string(pitch / 12 - 1);
    };
    const auto number = [](double v) {
        const double r = std::round(v * 100.0) / 100.0;
        std::string t = std::to_string(r);
        t.erase(t.find_last_not_of('0') + 1);
        if (!t.empty() && t.back() == '.') t.pop_back();
        return t;
    };
    const std::string name = clip->name.empty() ? std::string("The clip") : clip->name;
    out.text = name + ": " + std::to_string(out.notes) + (out.notes == 1 ? " note over " : " notes over ") + number(out.bars) +
               (std::abs(out.bars - 1.0) < 1e-9 ? " bar" : " bars");
    if (notes.empty()) {
        out.text += ".";
        return true;
    }
    // Range, and how many notes sound together at most (ends before starts where they touch).
    std::vector<std::pair<double, int>> edges;
    for (const auto& n : notes) {
        out.low = out.low < 0 ? n.pitch : std::min(out.low, n.pitch);
        out.high = std::max(out.high, n.pitch);
        edges.emplace_back(n.start, 1);
        edges.emplace_back(n.start + std::max(n.length, 1e-3) - 1e-6, -1);
    }
    std::sort(edges.begin(), edges.end());
    int sounding = 0;
    for (const auto& e : edges) out.voices = std::max(out.voices, sounding += e.second);
    for (const double grid : {4.0, 2.0, 1.0, 0.5, 0.25, 0.125}) {
        bool fits = true;
        for (const auto& n : notes) fits = fits && std::abs(n.start / grid - std::round(n.start / grid)) * grid < 0.02;
        if (fits) {
            out.grid = grid;
            break;
        }
    }
    out.text += out.low == out.high ? ", all on " + noteName(out.low) : ", " + noteName(out.low) + " to " + noteName(out.high);
    out.text += out.voices <= 1 ? ", one note at a time" : ", up to " + std::to_string(out.voices) + " at once";
    const char* grids[] = {"bar lines", "half notes", "quarters", "eighths", "sixteenths", "thirty-seconds"};
    int g = -1;
    for (int i = 0; i < 6; ++i)
        if (std::abs(out.grid - 4.0 / static_cast<double>(1 << i)) < 1e-9) g = i;
    out.text += g >= 0 ? std::string(", starting on ") + grids[g] + "." : std::string(", off the grid.");
    if (out.drums) return true;
    for (const auto& c : chordsFromNotes(notes)) out.chords.push_back(chordName(c.root, c.type, c.bass));
    if (!out.chords.empty()) {
        out.text += " It plays ";
        for (size_t i = 0; i < out.chords.size() && i < 16; ++i) out.text += (i == 0 ? "" : ", ") + out.chords[i];
        out.text += out.chords.size() > 16 ? " and more." : ".";
    }
    bool minor = false;
    int root = 0;
    if (keyFromNotes(notes, root, minor)) {
        out.keyRoot = root;
        out.keyMinor = minor;
        out.text += std::string(" Its notes point to ") + kNoteNames[static_cast<size_t>(root)] + (minor ? " minor." : " major.");
    }
    if (clock) {
        int keyRoot = clock->keyRoot;
        const std::string* scale = &clock->keyScale;
        for (const auto& k : clock->keyChanges)
            if (k.quarter <= clip->start + 1e-9) {
                keyRoot = k.root;
                scale = &k.scale;
            }
        if (const ScaleDef* key = scale->empty() ? nullptr : findScale(*scale)) {
            double in = 0.0, all = 0.0;
            for (const auto& n : notes) {
                all += n.length;
                if (key->mask & (1u << (((n.pitch - keyRoot) % 12 + 12) % 12))) in += n.length;
            }
            if (all > 0.0) {
                out.outside = static_cast<int>(std::lround(100.0 * (all - in) / all));
                const std::string keyName = std::string(kNoteNames[static_cast<size_t>(((keyRoot % 12) + 12) % 12)]) + " " + key->name;
                out.text += out.outside == 0 ? " Every note is in " + keyName + "."
                                             : " " + std::to_string(out.outside) + " percent of its note time is outside " + keyName + ".";
            }
        }
    }
    return true;
}

int Session::clipInRhythm(const std::string& trackId, const std::string& clipId, const std::string& rhythmTrack,
                          const std::string& rhythmClip, std::string& error) {
    auto midiClip = [&](const std::string& t, const std::string& id) -> const Clip* {
        const TrackModel* m = findModel(t);
        if (m)
            for (const auto& c : m->clips)
                if (c.id == id && c.type == Clip::Type::Midi) return &c;
        error = "No MIDI clip '" + id + "' on track '" + t + "'";
        return nullptr;
    };
    const Clip* target = midiClip(trackId, clipId);
    const Clip* source = target ? midiClip(rhythmTrack, rhythmClip) : nullptr;
    if (!target || !source) return -1;
    if (trackId == rhythmTrack && clipId == rhythmClip) {
        error = "A clip already plays in its own rhythm: name another clip";
        return -1;
    }
    std::vector<ClipNote> rhythm;
    std::vector<ClipControl> controls;
    heardContent(*source, rhythm, controls);
    if (rhythm.empty() || target->notes.empty()) {
        error = rhythm.empty() ? "The rhythm's clip plays no notes" : "The clip has no notes to play in that rhythm";
        return -1;
    }
    const double span = target->loopLength > 0 ? target->loopLength : target->offset + target->length;
    const double rhythmSpan = source->length;
    return editClipNotes(trackId, clipId, "Play in a rhythm", [&](std::vector<ClipNote>& notes) {
        auto written = notesInRhythm(notes, rhythm, rhythmSpan, span);
        if (written.empty()) return 0;
        notes = std::move(written);
        return static_cast<int>(notes.size());
    });
}

bool Session::keyFromParts(const std::string& clockId, std::string& error) {
    const ClockModel* clock = findClockModel(clockId);
    if (!clock) {
        error = "No clock '" + clockId + "'";
        return false;
    }
    std::vector<ClipNote> together;
    for (const auto& t : tracks_) {
        if (t.clock != clock->id || !transposesWithSong(t.id)) continue;
        for (const auto& c : t.clips) {
            if (c.type != Clip::Type::Midi || c.muted) continue;
            std::vector<ClipNote> notes;
            std::vector<ClipControl> controls;
            heardContent(c, notes, controls);
            together.insert(together.end(), notes.begin(), notes.end());
        }
    }
    int root = 0;
    bool minor = false;
    if (!keyFromNotes(together, root, minor)) {
        error = "Too few notes to tell a key: the parts need notes of three different names";
        return false;
    }
    const std::string id = clock->id;
    return setClockKey(id, root, minor ? "minor" : "major", error);
}

bool Session::keyFromChords(const std::string& clockId, std::string& error) {
    const ClockModel* clock = findClockModel(clockId);
    if (!clock) {
        error = "No clock '" + clockId + "'";
        return false;
    }
    // The chords that sound (not "no chord"), each until the next.
    std::vector<ClipNote> together;
    const auto& chords = clock->chords;
    size_t first = chords.size(), last = chords.size();
    for (size_t i = 0; i < chords.size(); ++i)
        if (chordTones(chords[i]) != 0) {
            if (first == chords.size()) first = i;
            last = i;
        }
    for (size_t i = 0; i < chords.size(); ++i) {
        const uint16_t tones = chordTones(chords[i]);
        if (tones == 0) continue;
        const double length = std::clamp(i + 1 < chords.size() ? chords[i + 1].quarter - chords[i].quarter : 4.0, 0.25, 8.0);
        const int turns = i == first || i == last ? 2 : 1;
        for (int turn = 0; turn < turns; ++turn)
            for (int step = 0; step < 12; ++step) {
                if (!(tones & (1u << step))) continue;
                ClipNote n;
                n.start = chords[i].quarter;
                n.length = length;
                n.pitch = 60 + (chords[i].root + step) % 12;
                together.push_back(n);
                if (step == 0) together.push_back(n);  // the root counts twice
            }
    }
    int root = 0;
    bool minor = false;
    if (!keyFromNotes(together, root, minor)) {
        error = "Too few chords to tell a key: they need notes of three different names";
        return false;
    }
    // A relative major and minor hold the same notes: the chord the song opens on says which.
    const int relative = minor ? (root + 3) % 12 : (root + 9) % 12;
    const ChordPoint& opening = chords[first];
    const uint16_t openingTones = chordTones(opening);
    const bool openingMinor = (openingTones & (1u << 3)) && !(openingTones & (1u << 4));
    if (((opening.root % 12) + 12) % 12 == relative && openingMinor == !minor) {
        root = relative;
        minor = !minor;
    }
    const std::string id = clock->id;
    return setClockKey(id, root, minor ? "minor" : "major", error);
}

std::vector<std::string> Session::repeatClipUntil(const std::string& trackId, const std::string& clipId, double untilSeconds,
                                                   std::string& error) {
    const TrackModel* m = findModel(trackId);
    const Clip* clip = nullptr;
    if (m)
        for (const auto& c : m->clips)
            if (c.id == clipId) clip = &c;
    if (!clip) {
        error = "No clip '" + clipId + "' on track '" + trackId + "'";
        return {};
    }
    if (untilSeconds < 0.0) {
        untilSeconds = 0.0;
        for (const auto& t : tracks_)
            for (const auto& c : t.clips) untilSeconds = std::max(untilSeconds, secondsAt(t.clock, clipEndQuarter(t, c)));
    }
    const double kLeast = 1.0 / 64.0;
    const double end = clipEndQuarter(*m, *clip);
    double until = quarterAt(m->clock, untilSeconds);
    // The next clip on its lane is a wall: the copies stop there.
    for (const auto& c : m->clips)
        if (c.id != clipId && c.lane == clip->lane && c.start >= end - 1e-9) until = std::min(until, c.start);
    if (until - end < kLeast) {
        error = "There is no room after the clip to repeat it into";
        return {};
    }
    EditScope editScope(*this, "Repeat clip");
    std::vector<std::string> ids;
    const double from = clip->start;
    double at = end;
    for (int i = 0; i < 256 && until - at >= kLeast; ++i) {
        // Each copy is put straight where it goes and cut before anything is
        // moved out of its way: nothing is in its way once it is cut.
        TrackModel* model = findModel(trackId);
        Clip copy;
        for (const auto& c : model->clips)
            if (c.id == clipId) copy = c;
        copy.id = newClipId();
        copy.start = at;
        const std::string id = copy.id;
        model->clips.push_back(std::move(copy));
        const double next = clipEnd(trackId, id);
        const bool last = next > until + 1e-9;
        if (last && !trimClip(trackId, id, at, until)) {
            model = findModel(trackId);
            std::erase_if(model->clips, [&](const Clip& c) { return c.id == id; });
            break;
        }
        if (automationFollowsClips()) shiftAutomation(trackId, from, last ? from + (until - at) : end, at - from, true);
        clipsChanged(*findModel(trackId));
        ids.push_back(id);
        if (last || !(next > at)) break;
        at = next;
    }
    if (ids.empty()) error = "Could not repeat clip '" + clipId + "'";
    return ids;
}

std::vector<Session::ClipRef> Session::splitClipsAt(const std::vector<ClipRef>& clips, std::vector<double> seconds) {
    std::vector<ClipRef> made;
    std::sort(seconds.begin(), seconds.end());
    seconds.erase(std::unique(seconds.begin(), seconds.end()), seconds.end());
    if (clips.empty() || seconds.empty()) return made;
    EditScope editScope(*this, "Split clip");
    for (const auto& ref : clips) {
        TrackModel* m = findModel(ref.track);
        if (!m || !clipIn(m->clips, ref.clip)) continue;
        // Cut right to left, so the clip being cut keeps its id each time.
        for (auto it = seconds.rbegin(); it != seconds.rend(); ++it) {
            const std::string right = splitClip(ref.track, ref.clip, quarterAt(m->clock, *it));
            if (!right.empty()) made.push_back({ref.track, right});
        }
    }
    return made;
}

bool Session::arrangeClips(const std::string& trackId, const std::vector<std::string>& order, std::string& error) {
    TrackModel* m = findModel(trackId);
    if (!m) {
        error = "No track '" + trackId + "'";
        return false;
    }
    if (order.size() < 2) {
        error = "Name two clips or more, in the order they should play";
        return false;
    }
    auto find = [&](const std::string& id) -> Clip* {
        for (auto& c : m->clips)
            if (c.id == id) return &c;
        return nullptr;
    };
    int lane = 0;
    for (size_t i = 0; i < order.size(); ++i) {
        const Clip* c = find(order[i]);
        if (!c) {
            error = "No clip '" + order[i] + "' on track '" + trackId + "'";
            return false;
        }
        if (std::count(order.begin(), order.end(), order[i]) > 1) {
            error = "Clip '" + order[i] + "' is named twice";
            return false;
        }
        if (i == 0) lane = c->lane;
        else if (c->lane != lane) {
            error = "The clips must be on one lane";
            return false;
        }
    }
    // As they lie now: the places, and the gaps between them, stay.
    std::vector<const Clip*> now;
    for (const auto& id : order) now.push_back(find(id));
    std::sort(now.begin(), now.end(), [](const Clip* x, const Clip* y) { return x->start < y->start; });
    std::vector<double> gaps;
    for (size_t i = 0; i + 1 < now.size(); ++i) gaps.push_back(std::max(0.0, now[i + 1]->start - clipEndQuarter(*m, *now[i])));
    const double first = now.front()->start, last = clipEndQuarter(*m, *now.back());
    for (const auto& c : m->clips) {
        if (c.lane != lane || std::find(order.begin(), order.end(), c.id) != order.end()) continue;
        if (clipEndQuarter(*m, c) > first + 1e-9 && c.start < last - 1e-9) {
            error = "Clip '" + c.id + "' lies among them: name every clip in the stretch";
            return false;
        }
    }
    bool same = true;
    for (size_t i = 0; i < order.size(); ++i) same = same && now[i]->id == order[i];
    if (same) return true;  // already in that order: no undo step
    std::vector<double> lengths;
    for (const auto& id : order) lengths.push_back(clipEndQuarter(*m, *find(id)) - find(id)->start);
    EditScope editScope(*this, "Arrange clips");
    double at = first;
    for (size_t i = 0; i < order.size(); ++i) {
        find(order[i])->start = at;
        at += lengths[i] + (i < gaps.size() ? gaps[i] : 0.0);
    }
    pushClips(*m);
    notify(SessionEvent::Kind::Clips, trackId);
    markDirty();
    return true;
}

std::vector<double> Session::gridCuts(const std::string& trackId, const std::string& clipId, double everyQuarters) const {
    std::vector<double> none;
    const TrackModel* m = findModel(trackId);
    const Clip* c = nullptr;
    if (m)
        for (const auto& x : m->clips)
            if (x.id == clipId) c = &x;
    if (!c || !std::isfinite(everyQuarters) || (everyQuarters > 0.0 && everyQuarters < 1.0 / 64.0)) return none;
    const double start = c->start, end = clipEndQuarter(*m, *c);
    const ClockModel* cm = findClockModel(m->clock);
    const TimeMap* map = cm && cm->map ? cm->map.get() : nullptr;
    constexpr size_t kMost = 256;
    std::vector<double> cuts;
    if (everyQuarters <= 0.0) {
        // Bar lines, which follow the meter changes.
        double at = map ? map->nextBarAtOrAfter(start + 1e-6) : (std::floor(start / 4.0) + 1.0) * 4.0;
        while (at < end - 1e-6 && cuts.size() <= kMost) {
            cuts.push_back(at);
            at = map ? map->nextBarAtOrAfter(at + 1e-6) : at + 4.0;
        }
    } else {
        // Steps counted from the bar line before the clip, so the cuts sit on the grid.
        const double origin = map ? map->barStartAtOrBefore(start + 1e-9) : std::floor(start / 4.0) * 4.0;
        for (double k = std::floor((start - origin) / everyQuarters) + 1.0; cuts.size() <= kMost; k += 1.0) {
            const double at = origin + k * everyQuarters;
            if (at <= start + 1e-6) continue;
            if (at >= end - 1e-6) break;
            cuts.push_back(at);
        }
    }
    return cuts.size() > kMost ? none : cuts;
}

int Session::clearTime(std::vector<std::string> trackIds, double fromSeconds, double toSeconds) {
    if (!(toSeconds > fromSeconds) || fromSeconds < 0.0) return -1;
    if (trackIds.empty())
        for (const auto& t : tracks_) trackIds.push_back(t.id);
    const auto touched = clipsBetween(trackIds, fromSeconds, toSeconds);
    if (touched.empty()) return 0;  // nothing there: no undo step
    EditScope editScope(*this, "Clear");
    splitClipsAt(touched, {fromSeconds, toSeconds});
    // What lies inside now starts and ends inside.
    int removed = 0;
    for (const auto& r : clipsBetween(trackIds, fromSeconds, toSeconds)) {
        const TrackModel* m = findModel(r.track);
        const Clip* c = nullptr;
        if (m)
            for (const auto& x : m->clips)
                if (x.id == r.clip) c = &x;
        if (!c) continue;
        const double a = secondsAt(m->clock, c->start), b = secondsAt(m->clock, clipEndQuarter(*m, *c));
        if (a < fromSeconds - 1e-4 || b > toSeconds + 1e-4) continue;  // a clip that could not be cut stays whole
        if (removeClip(r.track, r.clip)) ++removed;
    }
    return removed;
}

std::vector<Session::ClipRef> Session::clipsBetween(const std::vector<std::string>& tracks, double fromSeconds,
                                                     double toSeconds) const {
    std::vector<ClipRef> out;
    for (const auto& id : tracks) {
        const TrackModel* m = findModel(id);
        if (!m) continue;
        for (const auto& c : m->clips) {
            const double a = secondsAt(m->clock, c.start);
            const double b = secondsAt(m->clock, clipEndQuarter(*m, c));
            if (b > fromSeconds + kEps && a < toSeconds - kEps) out.push_back({id, c.id});
        }
    }
    return out;
}

// ------------------------------------------------------------------ join

std::string Session::joinClips(const std::string& trackId, const std::vector<std::string>& clipIds,
                               std::string& error) {
    TrackModel* m = findModel(trackId);
    if (!m) {
        error = "no track '" + trackId + "'";
        return {};
    }
    std::vector<const Clip*> parts;
    std::set<std::string> seen;
    for (const auto& id : clipIds) {
        if (!seen.insert(id).second) continue;
        const Clip* c = clipIn(m->clips, id);
        if (!c) {
            error = "no clip '" + id + "' on track '" + trackId + "'";
            return {};
        }
        if (c->muted) {
            error = "clip '" + id + "' is a muted take: unmute or comp it first";
            return {};
        }
        parts.push_back(c);
    }
    if (parts.size() < 2) {
        error = "pick at least two clips to join";
        return {};
    }
    const Clip::Type type = parts.front()->type;
    for (const Clip* c : parts)
        if (c->type != type) {
            error = "MIDI and audio clips can't be joined together";
            return {};
        }
    std::sort(parts.begin(), parts.end(), [](const Clip* a, const Clip* b) { return a->start < b->start; });
    const double start = parts.front()->start;
    double end = start;
    for (const Clip* c : parts) end = std::max(end, clipEndQuarter(*m, *c));

    Clip joined;
    joined.type = type;
    joined.name = parts.front()->name;
    joined.lane = parts.front()->lane;
    joined.start = start;

    if (type == Clip::Type::Midi) {
        joined.length = end - start;
        for (const Clip* c : parts) {
            std::vector<ClipNote> notes;
            std::vector<ClipControl> controls;
            heardContent(*c, notes, controls);
            const double shift = c->start - start;
            for (auto& n : notes) {
                n.start += shift;
                joined.notes.push_back(n);
            }
            for (auto& k : controls) {
                k.quarter += shift;
                joined.controls.push_back(k);
            }
        }
        std::stable_sort(joined.notes.begin(), joined.notes.end(),
                         [](const ClipNote& a, const ClipNote& b) { return a.start < b.start; });
        std::stable_sort(joined.controls.begin(), joined.controls.end(),
                         [](const ClipControl& a, const ClipControl& b) { return a.quarter < b.quarter; });
    } else {
        // Render the clips as the track plays them, with nothing else on it:
        // no instrument, no inserts, no other clips.
        const double fromSeconds = secondsAt(m->clock, start);
        const double seconds = secondsAt(m->clock, end) - fromSeconds;
        if (!(seconds > 0) || seconds > kMaxRenderSeconds) {
            error = "joined clips are limited to 30 minutes";
            return {};
        }
        json j = json::parse(toJson());
        json only = json::array();
        for (auto& t : j["tracks"]) {
            if (t.value("id", std::string()) != trackId) continue;
            json keep = json::array();
            for (const auto& cj : t["clips"])
                if (seen.count(cj.value("id", std::string()))) keep.push_back(cj);
            t["clips"] = keep;
            t.erase("frozen");
            t["slots"] = json::array();
            t.erase("instrument");
            t.erase("pattern");
            t.erase("midiEffects");
            t["muted"] = false;
            t["solo"] = false;
            only.push_back(t);
        }
        j["tracks"] = only;
        j.erase("cues");
        Session off;
        off.loaders_ = loaders_;
        off.kinds_ = kinds_;
        off.prepare(sampleRate_, kRenderBlock, 0, 2);
        if (!off.loadJson(j.dump(), projectPath_, error)) return {};
        FreezeTap tap;
        const auto frames = static_cast<int64_t>(std::llround(seconds * sampleRate_));
        tap.left.reserve(static_cast<size_t>(frames) + 2 * kRenderBlock);
        tap.right.reserve(static_cast<size_t>(frames) + 2 * kRenderBlock);
        if (!renderNow(off, fromSeconds, frames, tap)) {
            error = "the clips could not be rendered";
            return {};
        }
        bool mono = true;
        for (const Clip* c : parts) mono = mono && c->audio && c->audio->channels.size() == 1;
        auto audio = std::make_shared<AudioData>();
        audio->sampleRate = sampleRate_;
        const auto skip = static_cast<size_t>(std::max(0, tap.latency));
        const auto count = static_cast<size_t>(frames);
        audio->channels.assign(mono ? 1 : 2, std::vector<float>(count, 0.0f));
        for (size_t i = 0; i < count && skip + i < tap.left.size(); ++i) {
            audio->channels[0][i] = tap.left[skip + i];
            if (!mono) audio->channels[1][i] = tap.right[skip + i];
        }
        const std::string dir = projectPath_.empty() ? scratchDir_ : (fs::path(projectPath_) / "audio").string();
        std::error_code ec;
        fs::create_directories(dir, ec);
        const std::string label = safeName(joined.name.empty() ? m->name : joined.name) + " joined";
        std::string file;
        for (int n = 1;; ++n) {
            file = (fs::path(dir) / (label + (n > 1 ? " " + std::to_string(n) : "") + ".wav")).string();
            if (!fs::exists(file, ec)) break;
        }
        if (!writeWav(file, *audio, 32)) {
            error = "cannot write " + file;
            return {};
        }
        audioCache_[file] = audio;
        joined.audio = audio;
        joined.file = file;
        joined.sourceFrames = static_cast<int64_t>(count);
        joined.length = end - start;
        // Clips that followed the tempo keep doing so, when the tempo is
        // steady across them (one source tempo describes the render then).
        bool stretched = true;
        for (const Clip* c : parts) stretched = stretched && c->stretch;
        const double bpm = tempoAt(m->clock, start);
        if (stretched && std::abs(tempoAt(m->clock, end - kEps) - bpm) < 1e-6 && bpm > 0) {
            joined.stretch = true;
            joined.sourceBpm = bpm;
        }
    }

    EditScope editScope(*this, "Join clips");
    joined.id = newClipId();
    const auto first = std::find_if(m->clips.begin(), m->clips.end(), [&](const Clip& c) { return seen.count(c.id) > 0; });
    const auto at = static_cast<size_t>(first - m->clips.begin());
    m->clips.erase(std::remove_if(m->clips.begin(), m->clips.end(), [&](const Clip& c) { return seen.count(c.id) > 0; }),
                   m->clips.end());
    m->clips.insert(m->clips.begin() + static_cast<std::ptrdiff_t>(std::min(at, m->clips.size())), joined);
    keepLaneClear(*m, joined.id);
    clipsChanged(*m);
    return joined.id;
}

// ------------------------------------------------------------------ bounce in place

bool Session::bounceRange(const std::string& trackId, const BounceRange& range, std::string& error) {
    const TrackModel* m = findModel(trackId);
    if (!m) {
        error = "no track " + trackId;
        return false;
    }
    if (m->holdsSignal) {
        error = "a signal track makes no audio to bounce";
        return false;
    }
    if (freezer_->find(trackId)) {
        error = "track " + trackId + " is already rendering";
        return false;
    }
    if (engine_->track(engineTrack(trackId)).armed.load()) {
        error = "disarm the track first";
        return false;
    }
    if (range.sameTrack && range.source == BounceRange::Source::Keep) {
        error = "a bounce on the same track replaces its source: mute or delete it";
        return false;
    }
    std::set<std::string> only(range.clips.begin(), range.clips.end());
    for (const auto& id : only)
        if (!std::any_of(m->clips.begin(), m->clips.end(), [&](const Clip& c) { return c.id == id; })) {
            error = "no clip '" + id + "' on track '" + trackId + "'";
            return false;
        }
    double from = range.from, to = range.to;
    if (!(to > from)) {
        // The listed clips' extent (or every clip's).
        bool any = false;
        for (const auto& c : m->clips) {
            if (c.muted || (!only.empty() && !only.count(c.id))) continue;
            const double a = secondsAt(m->clock, c.start), b = secondsAt(m->clock, clipEndQuarter(*m, c));
            from = any ? std::min(from, a) : a;
            to = any ? std::max(to, b) : b;
            any = true;
        }
        if (!any) {
            error = "nothing to bounce: no clips there (give a time range)";
            return false;
        }
    }
    from = std::max(0.0, from);
    const double tail = std::clamp(range.tail, 0.0, 60.0);
    if (!(to > from) || to - from + tail > kMaxRenderSeconds) {
        error = !(to > from) ? "the range is empty" : "renders are limited to 30 minutes";
        return false;
    }

    // The project with only this track, as it sounds now.
    json j = json::parse(toJson());
    json tracks = json::array();
    for (auto& t : j["tracks"]) {
        if (t.value("id", std::string()) != trackId) continue;
        t.erase("frozen");
        t["muted"] = false;
        t["solo"] = false;
        if (!only.empty()) {
            json keep = json::array();
            for (const auto& cj : t["clips"])
                if (only.count(cj.value("id", std::string()))) keep.push_back(cj);
            t["clips"] = keep;
        }
        if (range.sameTrack) {
            // On its own track the render plays into the inserts again, so
            // it is made without them: only the instrument stays.
            const bool instrument = !m->processors.empty() && m->processors[0] && m->processors[0]->isInstrument();
            json keep = json::array();
            for (const auto& sj : t.value("slots", json::array()))
                if (instrument && sj.value("slot", -1) == 0) keep.push_back(sj);
            t["slots"] = keep;
            if (!instrument) t.erase("instrument");
        }
        tracks.push_back(t);
    }
    j["tracks"] = tracks;
    auto off = std::make_unique<Session>();
    off->loaders_ = loaders_;
    off->kinds_ = kinds_;
    off->prepare(sampleRate_, kRenderBlock, 0, 2);
    if (!off->loadJson(j.dump(), projectPath_, error)) return false;

    FreezeJob job;
    job.trackId = trackId;
    job.bounce = true;
    job.range = true;
    job.from = from;
    job.to = to;
    job.clips = range.clips;
    job.sameTrack = range.sameTrack;
    job.source = static_cast<int>(range.source);
    job.offline = std::move(off);
    job.frames = static_cast<int64_t>(std::llround((to - from + tail) * sampleRate_));
    job.tap.left.reserve(static_cast<size_t>(job.frames) + 2 * kRenderBlock);
    job.tap.right.reserve(static_cast<size_t>(job.frames) + 2 * kRenderBlock);
    freezer_->jobs.push_back(std::move(job));
    notify(SessionEvent::Kind::Track, trackId);
    return true;
}

void Session::finishRangeBounce(FreezeJob& job, Clip render) {
    TrackModel* m = findModel(job.trackId);
    if (!m) return;
    const double qFrom = quarterAt(m->clock, job.from);
    const double qTo = quarterAt(m->clock, job.to);
    render.start = qFrom;
    render.length = quarterAt(m->clock, job.from + static_cast<double>(render.sourceFrames) / sampleRate_) - qFrom;

    beginEdit("Bounce in place");
    // The source inside the range: cut out at its edges, then muted or deleted.
    std::set<std::string> only(job.clips.begin(), job.clips.end());
    std::vector<std::string> inside;
    const auto source = static_cast<BounceRange::Source>(job.source);
    if (source != BounceRange::Source::Keep) {
        std::vector<std::string> ids;
        for (const auto& c : m->clips)
            if (!c.muted && (only.empty() || only.count(c.id))) ids.push_back(c.id);
        for (const auto& id : ids) {
            std::string piece = id;
            const Clip* c = clipIn(m->clips, piece);
            if (!c || clipEndQuarter(*m, *c) <= qFrom + kEps || c->start >= qTo - kEps) continue;
            if (c->start < qFrom - kEps) {
                const std::string right = splitClip(m->id, piece, qFrom);
                if (!right.empty()) piece = right;
            }
            c = clipIn(m->clips, piece);
            if (c && clipEndQuarter(*m, *c) > qTo + kEps) splitClip(m->id, piece, qTo);
            inside.push_back(piece);
        }
    }
    int lane = 0;
    for (const auto& c : m->clips) lane = std::max(lane, c.lane);
    for (const auto& id : inside) {
        if (source == BounceRange::Source::Delete) {
            removeClip(m->id, id);
        } else {
            setClipMuted(m->id, id, true);
            // On the same track the muted source moves to a lane of its own,
            // like an old take under the render.
            if (job.sameTrack) setClipLane(m->id, id, std::min(lane + 1, kMaxLanes - 1));
        }
    }

    if (job.sameTrack) {
        render.lane = 0;
        m = findModel(job.trackId);
        m->clips.push_back(render);
        keepLaneClear(*m, render.id);
        clipsChanged(*m);
        endEdit();
        notify(SessionEvent::Kind::Track, job.trackId);
        return;
    }

    // A new audio track right after this one, through the same fader, pan
    // and output.
    const std::string sourceId = m->id;
    const std::string name = m->name + " bounce";
    const std::string clock = m->clock;
    const int at = engineTrack(sourceId);
    const Track& src = engine_->track(at);
    const float gain = src.gain.load(), pan = src.pan.load();
    const std::string id = addTrack("audio", name, clock);
    if (id.empty()) {
        endEdit();
        undo();  // take back the cuts and mutes: nothing was bounced
        redo_.clear();
        notify(SessionEvent::Kind::Error, sourceId, -1,
               "cannot add an audio track for the bounce (is the audio track type turned off?)");
        notify(SessionEvent::Kind::Track, sourceId);
        return;
    }
    TrackModel* b = findModel(id);
    b->clips.push_back(render);
    pushClips(*b);
    setGain(id, gain);
    setPan(id, pan);
    std::string err;
    setOutput(id, mixer_->outputOf(sourceId), err);
    moveTrack(id, at + 1);
    endEdit();
    notify(SessionEvent::Kind::Clips, id);
    notify(SessionEvent::Kind::Track, sourceId);
    markDirty();
}

}  // namespace signalbox
