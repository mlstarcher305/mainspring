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
        const double fpq = framesPerQuarter(c);
        const double a = c.loopLength > 0 ? 0.0 : c.offset;
        const double b = c.loopLength > 0 ? c.loopLength : c.offset + c.length;
        from = c.sourceOffset + static_cast<int64_t>(std::floor(a * fpq));
        to = c.sourceOffset + static_cast<int64_t>(std::ceil(b * fpq));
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
        const double cq = static_cast<double>(f - c->sourceOffset) / fpq;  // content quarter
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
