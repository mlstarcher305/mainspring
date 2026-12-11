// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The samples.* methods: the user's sample library (folders, search, tags,
// favorites, corrections), auditioning, and relinking a project's missing
// audio. See docs/SAMPLES.md.
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <stdexcept>

#include "signalbox/api/ApiHost.h"

namespace signalbox::api {

namespace fs = std::filesystem;

namespace {

json sampleJson(const SampleInfo& s) {
    const auto& a = s.analysis;
    json overview = json::array();
    for (uint8_t v : a.overview) overview.push_back(static_cast<int>(v));
    const double bpm = s.bpm();
    const std::string key = s.key();
    auto round = [](double v, double step) { return std::round(v / step) * step; };
    return {{"path", s.path},
            {"name", s.name},
            {"format", s.format},
            {"root", s.root},
            {"folder", s.folder},
            {"seconds", round(a.seconds, 0.001)},
            {"sampleRate", a.sampleRate},
            {"channels", a.channels},
            {"bpm", bpm > 0 ? json(bpm) : json(nullptr)},
            {"bpmFrom", s.bpmSet ? (bpm > 0 ? "user" : "") : (bpm > 0 ? a.bpmFrom : "")},
            {"key", key.empty() ? json(nullptr) : json(key)},
            {"keyFrom", s.keySet ? (key.empty() ? "" : "user") : (key.empty() ? "" : a.keyFrom)},
            {"type", s.type() == "loop" ? "loop" : "one-shot"},
            {"category", s.category()},
            {"peak", round(a.peak, 0.0001)},
            {"loudness", round(a.loudness, 0.0001)},
            {"overview", overview},
            {"favorite", s.favorite},
            {"tags", s.tags},
            {"collections", s.collections},
            {"uses", s.uses},
            {"lastUsed", s.lastUsed},
            {"error", s.error}};
}

json scanJson(const SampleScanStatus& st) {
    return {{"scanning", st.scanning},
            {"folder", st.folder},
            {"seen", st.seen},
            {"analysed", st.analysed},
            {"samples", st.samples}};
}

json facetJson(const std::vector<SampleLibrary::Facet>& list) {
    json out = json::array();
    for (const auto& f : list) out.push_back({{"name", f.name}, {"count", f.count}});
    return out;
}

std::string canonical(const std::string& path) {
    std::error_code ec;
    auto p = fs::weakly_canonical(fs::absolute(path), ec);
    return ec ? path : p.string();
}

}  // namespace

json ApiHost::previewJson() const {
    const auto st = session_.preview().state();
    return {{"playing", st.playing},
            {"path", st.playing ? st.name : std::string()},
            {"seconds", st.playing ? std::round(st.seconds * 1000.0) / 1000.0 : 0.0},
            {"length", st.playing ? std::round(st.length * 1000.0) / 1000.0 : 0.0},
            {"speed", st.playing ? st.speed : 1.0},
            {"loop", st.playing && st.loop}};
}

void ApiHost::preview(const std::string& path, bool sync, bool loop, float gain, double start) {
    auto audio = std::make_shared<AudioData>();
    std::string error;
    if (!samples_->read(path, *audio, error)) throw std::runtime_error(error.empty() ? "can't read " + path : error);
    Preview::Options o;
    o.loop = loop;
    o.gain = gain;
    o.startSeconds = start;
    previewBpm_ = 0.0;
    if (sync) {
        double bpm = 0.0;
        if (auto s = samples_->get(path)) bpm = s->bpm();
        if (bpm <= 0.0) {
            // Not in the library: read its name and listen to it.
            const auto a = analyseSample(*audio, fs::path(path).stem().string(), fs::path(path).parent_path().filename().string());
            if (a.type == "loop") bpm = a.bpm;
        }
        const auto st = session_.state();
        if (bpm > 0.0 && !st.clocks.empty()) {
            const auto& clock = st.clocks.front();
            o.speed = clock.bpm / bpm;
            previewBpm_ = bpm;
            if (st.transport.playing && start <= 0.0 && audio->sampleRate > 0) {
                // In time with the beat: as far into the sample as the clock
                // is into a stretch of the sample's length.
                const double quarters = static_cast<double>(audio->numFrames()) / audio->sampleRate * bpm / 60.0;
                if (quarters > 0.0) o.startSeconds = std::fmod(clock.quarter, quarters) * 60.0 / bpm;
            }
        }
    }
    session_.preview().play(std::move(audio), path, o);
}

void ApiHost::bindSamples() {
    auto roots = [this] {
        json list = json::array();
        const auto all = samples_->roots();
        std::map<std::string, int> counts;
        SampleQuery q;
        q.limit = 0;
        for (const auto& r : all) {
            q.root = r;
            counts[r] = static_cast<int>(samples_->search(q).total);
        }
        for (const auto& r : all) {
            std::error_code ec;
            list.push_back({{"path", r},
                            {"name", fs::path(r).filename().string()},
                            {"samples", counts[r]},
                            {"exists", fs::is_directory(r, ec)}});
        }
        return json{{"roots", list}, {"scan", scanJson(samples_->status())}};
    };

    api_->on("samples.roots", [roots](const json&, CallContext&) { return roots(); });
    api_->on("samples.addRoot", [this, roots](const json& p, CallContext&) {
        std::string error;
        if (!samples_->addRoot(p.at("path").get<std::string>(), error)) throw ApiError(errc::InvalidValue, error);
        return roots();
    });
    api_->on("samples.removeRoot", [this, roots](const json& p, CallContext&) {
        const auto path = p.at("path").get<std::string>();
        if (!samples_->removeRoot(path)) throw ApiError(errc::NotFound, "not a library folder: " + path);
        return roots();
    });
    api_->on("samples.scan", [this](const json& p, CallContext&) {
        const auto path = p.value("path", std::string());
        if (!path.empty()) {
            const auto all = samples_->roots();
            if (std::find(all.begin(), all.end(), canonical(path)) == all.end() &&
                std::find(all.begin(), all.end(), path) == all.end())
                throw ApiError(errc::NotFound, "not a library folder: " + path);
            samples_->scan(canonical(path));
        } else {
            samples_->scan();
        }
        return scanJson(samples_->status());
    });
    api_->on("samples.search", [this](const json& p, CallContext&) {
        SampleQuery q;
        q.text = p.value("text", std::string());
        q.type = p.value("type", std::string());
        q.category = p.value("category", std::string());
        q.bpmMin = p.value("bpmMin", 0.0);
        q.bpmMax = p.value("bpmMax", 0.0);
        q.key = p.value("key", std::string());
        if (!q.key.empty() && normaliseKey(q.key).empty()) throw ApiError(errc::InvalidValue, "not a key: " + q.key);
        q.keyRelative = p.value("keyRelative", false);
        q.favorites = p.value("favorites", false);
        q.tag = p.value("tag", std::string());
        q.collection = p.value("collection", std::string());
        q.root = p.value("root", std::string());
        q.maxSeconds = p.value("maxSeconds", 0.0);
        q.sort = p.value("sort", std::string("name"));
        q.offset = p.value("offset", size_t{0});
        q.limit = p.value("limit", size_t{100});
        const auto r = samples_->search(q);
        json list = json::array();
        for (const auto& s : r.samples) list.push_back(sampleJson(s));
        return json{{"total", r.total}, {"samples", list}};
    });
    api_->on("samples.get", [this](const json& p, CallContext&) {
        const auto path = p.at("path").get<std::string>();
        auto s = samples_->get(path);
        if (!s) throw ApiError(errc::NotFound, "not in the library: " + path);
        return sampleJson(*s);
    });
    api_->on("samples.update", [this](const json& p, CallContext& ctx) {
        const auto path = p.at("path").get<std::string>();
        if (!ctx.local && !samples_->get(path)) throw ApiError(errc::LocalOnly, "only files in the library can be changed from another computer");
        SampleLibrary::Change c;
        if (p.contains("favorite")) c.favorite = p["favorite"].get<bool>();
        if (p.contains("tags")) c.tags = p["tags"].get<std::vector<std::string>>();
        if (p.contains("collections")) c.collections = p["collections"].get<std::vector<std::string>>();
        if (p.contains("bpm"))
            c.bpm = p["bpm"].is_null() ? std::optional<double>() : std::optional<double>(p["bpm"].get<double>());
        auto text = [&](const char* name, std::optional<std::optional<std::string>>& field) {
            if (!p.contains(name)) return;
            field = p[name].is_null() ? std::optional<std::string>() : std::optional<std::string>(p[name].get<std::string>());
        };
        text("key", c.key);
        text("type", c.type);
        text("category", c.category);
        if (c.key && *c.key && !c.key->value().empty() && normaliseKey(**c.key).empty())
            throw ApiError(errc::InvalidValue, "not a key: " + **c.key);
        std::string error;
        auto s = samples_->update(path, c, error);
        if (!s) throw ApiError(errc::NotFound, error);
        return sampleJson(*s);
    });
    api_->on("samples.facets", [this](const json&, CallContext&) {
        const auto f = samples_->facets();
        return json{{"total", f.total},
                    {"loops", f.loops},
                    {"oneShots", f.oneShots},
                    {"favorites", f.favorites},
                    {"categories", facetJson(f.categories)},
                    {"keys", facetJson(f.keys)},
                    {"tags", facetJson(f.tags)},
                    {"collections", facetJson(f.collections)}};
    });
    api_->on("samples.renameCollection", [this](const json& p, CallContext&) {
        return json{{"changed", samples_->renameCollection(p.at("from").get<std::string>(), p.at("to").get<std::string>())}};
    });
    api_->on("samples.preview", [this](const json& p, CallContext&) {
        const auto path = p.at("path").get<std::string>();
        std::error_code ec;
        if (!fs::is_regular_file(path, ec)) throw ApiError(errc::NotFound, "no file " + path);
        try {
            preview(path, p.value("sync", false), p.value("loop", false), p.value("gain", 0.7f), p.value("start", 0.0));
        } catch (const std::runtime_error& e) {
            throw ApiError(errc::InvalidValue, e.what());
        }
        return previewJson();
    });
    api_->on("samples.stopPreview", [this](const json&, CallContext&) {
        session_.preview().stop();
        previewBpm_ = 0.0;
        return json{{"playing", false}, {"path", ""}, {"seconds", 0.0}, {"length", 0.0}, {"speed", 1.0}, {"loop", false}};
    });
    api_->on("samples.previewState", [this](const json&, CallContext&) { return previewJson(); });
    api_->on("samples.missing", [this](const json&, CallContext&) {
        json files = json::array();
        for (const auto& m : session_.missingAudio()) {
            json clips = json::array();
            for (const auto& [track, clip] : m.clips) clips.push_back({{"track", track}, {"clip", clip}});
            files.push_back({{"file", m.file}, {"clips", clips}, {"candidates", samples_->findByName(m.file)}});
        }
        return json{{"files", files}};
    });
    api_->on("samples.relink", [this](const json& p, CallContext&) {
        std::string error;
        const int n = session_.relinkAudio(p.at("from").get<std::string>(), p.at("to").get<std::string>(), error);
        if (n < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"clips", n}};
    });
    api_->on("samples.relinkFound", [this](const json&, CallContext&) {
        int relinked = 0, remaining = 0;
        for (const auto& m : session_.missingAudio()) {
            bool done = false;
            for (const auto& candidate : samples_->findByName(m.file)) {
                std::string error;
                if (session_.relinkAudio(m.file, candidate, error) >= 0) {
                    done = true;
                    break;
                }
            }
            if (done) ++relinked;
            else ++remaining;
        }
        return json{{"relinked", relinked}, {"remaining", remaining}};
    });
}

}  // namespace signalbox::api
