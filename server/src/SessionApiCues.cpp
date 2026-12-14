// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The cues.* methods: the cue list for live playback (markers in play order,
// each with a follow action), Go, and jumps.
#include <algorithm>
#include <chrono>
#include <thread>

#include "signalbox/api/Api.h"
#include "signalbox/api/SessionApi.h"

namespace signalbox::api {

namespace {

const char* followName(CueFollow f) {
    switch (f) {
        case CueFollow::Stop: return "stop";
        case CueFollow::Wait: return "wait";
        case CueFollow::Loop: return "loop";
        case CueFollow::Next: break;
    }
    return "next";
}

CueFollow followFrom(const std::string& s) {
    if (s == "stop") return CueFollow::Stop;
    if (s == "wait") return CueFollow::Wait;
    if (s == "loop") return CueFollow::Loop;
    return CueFollow::Next;
}

json orNull(const std::string& s) { return s.empty() ? json(nullptr) : json(s); }
json orNull(double v) { return v < 0 ? json(nullptr) : json(v); }

// Fields shared by cues.add and cues.update.
void applyEdits(CueInfo& q, const json& p) {
    if (p.contains("marker")) q.marker = p["marker"].get<std::string>();
    if (p.contains("follow")) q.follow = followFrom(p["follow"].get<std::string>());
    if (p.contains("wait")) q.wait = p["wait"].get<double>();
    if (p.contains("end")) q.endMarker = p["end"].is_string() ? p["end"].get<std::string>() : std::string();
    if (p.contains("name")) q.name = p["name"].is_string() ? p["name"].get<std::string>() : std::string();
    if (p.contains("skip")) q.skip = p["skip"].get<bool>();
    if (p.contains("loopFrom")) q.loopFrom = p["loopFrom"].is_number() ? p["loopFrom"].get<int>() : 0;
    if (p.contains("loopTo")) q.loopTo = p["loopTo"].is_number() ? p["loopTo"].get<int>() : 0;
}

}  // namespace

json SessionApi::cueStateJson() const {
    const CueState s = session_.cueState();
    return {{"current", orNull(s.current)},
            {"queued", orNull(s.queued)},
            {"queuedWhen", orNull(s.queuedWhen)},
            {"waitLeft", orNull(s.waitLeft)},
            {"playing", s.playing},
            {"positionSeconds", s.positionSeconds},
            {"startSeconds", s.current.empty() ? json(nullptr) : orNull(s.startSeconds)},
            {"endSeconds", s.current.empty() ? json(nullptr) : orNull(s.endSeconds)}};
}

json SessionApi::cuesJson() const {
    json out = json::array();
    const auto& cues = session_.cues();
    const auto spans = session_.cueSpans();
    for (size_t i = 0; i < cues.size(); ++i) {
        const CueInfo& q = cues[i];
        std::string title = q.name;
        if (title.empty())
            for (const auto& m : session_.markers())
                if (m.id == q.marker) title = m.name;
        out.push_back({{"id", q.id},
                       {"marker", q.marker},
                       {"end", orNull(q.endMarker)},
                       {"name", orNull(q.name)},
                       {"title", title},
                       {"follow", followName(q.follow)},
                       {"wait", q.wait},
                       {"skip", q.skip},
                       {"loopFrom", q.loopFrom > 0 ? json(q.loopFrom) : json(nullptr)},
                       {"loopTo", q.loopTo > 0 ? json(q.loopTo) : json(nullptr)},
                       {"startSeconds", orNull(spans[i].start)},
                       {"endSeconds", orNull(spans[i].end)}});
    }
    return out;
}

// Waits until the audio thread has run a whole block since now (at most a
// tenth of a second; not at all when no audio runs), so a command just sent
// has been applied.
void SessionApi::settleCues() {
    using namespace std::chrono;
    const auto deadline = steady_clock::now() + milliseconds(100);
    double seen = session_.engine().timing().wallMs;
    if (seen <= 0.0) return;
    for (int blocks = 0; blocks < 2 && steady_clock::now() < deadline;) {
        std::this_thread::sleep_for(microseconds(500));
        const double now = session_.engine().timing().wallMs;
        if (now > seen) {
            seen = now;
            ++blocks;
        }
    }
}

void SessionApi::bindCues() {
    auto find = [this](const std::string& id) -> json {
        for (const auto& q : cuesJson())
            if (q["id"] == id) return q;
        throw ApiError(errc::NotFound, "No cue " + id);
    };
    auto requireMarker = [this](const json& p, const char* key) {
        if (!p.contains(key) || !p[key].is_string()) return;
        const std::string id = p[key].get<std::string>();
        const auto& ms = session_.markers();
        if (std::none_of(ms.begin(), ms.end(), [&](const MarkerInfo& m) { return m.id == id; }))
            throw ApiError(errc::NotFound, "No marker " + id);
    };
    auto list = [this] { return json{{"cues", cuesJson()}, {"state", cueStateJson()}}; };

    api_.on("cues.list", [list](const json&, CallContext&) { return list(); });
    api_.on("cues.get", [this](const json&, CallContext&) { return cueStateJson(); });
    api_.on("cues.add", [this, find, requireMarker](const json& p, CallContext&) {
        requireMarker(p, "marker");
        requireMarker(p, "end");
        CueInfo q;
        applyEdits(q, p);
        std::string error;
        const std::string id = session_.addCue(q, p.contains("index") ? p["index"].get<int>() : -1, error);
        if (id.empty()) throw ApiError(errc::InvalidValue, error);
        return find(id);
    });
    api_.on("cues.update", [this, find, requireMarker](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        requireMarker(p, "marker");
        requireMarker(p, "end");
        CueInfo q;
        for (const auto& c : session_.cues())
            if (c.id == id) q = c;
        applyEdits(q, p);
        std::string error;
        if (!session_.updateCue(q, error)) throw ApiError(errc::InvalidValue, error);
        return find(id);
    });
    api_.on("cues.remove", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        session_.removeCue(id);
        return json{{"removed", id}};
    });
    api_.on("cues.move", [this, find, list](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        session_.moveCue(id, p["index"].get<int>());
        return list();
    });
    api_.on("cues.fromMarkers", [this, list](const json&, CallContext&) {
        session_.cuesFromMarkers();
        return list();
    });
    // Go and jumps take effect in the audio thread's next block: wait for it
    // (briefly) so the answer already shows the new state.
    api_.on("cues.go", [this](const json&, CallContext&) {
        std::string error;
        if (!session_.cueGo(error)) throw ApiError(errc::InvalidValue, error);
        settleCues();
        return cueStateJson();
    });
    api_.on("cues.jump", [this, find](const json& p, CallContext&) {
        const std::string id = p["cue"].get<std::string>();
        find(id);
        std::string error;
        if (!session_.cueJump(id, p.value("when", std::string("now")), p.value("play", true), error))
            throw ApiError(errc::InvalidValue, error);
        settleCues();
        return cueStateJson();
    });
    api_.on("cues.cancel", [this](const json&, CallContext&) {
        session_.cueCancel();
        settleCues();
        return cueStateJson();
    });
}

}  // namespace signalbox::api
