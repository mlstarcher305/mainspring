// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Signal tracks (curves and cues on a clock), output ports and the frame
// scheduler that feeds them. See docs/SIGNALS.md.
#include <algorithm>
#include <chrono>
#include <cmath>

#include "SessionInternal.h"
#include "signalbox/Session.h"

namespace signalbox {

using json = nlohmann::json;

// ------------------------------------------------------------------ values

double SignalLane::valueAt(double q) const {
    if (points.empty()) return defaultValue;
    if (q <= points.front().quarter) return points.front().value;
    if (q >= points.back().quarter) return points.back().value;
    auto it = std::upper_bound(points.begin(), points.end(), q,
                               [](double x, const SignalPoint& p) { return x < p.quarter; });
    const SignalPoint& b = *it;
    const SignalPoint& a = *(it - 1);
    if (a.step || b.quarter <= a.quarter) return a.value;
    const double t = (q - a.quarter) / (b.quarter - a.quarter);
    return a.value + (b.value - a.value) * t;
}

double SignalTrack::fold(double q) const {
    if (!(loop > 0)) return q;
    double f = std::fmod(q, loop);
    if (f < 0) f += loop;
    return f;
}

void normalise(SignalLane& lane) {
    if (lane.max < lane.min) std::swap(lane.min, lane.max);
    auto clamp = [&](double v) { return std::isfinite(v) ? std::clamp(v, lane.min, lane.max) : lane.min; };
    lane.defaultValue = clamp(lane.defaultValue);
    for (auto& p : lane.points) p.value = clamp(p.value);
    std::stable_sort(lane.points.begin(), lane.points.end(),
                     [](const SignalPoint& a, const SignalPoint& b) { return a.quarter < b.quarter; });
    std::stable_sort(lane.cues.begin(), lane.cues.end(),
                     [](const SignalCue& a, const SignalCue& b) { return a.quarter < b.quarter; });
}

// ------------------------------------------------------------------ JSON

json signalLaneToJson(const SignalLane& l) {
    json j = {{"id", l.id},
              {"name", l.name},
              {"kind", l.kind == SignalLaneKind::Cues ? "cues" : "curve"},
              {"min", l.min},
              {"max", l.max},
              {"default", l.defaultValue},
              {"address", l.address}};
    if (l.level) j["level"] = true;
    json pts = json::array();
    for (const auto& p : l.points) {
        json pj = {{"quarter", p.quarter}, {"value", p.value}};
        if (p.step) pj["step"] = true;
        pts.push_back(pj);
    }
    j["points"] = pts;
    json cues = json::array();
    for (const auto& c : l.cues) {
        json cj = {{"quarter", c.quarter}, {"name", c.name}};
        cj["data"] = c.data.empty() ? json(nullptr) : json::parse(c.data, nullptr, false);
        if (cj["data"].is_discarded()) cj["data"] = c.data;
        cues.push_back(cj);
    }
    j["cues"] = cues;
    return j;
}

SignalLane signalLaneFromJson(const json& j) {
    SignalLane l;
    l.id = j.at("id").get<std::string>();
    l.name = j.value("name", l.id);
    l.kind = j.value("kind", std::string("curve")) == "cues" ? SignalLaneKind::Cues : SignalLaneKind::Curve;
    l.min = j.value("min", 0.0);
    l.max = j.value("max", 1.0);
    l.defaultValue = j.value("default", l.min);
    l.address = j.value("address", "");
    l.level = j.value("level", false);
    for (const auto& p : j.value("points", json::array()))
        l.points.push_back({p.at("quarter").get<double>(), p.at("value").get<double>(), p.value("step", false)});
    for (const auto& c : j.value("cues", json::array())) {
        SignalCue cue;
        cue.quarter = c.at("quarter").get<double>();
        cue.name = c.value("name", "");
        if (c.contains("data") && !c["data"].is_null()) cue.data = c["data"].dump();
        l.cues.push_back(cue);
    }
    normalise(l);
    return l;
}

json signalTrackToJson(const SignalTrack& t) {
    json lanes = json::array();
    for (const auto& l : t.lanes) lanes.push_back(signalLaneToJson(l));
    json j = {{"type", t.type}, {"port", t.port}, {"loop", t.loop}, {"lanes", lanes}};
    if (!t.controls.empty()) {
        json c = json::parse(t.controls, nullptr, false);
        if (!c.is_discarded()) j["controls"] = c;
    }
    return j;
}

SignalTrack signalTrackFromJson(const json& j) {
    SignalTrack t;
    t.type = j.value("type", "");
    t.port = j.value("port", "");
    t.loop = std::max(0.0, j.value("loop", 0.0));
    for (const auto& l : j.value("lanes", json::array())) t.lanes.push_back(signalLaneFromJson(l));
    if (j.contains("controls") && !j["controls"].is_null()) t.controls = j["controls"].dump();
    return t;
}

// ------------------------------------------------------------------ tracks

std::string Session::addSignalTrack(const std::string& typeId, const std::string& name, const std::string& clock) {
    // A signal track is a track of the "signal" kind; a track type (an
    // extension's preset such as "RGB light") gives its lanes, port and loop.
    const TrackKindDef* def = kinds_.find("signal");
    if (!def || !kinds_.enabled("signal")) return {};
    const TrackKindDef kind = *def;
    if (typeId.empty()) return addKindTrack(kind, name, clock, nullptr);
    auto it = std::find_if(trackTypes_.begin(), trackTypes_.end(), [&](const TrackTypeInfo& t) { return t.id == typeId; });
    if (it == trackTypes_.end()) return {};
    SignalTrack sig;
    sig.type = it->id;
    sig.port = it->port;
    sig.loop = it->loop;
    sig.lanes = it->lanes;
    sig.controls = it->controls;
    return addKindTrack(kind, name.empty() ? uniqueTrackName(it->name) : name, clock, &sig);
}

bool Session::setSignalTrack(const std::string& trackId, SignalTrack signal, std::string& error) {
    TrackModel* m = findModel(trackId);
    if (!m || !m->holdsSignal) {
        error = "no signal track " + trackId;
        return false;
    }
    if (!(signal.loop >= 0) || !std::isfinite(signal.loop)) {
        error = "loop must be 0 or more quarters";
        return false;
    }
    for (size_t i = 0; i < signal.lanes.size(); ++i) {
        if (signal.lanes[i].id.empty()) {
            error = "every lane needs an id";
            return false;
        }
        for (size_t k = 0; k < i; ++k)
            if (signal.lanes[k].id == signal.lanes[i].id) {
                error = "two lanes are called " + signal.lanes[i].id;
                return false;
            }
        normalise(signal.lanes[i]);
    }
    if (m->signal == signal) return true;
    EditScope editScope(*this, "Signal");
    m = findModel(trackId);
    m->signal = std::move(signal);
    SessionMixer::pushModulationOf(*this, trackId);  // modulators that follow a lane here
    notify(SessionEvent::Kind::Clips, trackId);
    markDirty();
    return true;
}

bool Session::setSignalLane(const std::string& trackId, SignalLane lane, std::string& error) {
    const TrackModel* m = findModel(trackId);
    if (!m || !m->holdsSignal) {
        error = "no signal track " + trackId;
        return false;
    }
    SignalTrack next = m->signal;
    auto it = std::find_if(next.lanes.begin(), next.lanes.end(), [&](const SignalLane& l) { return l.id == lane.id; });
    if (it == next.lanes.end())
        next.lanes.push_back(std::move(lane));
    else
        *it = std::move(lane);
    return setSignalTrack(trackId, std::move(next), error);
}

// ------------------------------------------------------------------ ports and track types

bool Session::registerPort(PortInfo port, std::string& error) {
    if (port.id.empty()) {
        error = "a port needs an id";
        return false;
    }
    if (!(port.rateHz >= 1 && port.rateHz <= 1000) || !(port.latencyMs >= 0 && port.latencyMs <= 2000) ||
        !(port.leadMs >= 10 && port.leadMs <= 2000)) {
        error = "rateHz must be 1 to 1000, latencyMs 0 to 2000 and leadMs 10 to 2000";
        return false;
    }
    if (port.name.empty()) port.name = port.id;
    auto it = std::find_if(ports_.begin(), ports_.end(), [&](const PortInfo& p) { return p.id == port.id; });
    if (it != ports_.end()) {
        if (it->owner != port.owner) {
            error = "port " + port.id + " belongs to someone else";
            return false;
        }
        *it = std::move(port);
    } else {
        portRuns_[port.id] = {};
        ports_.push_back(std::move(port));
    }
    return true;
}

bool Session::unregisterPort(const std::string& id) {
    auto it = std::find_if(ports_.begin(), ports_.end(), [&](const PortInfo& p) { return p.id == id; });
    if (it == ports_.end()) return false;
    ports_.erase(it);
    portRuns_.erase(id);
    return true;
}

std::vector<PortInfo> Session::ports() const { return ports_; }

bool Session::registerTrackType(TrackTypeInfo type, std::string& error) {
    if (type.id.empty()) {
        error = "a track type needs an id";
        return false;
    }
    if (type.name.empty()) type.name = type.id;
    for (auto& l : type.lanes) normalise(l);
    auto it = std::find_if(trackTypes_.begin(), trackTypes_.end(), [&](const TrackTypeInfo& t) { return t.id == type.id; });
    if (it != trackTypes_.end()) {
        if (it->owner != type.owner) {
            error = "track type " + type.id + " belongs to someone else";
            return false;
        }
        *it = std::move(type);
    } else {
        trackTypes_.push_back(std::move(type));
    }
    notify(SessionEvent::Kind::Tracks);
    return true;
}

std::vector<TrackTypeInfo> Session::trackTypes() const { return trackTypes_; }

void Session::removeOwned(const std::string& owner) {
    if (owner.empty()) return;
    for (size_t i = ports_.size(); i-- > 0;)
        if (ports_[i].owner == owner) unregisterPort(ports_[i].id);
    const size_t before = trackTypes_.size();
    std::erase_if(trackTypes_, [&](const TrackTypeInfo& t) { return t.owner == owner; });
    const bool kindsChanged = kinds_.removeOwned(owner);
    if (trackTypes_.size() != before || kindsChanged) notify(SessionEvent::Kind::Tracks);
}

// ------------------------------------------------------------------ scheduling

double Session::wallMs() {
    return std::chrono::duration<double, std::milli>(std::chrono::system_clock::now().time_since_epoch()).count();
}

double Session::heardQuarter(const std::string& clock, double atMs, bool& playing) const {
    const int ci = engineClock(clock);
    playing = false;
    if (ci < 0) return 0.0;
    const double q = engine_->clockQuarter(ci);
    const Engine::Timing tm = engine_->timing();
    if (!tm.playing || tm.wallMs <= 0) return q;
    playing = true;
    // The view was taken at tm.sample, processed at tm.wallMs and heard an
    // output latency later.
    const double latency = engine_->midiRecordLatency.load();
    const double samples = (atMs - tm.wallMs) * sampleRate_ / 1000.0 - latency;
    return q + samples * engine_->clockBpm(ci) / (60.0 * sampleRate_);
}

void Session::pumpSignals(double nowMs) {
    const auto shifts = SessionMixer::intensityShifts(*this);
    for (const PortInfo& port : ports_) {
        PortRun& run = portRuns_[port.id];
        const double period = 1000.0 / port.rateHz;
        // First frame, or after a stall: start from now rather than catch up.
        if (run.nextAtMs <= 0 || run.nextAtMs < nowMs - 500.0) run.nextAtMs = nowMs + port.latencyMs;
        const double horizon = nowMs + port.leadMs + port.latencyMs;
        int guard = 0;
        while (run.nextAtMs <= horizon && guard++ < 1000) {
            PortFrame f;
            f.port = port.id;
            f.atMs = run.nextAtMs;
            f.sendAtMs = run.nextAtMs - port.latencyMs;
            for (const TrackModel& m : tracks_) {
                const std::string& routed = port.mirror.empty() ? port.id : port.mirror;
                if (!m.holdsSignal) continue;
                // The groups it sits in: their intensity scales level lanes,
                // their mute mutes it, and the nearest port is used when the
                // track has none of its own.
                std::string trackPort = m.signal.port;
                double intensity = 1.0;
                bool groupMuted = false;
                std::string at = mixer_->outputOf(m.id);
                for (size_t hops = 0; hops <= mixer_->buses.size(); ++hops) {
                    const BusModel* g = mixer_->group(at);
                    if (!g) break;
                    double own = mixer_->intensityOf(*g);
                    if (const auto shift = shifts.find(g->id); shift != shifts.end())
                        own = std::clamp(own + static_cast<double>(shift->second), 0.0, 1.0);
                    intensity *= own;
                    groupMuted = groupMuted || g->muted;
                    if (trackPort.empty()) trackPort = g->port;
                    at = g->strip.output;
                }
                if (trackPort != routed) continue;
                const int ti = engineTrack(m.id);
                const bool muted = groupMuted || (ti >= 0 && engine_->track(ti).muted.load());
                bool playing = false;
                const double q = heardQuarter(m.clock, f.atMs, playing);
                f.playing = f.playing || playing;
                const double fq = m.signal.fold(q);
                for (const SignalLane& lane : m.signal.lanes) {
                    if (lane.kind == SignalLaneKind::Curve) {
                        double v = muted ? lane.defaultValue : lane.valueAt(fq);
                        if (lane.level && !muted) v = lane.min + (v - lane.min) * intensity;
                        f.values.push_back({m.id, lane.id, lane.address, v});
                        continue;
                    }
                    LaneRun& lr = laneRuns_[port.id + "/" + m.id + "/" + lane.id];
                    // Cues fire between the previous frame and this one while
                    // playing forward; a jump (or stop) starts over.
                    if (playing && lr.valid && q > lr.lastQuarter && q - lr.lastQuarter < 16.0 && !muted) {
                        const double loop = m.signal.loop;
                        const double from = lr.lastQuarter, to = q;
                        const double k0 = loop > 0 ? std::floor(from / loop) : 0.0;
                        const double k1 = loop > 0 ? std::floor(to / loop) : 0.0;
                        for (double k = k0; k <= k1; k += 1.0)
                            for (const SignalCue& c : lane.cues) {
                                const double at = k * loop + c.quarter;
                                if (at > from && at <= to) f.cues.push_back({m.id, lane.id, lane.address, c.name, c.data, at});
                            }
                    }
                    // The heard position is extrapolated from wall time, so a
                    // stalled audio thread can put it slightly ahead and the
                    // next view slightly behind. Hold the high mark through such
                    // small steps back so a cue is not fired twice.
                    const bool jitter = playing && lr.valid && q <= lr.lastQuarter && lr.lastQuarter - q < 1.0;
                    if (!jitter) lr.lastQuarter = q;
                    lr.valid = playing;
                }
            }
            if (portSink_) portSink_(f);
            run.nextAtMs += period;
        }
    }
}

}  // namespace signalbox
