// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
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
#include "mainspring/Flac.h"

namespace mainspring {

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

bool Session::startExport(const ExportOptions& opts, std::string& error) {
    SessionExporter& ex = *exporter_;
    if (ex.status.running) {
        error = "an export is already running";
        return false;
    }
    static const std::vector<std::string> formats = {"wav16", "wav24", "wav32f", "flac16", "flac24"};
    if (std::find(formats.begin(), formats.end(), opts.format) == formats.end()) {
        error = "format must be one of wav16, wav24, wav32f, flac16, flac24";
        return false;
    }
    if (!opts.mix && !opts.stems) {
        error = "nothing to export: ask for the mix, stems or both";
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

    ex = SessionExporter{};
    ex.options = opts;
    ex.offline = std::move(off);
    ex.status.running = true;
    ex.tap.stems = opts.stems;
    for (const auto& t : ex.offline->tracks_) {
        ex.tap.trackIds.push_back(t.id);
        ex.names["track:" + t.id] = t.name.empty() ? t.id : t.name;
    }
    for (const auto& b : ex.offline->mixer_->buses) {
        ex.tap.busIds[b.key] = b.id;
        ex.names["bus:" + b.id] = b.name.empty() ? b.id : b.name;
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
    ex.status.running = false;
    ex.status.finished = true;
    ex.status.error = "cancelled";
    notify(SessionEvent::Kind::Export, {}, -1, "cancelled");
}

void Session::exportIdle() {
    SessionExporter& ex = *exporter_;
    if (!ex.status.running || !ex.offline) return;
    Session& off = *ex.offline;
    off.idle();
    if (!ex.rendering) {
        // Wait for slots that load in the background (Faust, plugins).
        for (const auto& t : off.tracks_)
            for (int n : t.loading)
                if (n > 0) return;
        off.engine().mixer().setTap(&ex.tap);
        off.locateSeconds(ex.options.startSeconds);
        off.play();
        ex.rendering = true;
    }

    std::vector<float> l(kExportBlock), r(kExportBlock);
    float* out[2] = {l.data(), r.data()};
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(30);
    double lastReported = ex.status.progress;
    while (std::chrono::steady_clock::now() < deadline) {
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

    // Done: trim each stream by its own latency and write the files.
    off.engine().mixer().setTap(nullptr);
    std::string error;
    std::vector<std::string> files;
    const std::string ext = ex.options.format.rfind("flac", 0) == 0 ? ".flac" : ".wav";
    const std::string stem = safeName(ex.options.name);
    for (auto& [key, s] : ex.tap.streams) {
        if (key == "master" && !ex.options.mix) continue;
        AudioData a;
        a.sampleRate = sampleRate_;
        const size_t from = static_cast<size_t>(std::max(0, s.latency));
        const size_t count = static_cast<size_t>(ex.frames);
        for (auto* src : {&s.l, &s.r}) {
            std::vector<float> ch(count, 0.0f);
            for (size_t i = 0; i < count && from + i < src->size(); ++i) ch[i] = (*src)[from + i];
            a.channels.push_back(std::move(ch));
        }
        const std::string label = key == "master" ? stem : stem + " - " + safeName(ex.names[key]);
        const std::string path = (fs::path(ex.options.folder) / (label + ext)).string();
        if (!writeAudio(path, a, ex.options.format, error)) break;
        files.push_back(path);
    }
    ex.offline.reset();
    ex.status.running = false;
    ex.status.finished = true;
    ex.status.progress = 1.0;
    ex.status.error = error;
    ex.status.files = files;
    notify(SessionEvent::Kind::Export, {}, -1, error.empty() ? "finished" : error);
}

}  // namespace mainspring
