// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Session: freezing a track and bouncing it in place. Like export, a second,
// offline Session renders the track faster than real time, a slice per
// idle(), so the app and the API stay responsive and the live engine is
// untouched. What is recorded is the track before its fader and pan, so the
// mixer still works on a frozen or bounced track as before.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>

#include "SessionInternal.h"

namespace signalbox {

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

constexpr int kFreezeBlock = 1024;
constexpr double kMaxFreezeSeconds = 30.0 * 60.0;

std::string fileName(std::string s) {
    for (char& ch : s)
        if (ch == '/' || ch == '\\' || ch == ':' || ch == '*' || ch == '?' || ch == '"' || ch == '<' || ch == '>' ||
            ch == '|')
            ch = '_';
    return s.empty() ? "track" : s;
}

// FNV-1a, so the same project gives the same value on every platform.
std::string fingerprint(const std::string& text) {
    uint64_t h = 1469598103934665603ULL;
    for (unsigned char ch : text) {
        h ^= ch;
        h *= 1099511628211ULL;
    }
    char buf[17];
    std::snprintf(buf, sizeof buf, "%016llx", static_cast<unsigned long long>(h));
    return buf;
}

}  // namespace

std::string Session::freezeSource(const TrackModel& m) const {
    // What the render was made from: the clips (wherever their files now
    // live) and what is in the slots (not their saved state, which changes
    // as plugins run).
    json src = json::array();
    for (const auto& c : m.clips) {
        json cj = clipJson(c);
        cj.erase("file");
        src.push_back(cj);
    }
    json slots = json::array();
    for (const auto& s : m.slots) slots.push_back({s.kind, s.name, s.path, s.code, s.pluginId});
    json all = {{"clips", src}, {"slots", slots}, {"clock", m.clock}};
    if (m.groove.active()) all["groove"] = {m.groove.swing, m.groove.grid};  // older renders stay fresh
    if (!m.midiFx.empty()) {
        // Only when there are any, so tracks frozen before MIDI effects existed stay fresh.
        json fx = json::array();
        for (const auto& f : m.midiFx)
            fx.push_back({f.spec.kind, f.spec.name, f.spec.path, f.spec.code, f.spec.pluginId, f.bypass, f.params});
        all["midiEffects"] = fx;
    }
    return fingerprint(all.dump());
}

bool Session::freezeTrack(const std::string& id, double tail, double seconds, std::string& error) {
    return startTrackRender(id, tail, seconds, false, error);
}

bool Session::bounceTrack(const std::string& id, double tail, double seconds, std::string& error) {
    return startTrackRender(id, tail, seconds, true, error);
}

bool Session::startTrackRender(const std::string& id, double tail, double seconds, bool bounce, std::string& error) {
    const TrackModel* m = findModel(id);
    if (!m) {
        error = "no track " + id;
        return false;
    }
    if (m->holdsSignal) {
        error = "a signal track makes no audio to freeze or bounce";
        return false;
    }
    if (freezer_->find(id)) {
        error = "track " + id + " is already rendering";
        return false;
    }
    if (engine_->track(engineTrack(id)).armed.load()) {
        error = "disarm the track first";
        return false;
    }
    double end = seconds;
    if (!(end > 0)) {
        double last = 0.0;
        for (const auto& c : m->clips) last = std::max(last, secondsAt(m->clock, c.start + c.length));
        if (last <= 0.0) {
            error = "nothing to render: the track has no clips (give a length in seconds)";
            return false;
        }
        end = last + std::clamp(tail, 0.0, 60.0);
    }
    if (end > kMaxFreezeSeconds) {
        error = "renders are limited to 30 minutes";
        return false;
    }

    // The project with only this track, as it sounds unfrozen.
    json j = json::parse(toJson());
    json only = json::array();
    for (auto& t : j["tracks"])
        if (t.value("id", std::string()) == id) {
            t.erase("frozen");
            t["muted"] = false;
            t["solo"] = false;
            only.push_back(t);
        }
    j["tracks"] = only;
    auto off = std::make_unique<Session>();
    off->loaders_ = loaders_;
    off->kinds_ = kinds_;
    off->prepare(sampleRate_, kFreezeBlock, 0, 2);
    if (!off->loadJson(j.dump(), projectPath_, error)) return false;

    FreezeJob job;
    job.trackId = id;
    job.bounce = bounce;
    job.offline = std::move(off);
    job.frames = static_cast<int64_t>(std::llround(end * sampleRate_));
    job.tap.left.reserve(static_cast<size_t>(job.frames) + 2 * kFreezeBlock);
    job.tap.right.reserve(static_cast<size_t>(job.frames) + 2 * kFreezeBlock);
    freezer_->jobs.push_back(std::move(job));
    notify(SessionEvent::Kind::Track, id);
    return true;
}

bool Session::cancelFreeze(const std::string& id) {
    auto& jobs = freezer_->jobs;
    for (auto it = jobs.begin(); it != jobs.end(); ++it)
        if (it->trackId == id) {
            if (it->offline) it->offline->engine().mixer().setTap(nullptr);
            jobs.erase(it);
            notify(SessionEvent::Kind::Track, id);
            return true;
        }
    return false;
}

bool Session::unfreezeTrack(const std::string& id, std::string& error) {
    TrackModel* m = findModel(id);
    if (!m) {
        error = "no track " + id;
        return false;
    }
    if (!m->frozen) {
        notify(SessionEvent::Kind::Track, id);  // nothing to undo, but say so
        return true;
    }
    EditScope editScope(*this, "Unfreeze");
    m->frozen.reset();
    m->frozenSource.clear();
    pushClips(*m);
    notify(SessionEvent::Kind::Track, id);
    notify(SessionEvent::Kind::Clips, id);
    markDirty();
    return true;
}

void Session::freezeIdle() {
    auto& jobs = freezer_->jobs;
    while (!jobs.empty()) {
        FreezeJob& job = jobs.front();
        if (!findModel(job.trackId)) {  // removed while it rendered
            jobs.pop_front();
            continue;
        }
        Session& off = *job.offline;
        off.idle();
        if (!job.rendering) {
            for (const auto& t : off.tracks_)
                for (int n : t.loading)
                    if (n > 0) return;  // slots still loading
            off.engine().mixer().setTap(&job.tap);
            off.locateSeconds(job.range ? job.from : 0.0);
            off.play();
            job.rendering = true;
        }
        std::vector<float> l(kFreezeBlock), r(kFreezeBlock);
        float* out[2] = {l.data(), r.data()};
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(30);
        auto have = [&] {
            return static_cast<int64_t>(job.tap.left.size()) - std::max(0, job.tap.latency);
        };
        const double before = job.progress;
        while (have() < job.frames && std::chrono::steady_clock::now() < deadline) {
            OfflineRenderScope offline;
            off.process(nullptr, 0, out, 2, kFreezeBlock);
            if (job.tap.left.empty()) {
                // The track never reached the mixer (no clock): give up.
                job.tap.latency = 0;
                break;
            }
        }
        job.progress = std::clamp(static_cast<double>(have()) / static_cast<double>(std::max<int64_t>(1, job.frames)),
                                  0.0, 1.0);
        if (have() < job.frames && !job.tap.left.empty()) {
            if (job.progress - before >= 0.1) notify(SessionEvent::Kind::Track, job.trackId);
            return;
        }
        off.engine().mixer().setTap(nullptr);
        job.offline.reset();
        finishTrackRender(job);
        jobs.pop_front();
        return;  // one finished job per idle is plenty
    }
}

void Session::finishTrackRender(FreezeJob& job) {
    TrackModel* m = findModel(job.trackId);
    if (!m) return;
    auto audio = std::make_shared<AudioData>();
    audio->sampleRate = sampleRate_;
    const auto skip = static_cast<size_t>(std::max(0, job.tap.latency));
    const auto count = static_cast<size_t>(std::max<int64_t>(0, job.frames));
    audio->channels.assign(2, std::vector<float>(count, 0.0f));
    for (size_t i = 0; i < count && skip + i < job.tap.left.size(); ++i) {
        audio->channels[0][i] = job.tap.left[skip + i];
        audio->channels[1][i] = job.tap.right[skip + i];
    }
    job.tap.left = {};
    job.tap.right = {};

    const std::string dir = projectPath_.empty() ? scratchDir_ : (fs::path(projectPath_) / "audio").string();
    std::error_code ec;
    fs::create_directories(dir, ec);
    const std::string label = fileName(m->name) + (job.bounce ? " bounce" : " frozen");
    std::string file;
    for (int n = 1;; ++n) {
        file = (fs::path(dir) / (label + (n > 1 ? " " + std::to_string(n) : "") + ".wav")).string();
        if (!fs::exists(file, ec)) break;
    }
    if (!writeWav(file, *audio, 32)) {
        notify(SessionEvent::Kind::Error, job.trackId, -1, "cannot write " + file);
        notify(SessionEvent::Kind::Track, job.trackId);
        return;
    }
    audioCache_[file] = audio;

    Clip c;
    c.type = Clip::Type::Audio;
    c.id = newClipId();
    c.name = m->name + (job.bounce ? " (bounce)" : " (frozen)");
    c.start = 0.0;
    c.audio = audio;
    c.file = file;
    c.sourceOffset = 0;
    c.sourceFrames = static_cast<int64_t>(count);
    c.length = quarterAt(m->clock, static_cast<double>(count) / sampleRate_);
    if (job.range) {
        finishRangeBounce(job, c);
        return;
    }

    if (!job.bounce) {
        EditScope editScope(*this, "Freeze");
        m->frozen = c;
        m->frozenSource = freezeSource(*m);
        pushClips(*m);
        notify(SessionEvent::Kind::Track, m->id);
        notify(SessionEvent::Kind::Clips, m->id);
        markDirty();
        return;
    }

    // Bounce: a new audio track right after this one, sounding the same
    // through the same fader, pan and output; this one is muted.
    beginEdit("Bounce");
    const std::string source = m->id;
    const std::string name = m->name + " bounce";
    const std::string clock = m->clock;
    const int at = engineTrack(source);
    const Track& src = engine_->track(at);
    const float gain = src.gain.load(), pan = src.pan.load();
    std::string id = addTrack("audio", name, clock);
    if (id.empty()) {
        endEdit();
        notify(SessionEvent::Kind::Error, source, -1, "cannot add an audio track for the bounce (is the audio track type turned off?)");
        notify(SessionEvent::Kind::Track, source);
        return;
    }
    TrackModel* b = findModel(id);
    b->clips.push_back(c);
    pushClips(*b);
    setGain(id, gain);
    setPan(id, pan);
    std::string err;
    setOutput(id, mixer_->outputOf(source), err);
    moveTrack(id, at + 1);
    setMuted(source, true);
    endEdit();
    notify(SessionEvent::Kind::Clips, id);
    notify(SessionEvent::Kind::Track, source);
    markDirty();
}

}  // namespace signalbox
