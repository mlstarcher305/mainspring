// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "mainspring/api/EngineApi.h"

#include <algorithm>
#include <cmath>

#include "mainspring/api/Server.h"

namespace mainspring::api {

EngineApi::EngineApi(Api& api, Engine& engine, std::string appVersion, std::vector<std::string> capabilities)
    : api_(api), engine_(engine), appVersion_(std::move(appVersion)), capabilities_(std::move(capabilities)) {
    // Read the starting state once, before the API can change it. After this
    // the mirror is the message thread's record of meters and links.
    for (int i = 0; i < engine_.numClocks(); ++i) {
        const Clock& c = engine_.clock(i);
        ClockMirror m;
        m.meter = c.meter();
        if (c.isLinked())
            for (int p = 0; p < engine_.numClocks(); ++p)
                if (&engine_.clock(p) == c.parent()) m.link = std::make_pair(p, c.linkRatio());
        m.lastBpm = engine_.clockBpm(i);
        clocks_.push_back(m);
    }
    lastPlaying_ = engine_.isPlaying();

    api_.on("session.hello", [this](const json&, CallContext&) {
        return json{{"app", "Mainspring"},
                    {"appVersion", appVersion_},
                    {"apiVersion", api_.schema().version()},
                    {"sampleRate", engine_.sampleRate()},
                    {"capabilities", capabilities_}};
    });

    api_.on("transport.play", [this](const json&, CallContext&) {
        engine_.play();
        return transportState(true);
    });
    api_.on("transport.stop", [this](const json&, CallContext&) {
        engine_.stop();
        json s = transportState(false);
        s["positionSamples"] = 0;
        s["positionSeconds"] = 0.0;
        return s;
    });
    api_.on("transport.get", [this](const json&, CallContext&) { return transportState(engine_.isPlaying()); });

    api_.on("clocks.list", [this](const json&, CallContext&) {
        json list = json::array();
        for (int i = 0; i < engine_.numClocks(); ++i) list.push_back(clockState(i));
        return json{{"clocks", list}};
    });
    api_.on("clocks.get", [this](const json& p, CallContext&) { return clockState(clockIndex(p["clock"])); });
    api_.on("clocks.setTempo", [this](const json& p, CallContext&) {
        const int i = clockIndex(p["clock"]);
        const double bpm = p["bpm"].get<double>();
        engine_.setTempo(i, bpm);
        clocks_[static_cast<size_t>(i)].link.reset();
        changedClocks_.push_back(i);
        json s = clockState(i);
        s["bpm"] = bpm;  // the engine applies it within one block
        return s;
    });
    api_.on("clocks.setMeter", [this](const json& p, CallContext&) {
        const int i = clockIndex(p["clock"]);
        const int num = p["numerator"].get<int>();
        const int den = p["denominator"].get<int>();
        engine_.setMeter(i, num, den);
        clocks_[static_cast<size_t>(i)].meter = Meter{num, den};
        changedClocks_.push_back(i);
        return clockState(i);
    });
    api_.on("clocks.link", [this](const json& p, CallContext&) {
        const int i = clockIndex(p["clock"]);
        const int parent = clockIndex(p["parent"]);
        if (wouldCycle(i, parent))
            throw ApiError(errc::InvalidLink, "Clock '" + engine_.clockId(i) + "' cannot follow '" +
                                                  engine_.clockId(parent) + "': that would make it follow itself");
        const double ratio = p["ratio"].get<double>();
        engine_.link(i, parent, ratio);
        clocks_[static_cast<size_t>(i)].link = std::make_pair(parent, ratio);
        changedClocks_.push_back(i);
        return clockState(i);
    });
    api_.on("clocks.unlink", [this](const json& p, CallContext&) {
        const int i = clockIndex(p["clock"]);
        if (clocks_[static_cast<size_t>(i)].link) {
            engine_.unlink(i);
            clocks_[static_cast<size_t>(i)].link.reset();
            changedClocks_.push_back(i);
        }
        return clockState(i);
    });

    api_.on("tracks.list", [this](const json&, CallContext&) {
        json list = json::array();
        for (int i = 0; i < engine_.numTracks(); ++i) list.push_back(trackState(i));
        return json{{"tracks", list}};
    });
    api_.on("tracks.update", [this](const json& p, CallContext&) {
        const int i = trackIndex(p["track"]);
        Track& t = engine_.track(i);
        if (p.contains("gain")) t.gain.store(p["gain"].get<float>());
        if (p.contains("pan")) t.pan.store(p["pan"].get<float>());
        if (p.contains("muted")) t.muted.store(p["muted"].get<bool>());
        changedTracks_.push_back(i);
        return trackState(i);
    });
}

std::pair<int, int> EngineApi::barAndBeat(double quarter, const Meter& meter) {
    const double qpb = meter.quartersPerBar();
    const double q = std::max(0.0, quarter);
    const auto bar = static_cast<int>(std::floor(q / qpb + 1e-9));
    const double inBar = std::max(0.0, q - bar * qpb);
    const auto beat = static_cast<int>(std::floor(inBar / meter.quartersPerMeterBeat() + 1e-9));
    return {bar + 1, std::min(beat, meter.numerator - 1) + 1};
}

int EngineApi::clockIndex(const json& id) const {
    const int i = engine_.findClock(id.get<std::string>());
    if (i < 0) throw ApiError(errc::NotFound, "No clock with id '" + id.get<std::string>() + "'", json{{"clock", id}});
    return i;
}

int EngineApi::trackIndex(const json& id) const {
    const int i = engine_.findTrack(id.get<std::string>());
    if (i < 0) throw ApiError(errc::NotFound, "No track with id '" + id.get<std::string>() + "'", json{{"track", id}});
    return i;
}

bool EngineApi::wouldCycle(int clock, int parent) const {
    for (int p = parent, hops = 0; hops <= static_cast<int>(clocks_.size()); ++hops) {
        if (p == clock) return true;
        const auto& link = clocks_[static_cast<size_t>(p)].link;
        if (!link) return false;
        p = link->first;
    }
    return true;
}

json EngineApi::clockState(int i) const {
    const auto& m = clocks_[static_cast<size_t>(i)];
    const double q = engine_.clockQuarter(i);
    const auto [bar, beat] = barAndBeat(q, m.meter);
    json link = nullptr;
    if (m.link) link = {{"parent", engine_.clockId(m.link->first)}, {"ratio", m.link->second}};
    return {{"id", engine_.clockId(i)},
            {"bpm", engine_.clockBpm(i)},
            {"meter", {{"numerator", m.meter.numerator}, {"denominator", m.meter.denominator}}},
            {"link", link},
            {"quarter", q},
            {"bar", bar},
            {"beat", beat}};
}

json EngineApi::trackState(int i) const {
    Track& t = engine_.track(i);
    return {{"id", t.id()},
            {"clock", engine_.clockId(t.clockIndex())},
            {"gain", t.gain.load()},
            {"pan", t.pan.load()},
            {"muted", t.muted.load()}};
}

json EngineApi::transportState(bool playing) const {
    const int64_t pos = engine_.position();
    return {{"playing", playing},
            {"sampleRate", engine_.sampleRate()},
            {"positionSamples", pos},
            {"positionSeconds", static_cast<double>(pos) / engine_.sampleRate()}};
}

void EngineApi::noteMeterChanged(int clock, int numerator, int denominator) {
    clocks_[static_cast<size_t>(clock)].meter = Meter{numerator, denominator};
    changedClocks_.push_back(clock);
}

void EngineApi::noteLinked(int clock, int parent, double ratio) {
    clocks_[static_cast<size_t>(clock)].link = std::make_pair(parent, ratio);
    changedClocks_.push_back(clock);
}

void EngineApi::noteUnlinked(int clock) {
    clocks_[static_cast<size_t>(clock)].link.reset();
    changedClocks_.push_back(clock);
}

void EngineApi::publish(Server& server) {
    const bool playing = engine_.isPlaying();
    if (playing != lastPlaying_) {
        lastPlaying_ = playing;
        server.publish("transport.changed", transportState(playing));
    }

    // Tempo changes the API did not make itself: links taking effect, linked
    // clocks following their parent, the app's own controls.
    for (int i = 0; i < engine_.numClocks(); ++i) {
        auto& m = clocks_[static_cast<size_t>(i)];
        const double bpm = engine_.clockBpm(i);
        if (std::fabs(bpm - m.lastBpm) > 1e-9) {
            m.lastBpm = bpm;
            changedClocks_.push_back(i);
        }
    }
    std::sort(changedClocks_.begin(), changedClocks_.end());
    changedClocks_.erase(std::unique(changedClocks_.begin(), changedClocks_.end()), changedClocks_.end());
    for (int i : changedClocks_) server.publish("clocks.changed", clockState(i));
    changedClocks_.clear();
    std::sort(changedTracks_.begin(), changedTracks_.end());
    changedTracks_.erase(std::unique(changedTracks_.begin(), changedTracks_.end()), changedTracks_.end());
    for (int i : changedTracks_) server.publish("tracks.changed", trackState(i));
    changedTracks_.clear();

    if (playing || !sentStopTick_) {
        sentStopTick_ = !playing;
        if (server.hasSubscribers("clocks.tick")) {
            json clocks = json::array();
            for (int i = 0; i < engine_.numClocks(); ++i) {
                const double q = engine_.clockQuarter(i);
                const auto [bar, beat] = barAndBeat(q, clocks_[static_cast<size_t>(i)].meter);
                clocks.push_back({{"id", engine_.clockId(i)}, {"bpm", engine_.clockBpm(i)}, {"quarter", q},
                                  {"bar", bar}, {"beat", beat}});
            }
            server.publish("clocks.tick", {{"positionSamples", engine_.position()}, {"clocks", clocks}});
        }
    }
}

}  // namespace mainspring::api
