// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Audio clip editing for the audio editor and the API: gain envelopes,
// reverse, normalize, transient detection and slicing.
#include <algorithm>
#include <cmath>
#include <filesystem>

#include "signalbox/Session.h"
#include "signalbox/AudioToMidi.h"
#include "signalbox/Looper.h"
#include "signalbox/Transients.h"

namespace fs = std::filesystem;

namespace signalbox {

namespace {

Clip* audioClip(std::vector<Clip>& clips, const std::string& id) {
    for (auto& c : clips)
        if (c.id == id) return c.type == Clip::Type::Audio && c.audio ? &c : nullptr;
    return nullptr;
}

const Clip* audioClip(const std::vector<Clip>& clips, const std::string& id) {
    return audioClip(const_cast<std::vector<Clip>&>(clips), id);
}

double framesPerQuarter(const Clip& c) { return 60.0 / c.sourceBpm * c.audio->sampleRate; }

// The source frames a clip can play: [from, to).
std::pair<int64_t, int64_t> playedFrames(const Clip& c) {
    const auto total = static_cast<int64_t>(c.audio->numFrames());
    int64_t from = c.sourceOffset, to = c.sourceOffset + c.sourceFrames;
    if (c.stretch) {
        const double a = c.loopLength > 0 ? 0.0 : c.offset;
        const double b = c.loopLength > 0 ? c.loopLength : c.offset + c.length;
        from = static_cast<int64_t>(std::floor(c.sourceFrameAt(a)));
        to = static_cast<int64_t>(std::ceil(c.sourceFrameAt(b)));
    }
    from = std::clamp<int64_t>(from, 0, total);
    return {from, std::clamp<int64_t>(to, from, total)};
}

std::string fileSafe(std::string s) {
    for (auto& ch : s)
        if (!(std::isalnum(static_cast<unsigned char>(ch)) || ch == '-' || ch == '_' || ch == ' ')) ch = '_';
    return s.empty() ? std::string("clip") : s;
}

}  // namespace

bool Session::setClipEnvelope(const std::string& trackId, const std::string& clipId, std::vector<GainPoint> points,
                              std::string& error) {
    TrackModel* m = findModel(trackId);
    Clip* c = m ? audioClip(m->clips, clipId) : nullptr;
    if (!c) {
        error = "no audio clip '" + clipId + "' on track '" + trackId + "'";
        return false;
    }
    for (auto& p : points) {
        if (!std::isfinite(p.time) || !std::isfinite(p.gain) || p.time < 0 || p.gain < 0) {
            error = "envelope points need a time of 0 or more and a gain of 0 or more";
            return false;
        }
        p.gain = std::min(p.gain, 8.0f);
    }
    std::stable_sort(points.begin(), points.end(), [](const GainPoint& a, const GainPoint& b) { return a.time < b.time; });
    EditScope editScope(*this, "Clip envelope");
    c->envelope = std::move(points);
    clipsChanged(*m);
    return true;
}

bool Session::reverseClip(const std::string& trackId, const std::string& clipId, std::string& error) {
    TrackModel* m = findModel(trackId);
    Clip* c = m ? audioClip(m->clips, clipId) : nullptr;
    if (!c) {
        error = "no audio clip '" + clipId + "' on track '" + trackId + "'";
        return false;
    }
    if (c->stretch && c->loopLength > 0) {
        error = "turn the clip's loop off before reversing it";
        return false;
    }
    if (!c->warp.empty()) {
        error = "remove the clip's warp markers first";
        return false;
    }
    const auto total = static_cast<int64_t>(c->audio->numFrames());
    auto reversed = std::make_shared<AudioData>();
    reversed->sampleRate = c->audio->sampleRate;
    for (const auto& ch : c->audio->channels) reversed->channels.emplace_back(ch.rbegin(), ch.rend());

    const std::string dir = projectPath_.empty() ? scratchDir_ : (fs::path(projectPath_) / "audio").string();
    std::error_code ec;
    fs::create_directories(dir, ec);
    const std::string stem = fileSafe(fs::path(c->file).stem().string());
    std::string file;
    for (int n = 1;; ++n) {
        file = (fs::path(dir) / (stem + " reversed" + (n > 1 ? " " + std::to_string(n) : "") + ".wav")).string();
        if (!fs::exists(file, ec)) break;
    }
    if (!writeWav(file, *reversed, 32)) {
        error = "could not write " + file;
        return false;
    }

    EditScope editScope(*this, "Reverse clip");
    // Frame f of the old source is frame total - 1 - f of the new one, so the
    // played window [a, b) becomes [total - b, total - a).
    if (c->stretch) {
        const double fpq = framesPerQuarter(*c);
        const auto end = c->sourceOffset + static_cast<int64_t>(std::llround((2.0 * c->offset + c->length) * fpq));
        c->sourceOffset = total - end;
    } else {
        c->sourceOffset = total - (c->sourceOffset + c->sourceFrames);
    }
    const double seconds = static_cast<double>(total) / reversed->sampleRate;
    for (auto& p : c->envelope) p.time = seconds - p.time;
    std::reverse(c->envelope.begin(), c->envelope.end());
    audioCache_[file] = reversed;
    c->file = file;
    c->audio = std::move(reversed);
    clipsChanged(*m);
    return true;
}

bool Session::normalizeClip(const std::string& trackId, const std::string& clipId, double peakDb, std::string& error) {
    TrackModel* m = findModel(trackId);
    Clip* c = m ? audioClip(m->clips, clipId) : nullptr;
    if (!c) {
        error = "no audio clip '" + clipId + "' on track '" + trackId + "'";
        return false;
    }
    if (!std::isfinite(peakDb) || peakDb > 6.0 || peakDb < -60.0) {
        error = "peak must be between -60 and 6 dBFS";
        return false;
    }
    const auto [from, to] = playedFrames(*c);
    float peak = 0.0f;
    if (c->envelope.empty()) {
        peak = peakLevel(*c->audio, from, to);
    } else {
        size_t cursor = 0;
        const double perFrame = 1.0 / c->audio->sampleRate;
        for (int64_t i = from; i < to; ++i) {
            float v = 0.0f;
            for (const auto& ch : c->audio->channels) v = std::max(v, std::abs(ch[static_cast<size_t>(i)]));
            peak = std::max(peak, v * envelopeGain(c->envelope, static_cast<double>(i) * perFrame, cursor));
        }
    }
    if (peak <= 1e-6f) {
        error = "the clip is silent";
        return false;
    }
    EditScope editScope(*this, "Normalize clip");
    c->gain = std::min(8.0f, static_cast<float>(std::pow(10.0, peakDb / 20.0)) / peak);
    clipsChanged(*m);
    return true;
}

std::vector<double> Session::clipTransients(const std::string& trackId, const std::string& clipId,
                                            double sensitivity) const {
    std::vector<double> out;
    const TrackModel* m = findModel(trackId);
    const Clip* c = m ? audioClip(m->clips, clipId) : nullptr;
    if (!c) return out;
    const auto [from, to] = playedFrames(*c);
    const auto frames = detectTransients(*c->audio, from, to, sensitivity);
    const double sr = c->audio->sampleRate;
    constexpr size_t kMax = 4096;
    // A cut within 10 ms of the clip start would only make a sliver.
    const double minLead = sr * 0.01;
    if (!c->stretch) {
        const double startSec = secondsAt(m->clock, c->start);
        for (int64_t f : frames) {
            if (static_cast<double>(f - c->sourceOffset) < minLead) continue;
            out.push_back(quarterAt(m->clock, startSec + static_cast<double>(f - c->sourceOffset) / sr));
        }
        return out;
    }
    const double fpq = framesPerQuarter(*c);
    for (int64_t f : frames) {
        const double cq = c->contentQuarterAt(static_cast<double>(f));  // content quarter
        if (c->loopLength > 0) {
            for (double k = 0; k * c->loopLength + cq - c->offset < c->length && out.size() < kMax; k += 1) {
                const double T = k * c->loopLength + cq - c->offset;
                if (T * fpq >= minLead) out.push_back(c->start + T);
            }
        } else {
            const double T = cq - c->offset;
            if (T * fpq >= minLead && T < c->length) out.push_back(c->start + T);
        }
    }
    std::sort(out.begin(), out.end());
    if (out.size() > kMax) out.resize(kMax);
    return out;
}

bool Session::clipToMidi(const std::string& trackId, const std::string& clipId, const std::string& mode,
                         const std::string& toTrack, double sensitivity, ClipToMidi& out, std::string& error) {
    const TrackModel* m = findModel(trackId);
    const Clip* c = m ? audioClip(m->clips, clipId) : nullptr;
    if (!c) {
        error = "no audio clip '" + clipId + "' on track '" + trackId + "'";
        return false;
    }
    if (mode != "melody" && mode != "drums" && mode != "expressive") {
        error = "mode is melody (one note at a time), expressive (a melody with each note's pitch movement) or drums";
        return false;
    }
    if (!toTrack.empty()) {
        const TrackModel* t = findModel(toTrack);
        if (!t) {
            error = "no track '" + toTrack + "'";
            return false;
        }
        if (t->kind == "audio" || t->holdsSignal) {
            error = "the notes need a track that holds notes, and '" + toTrack + "' does not";
            return false;
        }
    }
    const auto [from, to] = playedFrames(*c);
    const auto heard = mode == "drums" ? detectDrumHits(*c->audio, from, to, sensitivity) : detectMelody(*c->audio, from, to, sensitivity, mode == "expressive");
    if (heard.empty()) {
        error = mode == "drums" ? "no drum hits were found in the clip" : "no notes were found in the clip";
        return false;
    }
    // Source frames to quarters after the clip's start (the first pass of a looped clip).
    const double sr = c->audio->sampleRate;
    const double startSec = secondsAt(m->clock, c->start);
    const bool stretch = c->stretch;
    const Clip& clip = *c;
    const std::string clock = m->clock;
    auto quarterOf = [&](int64_t frame) {
        if (stretch) return clip.contentQuarterAt(static_cast<double>(frame)) - (clip.loopLength > 0 ? 0.0 : clip.offset);
        return quarterAt(clock, startSec + static_cast<double>(frame - clip.sourceOffset) / sr) - clip.start;
    };
    const double length = std::max(0.25, stretch ? (clip.loopLength > 0 ? clip.loopLength : clip.length) : quarterOf(to));
    std::vector<ClipNote> notes;
    for (size_t i = 0; i < heard.size() && notes.size() < 8192; ++i) {
        ClipNote n;
        n.start = std::clamp(quarterOf(heard[i].start), 0.0, length);
        double end = std::min(length, quarterOf(heard[i].end));
        if (mode == "drums") end = std::min(end, n.start + 0.25);
        n.length = std::max(1.0 / 64.0, end - n.start);
        n.pitch = heard[i].pitch;
        n.velocity = heard[i].velocity;
        if (mode == "expressive") {
            // The pitch movement heard inside the note becomes the note's own bend.
            for (const auto& b : heard[i].bend) {
                const double at = std::clamp(quarterOf(b.frame) - n.start, 0.0, n.length);
                if (!n.expression.empty() && at <= n.expression.back().at) continue;
                n.expression.push_back({at, NoteExpression::Bend, b.semitones});
            }
        }
        if (n.start < length) notes.push_back(n);
    }
    const double start = clip.start;
    const std::string name = clip.name;
    const double loop = stretch && clip.loopLength > 0 ? clip.loopLength : 0.0;
    const double shown = stretch ? clip.length : length;

    EditScope editScope(*this, "Convert to MIDI");
    out = {};
    out.track = toTrack;
    if (out.track.empty()) {
        out.track = addTrack(mode == "drums" ? "trigger" : "midi", name + (mode == "drums" ? " drums" : " notes"), clock);
        if (out.track.empty()) {
            error = "could not add a track for the notes";
            return false;
        }
    }
    out.clip = addMidiClip(out.track, start, loop > 0 ? loop : shown, notes);
    if (out.clip.empty()) {
        error = "could not add the clip";
        return false;
    }
    if (TrackModel* tm = findModel(out.track))
        for (auto& x : tm->clips)
            if (x.id == out.clip) {
                x.name = name;
                if (loop > 0) {
                    x.loopLength = loop;
                    x.length = shown;
                }
                clipsChanged(*tm);
            }
    out.notes = static_cast<int>(notes.size());
    return true;
}

bool Session::looperToClip(const std::string& trackId, int slot, const std::string& toTrack, double start, ClipRef& out,
                           std::string& error) {
    const TrackModel* m = findModel(trackId);
    if (!m) {
        error = "no track '" + trackId + "'";
        return false;
    }
    const auto* looper = dynamic_cast<const Looper*>(slotProcessor(trackId, slot));
    if (!looper) {
        error = "slot " + std::to_string(slot) + " of '" + trackId + "' holds no Looper";
        return false;
    }
    if (!toTrack.empty()) {
        const TrackModel* t = findModel(toTrack);
        if (!t) {
            error = "no track '" + toTrack + "'";
            return false;
        }
        if (t->kind != "audio") {
            error = "the loop needs an audio track, and '" + toTrack + "' is not one";
            return false;
        }
    }
    auto audio = std::make_shared<AudioData>();
    audio->sampleRate = sampleRate_;
    audio->channels.resize(2);
    if (!looper->copyLoop(audio->channels[0], audio->channels[1])) {
        error = looper->mode() == Looper::Record ? "the loop is still being recorded: close it first (Play or Dub)" : "the looper holds no loop yet";
        return false;
    }
    if (audio->channels[0] == audio->channels[1]) audio->channels.pop_back();  // a mono source stays mono

    const std::string dir = projectPath_.empty() ? scratchDir_ : (fs::path(projectPath_) / "audio").string();
    std::error_code ec;
    fs::create_directories(dir, ec);
    const std::string stem = fileSafe(m->name) + " loop";
    std::string file;
    for (int n = 1;; ++n) {
        file = (fs::path(dir) / (stem + (n > 1 ? " " + std::to_string(n) : "") + ".wav")).string();
        if (!fs::exists(file, ec)) break;
    }
    if (!writeWav(file, *audio, 32)) {
        error = "could not write " + file;
        return false;
    }
    const std::string clock = m->clock;
    const std::string name = m->name;
    const bool ownTrack = m->kind == "audio";
    if (start < 0) {
        start = quarterAt(clock, samplesToSeconds(engine_->position()));
        if (const ClockModel* cm = findClockModel(clock); cm && cm->map) start = cm->map->barStartAtOrBefore(start + 1e-6);
    }

    EditScope editScope(*this, "Loop to clip");
    out = {};
    out.track = !toTrack.empty() ? toTrack : ownTrack ? trackId : addTrack("audio", name + " loop", clock);
    if (out.track.empty()) {
        error = "could not add a track for the loop";
        return false;
    }
    out.clip = addAudioClip(out.track, file, start, error);
    if (out.clip.empty()) return false;
    // It follows the tempo from here on: looped at today's tempo, it stays in time when the tempo moves.
    if (TrackModel* tm = findModel(out.track))
        for (auto& c : tm->clips)
            if (c.id == out.clip && !c.stretch) {
                const double bpm = tempoAt(tm->clock, start);
                const double end = quarterAt(tm->clock, secondsAt(tm->clock, start) + static_cast<double>(c.sourceFrames) / sampleRate_);
                if (bpm > 0 && std::abs(tempoAt(tm->clock, std::max(start, end - 1e-6)) - bpm) < 1e-6) {
                    c.stretch = true;
                    c.sourceBpm = bpm;
                    c.length = end - start;
                    clipsChanged(*tm);
                }
            }
    return true;
}

std::vector<std::string> Session::sliceClip(const std::string& trackId, const std::string& clipId, std::vector<double> at,
                                            std::string& error) {
    TrackModel* m = findModel(trackId);
    Clip* c = nullptr;
    if (m)
        for (auto& x : m->clips)
            if (x.id == clipId) c = &x;
    if (!c) {
        error = "no clip '" + clipId + "' on track '" + trackId + "'";
        return {};
    }
    const double start = c->start, end = clipEndQuarter(*m, *c);
    std::sort(at.begin(), at.end());
    std::vector<double> cuts;
    for (double q : at)
        if (std::isfinite(q) && q > start + 1e-6 && q < end - 1e-6 && (cuts.empty() || q - cuts.back() > 1e-6))
            cuts.push_back(q);
    if (cuts.empty()) {
        error = "none of the positions fall inside the clip";
        return {};
    }
    EditScope editScope(*this, "Slice clip");
    std::vector<std::string> pieces{clipId};
    for (double q : cuts) {
        const std::string right = splitClip(trackId, pieces.back(), q);
        if (!right.empty()) pieces.push_back(right);
    }
    return pieces;
}

}  // namespace signalbox

// ------------------------------------------------------------------ warp markers

namespace signalbox {

namespace {
// The slowest and fastest a stretch between two markers may run, against the source tempo.
constexpr double kMinWarpRate = 0.125, kMaxWarpRate = 8.0;

std::string warpProblem(const std::vector<WarpPoint>& points, double sourceSeconds, double secondsPerQuarter) {
    if (points.size() > 4096) return "at most 4096 warp markers";
    for (size_t i = 0; i < points.size(); ++i) {
        const auto& p = points[i];
        if (!std::isfinite(p.quarter) || !std::isfinite(p.time)) return "a warp marker is not a number";
        if (p.time < 0.0 || p.time > sourceSeconds) return "a warp marker is outside the audio file";
        if (i == 0) continue;
        const double dq = p.quarter - points[i - 1].quarter, dt = p.time - points[i - 1].time;
        if (dq <= 1e-6 || dt <= 1e-6) return "warp markers must rise in both quarter and time (two markers cannot cross)";
        const double rate = dt / (dq * secondsPerQuarter);  // source seconds played per second at the source tempo
        if (rate < kMinWarpRate || rate > kMaxWarpRate) return "two warp markers stretch the audio by more than 8 times";
    }
    return {};
}
}  // namespace

bool Session::setClipWarp(const std::string& trackId, const std::string& clipId, std::vector<WarpPoint> points,
                          std::string& error) {
    TrackModel* m = findModel(trackId);
    Clip* c = m ? audioClip(m->clips, clipId) : nullptr;
    if (!c) {
        error = "only audio clips have warp markers";
        return false;
    }
    std::stable_sort(points.begin(), points.end(), [](const WarpPoint& a, const WarpPoint& b) { return a.quarter < b.quarter; });
    const double seconds = static_cast<double>(c->audio->numFrames()) / c->audio->sampleRate;
    // A clip at its own speed starts following the tempo (sounding the same
    // today), so the markers have quarters to live in.
    const double bpm = c->stretch ? c->sourceBpm : tempoAt(m->clock, c->start);
    error = warpProblem(points, seconds, 60.0 / bpm);
    if (!error.empty()) return false;
    if (points.empty() && c->warp.empty()) return true;
    EditScope editScope(*this, points.empty() ? "Remove warp markers" : "Warp");
    if (!c->stretch) {
        setClipStretch(trackId, clipId, true);
        m = findModel(trackId);
        c = m ? audioClip(m->clips, clipId) : nullptr;
        if (!c) return false;
    }
    c->warp = std::move(points);
    clipsChanged(*m);
    return true;
}

int Session::warpClipToGrid(const std::string& trackId, const std::string& clipId, double grid, double strength,
                            double sensitivity, std::string& error) {
    const TrackModel* m = findModel(trackId);
    const Clip* c = m ? audioClip(m->clips, clipId) : nullptr;
    if (!c) {
        error = "only audio clips can be warped";
        return -1;
    }
    if (!(grid > 0.0) || !std::isfinite(grid)) {
        error = "grid must be above 0";
        return -1;
    }
    if (c->loopLength > 0) {
        error = "stop the clip looping first";
        return -1;
    }
    strength = std::clamp(strength, 0.0, 1.0);
    EditScope editScope(*this, "Quantize audio");
    if (!c->stretch) setClipStretch(trackId, clipId, true);
    m = findModel(trackId);
    c = m ? audioClip(m->clips, clipId) : nullptr;
    if (!c) return -1;
    // Each hit becomes a marker where it is now, then moves toward the grid
    // line nearest to it on the timeline. The clip's two ends are pinned so
    // only the inside moves.
    const auto [from, to] = playedFrames(*c);
    const auto hits = detectTransients(*c->audio, from, to, sensitivity);
    const double sr = c->audio->sampleRate;
    QuantizeOptions o;
    o.grid = grid;
    o.origin = c->offset - c->start;
    std::vector<WarpPoint> points;
    points.push_back({c->offset, c->sourceFrameAt(c->offset) / sr});
    const double endTime = std::min(c->sourceFrameAt(c->offset + c->length), static_cast<double>(c->audio->numFrames())) / sr;
    const double endQuarter = c->contentQuarterAt(endTime * sr);
    const double spq = 60.0 / c->sourceBpm;
    int moved = 0;
    for (int64_t f : hits) {
        const double time = static_cast<double>(f) / sr;
        const double cq = c->contentQuarterAt(static_cast<double>(f));
        if (cq <= c->offset + 1e-3 || cq >= endQuarter - 1e-3) continue;
        const double target = cq + (quantizeTarget(cq, o) - cq) * strength;
        // Keep it only when it sits after the marker before it without an extreme stretch.
        const auto& prev = points.back();
        const double dq = target - prev.quarter, dt = time - prev.time;
        if (dq <= 1e-3 || dt <= 1e-3) continue;
        const double rate = dt / (dq * spq);
        if (rate < 0.25 || rate > 4.0) continue;
        if (endQuarter - target <= 1e-3) continue;
        const double endRate = (endTime - time) / ((endQuarter - target) * spq);
        if (endRate < 0.25 || endRate > 4.0) continue;
        points.push_back({target, time});
        if (std::fabs(target - cq) > 1e-6) ++moved;
    }
    points.push_back({endQuarter, endTime});
    if (points.size() <= 2) {
        error = "no hits found in the clip; try a higher sensitivity";
        return -1;
    }
    if (!setClipWarp(trackId, clipId, std::move(points), error)) return -1;
    return moved;
}

}  // namespace signalbox
