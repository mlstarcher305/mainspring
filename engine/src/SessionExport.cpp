// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Session: exporting the mix and stems. A second, offline Session is built
// from the project and rendered faster than real time, a slice per idle(),
// so the app and the API stay responsive and the live engine is untouched.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>

#include "SessionInternal.h"
#include "signalbox/Flac.h"
#include "signalbox/Loudness.h"

namespace signalbox {

namespace fs = std::filesystem;

namespace {

constexpr int kExportBlock = 1024;

std::string safeName(std::string s) {
    for (auto& c : s)
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
            c = '-';
    while (!s.empty() && (s.back() == ' ' || s.back() == '.')) s.pop_back();
    return s.empty() ? "untitled" : s;
}

bool writeWav24(const std::string& path, const AudioData& a) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const uint32_t ch = static_cast<uint32_t>(a.channels.size());
    const uint32_t rate = static_cast<uint32_t>(std::lround(a.sampleRate));
    const uint32_t frames = static_cast<uint32_t>(a.numFrames());
    const uint32_t dataBytes = frames * ch * 3;
    auto u32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i) std::fputc(static_cast<int>((v >> (8 * i)) & 0xFF), f);
    };
    auto u16 = [&](uint16_t v) {
        std::fputc(v & 0xFF, f);
        std::fputc(v >> 8, f);
    };
    std::fwrite("RIFF", 1, 4, f);
    u32(36 + dataBytes);
    std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16);
    u16(1);
    u16(static_cast<uint16_t>(ch));
    u32(rate);
    u32(rate * ch * 3);
    u16(static_cast<uint16_t>(ch * 3));
    u16(24);
    std::fwrite("data", 1, 4, f);
    u32(dataBytes);
    std::vector<uint8_t> buf;
    buf.reserve(static_cast<size_t>(frames) * ch * 3);
    for (uint32_t i = 0; i < frames; ++i)
        for (uint32_t c = 0; c < ch; ++c) {
            const int32_t v = floatToPcm(a.channels[c][i], 24);
            buf.push_back(static_cast<uint8_t>(v & 0xFF));
            buf.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
            buf.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
        }
    const bool ok = std::fwrite(buf.data(), 1, buf.size(), f) == buf.size();
    return std::fclose(f) == 0 && ok;
}

bool writeAudio(const std::string& path, const AudioData& a, const std::string& format, std::string& error) {
    bool ok = false;
    if (format == "wav16") ok = writeWav(path, a, 16);
    else if (format == "wav24") ok = writeWav24(path, a);
    else if (format == "wav32f") ok = writeWav(path, a, 32);
    else if (format == "flac16") return writeFlac(path, a, 16, error);
    else if (format == "flac24") return writeFlac(path, a, 24, error);
    if (!ok) error = "cannot write " + path;
    return ok;
}

}  // namespace

void SessionExporter::Tap::removeSpool() {
    close();
    streams.clear();
    if (!spoolDir.empty()) {
        std::error_code ec;
        fs::remove_all(spoolDir, ec);
        spoolDir.clear();
    }
}

bool Session::startExport(const ExportOptions& asked, std::string& error) {
    SessionExporter& ex = *exporter_;
    ExportOptions opts = asked;
    if (opts.measureOnly) {
        // Only the mix, spooled in the system's temporary folder and thrown away once it is measured.
        std::error_code ec;
        opts.folder = (fs::temp_directory_path(ec) / "signalbox-measure").string();
        opts.format = "wav32f";
        opts.mix = true;
        opts.stems = false;
        opts.groups.clear();
    }
    if (ex.status.running) {
        error = "an export is already running";
        return false;
    }
    if (ex.listen.running) {
        error = "the levels are being set by listening: wait for that to end";
        return false;
    }
    static const std::vector<std::string> formats = {"wav16", "wav24", "wav32f", "flac16", "flac24"};
    if (std::find(formats.begin(), formats.end(), opts.format) == formats.end()) {
        error = "format must be one of wav16, wav24, wav32f, flac16, flac24";
        return false;
    }
    if (!opts.mix && !opts.stems && opts.groups.empty()) {
        error = "nothing to export: ask for the mix, stems, groups or any of them";
        return false;
    }
    for (const auto& g : opts.groups) {
        const BusModel* b = mixer_->group(g);
        if (!b || b->mode != "sum") {
            error = "no group " + g + " with its own audio to bounce (vca groups have none)";
            return false;
        }
    }
    if (opts.normalize && !(opts.normalizeDb <= 0.0 && opts.normalizeDb >= -60.0)) {
        error = "normalize to a peak between -60 and 0 dBFS";
        return false;
    }
    if (opts.loudness && !(opts.loudnessLufs <= -5.0 && opts.loudnessLufs >= -40.0)) {
        error = "a loudness between -40 and -5 LUFS";
        return false;
    }
    if (opts.folder.empty()) {
        error = "give a folder to export into";
        return false;
    }
    std::error_code ec;
    fs::create_directories(opts.folder, ec);
    if (!fs::is_directory(opts.folder, ec)) {
        error = "cannot create " + opts.folder;
        return false;
    }

    // Length: the end of the last clip unless given.
    double end = opts.endSeconds;
    if (end < 0) {
        double last = 0.0;
        for (const auto& t : tracks_)
            for (const auto& c : t.clips) last = std::max(last, secondsAt(t.clock, c.start + c.length));
        end = (last > 0 ? last : 10.0) + std::max(0.0, opts.tailSeconds);
    }
    if (!(end > opts.startSeconds) || opts.startSeconds < 0) {
        error = "the end must come after the start";
        return false;
    }
    if (end - opts.startSeconds > 3 * 3600) {
        error = "exports are limited to three hours";
        return false;
    }

    auto off = std::make_unique<Session>();
    off->loaders_ = loaders_;
    off->prepare(sampleRate_, kExportBlock, 0, 2);
    if (!off->loadJson(toJson(), projectPath_, error)) return false;

    ex.offline.reset();
    ex.tap = std::make_unique<SessionExporter::Tap>();
    ex.names.clear();
    ex.rendering = false;
    ex.frames = ex.rendered = 0;
    ex.latency = 0;
    ex.status = {};
    ex.options = opts;
    // Spool folder for the raw streams, removed when the export ends.
    for (int n = 0;; ++n) {
        const fs::path dir = fs::path(opts.folder) / (".signalbox-export-" + std::to_string(n));
        if (fs::create_directory(dir, ec)) {
            ex.tap->spoolDir = dir.string();
            break;
        }
        if (ec || n > 1000) {
            error = "cannot write in " + opts.folder;
            return false;
        }
    }
    ex.offline = std::move(off);
    ex.status.running = true;
    ex.tap->stems = opts.stems;
    for (const auto& g : opts.groups) ex.tap->groups.push_back(mixer_->group(g)->id);
    ex.tap->mixPair = ex.offline->engine().mixer().mixPair();
    for (const auto& t : ex.offline->tracks_) {
        ex.tap->trackIds.push_back(t.id);
        ex.names["track:" + t.id] = t.name.empty() ? t.id : t.name;
    }
    // A group that is the only thing reaching the mix outputs is the mix
    // itself: no stem for it unless asked for by name.
    const SessionMixer& omx = *ex.offline->mixer_;
    std::string soleMix;
    for (const auto& t : ex.offline->tracks_)
        if (omx.outputOf(t.id) == omx.mixTarget) soleMix = "\x01";
    for (const auto& b : omx.buses)
        if (b.strip.output == omx.mixTarget) soleMix = soleMix.empty() ? b.id : "\x01";
    for (const auto& b : omx.buses) {
        if (b.key < 0) continue;
        if (b.id == soleMix && std::find(ex.tap->groups.begin(), ex.tap->groups.end(), b.id) == ex.tap->groups.end()) continue;
        ex.tap->busIds[b.key] = b.id;
        ex.names["group:" + b.id] = b.name.empty() ? b.id : b.name;
    }
    ex.frames = static_cast<int64_t>(std::llround((end - opts.startSeconds) * sampleRate_));
    ex.status.seconds = end - opts.startSeconds;
    notify(SessionEvent::Kind::Export);
    return true;
}

ExportStatus Session::exportStatus() const { return exporter_->status; }

void Session::cancelExport() {
    SessionExporter& ex = *exporter_;
    if (!ex.status.running) return;
    if (ex.offline) ex.offline->engine().mixer().setTap(nullptr);
    ex.offline.reset();
    ex.tap->removeSpool();
    ex.status.running = false;
    ex.status.finished = true;
    ex.status.error = "cancelled";
    notify(SessionEvent::Kind::Export, {}, -1, "cancelled");
}

void Session::exportIdle() {
    SessionExporter& ex = *exporter_;
    if (ex.listen.running) {
        listenIdle();
        return;
    }
    if (!ex.status.running || !ex.offline) return;
    Session& off = *ex.offline;
    off.idle();
    if (!ex.rendering) {
        // Wait for slots that load in the background (Faust, plugins).
        for (const auto& t : off.tracks_)
            for (int n : t.loading)
                if (n > 0) return;
        off.engine().mixer().setTap(ex.tap.get());
        off.locateSeconds(ex.options.startSeconds);
        off.play();
        ex.rendering = true;
    }

    std::vector<float> l(kExportBlock), r(kExportBlock);
    float* out[2] = {l.data(), r.data()};
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(30);
    double lastReported = ex.status.progress;
    while (std::chrono::steady_clock::now() < deadline) {
        OfflineRenderScope offline;
        off.process(nullptr, 0, out, 2, kExportBlock);
        ex.rendered += kExportBlock;
        ex.latency = std::max(ex.latency, off.engine().mixer().latency());
        if (ex.rendered >= ex.frames + ex.latency) break;
    }
    ex.status.progress = std::min(1.0, double(ex.rendered) / double(std::max<int64_t>(1, ex.frames + ex.latency)));
    if (ex.rendered < ex.frames + ex.latency) {
        if (ex.status.progress - lastReported >= 0.1 || lastReported == 0.0)
            notify(SessionEvent::Kind::Export, {}, -1, "progress");
        return;
    }

    // Done: trim each stream by its own latency and write the files, one
    // stream in memory at a time.
    off.engine().mixer().setTap(nullptr);
    ex.tap->close();
    std::string error;
    if (ex.tap->failed) error = "cannot write temporary files in " + ex.options.folder;
    std::vector<std::string> files;
    const std::string ext = ex.options.format.rfind("flac", 0) == 0 ? ".flac" : ".wav";
    const std::string stem = safeName(ex.options.name);
    // The mix first, then tracks in their order, then groups.
    std::vector<std::string> order = {"mix"};
    for (const auto& id : ex.tap->trackIds) order.push_back("track:" + id);
    for (const auto& [k, id] : ex.tap->busIds) order.push_back("group:" + id);
    const size_t count = static_cast<size_t>(ex.frames);
    auto read = [&](const SessionExporter::Tap::Stream& s) {
        AudioData a;
        a.sampleRate = sampleRate_;
        a.channels.assign(2, std::vector<float>(count, 0.0f));
        if (std::FILE* f = std::fopen(s.path.c_str(), "rb")) {
            std::fseek(f, static_cast<long>(std::max(0, s.latency)) * 2 * static_cast<long>(sizeof(float)), SEEK_SET);
            std::vector<float> buf(8192 * 2);
            size_t at = 0;
            while (at < count) {
                const size_t want = std::min<size_t>(8192, count - at);
                const size_t got = std::fread(buf.data(), sizeof(float) * 2, want, f);
                for (size_t i = 0; i < got; ++i) {
                    a.channels[0][at + i] = buf[i * 2];
                    a.channels[1][at + i] = buf[i * 2 + 1];
                }
                at += got;
                if (got < want) break;
            }
            std::fclose(f);
        }
        return a;
    };
    // Normalize: one gain, measured on the mix and used for every file, so
    // the stems still add up to the mix.
    float gain = 1.0f;
    double gainDb = 0.0;
    bool measured = false;
    double lufs = 0.0, peakDb = 0.0;
    if (auto mix = ex.tap->streams.find("mix"); mix != ex.tap->streams.end() && error.empty()) {
        // The mix is measured whole on every export: its highest sample and its integrated loudness.
        const AudioData a = read(mix->second);
        float peak = 0.0f;
        for (const auto& ch : a.channels)
            for (float v : ch) peak = std::max(peak, std::abs(v));
        Loudness meter;
        meter.prepare(a.sampleRate);
        const size_t frames = a.numFrames();
        for (size_t at = 0; at < frames && a.channels.size() >= 2; at += 4096)
            meter.process(a.channels[0].data() + at, a.channels[1].data() + at, static_cast<int>(std::min<size_t>(4096, frames - at)));
        const double heard = meter.integrated();
        const double top = peak > 1e-6f ? 20.0 * std::log10(double(peak)) : 0.0;
        if (peak > 1e-6f && !ex.options.measureOnly) {
            if (ex.options.loudness && heard > -70.0) {
                // To a loudness: the gain that brings the mix to the target, held back where it would lift
                // the highest sample over the ceiling.
                const double ceiling = ex.options.normalize ? ex.options.normalizeDb : -1.0;
                gainDb = std::min(ex.options.loudnessLufs - heard, ceiling - top);
            } else if (ex.options.normalize && !ex.options.loudness) {
                gainDb = ex.options.normalizeDb - top;
            }
            if (gainDb != 0.0) gain = static_cast<float>(std::pow(10.0, gainDb / 20.0));
        }
        if (peak > 1e-6f && heard > -70.0) {
            measured = true;
            lufs = heard + gainDb;
            peakDb = top + gainDb;
        }
    }
    for (const auto& key : order) {
        auto found = ex.tap->streams.find(key);
        if (found == ex.tap->streams.end()) continue;
        if (!error.empty()) break;
        if (key == "mix" && !ex.options.mix) continue;
        if (ex.options.measureOnly) break;
        AudioData a = read(found->second);
        if (gain != 1.0f)
            for (auto& ch : a.channels)
                for (float& v : ch) v *= gain;
        const std::string label = key == "mix" ? stem : stem + " - " + safeName(ex.names[key]);
        const std::string path = (fs::path(ex.options.folder) / (label + ext)).string();
        if (!writeAudio(path, a, ex.options.format, error)) break;
        files.push_back(path);
    }
    ex.tap->removeSpool();
    ex.offline.reset();
    ex.status.running = false;
    ex.status.finished = true;
    ex.status.progress = 1.0;
    ex.status.error = error;
    ex.status.files = files;
    ex.status.gainDb = error.empty() ? gainDb : 0.0;
    ex.status.measured = error.empty() && measured;
    ex.status.lufs = ex.status.measured ? lufs : 0.0;
    ex.status.peakDb = ex.status.measured ? peakDb : 0.0;
    notify(SessionEvent::Kind::Export, {}, -1, error.empty() ? "finished" : error);
}

bool Session::levelByListening(const std::vector<std::string>& trackIds, std::string& error, const std::string& markerId) {
    SessionExporter& ex = *exporter_;
    if (ex.status.running || ex.listen.running) {
        error = ex.status.running ? "an export is running" : "already listening";
        return false;
    }
    for (const auto& id : trackIds)
        if (!findModel(id)) {
            error = "no track '" + id + "'";
            return false;
        }
    double from = 0.0, to = 0.0;
    if (!markerId.empty()) {
        if (!sectionRange(markerId, from, to)) {
            error = "no marker '" + markerId + "'";
            return false;
        }
        if (to - from < 0.25) {
            error = "the section is too short to listen to";
            return false;
        }
    }
    int withClips = 0;
    std::vector<std::string> here;  // the tracks to level when a section is heard
    double last = 0.0;
    for (const auto& t : tracks_) {
        if (t.holdsSignal || t.clips.empty()) continue;
        bool inside = markerId.empty();
        for (const auto& c : t.clips) {
            const double a = secondsAt(t.clock, c.start), b = secondsAt(t.clock, c.start + c.length);
            last = std::max(last, b);
            inside = inside || (a < to - 1e-6 && b > from + 1e-6);
        }
        if (inside && (trackIds.empty() || std::find(trackIds.begin(), trackIds.end(), t.id) != trackIds.end())) {
            ++withClips;
            here.push_back(t.id);
        }
    }
    if (withClips < 2) {
        error = markerId.empty() ? "two tracks or more with clips are needed to balance" : "two tracks or more with clips in the section are needed to balance";
        return false;
    }
    // The project as it is, with nothing soloed: every part is heard on its own anyway.
    nlohmann::json j = nlohmann::json::parse(toJson());
    for (auto& t : j["tracks"]) t["solo"] = false;
    auto off = std::make_unique<Session>();
    off->loaders_ = loaders_;
    off->prepare(sampleRate_, kExportBlock, 0, 2);
    if (!off->loadJson(j.dump(), projectPath_, error)) return false;

    ex.ear = std::make_unique<SessionExporter::Ear>();
    ex.earIds.clear();
    for (const auto& t : off->tracks_) ex.earIds.push_back(t.id);
    ex.ear->tracks.assign(ex.earIds.size(), {});
    // A section's listen runs to the end of a block, where the next section may already sound.
    ex.earOnly = markerId.empty() ? trackIds : here;
    ex.offline = std::move(off);
    ex.rendering = false;
    ex.rendered = 0;
    ex.latency = 0;
    // Half an hour of song says as much as the whole of a longer one.
    ex.frames = static_cast<int64_t>(std::llround(std::min(markerId.empty() ? last + 1.0 : to - from, 1800.0) * sampleRate_));
    ex.earFrom = from;
    const int serial = ex.listen.serial + 1;
    ex.listen = {};
    ex.listen.serial = serial;
    ex.listen.running = true;
    return true;
}

Session::ListenStatus Session::listenStatus() const { return exporter_->listen; }

void Session::listenIdle() {
    SessionExporter& ex = *exporter_;
    if (!ex.listen.running || !ex.offline) return;
    Session& off = *ex.offline;
    off.idle();
    if (!ex.rendering) {
        // Wait for slots that load in the background (Faust, plugins).
        for (const auto& t : off.tracks_)
            for (int n : t.loading)
                if (n > 0) return;
        off.engine().mixer().setTap(ex.ear.get());
        off.locateSeconds(ex.earFrom);
        off.play();
        ex.rendering = true;
    }
    std::vector<float> l(kExportBlock), r(kExportBlock);
    float* out[2] = {l.data(), r.data()};
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(30);
    while (std::chrono::steady_clock::now() < deadline) {
        OfflineRenderScope offline;
        off.process(nullptr, 0, out, 2, kExportBlock);
        ex.rendered += kExportBlock;
        if (ex.rendered >= ex.frames) break;
    }
    ex.listen.progress = std::min(1.0, double(ex.rendered) / double(std::max<int64_t>(1, ex.frames)));
    if (ex.rendered < ex.frames) return;

    off.engine().mixer().setTap(nullptr);
    ex.offline.reset();
    ex.listen.running = false;
    ex.listen.finished = true;
    ++ex.listen.serial;
    ex.listen.progress = 1.0;
    // What each fader should be for its part, before any is held to the top of the scale.
    struct Want {
        HeardLevel level;
        double gain = 0.0;
        float now = 0.0f;
        std::vector<float> peaks;
    };
    std::vector<Want> wants;
    double top = 0.0;
    for (const auto& t : state().tracks) {
        if (t.holdsSignal || t.clips.empty() || t.muted) continue;
        if (!ex.earOnly.empty() && std::find(ex.earOnly.begin(), ex.earOnly.end(), t.id) == ex.earOnly.end()) continue;
        const auto at = std::find(ex.earIds.begin(), ex.earIds.end(), t.id);
        if (at == ex.earIds.end()) continue;  // added since the listen began
        const auto& heard = ex.ear->tracks[static_cast<size_t>(at - ex.earIds.begin())];
        if (heard.blocks == 0) continue;  // it never sounded
        const double rms = std::sqrt(heard.sum / double(heard.blocks));
        Want w;
        w.level.id = t.id;
        w.level.role = balanceRole(t);
        w.level.loudness = 20.0 * std::log10(rms);
        w.gain = (w.level.role == "drums" ? 0.8 : w.level.role == "support" ? 0.5 : 0.7) / rms;
        w.now = t.gain;
        w.peaks = heard.peaks;
        top = std::max(top, w.gain);
        wants.push_back(w);
    }
    ex.ear.reset();
    if (wants.size() < 2) {
        ex.listen.error = "fewer than two tracks made a sound";
        return;
    }
    // Room at the top: the tracks' peaks at these faders, added the way sounds
    // that do not move together add (the root of the sum of their squares),
    // block by block. Where the loudest block would pass -1 dB every fader
    // comes down by the same amount, so the balance stays.
    size_t blocks = 0;
    for (const auto& w : wants) blocks = std::max(blocks, w.peaks.size());
    double loudest = 0.0;
    for (size_t b = 0; b < blocks; ++b) {
        double sum = 0.0;
        for (const auto& w : wants) {
            if (b >= w.peaks.size()) continue;
            const double v = std::clamp(w.gain * 0.8 / top, 0.05, 0.8) * w.peaks[b];
            sum += v * v;
        }
        loudest = std::max(loudest, std::sqrt(sum));
    }
    const double ceiling = 0.891;  // -1 dB
    const double trim = loudest > ceiling ? ceiling / loudest : 1.0;
    ex.listen.trim = trim < 1.0 ? std::round(20.0 * std::log10(trim) * 10.0) / 10.0 : 0.0;
    ex.listen.peak = loudest > 0.0 ? std::round(20.0 * std::log10(loudest * trim) * 10.0) / 10.0 : -144.0;
    bool any = false;
    for (auto& w : wants) {
        w.level.gain = static_cast<float>(std::clamp(w.gain * 0.8 / top * trim, 0.05, 0.8));
        w.level.gain = std::round(w.level.gain * 1000.0f) / 1000.0f;
        w.level.changed = std::abs(w.level.gain - w.now) > 2e-3f;
        any = any || w.level.changed;
    }
    if (any) {
        beginEdit("Levels by listening");
        for (const auto& w : wants)
            if (w.level.changed) setGain(w.level.id, w.level.gain);
        endEdit();
    }
    for (const auto& w : wants) ex.listen.tracks.push_back(w.level);
}

}  // namespace signalbox
