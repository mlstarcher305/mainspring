// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Tuning.h"
#include "signalbox/api/SessionApi.h"

#include <chrono>
#include <random>
#include <algorithm>
#include <cmath>

#include "signalbox/Scales.h"
#include "signalbox/Rack.h"
#include "signalbox/api/Server.h"

namespace signalbox::api {

namespace {

const char* monitorName(MonitorMode m) {
    switch (m) {
        case MonitorMode::Off: return "off";
        case MonitorMode::On: return "on";
        default: return "auto";
    }
}

MonitorMode monitorFrom(const std::string& s) {
    if (s == "off") return MonitorMode::Off;
    if (s == "on") return MonitorMode::On;
    return MonitorMode::Auto;
}

std::vector<ClipNote> notesFrom(const json& arr) {
    std::vector<ClipNote> notes;
    notes.reserve(arr.size());
    for (const auto& n : arr) {
        notes.push_back({n["start"].get<double>(), n["length"].get<double>(), n["pitch"].get<int>(),
                         n.value("velocity", 0.8f), n.value("chance", 1.0f)});
        if (n.contains("expression"))
            for (const auto& p : n["expression"]) {
                const std::string type = p["type"].get<std::string>();
                const int kind = type == "bend" ? NoteExpression::Bend : type == "pressure" ? NoteExpression::Pressure : NoteExpression::Timbre;
                notes.back().expression.push_back({p["at"].get<double>(), kind, p["value"].get<float>()});
            }
        tidyExpression(notes.back().expression);
    }
    return notes;
}

void addUnique(std::vector<std::string>& v, const std::string& s) {
    if (std::find(v.begin(), v.end(), s) == v.end()) v.push_back(s);
}

double round6(double v) { return std::round(v * 1e6) / 1e6; }

}  // namespace

std::pair<int, int> SessionApi::barAndBeat(double quarter, int numerator, int denominator) {
    const Meter meter{std::max(1, numerator), std::max(1, denominator)};
    const double qpb = meter.quartersPerBar();
    const double q = std::max(0.0, quarter);
    const auto bar = static_cast<int>(std::floor(q / qpb + 1e-9));
    const double inBar = std::max(0.0, q - bar * qpb);
    const auto beat = static_cast<int>(std::floor(inBar / meter.quartersPerMeterBeat() + 1e-9));
    return {bar + 1, std::min(beat, meter.numerator - 1) + 1};
}

json SessionApi::clockJson(const ClockInfo& c) {
    const auto [bar, beat] = barAndBeat(c.quarter, c.numerator, c.denominator);
    json link = nullptr;
    if (!c.linkedTo.empty()) link = {{"parent", c.linkedTo}, {"ratio", c.ratio}};
    json j = {{"id", c.id},
              {"bpm", round6(c.bpm)},
              {"meter", {{"numerator", c.numerator}, {"denominator", c.denominator}}},
              {"link", link},
              {"quarter", std::max(0.0, c.quarter)},
              {"bar", bar},
              {"beat", beat}};
    if (const ScaleDef* def = findScale(c.keyScale))
        j["key"] = {{"root", c.keyRoot},
                    {"scale", c.keyScale},
                    {"name", keyName(c.keyRoot, def->id)}};
    if (c.tuning.active()) {
        json cents = json::array();
        for (double v : c.tuning.cents) cents.push_back(round6(v));
        j["tuning"] = {{"name", c.tuning.name}, {"root", c.tuning.root}, {"cents", cents}, {"a4", c.tuning.a4}};
        if (c.tuning.cents.empty()) j["tuning"]["name"] = "Twelve equal steps";
        if (c.tuning.firstKey > 0 || c.tuning.lastKey < 127) {
            j["tuning"]["firstKey"] = c.tuning.firstKey;
            j["tuning"]["lastKey"] = c.tuning.lastKey;
        }
        if (!c.tuning.keys.empty()) {
            j["tuning"]["keys"] = c.tuning.keys;
            j["tuning"]["keysOctave"] = c.tuning.keysOctave > 0 ? c.tuning.keysOctave : static_cast<int>(c.tuning.cents.empty() ? 12 : c.tuning.cents.size());
        }
        // A preset is saved under its id and shown by its name.
        if (const TuningPreset* preset = findTuning(c.tuning.name)) {
            j["tuning"]["id"] = preset->id;
            j["tuning"]["name"] = preset->name;
        }
    }
    if (!c.keyChanges.empty()) {
        json changes = json::array();
        for (const auto& k : c.keyChanges) {
            json one = {{"at", k.quarter}};
            if (const ScaleDef* scale = findScale(k.scale)) {
                one["root"] = k.root;
                one["scale"] = k.scale;
                one["name"] = keyName(k.root, scale->id);
            }
            changes.push_back(one);
        }
        j["keyChanges"] = changes;
    }
    if (!c.chords.empty()) {
        json chords = json::array();
        for (const auto& p : c.chords) {
            chords.push_back({{"at", p.quarter}, {"root", p.root}, {"type", p.type}, {"name", chordName(p.root, p.type, p.bass, c.flatsAt(p.quarter))}});
            if (p.bass >= 0) chords.back()["bass"] = p.bass;
        }
        j["chords"] = chords;
    }
    return j;
}

// Tempo and meter changes along a clock, as lists that start with the base.
// Only a clock that has changes carries them.
static void addClockMaps(json& j, const ClockInfo& c) {
    if (c.tempos.size() > 1 || (!c.tempos.empty() && c.tempos.front().ramp)) {
        json t = json::array();
        for (const auto& p : c.tempos) t.push_back({{"at", p.quarter}, {"bpm", round6(p.bpm)}, {"ramp", p.ramp}});
        j["tempos"] = t;
    }
    if (c.meters.size() > 1) {
        json m = json::array();
        for (const auto& p : c.meters)
            m.push_back({{"bar", p.bar + 1}, {"numerator", p.meter.numerator}, {"denominator", p.meter.denominator}});
        j["meters"] = m;
    }
}

json SessionApi::slotJson(const SlotInfo& s) {
    return {{"index", s.index},          {"kind", s.spec.kind},   {"name", s.spec.name},
            {"loaded", s.loadedName},    {"loading", s.loading},  {"error", s.error},
            {"bypassedForCpu", s.bypassedForCpu}, {"sandbox", s.spec.sandbox}};
}

json SessionApi::clipJson(const Clip& c, double sampleRate, double bpm) {
    json notes = json::array();
    for (const auto& n : c.notes) {
        json nj = {{"start", n.start}, {"length", n.length}, {"pitch", n.pitch}, {"velocity", round6(n.velocity)}};
        if (n.chance < 1.0f) nj["chance"] = round6(n.chance);
        if (!n.expression.empty()) {
            static const char* const kinds[] = {"bend", "pressure", "timbre"};
            json expr = json::array();
            for (const auto& p : n.expression)
                expr.push_back({{"at", p.at}, {"type", kinds[std::clamp(p.kind, 0, 2)]}, {"value", round6(p.value)}});
            nj["expression"] = expr;
        }
        notes.push_back(nj);
    }
    double length = c.length;
    if (c.type == Clip::Type::Audio && !c.stretch) {
        const double rate = c.audio ? c.audio->sampleRate : sampleRate;
        length = static_cast<double>(c.sourceFrames) / rate * bpm / 60.0;
    }
    json j = {{"id", c.id},
              {"type", c.type == Clip::Type::Audio ? "audio" : "midi"},
              {"name", c.name},
              {"muted", c.muted},
              {"lane", c.lane},
              {"start", std::max(0.0, c.start)},
              {"length", std::max(0.0, length)},
              {"notes", notes}};
    if (c.colour >= 0) j["colour"] = c.colour;
    if (!c.file.empty()) j["file"] = c.file;
    if (c.inQuarters() && c.offset != 0.0) j["offset"] = c.offset;
    if (c.inQuarters() && c.loopLength > 0.0) j["loop"] = c.loopLength;
    if (!c.link.empty()) j["link"] = c.link;
    if (!c.pattern.empty()) j["pattern"] = {{"text", c.pattern}, {"cycle", c.patternCycle}};
    if (c.type == Clip::Type::Audio) {
        j["gain"] = round6(c.gain);
        if (c.fadeIn > 0.0) j["fadeIn"] = c.fadeIn;
        if (c.fadeOut > 0.0) j["fadeOut"] = c.fadeOut;
        if (c.crossfade > 0.0) j["crossfade"] = c.crossfade;
        if (!c.warp.empty()) {
            json warp = json::array();
            for (const auto& w : c.warp) warp.push_back({{"quarter", round6(w.quarter)}, {"time", round6(w.time)}});
            j["warp"] = warp;
        }
        if (c.stretch) j["followTempo"] = {{"bpm", c.sourceBpm}};
        if (!c.envelope.empty()) {
            json env = json::array();
            for (const auto& p : c.envelope) env.push_back({{"at", p.time}, {"gain", round6(p.gain)}});
            j["envelope"] = env;
        }
        if (c.audio)
            j["source"] = {{"offset", c.sourceOffset},
                           {"frames", c.sourceFrames},
                           {"length", static_cast<int64_t>(c.audio->numFrames())},
                           {"sampleRate", c.audio->sampleRate},
                           {"channels", static_cast<int>(c.audio->channels.size())}};
    }
    if (!c.controls.empty()) {
        json controls = json::array();
        for (const auto& k : c.controls) controls.push_back({{"start", k.quarter}, {"cc", k.cc}, {"value", round6(k.value)}});
        j["controls"] = controls;
    }
    return j;
}

json SessionApi::trackSummaryJson(const TrackInfo& t) {
    json j = {{"id", t.id},     {"name", t.name},         {"kind", t.kind},
              {"clock", t.clock}, {"gain", round6(t.gain)}, {"pan", round6(t.pan)},
              {"muted", t.muted}, {"solo", t.solo},         {"armed", t.armed}};
    if (t.colourIndex >= 0) j["colour"] = t.colourIndex;
    return j;
}

json SessionApi::trackJson(const TrackInfo& t) {
    json j = trackSummaryJson(t);
    j["monitor"] = monitorName(t.monitor);
    j["player"] = clipPlayerName(t.player);
    if (t.groove.active()) {
        j["swing"] = round6(t.groove.swing);
        j["swingGrid"] = t.groove.grid;
    }
    if (t.mpeBendRange != 48) j["mpeBendRange"] = t.mpeBendRange;
    j["input"] = {{"left", t.inputLeft}, {"right", t.inputRight}, {"midi", t.midiInput}};
    j["clips"] = json::array();  // filled by callers that know the clock's tempo
    json slots = json::array();
    for (const auto& s : t.slots) slots.push_back(slotJson(s));
    j["slots"] = slots;
    if (t.holdsSignal) j["signal"] = signalTrackToJson(t.signal);
    j["look"] = {{"kindName", t.kindName}, {"holds", t.holds}, {"editor", t.editor}, {"lane", t.lane}, {"colour", t.colour}};
    if (t.midiEffectChain) {
        json fx = json::array();
        for (const auto& e : t.midiEffects) fx.push_back(midiEffectJson(e));
        j["midiEffects"] = fx;
    }
    if (!t.midiOutput.empty()) j["midiOutput"] = {{"device", t.midiOutput}, {"channel", t.midiOutputChannel}};
    if (t.frozen || t.freezing >= 0.0)
        j["freeze"] = {{"frozen", t.frozen},
                       {"stale", t.frozenStale},
                       {"rendering", t.freezing >= 0.0 ? json(std::round(t.freezing * 1000.0) / 1000.0) : json(nullptr)}};
    return j;
}

SessionApi::SessionApi(Api& api, Session& session, std::string appVersion, std::vector<std::string> capabilities)
    : api_(api), session_(session), appVersion_(std::move(appVersion)), capabilities_(std::move(capabilities)) {
    listener_ = session_.addListener([this](const SessionEvent& e) { onSessionEvent(e); });
    session_.setPortSink([this](const PortFrame& f) {
        if (pendingFrames_.size() < 4096) pendingFrames_.push_back(f);
    });
    for (const auto& c : session_.state().clocks) lastClocks_[c.id] = clockJson(c);

    auto fullTrack = [this](const SessionState& s, const TrackInfo& t) {
        json j = trackJson(t);
        const double bpm = clockBpm(s, t.clock);
        for (const auto& c : t.clips) j["clips"].push_back(clipJson(c, s.sampleRate, bpm));
        return j;
    };
    auto trackList = [](const SessionState& s) {
        json list = json::array();
        for (const auto& t : s.tracks) list.push_back(trackSummaryJson(t));
        return json{{"tracks", list}};
    };

    // ---- session
    api_.on("session.hello", [this](const json& p, CallContext& ctx) {
        if (p.contains("client")) (void)p;  // shown in the server's connection log
        return json{{"app", "Signalbox"},
                    {"appVersion", appVersion_},
                    {"apiVersion", api_.schema().version()},
                    {"sampleRate", session_.state().sampleRate},
                    {"capabilities", capabilities_},
                    {"local", ctx.local},
                    {"extension", ctx.extension.empty() ? json(nullptr) : json(ctx.extension)},
                    {"permissions", ctx.permissions ? json(*ctx.permissions) : json(nullptr)}};
    });

    // ---- transport. The engine applies commands at its next audio block,
    // so results describe the state the call leads to.
    api_.on("transport.get", [this](const json&, CallContext&) { return transportJson(session_.state()); });
    api_.on("transport.play", [this](const json&, CallContext&) {
        session_.play();
        expectPlaying(true);
        json t = transportJson(session_.state());
        t["playing"] = true;
        return t;
    });
    api_.on("transport.setQuantize", [this](const json& p, CallContext&) {
        if (!session_.setLaunchQuantize(p["quantize"].get<std::string>()))
            throw ApiError(errc::InvalidValue, "quantize is none, 1/4, 1/2, 1bar, 2bars, 4bars or 8bars");
        return transportJson(session_.state());
    });
    api_.on("transport.stop", [this](const json&, CallContext&) {
        const SessionState before = session_.state();
        const bool quantized = before.transport.playing && session_.launchQuantize() != "none" &&
                               session_.pendingTransport().kind != "stop";
        session_.stop();
        if (quantized) {
            // Launch quantize: it stops at the next grid line (a second Stop stops now).
            settleCues();
            return transportJson(session_.state());
        }
        expectPlaying(false);
        json t = transportJson(session_.state());
        t["playing"] = false;
        t["recording"] = false;
        return t;
    });
    api_.on("transport.record", [this](const json& p, CallContext&) {
        const bool on = p["on"].get<bool>();
        const bool wasPlaying = session_.state().transport.playing;
        const SessionState before = session_.state();
        session_.record(on);
        json t = transportJson(session_.state());
        // What the call leads to: a count-in (from stopped) or a punch-in
        // point still ahead means it waits before it records.
        const auto& b = before.transport;
        const bool countsIn = on && !wasPlaying && b.countInBars > 0 && !b.recording;
        const bool waitsForPunch = on && b.punchEnabled && b.positionSeconds < b.punchInSeconds && !b.recording;
        t["recording"] = on && !countsIn && !waitsForPunch;
        t["recordWaiting"] = countsIn || waitsForPunch;
        t["playing"] = (on && !countsIn) || wasPlaying;
        return t;
    });
    api_.on("transport.setPunch", [this](const json& p, CallContext&) {
        const SessionState s = session_.state();
        const bool enabled = p["enabled"].get<bool>();
        const double in = p.value("inSeconds", s.transport.punchInSeconds);
        const double out = p.value("outSeconds", s.transport.punchOutSeconds);
        if (!session_.setPunch(enabled, in, out))
            throw ApiError(errc::InvalidValue, "Punch out must come after punch in", json{{"inSeconds", in}, {"outSeconds", out}});
        json t = transportJson(session_.state());
        t["punch"] = {{"enabled", enabled}, {"inSeconds", in}, {"outSeconds", out}};
        return t;
    });
    api_.on("transport.setCountIn", [this](const json& p, CallContext&) {
        if (!session_.setCountIn(p["bars"].get<int>())) throw ApiError(errc::InvalidValue, "bars is 0 to 8");
        return transportJson(session_.state());
    });
    api_.on("transport.setMetronome", [this](const json& p, CallContext&) {
        if (p.contains("output") || p.contains("levelDb") || p.contains("clock")) {
            const SessionState before = session_.state();
            const std::string clockId = p.contains("clock") ? clock(before, p["clock"]).id : before.transport.clickClock;
            if (!session_.setClick(p.value("output", before.transport.clickOutput), p.value("levelDb", before.transport.clickLevelDb), clockId))
                throw ApiError(errc::InvalidValue, "output is the left output of a pair (1, 3, 5, ...) and levelDb is from -60 to 12");
        }
        session_.setMetronome(p["on"].get<bool>());
        return transportJson(session_.state());
    });
    api_.on("transport.locate", [this](const json& p, CallContext&) {
        const double seconds = p["seconds"].get<double>();
        session_.locateSeconds(seconds);
        json t = transportJson(session_.state());
        const auto samples = static_cast<int64_t>(std::llround(seconds * session_.state().sampleRate));
        t["positionSamples"] = samples;
        t["positionSeconds"] = static_cast<double>(samples) / session_.state().sampleRate;
        return t;
    });
    api_.on("transport.setLoop", [this](const json& p, CallContext&) {
        const SessionState s = session_.state();
        const bool enabled = p["enabled"].get<bool>();
        const double start = p.value("startSeconds", s.transport.loopStartSeconds);
        const double end = p.value("endSeconds", s.transport.loopEndSeconds);
        if (enabled && end <= start)
            throw ApiError(errc::InvalidValue, "The loop must end after it starts", json{{"startSeconds", start}, {"endSeconds", end}});
        session_.setLoop(enabled, start, end);
        json t = transportJson(session_.state());
        t["loop"] = {{"enabled", enabled}, {"startSeconds", start}, {"endSeconds", end}};
        return t;
    });

    // ---- clocks
    api_.on("clocks.list", [this](const json&, CallContext&) {
        json list = json::array();
        for (const auto& c : session_.state().clocks) list.push_back(clockJson(c));
        return json{{"clocks", list}};
    });
    api_.on("clocks.get", [this](const json& p, CallContext&) {
        const SessionState s = session_.state();
        json j = clockJson(clock(s, p["clock"]));
        addClockMaps(j, clock(s, p["clock"]));
        return j;
    });
    api_.on("clocks.add", [this](const json& p, CallContext&) {
        const double bpm = p.value("bpm", 120.0);
        const int num = p.value("numerator", 4), den = p.value("denominator", 4);
        const std::string id = session_.addClock(bpm, num, den, p.value("id", std::string()));
        if (id.empty()) throw ApiError(errc::Limit, "No more clocks can be added");
        const SessionState s = session_.state();
        json c = clockJson(clock(s, json(id)));
        c["bpm"] = bpm;
        c["meter"] = {{"numerator", num}, {"denominator", den}};
        return c;
    });
    api_.on("clocks.setTempo", [this](const json& p, CallContext&) {
        const SessionState before = session_.state();
        clock(before, p["clock"]);
        const double bpm = p["bpm"].get<double>();
        session_.setTempo(p["clock"].get<std::string>(), bpm);
        json c = clockJson(clock(session_.state(), p["clock"]));
        c["bpm"] = bpm;
        c["link"] = nullptr;  // setting a tempo unlinks
        return c;
    });
    auto syncJson = [this] {
        const auto s = session_.syncInfo();
        return json{{"midiClockOut", s.midiClockOut},
                    {"midiClockIn", s.midiClockIn},
                    {"link", s.externalClock},
                    {"linkAvailable", session_.hasExternalClock()},
                    {"linkPeers", session_.externalClockPeers()},
                    {"midiClockInBpm", s.midiClockInBpm},
                    {"timecodeFps", s.timecodeFps},
                    {"timecodeOffsetSeconds", s.timecodeOffset},
                    {"timecodeIn", s.timecodeIn},
                    {"ltcInput", s.ltcInput},
                    {"timecodeInHeard", s.timecodeInHeard.empty() ? json(nullptr) : json(s.timecodeInHeard)},
                    {"timecodeInFps", s.timecodeInFps}};
    };
    api_.on("sync.get", [syncJson](const json&, CallContext&) { return syncJson(); });
    api_.on("sync.set", [this, syncJson](const json& p, CallContext&) {
        const SessionState st = session_.state();
        auto clockOrOff = [&](const char* key) {
            const std::string id = p[key].get<std::string>();
            if (!id.empty()) clock(st, p[key]);
            return id;
        };
        if (p.contains("link") && !session_.hasExternalClock() && !p["link"].get<std::string>().empty())
            throw ApiError(errc::Unavailable, "Ableton Link is not available in this host");
        if (p.contains("midiClockOut")) session_.setMidiClockOut(clockOrOff("midiClockOut"));
        if (p.contains("midiClockIn")) session_.setMidiClockIn(clockOrOff("midiClockIn"));
        if (p.contains("link")) session_.setExternalClock(clockOrOff("link"));
        if (p.contains("timecodeFps") || p.contains("timecodeOffsetSeconds")) {
            const auto now = session_.syncInfo();
            if (!session_.setTimecodeOut(p.value("timecodeFps", now.timecodeFps), p.value("timecodeOffsetSeconds", now.timecodeOffset)))
                throw ApiError(errc::InvalidValue, "Timecode runs at 24, 25 or 30 frames a second (0 turns it off), from a start time under 24 hours");
        }
        if (p.contains("timecodeIn")) session_.setTimecodeIn(p["timecodeIn"].get<bool>());
        if (p.contains("ltcInput") && !session_.setLtcInput(p["ltcInput"].get<int>()))
            throw ApiError(errc::InvalidValue, "ltcInput is a hardware input from 1 to 64, or 0 for off");
        return syncJson();
    });
    // ---- output ports, track types and signal tracks (M9)
    auto ownerOf = [](const CallContext& ctx) { return "conn:" + std::to_string(ctx.connection); };
    auto portJson = [](const PortInfo& p) {
        return json{{"id", p.id},         {"name", p.name},     {"rateHz", p.rateHz},
                    {"latencyMs", p.latencyMs}, {"leadMs", p.leadMs}, {"mirror", p.mirror}};
    };
    auto typeJson = [](const TrackTypeInfo& t) {
        json lanes = json::array();
        for (const auto& l : t.lanes) lanes.push_back(signalLaneToJson(l));
        json j = {{"id", t.id}, {"name", t.name}, {"port", t.port}, {"loop", t.loop}, {"lanes", lanes}};
        if (!t.controls.empty()) j["controls"] = json::parse(t.controls, nullptr, false);
        return j;
    };
    auto laneFrom = [](const json& j) {
        try {
            return signalLaneFromJson(j);
        } catch (const std::exception& e) {
            throw ApiError(errc::InvalidValue, std::string("Bad lane: ") + e.what());
        }
    };
    auto signalTrack = [this](const json& id) -> TrackInfo {
        const SessionState st = session_.state();
        TrackInfo t = track(st, id);
        if (!t.holdsSignal) throw ApiError(errc::InvalidValue, "Track " + t.id + " is not a signal track");
        return t;
    };
    api_.on("ports.register", [this, ownerOf, portJson](const json& p, CallContext& ctx) {
        PortInfo port;
        port.id = p["id"].get<std::string>();
        port.name = p.value("name", std::string());
        port.rateHz = p.value("rateHz", 40.0);
        port.latencyMs = p.value("latencyMs", 0.0);
        port.leadMs = p.value("leadMs", 120.0);
        port.mirror = p.value("mirror", std::string());
        port.owner = ownerOf(ctx);
        std::string error;
        if (!session_.registerPort(port, error)) throw ApiError(errc::InvalidValue, error);
        for (const auto& q : session_.ports())
            if (q.id == port.id) return portJson(q);
        return portJson(port);
    });
    api_.on("ports.unregister", [this, ownerOf](const json& p, CallContext& ctx) {
        const std::string id = p["id"].get<std::string>();
        const auto ports = session_.ports();
        auto it = std::find_if(ports.begin(), ports.end(), [&](const PortInfo& q) { return q.id == id; });
        if (it == ports.end() || it->owner != ownerOf(ctx)) throw ApiError(errc::NotFound, "You have no port " + id);
        session_.unregisterPort(id);
        return json{{"removed", id}};
    });
    api_.on("ports.list", [this, portJson](const json&, CallContext&) {
        json list = json::array();
        for (const auto& q : session_.ports()) list.push_back(portJson(q));
        return json{{"ports", list}};
    });
    api_.on("signals.registerType", [this, ownerOf, typeJson, laneFrom](const json& p, CallContext& ctx) {
        TrackTypeInfo t;
        t.id = p["id"].get<std::string>();
        t.name = p["name"].get<std::string>();
        t.port = p.value("port", std::string());
        t.loop = p.value("loop", 0.0);
        for (const auto& l : p["lanes"]) t.lanes.push_back(laneFrom(l));
        if (p.contains("controls")) t.controls = p["controls"].dump();
        t.owner = ownerOf(ctx);
        std::string error;
        if (!session_.registerTrackType(t, error)) throw ApiError(errc::InvalidValue, error);
        for (const auto& q : session_.trackTypes())
            if (q.id == t.id) return typeJson(q);
        return typeJson(t);
    });
    api_.on("signals.listTypes", [this, typeJson](const json&, CallContext&) {
        json list = json::array();
        for (const auto& t : session_.trackTypes()) list.push_back(typeJson(t));
        return json{{"types", list}};
    });
    api_.on("signals.get", [signalTrack](const json& p, CallContext&) { return signalTrackToJson(signalTrack(p["track"]).signal); });
    api_.on("signals.set", [this, signalTrack, laneFrom](const json& p, CallContext&) {
        SignalTrack sig = signalTrack(p["track"]).signal;
        if (p.contains("port")) sig.port = p["port"].get<std::string>();
        if (p.contains("loop")) sig.loop = p["loop"].get<double>();
        if (p.contains("lanes")) {
            sig.lanes.clear();
            for (const auto& l : p["lanes"]) sig.lanes.push_back(laneFrom(l));
        }
        std::string error;
        if (!session_.setSignalTrack(p["track"].get<std::string>(), sig, error)) throw ApiError(errc::InvalidValue, error);
        return signalTrackToJson(signalTrack(p["track"]).signal);
    });
    api_.on("signals.setLane", [this, signalTrack, laneFrom](const json& p, CallContext&) {
        signalTrack(p["track"]);
        SignalLane lane = laneFrom(p["lane"]);
        std::string error;
        if (!session_.setSignalLane(p["track"].get<std::string>(), lane, error)) throw ApiError(errc::InvalidValue, error);
        const TrackInfo after = signalTrack(p["track"]);
        for (const auto& l : after.signal.lanes)
            if (l.id == lane.id) return signalLaneToJson(l);
        throw ApiError(errc::Internal, "lane vanished");
    });

    api_.on("clocks.setMeter", [this](const json& p, CallContext&) {
        clock(session_.state(), p["clock"]);
        const int num = p["numerator"].get<int>(), den = p["denominator"].get<int>();
        session_.setMeter(p["clock"].get<std::string>(), num, den);
        json c = clockJson(clock(session_.state(), p["clock"]));
        c["meter"] = {{"numerator", num}, {"denominator", den}};
        return c;
    });
    api_.on("clocks.setKey", [this](const json& p, CallContext&) {
        const std::string id = clock(session_.state(), p["clock"]).id;
        const std::string scale = p.contains("scale") && p["scale"].is_string() ? p["scale"].get<std::string>() : "";
        std::string error;
        if (!session_.setClockKey(id, p.value("root", 0), scale, error))
            throw ApiError(errc::InvalidValue, error, json{{"clock", id}});
        return clockJson(clock(session_.state(), p["clock"]));
    });
    api_.on("clocks.setTuning", [this](const json& p, CallContext&) {
        const std::string id = clock(session_.state(), p["clock"]).id;
        const int given = (p.contains("preset") ? 1 : 0) + (p.contains("cents") ? 1 : 0) + (p.contains("scala") ? 1 : 0);
        if (given > 1) throw ApiError(errc::InvalidValue, "give one of preset, cents or scala", json{{"clock", id}});
        Tuning tuning;
        std::string error;
        if (p.contains("preset")) {
            const std::string name = p["preset"].get<std::string>();
            const TuningPreset* preset = findTuning(name);
            if (!preset) throw ApiError(errc::NotFound, "no tuning '" + name + "' (see clocks.tunings)", json{{"preset", name}});
            tuning.name = preset->id;
            tuning.cents = preset->cents;
        } else if (p.contains("cents")) {
            for (const auto& v : p["cents"]) tuning.cents.push_back(v.get<double>());
            tuning.name = p.value("name", std::string("Custom"));
        } else if (p.contains("scala")) {
            if (!parseScala(p["scala"].get<std::string>(), tuning, error)) throw ApiError(errc::InvalidValue, error, json{{"clock", id}});
            if (tuning.name.empty()) tuning.name = "Scala file";
        }
        tuning.root = p.value("root", 60);
        tuning.a4 = p.value("a4", 440.0);
        tuning.firstKey = p.value("firstKey", 0);
        tuning.lastKey = p.value("lastKey", 127);
        if (p.contains("keys")) {
            if (p.contains("kbm")) throw ApiError(errc::InvalidValue, "give keys or kbm, not both", json{{"clock", id}});
            for (const auto& v : p["keys"]) tuning.keys.push_back(v.get<int>());
            tuning.keysOctave = p.value("keysOctave", 0);
        }
        // A keyboard mapping says where the scale starts and what it is tuned to.
        if (p.contains("kbm") && !applyKeyboardMapping(p["kbm"].get<std::string>(), tuning, error))
            throw ApiError(errc::InvalidValue, error, json{{"clock", id}});
        if (!session_.setClockTuning(id, std::move(tuning), error)) throw ApiError(errc::InvalidValue, error, json{{"clock", id}});
        return clockJson(clock(session_.state(), p["clock"]));
    });
    api_.on("clocks.tunings", [](const json&, CallContext&) {
        json list = json::array();
        for (const auto& t : tuningPresets()) {
            json cents = json::array();
            for (double v : t.cents) cents.push_back(round6(v));
            list.push_back({{"id", t.id}, {"name", t.name}, {"cents", cents}});
        }
        return json{{"tunings", list}};
    });
    api_.on("clocks.setKeyChanges", [this](const json& p, CallContext&) {
        const std::string id = clock(session_.state(), p["clock"]).id;
        std::vector<KeyChange> changes;
        for (const auto& k : p["changes"])
            changes.push_back({k["at"].get<double>(), k.value("root", 0),
                               k.contains("scale") && k["scale"].is_string() ? k["scale"].get<std::string>() : std::string()});
        std::string error;
        if (!session_.setKeyChanges(id, std::move(changes), error)) throw ApiError(errc::InvalidValue, error, json{{"clock", id}});
        return clockJson(clock(session_.state(), p["clock"]));
    });
    api_.on("clocks.setChords", [this](const json& p, CallContext&) {
        const std::string id = clock(session_.state(), p["clock"]).id;
        std::vector<ChordPoint> chords;
        for (const auto& c : p["chords"])
            chords.push_back({c["at"].get<double>(), c["root"].get<int>(), c["type"].get<std::string>(),
                              c.contains("bass") && c["bass"].is_number_integer() ? c["bass"].get<int>() : -1});
        std::string error;
        if (!session_.setChords(id, std::move(chords), error)) throw ApiError(errc::InvalidValue, error, json{{"clock", id}});
        return clockJson(clock(session_.state(), p["clock"]));
    });
    // The chord lane's tools over the API: richer or plainer, another pace, a progression repeated.
    api_.on("clocks.colourChords", [this](const json& p, CallContext&) {
        const ClockInfo c = clock(session_.state(), p["clock"]);
        std::vector<ChordPoint> chords = c.chords;
        const std::string colour = p.value("colour", std::string("sevenths"));
        const int level = colour == "triads" ? 0 : colour == "ninths" ? 2 : 1;
        const double from = p.value("from", 0.0), to = p.value("to", 1e18);
        const auto key = c.keyAt(from);
        const ScaleDef* scale = findScale(key.second);
        std::string error;
        if (colourChords(chords, from, to, level, key.first, scale ? scale->mask : 0) > 0 && !session_.setChords(c.id, std::move(chords), error))
            throw ApiError(errc::InvalidValue, error, json{{"clock", c.id}});
        return clockJson(clock(session_.state(), p["clock"]));
    });
    api_.on("clocks.stepBass", [this](const json& p, CallContext&) {
        const ClockInfo c = clock(session_.state(), p["clock"]);
        std::vector<ChordPoint> chords = c.chords;
        std::string error;
        if (stepBass(chords, p.value("from", 0.0), p.value("to", 1e18), p.value("roots", false)) > 0 && !session_.setChords(c.id, std::move(chords), error))
            throw ApiError(errc::InvalidValue, error, json{{"clock", c.id}});
        return clockJson(clock(session_.state(), p["clock"]));
    });
    api_.on("clocks.paceChords", [this](const json& p, CallContext&) {
        const ClockInfo c = clock(session_.state(), p["clock"]);
        std::vector<ChordPoint> chords = c.chords;
        std::string error;
        if (scaleChordTimes(chords, p.value("from", 0.0), p["factor"].get<double>()) > 0 && !session_.setChords(c.id, std::move(chords), error))
            throw ApiError(errc::InvalidValue, error, json{{"clock", c.id}});
        return clockJson(clock(session_.state(), p["clock"]));
    });
    api_.on("clocks.pushChords", [this](const json& p, CallContext&) {
        const ClockInfo c = clock(session_.state(), p["clock"]);
        std::vector<ChordPoint> chords = c.chords;
        const std::string by = p.value("by", std::string("eighth"));
        std::string error;
        if (pushChords(chords, p.value("from", -1.0), p.value("to", 1e18), by == "none" ? 0.0 : by == "sixteenth" ? 0.25 : 0.5) > 0 &&
            !session_.setChords(c.id, std::move(chords), error))
            throw ApiError(errc::InvalidValue, error, json{{"clock", c.id}});
        return clockJson(clock(session_.state(), p["clock"]));
    });
    api_.on("clocks.repeatChords", [this](const json& p, CallContext&) {
        const ClockInfo c = clock(session_.state(), p["clock"]);
        std::vector<ChordPoint> chords = c.chords;
        const double from = p["from"].get<double>(), to = p["to"].get<double>(), until = p["until"].get<double>();
        if (!(to > from) || !(until > to)) throw ApiError(errc::InvalidValue, "from, to and until are quarters in that order", json{{"clock", c.id}});
        std::string error;
        if (repeatChords(chords, from, to, until) <= 0)
            throw ApiError(errc::InvalidValue, "No chord sounds between " + std::to_string(from) + " and " + std::to_string(to), json{{"clock", c.id}});
        if (!session_.setChords(c.id, std::move(chords), error)) throw ApiError(errc::InvalidValue, error, json{{"clock", c.id}});
        return clockJson(clock(session_.state(), p["clock"]));
    });
    api_.on("clocks.writeChords", [this](const json& p, CallContext&) {
        const std::string id = clock(session_.state(), p["clock"]).id;
        std::string error;
        double end = 0.0;
        if (!session_.writeChords(id, p["text"].get<std::string>(), p.value("at", 0.0), end, error))
            throw ApiError(errc::InvalidValue, error, json{{"clock", id}});
        return clockJson(clock(session_.state(), p["clock"]));
    });
    api_.on("clocks.tempoFromClip", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);
        std::string error;
        const double bpm = session_.tempoFromClip(t, c, p.value("bars", 1), error);
        if (!(bpm > 0.0)) throw ApiError(errc::InvalidValue, error, json{{"track", t}, {"clip", c}});
        const SessionState s = session_.state();
        for (const auto& tr : s.tracks)
            if (tr.id == t) {
                json j = clockJson(clock(s, json(tr.clock)));
                j["bpm"] = bpm;
                return j;
            }
        throw ApiError(errc::NotFound, "No track '" + t + "'");
    });
    api_.on("clocks.keyChords", [this](const json& p, CallContext&) {
        const ClockInfo c = clock(session_.state(), p["clock"]);
        const auto key = c.keyAt(p.value("at", 0.0));
        const ScaleDef* scale = findScale(key.second);
        if (!scale) throw ApiError(errc::InvalidValue, "Clock " + c.id + " has no key there: set one with clocks.setKey", json{{"clock", c.id}});
        json chords = json::array();
        for (const auto& ch : chordsOfKey(key.first, scale->mask, p.value("sevenths", false)))
            chords.push_back({{"step", static_cast<int>(ch.quarter)}, {"root", ch.root}, {"type", ch.type}, {"name", chordName(ch.root, ch.type, -1, keySpellsFlat(key.first, scale->mask))}});
        return json{{"clock", c.id}, {"key", {{"root", key.first}, {"scale", key.second}}}, {"chords", chords}};
    });
    api_.on("clocks.chordNumerals", [this](const json& p, CallContext&) {
        const ClockInfo c = clock(session_.state(), p["clock"]);
        auto chords = c.chords;
        std::sort(chords.begin(), chords.end(), [](const ChordPoint& x, const ChordPoint& y) { return x.quarter < y.quarter; });
        json list = json::array();
        std::string text;
        for (const auto& ch : chords) {
            const ChordDef* def = findChord(ch.type);
            if (!def || def->mask == 0) continue;
            const auto key = c.keyAt(ch.quarter);
            const ScaleDef* scale = findScale(key.second);
            json entry = {{"at", ch.quarter}, {"name", chordName(ch.root, ch.type, ch.bass, c.flatsAt(ch.quarter))}, {"numeral", nullptr}, {"inKey", nullptr}, {"key", nullptr}};
            if (scale) {
                bool inKey = true;
                const std::string numeral = chordNumeral(ch, key.first, scale->mask, &inKey);
                entry["numeral"] = numeral;
                entry["inKey"] = inKey;
                entry["key"] = {{"root", key.first}, {"scale", key.second}};
                if (!text.empty()) text += " ";
                text += numeral;
            }
            list.push_back(std::move(entry));
        }
        return json{{"clock", c.id}, {"chords", list}, {"text", text}};
    });
    api_.on("clocks.progressions", [this](const json& p, CallContext&) {
        const ClockInfo c = clock(session_.state(), p["clock"]);
        const auto key = c.keyAt(p.value("at", 0.0));
        const ScaleDef* scale = findScale(key.second);
        if (!scale) throw ApiError(errc::InvalidValue, "Clock " + c.id + " has no key there: set one with clocks.setKey", json{{"clock", c.id}});
        json list = json::array();
        for (const auto& progression : progressions()) {
            const std::string text = progressionText(progression, key.first, scale->mask);
            if (text.empty()) continue;
            list.push_back({{"name", progression.name}, {"steps", progression.steps}, {"text", text}, {"bars", progression.steps.size()}});
        }
        return json{{"clock", c.id}, {"key", {{"root", key.first}, {"scale", key.second}}}, {"progressions", list}};
    });
    api_.on("clocks.fitParts", [this](const json& p, CallContext&) {
        const ClockInfo c = clock(session_.state(), p["clock"]);
        int clips = 0, notes = 0;
        std::string error;
        if (!session_.fitPartsToChords(c.id, p.value("from", 0.0), p.value("to", 0.0), clips, notes, error))
            throw ApiError(errc::InvalidValue, error, json{{"clock", c.id}});
        return json{{"clock", c.id}, {"clips", clips}, {"notes", notes}};
    });
    api_.on("clips.describe", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);
        Session::ClipSummary d;
        std::string error;
        if (!session_.describeClip(t, c, d, error)) throw ApiError(errc::InvalidValue, error, json{{"track", t}, {"clip", c}});
        static const char* names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        return json{{"notes", d.notes},
                    {"bars", d.bars},
                    {"low", d.low < 0 ? json(nullptr) : json(d.low)},
                    {"high", d.high < 0 ? json(nullptr) : json(d.high)},
                    {"voices", d.voices},
                    {"grid", d.grid > 0.0 ? json(d.grid) : json(nullptr)},
                    {"drums", d.drums},
                    {"chords", d.chords},
                    {"key", d.keyRoot < 0 ? json(nullptr) : json(std::string(names[d.keyRoot]) + (d.keyMinor ? " minor" : " major"))},
                    {"outsideKey", d.outside < 0 ? json(nullptr) : json(d.outside)},
                    {"text", d.text}};
    });
    api_.on("clocks.keyFromClip", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);
        std::string error;
        if (!session_.keyFromClip(t, c, error)) throw ApiError(errc::InvalidValue, error, json{{"track", t}, {"clip", c}});
        const SessionState s = session_.state();
        for (const auto& tr : s.tracks)
            if (tr.id == t) return clockJson(clock(s, json(tr.clock)));
        throw ApiError(errc::NotFound, "No track '" + t + "'");
    });
    api_.on("clocks.chordsFromClip", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);
        std::string error;
        if (session_.chordsFromClip(t, c, error) <= 0) throw ApiError(errc::InvalidValue, error, json{{"track", t}, {"clip", c}});
        const SessionState s = session_.state();
        for (const auto& tr : s.tracks)
            if (tr.id == t) return clockJson(clock(s, json(tr.clock)));
        throw ApiError(errc::NotFound, "No track '" + t + "'");
    });
    api_.on("clocks.keyFromParts", [this](const json& p, CallContext&) {
        const std::string id = clock(session_.state(), p["clock"]).id;
        std::string error;
        if (!session_.keyFromParts(id, error)) throw ApiError(errc::InvalidValue, error, json{{"clock", id}});
        const SessionState s = session_.state();
        return clockJson(clock(s, json(id)));
    });
    api_.on("clocks.keyFromChords", [this](const json& p, CallContext&) {
        const std::string id = clock(session_.state(), p["clock"]).id;
        std::string error;
        if (!session_.keyFromChords(id, error)) throw ApiError(errc::InvalidValue, error, json{{"clock", id}});
        const SessionState s = session_.state();
        return clockJson(clock(s, json(id)));
    });
    api_.on("clocks.chordsFromParts", [this](const json& p, CallContext&) {
        const std::string id = clock(session_.state(), p["clock"]).id;
        std::string error;
        if (session_.chordsFromParts(id, error) <= 0) throw ApiError(errc::InvalidValue, error, json{{"clock", id}});
        const SessionState s = session_.state();
        return clockJson(clock(s, json(id)));
    });
    api_.on("clocks.setTempoChanges", [this](const json& p, CallContext&) {
        const SessionState before = session_.state();
        const ClockInfo& c = clock(before, p["clock"]);
        const std::string id = c.id;
        if (!c.linkedTo.empty())
            throw ApiError(errc::InvalidValue, "Clock " + id + " is linked and takes its tempo from " + c.linkedTo +
                                                   ": unlink it first", json{{"clock", id}});
        std::vector<TempoPoint> points;
        for (const auto& t : p["tempos"]) points.push_back({t["at"].get<double>(), t["bpm"].get<double>(), t.value("ramp", false)});
        if (points.empty() || points.front().quarter != 0.0)
            throw ApiError(errc::InvalidValue, "The first tempo must be at quarter 0 (it is the clock's base tempo)");
        session_.setTempoMap(id, std::move(points));
        const SessionState s = session_.state();
        json j = clockJson(clock(s, json(id)));
        addClockMaps(j, clock(s, json(id)));
        return j;
    });
    api_.on("clocks.slowEnding", [this](const json& p, CallContext&) {
        const std::string id = clock(session_.state(), p["clock"]).id;
        std::string error;
        const double from = session_.slowIntoEnd(id, p.value("bars", 2), p.value("to", 70.0), error);
        if (from < 0.0) throw ApiError(errc::InvalidValue, error, json{{"clock", id}});
        const SessionState s = session_.state();
        json j = clockJson(clock(s, json(id)));
        addClockMaps(j, clock(s, json(id)));
        return j;
    });
    api_.on("clocks.setMeterChanges", [this](const json& p, CallContext&) {
        const std::string id = clock(session_.state(), p["clock"]).id;
        std::vector<MeterPoint> points;
        for (const auto& m : p["meters"])
            points.push_back({m["bar"].get<int>() - 1, Meter{m["numerator"].get<int>(), m["denominator"].get<int>()}});
        if (points.empty() || points.front().bar != 0)
            throw ApiError(errc::InvalidValue, "The first meter must be at bar 1 (it is the clock's base meter)");
        session_.setMeterMap(id, std::move(points));
        const SessionState s = session_.state();
        json j = clockJson(clock(s, json(id)));
        addClockMaps(j, clock(s, json(id)));
        return j;
    });
    api_.on("clocks.link", [this](const json& p, CallContext&) {
        const SessionState s = session_.state();
        clock(s, p["clock"]);
        clock(s, p["parent"]);
        const std::string id = p["clock"].get<std::string>(), parent = p["parent"].get<std::string>();
        const double ratio = p["ratio"].get<double>();
        if (!session_.link(id, parent, ratio))
            throw ApiError(errc::InvalidLink, "Clock '" + id + "' cannot follow '" + parent +
                                                  "': that would make it follow itself");
        json c = clockJson(clock(session_.state(), p["clock"]));
        c["link"] = {{"parent", parent}, {"ratio", ratio}};
        return c;
    });
    api_.on("clocks.unlink", [this](const json& p, CallContext&) {
        clock(session_.state(), p["clock"]);
        session_.unlink(p["clock"].get<std::string>());
        json c = clockJson(clock(session_.state(), p["clock"]));
        c["link"] = nullptr;
        return c;
    });

    // ---- tracks
    api_.on("tracks.list", [trackList, this](const json&, CallContext&) { return trackList(session_.state()); });
    api_.on("tracks.get", [fullTrack, this](const json& p, CallContext&) {
        const SessionState s = session_.state();
        return fullTrack(s, track(s, p["track"]));
    });
    api_.on("tracks.add", [fullTrack, this](const json& p, CallContext&) {
        const std::string clockId = p.value("clock", std::string());
        if (!clockId.empty()) clock(session_.state(), json(clockId));
        const std::string kind = p["kind"].get<std::string>();
        const TrackKindDef* def = session_.kinds().find(kind);
        if (!def) throw ApiError(errc::NotFound, "No track kind " + kind);
        if (!session_.kinds().enabled(kind)) throw ApiError(errc::InvalidValue, "Track kind " + kind + " is turned off");
        std::string id;
        if (kind == "signal") {
            const std::string type = p.value("type", std::string());
            if (!type.empty()) {
                const auto types = session_.trackTypes();
                if (std::none_of(types.begin(), types.end(), [&](const TrackTypeInfo& t) { return t.id == type; }))
                    throw ApiError(errc::NotFound, "No track type " + type);
            }
            id = session_.addSignalTrack(type, p.value("name", std::string()), clockId);
        } else {
            if (p.contains("type")) throw ApiError(errc::InvalidValue, "Only signal tracks have a type");
            id = session_.addTrack(kind, p.value("name", std::string()), clockId);
        }
        if (id.empty()) throw ApiError(errc::Limit, "No more tracks can be added");
        const SessionState s = session_.state();
        return fullTrack(s, track(s, json(id)));
    });
    api_.on("tracks.duplicate", [fullTrack, this](const json& p, CallContext&) {
        track(session_.state(), p["track"]);
        const int transpose = p.value("transpose", 0);
        std::string error;
        if (transpose != 0 && !p.value("clips", true)) throw ApiError(errc::InvalidValue, "transpose moves the copied clips, so it needs them: leave clips out");
        const std::string id = transpose != 0 ? session_.doubleTrack(p["track"].get<std::string>(), transpose, error)
                                              : session_.duplicateTrack(p["track"].get<std::string>(), p.value("clips", true));
        if (id.empty() && transpose != 0) throw ApiError(errc::InvalidValue, error);
        if (id.empty()) throw ApiError(errc::Limit, "The track could not be duplicated");
        const SessionState s = session_.state();
        return fullTrack(s, track(s, json(id)));
    });
    api_.on("tracks.transpose", [fullTrack, this](const json& p, CallContext&) {
        track(session_.state(), p["track"]);
        const std::string id = p["track"].get<std::string>();
        std::string error;
        const int moved = session_.transposeTrack(id, p["semitones"].get<int>(), error);
        if (moved < 0) throw ApiError(errc::InvalidValue, error);
        const SessionState s = session_.state();
        return json{{"clips", moved}, {"track", fullTrack(s, track(s, json(id)))}};
    });
    api_.on("tracks.swapClips", [fullTrack, this](const json& p, CallContext&) {
        track(session_.state(), p["track"]);
        track(session_.state(), p["with"]);
        const std::string a = p["track"].get<std::string>(), b = p["with"].get<std::string>();
        std::string error;
        const int moved = session_.swapTrackClips(a, b, error);
        if (moved < 0) throw ApiError(errc::InvalidValue, error);
        const SessionState s = session_.state();
        return json{{"clips", moved}, {"tracks", json::array({fullTrack(s, track(s, json(a))), fullTrack(s, track(s, json(b)))})}};
    });
    api_.on("clips.toTracksByPitch", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);
        std::string error;
        const std::vector<std::string> made = session_.clipToTracksByPitch(t, c, error);
        if (made.empty()) throw ApiError(errc::InvalidValue, error, json{{"track", t}, {"clip", c}});
        return json{{"tracks", made}};
    });
    api_.on("clips.callAndAnswer", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);
        std::string error, answer;
        const std::string made = session_.callAndAnswer(t, c, p.value("bars", 1), answer, error);
        if (made.empty()) throw ApiError(errc::InvalidValue, error, json{{"track", t}, {"clip", c}});
        return json{{"track", made}, {"clip", clipById(made, answer)}};
    });
    api_.on("tracks.remove", [this](const json& p, CallContext&) {
        track(session_.state(), p["track"]);
        session_.removeTrack(p["track"].get<std::string>());
        return json{{"removed", p["track"]}};
    });
    api_.on("tracks.removeEmpty", [this](const json&, CallContext&) {
        std::string error;
        const auto removed = session_.removeEmptyTracks(error);
        if (removed.empty()) throw ApiError(errc::InvalidValue, error);
        return json{{"removed", removed}};
    });
    // Freeze and bounce in place: renders run in the background; the track's
    // "freeze" object shows progress and the result.
    auto startRender = [this](const json& p, bool bounce) {
        track(session_.state(), p["track"]);
        const std::string id = p["track"].get<std::string>();
        std::string error;
        const double tail = p.value("tail", 2.0);
        const double seconds = p.value("seconds", 0.0);
        const bool ok = bounce ? session_.bounceTrack(id, tail, seconds, error)
                               : session_.freezeTrack(id, tail, seconds, error);
        if (!ok) throw ApiError(errc::InvalidValue, error, json{{"track", id}});
        return json{{"track", id}, {"rendering", true}};
    };
    api_.on("tracks.freeze", [startRender](const json& p, CallContext&) { return startRender(p, false); });
    api_.on("tracks.bounce", [startRender](const json& p, CallContext&) { return startRender(p, true); });
    api_.on("tracks.bounceRange", [this](const json& p, CallContext&) {
        track(session_.state(), p["track"]);
        const std::string id = p["track"].get<std::string>();
        Session::BounceRange r;
        if (p.contains("from") != p.contains("to"))
            throw ApiError(errc::InvalidValue, "Give both from and to, or neither", json{{"track", id}});
        r.from = p.value("from", 0.0);
        r.to = p.value("to", 0.0);
        if (p.contains("from") && !(r.to > r.from))
            throw ApiError(errc::InvalidValue, "to must be after from", json{{"track", id}});
        if (p.contains("clips")) r.clips = p["clips"].get<std::vector<std::string>>();
        for (const auto& c : r.clips) clipById(id, c);
        r.sameTrack = p.value("target", std::string("new")) == "same";
        const std::string source = p.value("source", std::string("mute"));
        r.source = source == "keep"     ? Session::BounceRange::Source::Keep
                   : source == "delete" ? Session::BounceRange::Source::Delete
                                        : Session::BounceRange::Source::Mute;
        r.tail = p.value("tail", 0.0);
        std::string error;
        if (!session_.bounceRange(id, r, error)) throw ApiError(errc::InvalidValue, error, json{{"track", id}});
        return json{{"track", id}, {"rendering", true}};
    });
    api_.on("tracks.unfreeze", [this](const json& p, CallContext&) {
        track(session_.state(), p["track"]);
        const std::string id = p["track"].get<std::string>();
        session_.cancelFreeze(id);
        std::string error;
        if (!session_.unfreezeTrack(id, error)) throw ApiError(errc::InvalidValue, error);
        return json{{"track", id}, {"frozen", false}};
    });
    api_.on("tracks.setMidiOutput", [fullTrack, this](const json& p, CallContext&) {
        track(session_.state(), p["track"]);
        const std::string id = p["track"].get<std::string>();
        const std::string device = p["device"].is_null() ? std::string() : p["device"].get<std::string>();
        session_.setMidiOutput(id, device, p.value("channel", 0));
        const SessionState s = session_.state();
        return fullTrack(s, track(s, p["track"]));
    });
    api_.on("tracks.playNote", [this](const json& p, CallContext&) {
        track(session_.state(), p["track"]);
        const int note = p["note"].get<int>();
        const float velocity = p.value("velocity", 0.8f);
        const int channel = p.value("channel", 1) - 1;
        const bool on = velocity > 0.0f;
        const auto v = static_cast<uint8_t>(on ? std::clamp(static_cast<int>(std::lround(velocity * 127.0f)), 1, 127) : 0);
        if (!session_.playMidi(p["track"].get<std::string>(), static_cast<uint8_t>((on ? 0x90 : 0x80) | (channel & 0x0F)),
                               static_cast<uint8_t>(note & 0x7F), v))
            throw ApiError(errc::InvalidValue, "The track cannot take a note just now (too many at once)");
        return json{{"note", note}, {"on", on}};
    });
    api_.on("tracks.move", [trackList, this](const json& p, CallContext&) {
        track(session_.state(), p["track"]);
        session_.moveTrack(p["track"].get<std::string>(), p["index"].get<int>());
        return trackList(session_.state());
    });
    api_.on("tracks.spreadPans", [this](const json& p, CallContext&) {
        std::vector<std::string> ids;
        if (p.contains("tracks"))
            for (const auto& id : p["tracks"]) {
                track(session_.state(), id);
                ids.push_back(id.get<std::string>());
            }
        std::string error;
        const auto changed = session_.spreadPans(ids, p.value("width", 0.6), error);
        if (changed.empty() && !error.empty()) throw ApiError(errc::InvalidValue, error);
        json out = json::array();
        for (const auto& [id, pan] : changed) out.push_back({{"id", id}, {"pan", pan}});
        return json{{"tracks", out}};
    });
    api_.on("tracks.roughLevels", [this](const json& p, CallContext&) {
        std::vector<std::string> ids;
        if (p.contains("tracks"))
            for (const auto& id : p["tracks"]) {
                track(session_.state(), id);
                ids.push_back(id.get<std::string>());
            }
        std::string error;
        const auto changed = session_.roughLevels(ids, error);
        if (changed.empty() && !error.empty()) throw ApiError(errc::InvalidValue, error);
        json out = json::array();
        for (const auto& c : changed) out.push_back({{"id", c.id}, {"role", c.role}, {"gain", c.gain}});
        return json{{"tracks", out}};
    });
    // The same balance by ear: a silent render in the background, then the faders in one undo step.
    const auto listenJson = [](const Session::ListenStatus& st) {
        json heard = json::array();
        for (const auto& t : st.tracks)
            heard.push_back({{"id", t.id}, {"role", t.role}, {"loudness", std::round(t.loudness * 100.0) / 100.0}, {"gain", std::round(double(t.gain) * 1000.0) / 1000.0}, {"changed", t.changed}});
        return json{{"running", st.running}, {"finished", st.finished}, {"progress", st.progress}, {"error", st.error}, {"tracks", heard},
                    {"trim", st.trim}, {"peak", st.peak}};
    };
    api_.on("tracks.levelByListening", [this, listenJson](const json& p, CallContext&) {
        std::vector<std::string> ids;
        if (p.contains("tracks"))
            for (const auto& id : p["tracks"]) {
                track(session_.state(), id);
                ids.push_back(id.get<std::string>());
            }
        std::string error;
        const std::string marker = p.value("marker", std::string());
        if (!marker.empty()) {
            bool found = false;
            for (const auto& m : session_.markers()) found = found || m.id == marker;
            if (!found) throw ApiError(errc::NotFound, "no marker '" + marker + "'");
        }
        if (!session_.levelByListening(ids, error, marker)) throw ApiError(errc::InvalidValue, error);
        return listenJson(session_.listenStatus());
    });
    api_.on("tracks.listening", [this, listenJson](const json&, CallContext&) { return listenJson(session_.listenStatus()); });
    api_.on("tracks.update", [fullTrack, this](const json& p, CallContext&) {
        const SessionState s = session_.state();
        track(s, p["track"]);
        const std::string id = p["track"].get<std::string>();
        if (p.contains("clock")) clock(s, p["clock"]);
        if (p.value("armed", false) && track(s, p["track"]).frozen)
            throw ApiError(errc::InvalidValue, "Track " + id + " is frozen: unfreeze it to record", json{{"track", id}});
        if (p.contains("name")) session_.renameTrack(id, p["name"].get<std::string>());
        if (p.contains("clock")) session_.setTrackClock(id, p["clock"].get<std::string>());
        if (p.contains("gain")) session_.setGain(id, p["gain"].get<float>());
        if (p.contains("pan")) session_.setPan(id, p["pan"].get<float>());
        if (p.contains("muted")) session_.setMuted(id, p["muted"].get<bool>());
        if (p.contains("solo")) session_.setSolo(id, p["solo"].get<bool>());
        if (p.contains("armed")) session_.setArmed(id, p["armed"].get<bool>());
        if (p.contains("monitor")) session_.setMonitor(id, monitorFrom(p["monitor"].get<std::string>()));
        if (p.contains("player")) {
            ClipPlayer player = ClipPlayer::Stretch;
            clipPlayerFromString(p["player"].get<std::string>(), player);  // the schema allows only known names
            session_.setPlayer(id, player);
        }
        if (p.contains("swing") || p.contains("swingGrid")) {
            const Groove now = track(s, p["track"]).groove;
            session_.setSwing(id, p.value("swing", now.swing), p.value("swingGrid", now.grid));
        }
        if (p.contains("mpeBendRange")) session_.setMpeBendRange(id, p["mpeBendRange"].get<int>());
        if (p.contains("colour")) session_.setTrackColour(id, p["colour"].get<int>());
        const SessionState after = session_.state();
        return fullTrack(after, track(after, p["track"]));
    });
    api_.on("tracks.setInput", [fullTrack, this](const json& p, CallContext&) {
        track(session_.state(), p["track"]);
        const std::string id = p["track"].get<std::string>();
        session_.setInput(id, p["left"].get<int>(), p.value("right", -1), p.value("midi", false));
        const SessionState after = session_.state();
        return fullTrack(after, track(after, p["track"]));
    });

    // ---- slots
    api_.on("slots.set", [this](const json& p, CallContext& ctx) {
        track(session_.state(), p["track"]);
        SlotSpec spec = slotSpecFrom(p, ctx);
        const std::string id = p["track"].get<std::string>();
        const int slot = p["slot"].get<int>();
        session_.setSlot(id, slot, spec);
        const SessionState s = session_.state();
        json out = slotJson(track(s, json(id)).slots[static_cast<size_t>(slot)]);
        out["kind"] = spec.kind;
        out["name"] = spec.name;
        return out;
    });

    // ---- racks
    api_.on("racks.get", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);  // NotFound
        return rackJson(strip, p["slot"].get<int>());
    });
    api_.on("racks.set", [this](const json& p, CallContext& ctx) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);
        const int slot = p["slot"].get<int>();
        RackSpec spec;
        std::string error;
        if (!RackSpec::parse(p["rack"].dump(), spec, error)) throw ApiError(errc::InvalidValue, error);
        // Devices load like slots do, with the same rules (files only from this computer, ...).
        SlotSpec asSlot;
        asSlot.kind = "rack";
        asSlot.code = spec.toJson();
        json check = {{"kind", "rack"}, {"code", asSlot.code}};
        slotSpecFrom(check, ctx);
        if (!session_.setRack(strip, slot, spec, error)) throw ApiError(errc::InvalidValue, error);
        return rackJson(strip, slot);
    });
    // The rack presets that come with Signalbox: load one with slots.set (kind "rack") and racks.set.
    api_.on("racks.presets", [this](const json& p, CallContext&) {
        const std::string type = p.value("type", std::string());
        json out = json::array();
        for (const auto& preset : session_.rackPresets()) {
            if (!type.empty() && preset.type != type) continue;
            out.push_back({{"name", preset.name}, {"description", preset.description}, {"type", preset.type},
                           {"rack", json::parse(preset.rack, nullptr, false)}});
        }
        return json{{"presets", out}};
    });
    api_.on("racks.group", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);
        const int slot = p["slot"].get<int>();
        std::string error;
        if (!session_.groupIntoRack(strip, slot, error)) throw ApiError(errc::InvalidValue, error);
        return rackJson(strip, slot);
    });

    // ---- clips
    api_.on("clips.addMidi", [this](const json& p, CallContext&) {
        track(session_.state(), p["track"]);
        const std::string t = p["track"].get<std::string>();
        const std::string id = session_.addMidiClip(t, p["start"].get<double>(), p["length"].get<double>(),
                                                    notesFrom(p.value("notes", json::array())));
        if (id.empty()) throw ApiError(errc::InvalidValue, "Could not add a clip to track '" + t + "'");
        return clipById(t, id);
    });
    api_.on("clips.fromChords", [this](const json& p, CallContext&) {
        track(session_.state(), p["track"]);
        const std::string t = p["track"].get<std::string>();
        const std::string part = p.value("part", "chords");
        std::string error;
        const std::string id = session_.clipFromChords(
            t,
            part == "bass"          ? ChordPart::Bass
            : part == "arpeggio"    ? ChordPart::Arpeggio
            : part == "stabs"       ? ChordPart::Stabs
            : part == "offbeat"     ? ChordPart::Offbeat
            : part == "bassEighths" ? ChordPart::BassEighths
            : part == "bassFifths"  ? ChordPart::BassFifths
            : part == "bassWalk"    ? ChordPart::BassWalk
            : part == "melody"      ? ChordPart::Melody
            : part == "line"        ? ChordPart::Line
            : part == "bassKick"    ? ChordPart::BassKick
            : part == "pedal"       ? ChordPart::Pedal
            : part == "bassOctaves" ? ChordPart::BassOctaves
            : part == "strum"       ? ChordPart::Strum
            : part == "answer"      ? ChordPart::Answer
            : part == "harmony"     ? ChordPart::Harmony
            : part == "afterbeats"  ? ChordPart::Afterbeats
                                    : ChordPart::Chords,
            p.value("from", -1.0), p.value("to", -1.0), error, p.value("variation", 0));
        if (id.empty()) throw ApiError(errc::InvalidValue, error);
        return clipById(t, id);
    });
    api_.on("clips.partsFromChords", [this](const json& p, CallContext&) {
        std::string clockId = p.value("clock", std::string());
        if (clockId.empty() && !session_.state().clocks.empty()) clockId = session_.state().clocks.front().id;
        clock(session_.state(), json(clockId));
        std::string error;
        const auto written = session_.partsFromChords(clockId, p.value("from", -1.0), p.value("to", -1.0), error,
                                                      p.value("beat", std::string()), p.value("style", std::string()));
        if (written.empty()) throw ApiError(errc::InvalidValue, error);
        json clips = json::array();
        for (const auto& w : written) clips.push_back({{"track", w.track}, {"part", w.part}, {"clip", clipById(w.track, w.clip)}});
        return json{{"clock", clockId}, {"clips", clips}};
    });
    api_.on("clips.addEnding", [this](const json& p, CallContext&) {
        std::string clockId = p.value("clock", std::string());
        if (clockId.empty() && !session_.state().clocks.empty()) clockId = session_.state().clocks.front().id;
        clock(session_.state(), json(clockId));
        std::string error;
        const auto written = session_.addEnding(clockId, p.value("bars", 2), error);
        if (written.empty()) throw ApiError(errc::InvalidValue, error);
        json clips = json::array();
        for (const auto& w : written) clips.push_back({{"track", w.track}, {"part", w.part}, {"clip", clipById(w.track, w.clip)}});
        return json{{"clock", clockId}, {"from", clips[0]["clip"]["start"]}, {"clips", clips}};
    });
    api_.on("clips.addCountIn", [this](const json& p, CallContext&) {
        std::string clockId = p.value("clock", std::string());
        if (clockId.empty() && !session_.state().clocks.empty()) clockId = session_.state().clocks.front().id;
        clock(session_.state(), json(clockId));
        std::string error, clip;
        const std::string drums = session_.addCountIn(clockId, p.value("bars", 1), clip, error);
        if (drums.empty()) throw ApiError(errc::InvalidValue, error);
        return json{{"clock", clockId}, {"track", drums}, {"clip", clipById(drums, clip)}};
    });
    api_.on("clips.addAudio", [this](const json& p, CallContext& ctx) {
        requireLocal(ctx, "Adding audio files");
        track(session_.state(), p["track"]);
        const std::string t = p["track"].get<std::string>();
        std::string error;
        const std::string id = session_.addAudioClip(t, p["file"].get<std::string>(), p["start"].get<double>(), error);
        if (id.empty()) throw ApiError(errc::InvalidValue, error.empty() ? "Could not read the file" : error);
        return clipById(t, id);
    });
    auto clipEdit = [this](const json& p, const std::function<bool(const std::string&, const std::string&)>& edit) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);  // throws NotFound
        if (!edit(t, c)) throw ApiError(errc::InvalidValue, "Could not change clip '" + c + "'");
        return clipById(t, c);
    };
    api_.on("clips.setNotes", [this, clipEdit](const json& p, CallContext&) {
        return clipEdit(p, [&](const std::string& t, const std::string& c) {
            return session_.setClipNotes(t, c, notesFrom(p["notes"]));
        });
    });
    api_.on("clips.quantize", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);  // throws NotFound
        QuantizeOptions o;
        o.grid = p.value("grid", 0.25);
        o.strength = p.value("strength", 1.0);
        o.swing = p.value("swing", 0.0);
        o.ends = p.value("ends", false);
        if (!(o.grid > 0.0) || !(o.strength >= 0.0 && o.strength <= 1.0) || !(o.swing >= 0.0 && o.swing <= Groove::kMaxSwing))
            throw ApiError(errc::InvalidValue, "grid is above 0 (quarters), strength 0 to 1, swing 0 to 0.75");
        std::vector<int> which;
        if (p.contains("notes"))
            for (const auto& i : p["notes"]) which.push_back(i.get<int>());
        if (p.contains("notes") && which.empty()) return json{{"changed", 0}, {"clip", clipById(t, c)}};
        const int changed = session_.quantizeClip(t, c, o, which);
        if (changed < 0) throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        return json{{"changed", changed}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.glide", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);  // throws NotFound
        std::vector<int> which;
        if (p.contains("notes"))
            for (const auto& i : p["notes"]) which.push_back(i.get<int>());
        if (p.contains("notes") && which.empty()) return json{{"changed", 0}, {"clip", clipById(t, c)}};
        const int changed = session_.glideClip(t, c, p.value("glide", 0.25), which);
        if (changed < 0) throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        return json{{"changed", changed}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.legato", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);  // throws NotFound
        std::vector<int> which;
        if (p.contains("notes"))
            for (const auto& i : p["notes"]) which.push_back(i.get<int>());
        if (p.contains("notes") && which.empty()) return json{{"changed", 0}, {"clip", clipById(t, c)}};
        const int changed = session_.legatoClip(t, c, which);
        if (changed < 0) throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        return json{{"changed", changed}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.transpose", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        if (clipById(t, c).value("type", "") != "midi") throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        std::vector<int> which;
        if (p.contains("notes"))
            for (const auto& i : p["notes"]) which.push_back(i.get<int>());
        if (p.contains("notes") && which.empty()) return json{{"changed", 0}, {"clip", clipById(t, c)}};
        const bool inKey = p.value("inKey", false);
        const int changed = session_.transposeClip(t, c, p["steps"].get<int>(), inKey, which);
        if (changed < 0)
            throw ApiError(errc::InvalidValue, inKey ? "The track's clock has no key where clip '" + c + "' starts: set one with clocks.setKey"
                                                     : "Clip '" + c + "' is not a MIDI clip");
        return json{{"changed", changed}, {"clip", clipById(t, c)}};
    });
    // The notes a tool works on: `notes` when given, else every note. False when an empty list was given.
    auto whichNotes = [](const json& p, std::vector<int>& which) {
        if (!p.contains("notes")) return true;
        for (const auto& i : p["notes"]) which.push_back(i.get<int>());
        return !which.empty();
    };
    api_.on("clips.echo", [this, whichNotes](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        if (clipById(t, c).value("type", "") != "midi") throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        std::vector<int> which;
        if (!whichNotes(p, which)) return json{{"added", 0}, {"clip", clipById(t, c)}};
        const int added = session_.echoClip(t, c, p.value("step", 0.5), p.value("repeats", 3), p.value("decay", 0.6), which);
        return json{{"added", std::max(added, 0)}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.harmonize", [this, whichNotes](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        if (clipById(t, c).value("type", "") != "midi") throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        std::vector<int> which;
        if (!whichNotes(p, which)) return json{{"added", 0}, {"clip", clipById(t, c)}};
        const std::string interval = p.value("interval", std::string("thirdAbove"));
        const bool octave = interval.rfind("octave", 0) == 0;
        const bool below = interval.size() > 5 && interval.compare(interval.size() - 5, 5, "Below") == 0;
        const int size = octave ? 12 : interval.rfind("sixth", 0) == 0 ? 5 : 2;
        const int added = session_.harmonizeClip(t, c, below ? -size : size, !octave, which);
        if (added < 0)
            throw ApiError(errc::InvalidValue, "The track's clock has no key where clip '" + c + "' starts: set one with clocks.setKey");
        return json{{"added", added}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.mirror", [this, whichNotes](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        if (clipById(t, c).value("type", "") != "midi") throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        std::vector<int> which;
        if (!whichNotes(p, which)) return json{{"changed", 0}, {"clip", clipById(t, c)}};
        const int changed = session_.mirrorClip(t, c, p["axis"].get<std::string>() == "pitch" ? NoteMirror::Pitch : NoteMirror::Time, which);
        return json{{"changed", std::max(0, changed)}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.divideNotes", [this, whichNotes](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        if (clipById(t, c).value("type", "") != "midi") throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        std::vector<int> which;
        if (!whichNotes(p, which)) return json{{"divided", 0}, {"clip", clipById(t, c)}};
        const int divided = session_.divideClipNotes(t, c, p.value("parts", 2), which);
        return json{{"divided", std::max(0, divided)}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.setNoteLengths", [this, whichNotes](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        if (clipById(t, c).value("type", "") != "midi") throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        if (p.contains("scale") == p.contains("length")) throw ApiError(errc::InvalidValue, "Give scale or length, one of them");
        std::vector<int> which;
        if (!whichNotes(p, which)) return json{{"changed", 0}, {"clip", clipById(t, c)}};
        const int changed = session_.setClipNoteLengths(t, c, p.value("scale", 1.0), p.value("length", 0.0), which);
        return json{{"changed", std::max(0, changed)}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.fitToChords", [this, whichNotes](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        if (clipById(t, c).value("type", "") != "midi") throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        std::vector<int> which;
        if (!whichNotes(p, which)) return json{{"changed", 0}, {"clip", clipById(t, c)}};
        const int changed = session_.fitClipToChords(t, c, which);
        if (changed < 0)
            throw ApiError(errc::InvalidValue, "The track's clock has no chords: write some on the chord lane or with clocks.writeChords");
        return json{{"changed", changed}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.turnChords", [this, whichNotes](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        if (clipById(t, c).value("type", "") != "midi") throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        const std::string direction = p.value("direction", std::string("up"));
        const ChordTurn turn = direction == "down"     ? ChordTurn::Down
                               : direction == "smooth" ? ChordTurn::Smooth
                               : direction == "open"   ? ChordTurn::Open
                               : direction == "close"  ? ChordTurn::Close
                                                       : ChordTurn::Up;
        std::vector<int> which;
        if (!whichNotes(p, which)) return json{{"changed", 0}, {"clip", clipById(t, c)}};
        return json{{"changed", std::max(0, session_.turnClipChords(t, c, turn, which))}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.arpeggiate", [this, whichNotes](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        if (clipById(t, c).value("type", "") != "midi") throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        const std::string order = p.value("order", std::string("up"));
        const ArpOrder arp = order == "down" ? ArpOrder::Down : order == "upDown" ? ArpOrder::UpDown : ArpOrder::Up;
        std::vector<int> which;
        if (!whichNotes(p, which)) return json{{"changed", 0}, {"clip", clipById(t, c)}};
        return json{{"changed", std::max(0, session_.arpeggiateClip(t, c, p.value("step", 0.5), arp, which))}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.joinNotes", [this, whichNotes](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        if (clipById(t, c).value("type", "") != "midi") throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        std::vector<int> which;
        if (!whichNotes(p, which)) return json{{"joined", 0}, {"clip", clipById(t, c)}};
        return json{{"joined", std::max(0, session_.joinClipNotes(t, c, which))}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.keepLine", [this, whichNotes](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        if (clipById(t, c).value("type", "") != "midi") throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        std::vector<int> which;
        if (!whichNotes(p, which)) return json{{"removed", 0}, {"clip", clipById(t, c)}};
        const NoteLine line = p.value("line", std::string("top")) == "bottom" ? NoteLine::Bottom : NoteLine::Top;
        return json{{"removed", std::max(0, session_.keepClipNoteLine(t, c, line, which))}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.rotate", [this, whichNotes](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        if (clipById(t, c).value("type", "") != "midi") throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        std::vector<int> which;
        if (!whichNotes(p, which)) return json{{"moved", 0}, {"clip", clipById(t, c)}};
        return json{{"moved", std::max(0, session_.rotateClipNotes(t, c, p["by"].get<double>(), which))}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.applyRhythm", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        const std::string rt = p["rhythm"]["track"].get<std::string>(), rc = p["rhythm"]["clip"].get<std::string>();
        clipById(t, c);
        clipById(rt, rc);
        std::string error;
        const int notes = session_.clipInRhythm(t, c, rt, rc, error);
        if (notes < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"notes", notes}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.foldNotes", [this, whichNotes](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        if (clipById(t, c).value("type", "") != "midi") throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        const int low = p["low"].get<int>(), high = p["high"].get<int>();
        if (high - low < 11) throw ApiError(errc::InvalidValue, "The range has to span 11 semitones or more, so every note name has a place");
        std::vector<int> which;
        if (!whichNotes(p, which)) return json{{"changed", 0}, {"clip", clipById(t, c)}};
        return json{{"changed", std::max(0, session_.foldClipNotes(t, c, low, high, which))}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.thin", [this, whichNotes](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        if (clipById(t, c).value("type", "") != "midi") throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        std::vector<int> which;
        if (!whichNotes(p, which)) return json{{"removed", 0}, {"clip", clipById(t, c)}};
        const std::string kept = p.value("keep", std::string("everyOther"));
        const NoteThin keep = kept == "onBeats" ? NoteThin::OnBeats : kept == "oddBars" ? NoteThin::OddBars : kept == "evenBars" ? NoteThin::EvenBars : NoteThin::EveryOther;
        return json{{"removed", std::max(0, session_.thinClipNotes(t, c, keep, which))}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.setVelocities", [this, whichNotes](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        if (clipById(t, c).value("type", "") != "midi") throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        if (p.contains("from") != p.contains("to")) throw ApiError(errc::InvalidValue, "A ramp takes both from and to");
        std::vector<int> which;
        if (!whichNotes(p, which)) return json{{"changed", 0}, {"clip", clipById(t, c)}};
        VelocityChange change;
        change.scale = p.value("scale", 1.0);
        change.offset = p.value("offset", 0.0);
        if (p.contains("from")) change.rampFrom = p["from"].get<double>(), change.rampTo = p["to"].get<double>();
        change.accent = p.value("accent", 0.0);
        if (p.value("accentOn", std::string("beat")) == "bar") change.accentEvery = -1.0;
        const int changed = session_.changeClipVelocities(t, c, change, which);
        return json{{"changed", std::max(0, changed)}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.scaleNotes", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        if (clipById(t, c).value("type", "") != "midi") throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        std::vector<int> which;
        if (p.contains("notes"))
            for (const auto& i : p["notes"]) which.push_back(i.get<int>());
        if (p.contains("notes") && which.empty()) return json{{"changed", 0}, {"clip", clipById(t, c)}};
        const int changed = session_.scaleClipNotes(t, c, p["factor"].get<double>(), which);
        if (changed < 0) throw ApiError(errc::InvalidValue, "factor must be from 1/16 to 16");
        return json{{"changed", changed}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.double", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        if (clipById(t, c).value("type", "") != "midi") throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        const int added = session_.doubleClip(t, c);
        if (added < 0) throw ApiError(errc::InvalidValue, "Clip '" + c + "' is a pattern clip (double its text instead) or would be too long");
        return json{{"added", added}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.humanize", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);  // throws NotFound
        std::vector<int> which;
        if (p.contains("notes"))
            for (const auto& i : p["notes"]) which.push_back(i.get<int>());
        if (p.contains("notes") && which.empty()) return json{{"changed", 0}, {"clip", clipById(t, c)}};
        // Without a seed every call is different.
        const uint32_t seed = p.contains("seed") ? p["seed"].get<uint32_t>() : std::random_device{}();
        const int changed = session_.humanizeClip(t, c, p.value("timing", 0.02), p.value("velocity", 0.08f), seed, which);
        if (changed < 0) throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip");
        return json{{"changed", changed}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.strum", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);  // throws NotFound
        std::vector<int> which;
        if (p.contains("notes"))
            for (const auto& i : p["notes"]) which.push_back(i.get<int>());
        if (p.contains("notes") && which.empty()) return json{{"changed", 0}, {"clip", clipById(t, c)}};
        const int changed = session_.strumClip(t, c, p.value("step", 0.0625), p.value("down", false), which);
        if (changed < 0) throw ApiError(errc::InvalidValue, "Clip '" + c + "' is not a MIDI clip, or step is not above 0");
        return json{{"changed", changed}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.setControls", [this, clipEdit](const json& p, CallContext&) {
        return clipEdit(p, [&](const std::string& t, const std::string& c) {
            std::vector<ClipControl> controls;
            for (const auto& k : p["controls"])
                controls.push_back({k["start"].get<double>(), k["cc"].get<int>(), k["value"].get<float>()});
            return session_.setClipControls(t, c, std::move(controls));
        });
    });
    api_.on("clips.move", [this, clipEdit](const json& p, CallContext&) {
        return clipEdit(p, [&](const std::string& t, const std::string& c) {
            return session_.moveClip(t, c, p["start"].get<double>());
        });
    });
    api_.on("clips.setLength", [this, clipEdit](const json& p, CallContext&) {
        return clipEdit(p, [&](const std::string& t, const std::string& c) {
            return session_.setClipLength(t, c, p["length"].get<double>());
        });
    });
    api_.on("clips.remove", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);
        session_.removeClip(t, c);
        return json{{"removed", c}};
    });

    // ---- project
    auto historyJson = [this](int done) {
        const auto h = session_.history();
        json j = {{"undo", h.undo}, {"redo", h.redo}};
        if (done >= 0) j["done"] = done;
        return j;
    };
    api_.on("project.history", [historyJson](const json&, CallContext&) { return historyJson(-1); });
    api_.on("project.undo", [this, historyJson](const json& p, CallContext&) {
        return historyJson(session_.undoSteps(std::max(1, p.value("steps", 1))));
    });
    api_.on("project.redo", [this, historyJson](const json& p, CallContext&) {
        return historyJson(session_.redoSteps(std::max(1, p.value("steps", 1))));
    });
    // Time edits across the whole arrangement.
    api_.on("project.insertTime", [this](const json& p, CallContext&) {
        const double at = p["at"].get<double>(), length = p["length"].get<double>();
        std::string error;
        if (!session_.insertTime(at, length, error)) throw ApiError(errc::InvalidValue, error);
        return json{{"from", at}, {"length", length}};
    });
    auto stretch = [this](const json& p, bool duplicate) {
        const double from = p["from"].get<double>(), to = p["to"].get<double>();
        std::string error;
        const bool ok = duplicate ? session_.duplicateTime(from, to, error) : session_.deleteTime(from, to, error);
        if (!ok) throw ApiError(errc::InvalidValue, error);
        return json{{"from", from}, {"length", to - from}};
    };
    api_.on("project.deleteTime", [stretch](const json& p, CallContext&) { return stretch(p, false); });
    api_.on("project.duplicateTime", [stretch](const json& p, CallContext&) { return stretch(p, true); });
    api_.on("project.transpose", [this](const json& p, CallContext&) {
        std::vector<std::string> tracks;
        if (p.contains("tracks"))
            for (const auto& t : p["tracks"]) tracks.push_back(t.get<std::string>());
        std::string error;
        const int clips = session_.transposeSong(p["semitones"].get<int>(), tracks, error);
        if (clips < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"semitones", p["semitones"].get<int>()}, {"clips", clips}};
    });
    api_.on("project.humanize", [this](const json& p, CallContext&) {
        std::vector<std::string> tracks;
        if (p.contains("tracks"))
            for (const auto& t : p["tracks"]) tracks.push_back(t.get<std::string>());
        std::string error;
        int notes = 0;
        const int clips = session_.humanizeSong(p.value("timing", 0.02), p.value("velocity", 0.08f), p.value("seed", uint32_t{1}),
                                                tracks, notes, error);
        if (clips < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"clips", clips}, {"notes", notes}};
    });
    api_.on("project.swing", [this](const json& p, CallContext&) {
        std::vector<std::string> tracks;
        if (p.contains("tracks"))
            for (const auto& t : p["tracks"]) tracks.push_back(t.get<std::string>());
        std::string error;
        const double swing = p["swing"].get<double>(), grid = p.value("grid", 0.5);
        const int changed = session_.swingSong(swing, grid, tracks, error);
        if (changed < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"swing", swing}, {"grid", grid}, {"tracks", changed}};
    });
    api_.on("project.get", [this](const json& p, CallContext&) {
        return projectJson(session_.state(), p.value("document", false));
    });
    api_.on("project.new", [this](const json& p, CallContext&) {
        if (p.contains("template") && p["template"].is_string()) {
            std::string error;
            const std::string id = p["template"].get<std::string>();
            const auto all = session_.templates();
            if (std::none_of(all.begin(), all.end(), [&](const TemplateInfo& t) { return t.id == id; }))
                throw ApiError(errc::NotFound, "No template '" + id + "'");
            if (!session_.newFromTemplate(id, error)) throw ApiError(errc::Failed, "Could not start from the template: " + error);
        } else {
            session_.newProject();
        }
        return projectJson(session_.state(), false);
    });
    auto templateJson = [](const TemplateInfo& t) {
        json j = {{"id", t.id}, {"name", t.name}, {"builtin", t.builtin}};
        if (!t.description.empty()) j["description"] = t.description;
        return j;
    };
    api_.on("project.templates", [this, templateJson](const json&, CallContext&) {
        json list = json::array();
        for (const auto& t : session_.templates()) list.push_back(templateJson(t));
        return json{{"templates", list}};
    });
    api_.on("project.saveTemplate", [this, templateJson](const json& p, CallContext& ctx) {
        requireLocal(ctx, "Saving templates");
        std::string error, id;
        if (!session_.saveTemplate(p["name"].get<std::string>(), p.value("replace", false), error, &id))
            throw ApiError(errc::Failed, "Could not save the template: " + error);
        for (const auto& t : session_.templates())
            if (t.id == id && !t.builtin) return templateJson(t);
        return json{{"id", id}, {"name", id}, {"builtin", false}};
    });
    api_.on("project.save", [this](const json& p, CallContext& ctx) {
        requireLocal(ctx, "Saving projects");
        std::string error;
        if (!session_.save(p["folder"].get<std::string>(), error))
            throw ApiError(errc::Failed, "Could not save: " + error);
        return projectJson(session_.state(), false);
    });
    api_.on("project.preload", [this](const json& p, CallContext& ctx) {
        requireLocal(ctx, "Opening projects");
        std::string error;
        if (!session_.preload(p["path"].get<std::string>(), error))
            throw ApiError(errc::Failed, "Could not preload: " + error);
        return preloadJson();
    });

    // ---- message bus
    api_.on("bus.post", [this](const json& p, CallContext&) {
        json msg = {{"topic", p["topic"]}, {"data", p.contains("data") ? p["data"] : json(nullptr)}};
        if (msg.dump().size() > 64 * 1024) throw ApiError(errc::InvalidValue, "Messages are limited to 64 KB");
        return json{{"delivered", server_ ? server_->publish("bus.message", msg) : 0}};
    });

    // ---- performance mode
    api_.setShowLocked([this] { return session_.showSafe(); });
    api_.on("show.get", [this](const json&, CallContext&) { return showJson(); });
    api_.on("show.set", [this](const json& p, CallContext&) {
        session_.setShowSafe(p["safe"].get<bool>());
        return showJson();
    });

    api_.on("project.open", [this](const json& p, CallContext& ctx) {
        requireLocal(ctx, "Opening projects");
        std::string error;
        if (!session_.open(p["path"].get<std::string>(), error))
            throw ApiError(errc::Failed, "Could not open: " + error);
        return projectJson(session_.state(), false);
    });

    // ---- mixer
    api_.on("mixer.get", [this](const json&, CallContext&) { return mixerJson(); });
    api_.on("mixer.addBus", [this](const json& p, CallContext&) {
        const std::string id = session_.addBus(p.value("name", std::string()));
        if (id.empty()) throw ApiError(errc::Limit, "Too many groups");
        return busJson(id);
    });
    api_.on("mixer.removeBus", [this](const json& p, CallContext&) {
        const std::string id = p["bus"].get<std::string>();
        GroupInfo g;
        if (!session_.group(id, g)) throw ApiError(errc::NotFound, "No group with id '" + id + "'", json{{"bus", id}});
        session_.removeGroup(g.id);
        return mixerJson();
    });
    api_.on("mixer.updateBus", [this](const json& p, CallContext&) {
        const std::string id = busJson(p["bus"].get<std::string>())["id"].get<std::string>();
        if (p.contains("clock")) clock(session_.state(), p["clock"]);
        if (p.contains("name")) session_.renameBus(id, p["name"].get<std::string>());
        if (p.contains("gain")) session_.setBusGain(id, p["gain"].get<float>());
        if (p.contains("pan")) session_.setBusPan(id, p["pan"].get<float>());
        if (p.contains("muted")) session_.setBusMuted(id, p["muted"].get<bool>());
        if (p.contains("clock")) session_.setBusClock(id, p["clock"].get<std::string>());
        return busJson(id);
    });
    api_.on("mixer.setBusSlot", [this](const json& p, CallContext& ctx) {
        const std::string id = busJson(p["bus"].get<std::string>())["id"].get<std::string>();
        SlotSpec spec = slotSpecFrom(p, ctx);
        std::string error;
        if (!session_.setBusSlot(id, p["slot"].get<int>(), spec, error))
            throw ApiError(errc::InvalidValue, "Could not load the effect: " + error);
        return busJson(id);
    });
    api_.on("mixer.strip", [this](const json& p, CallContext&) { return stripJson(p["strip"].get<std::string>()); });
    api_.on("mixer.setOutput", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>();
        stripJson(t);  // NotFound
        std::string error;
        if (!session_.setOutput(t, p["bus"].get<std::string>(), error)) throw ApiError(errc::InvalidValue, error);
        return stripJson(t);
    });
    api_.on("mixer.setMixTarget", [this](const json& p, CallContext&) {
        std::string error;
        if (!session_.setMixTarget(p["output"].get<std::string>(), error)) throw ApiError(errc::InvalidValue, error);
        return mixerJson();
    });
    api_.on("mixer.setSend", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>();
        track(session_.state(), p["track"]);
        const std::string bus = p["bus"].get<std::string>();
        if (!bus.empty()) busJson(bus);  // NotFound: only sum groups take sends
        const int index = p["index"].get<int>();
        float level = p.value("level", -1.0f);
        bool pre = p.value("preFader", false);
        StripInfo info;
        session_.stripInfo(t, info);
        if (level < 0) level = index < static_cast<int>(info.sends.size()) && info.sends[index].level > 0 ? info.sends[index].level : 1.0f;
        if (!p.contains("preFader") && index < static_cast<int>(info.sends.size())) pre = info.sends[index].preFader;
        session_.setSend(t, index, bus, level, pre);
        return stripJson(t);
    });
    api_.on("mixer.setAutomation", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);
        std::vector<AutomationPoint> points;
        for (const auto& pt : p["points"])
            points.push_back({pt["quarter"].get<double>(), pt["value"].get<float>(), pt.value("step", false),
                              pt.value("curve", 0.0f)});
        std::string error;
        if (!session_.setAutomation(strip, p["target"].get<std::string>(), std::move(points), error))
            throw ApiError(errc::InvalidValue, "Could not set the automation: " + error);
        return stripJson(strip);
    });
    api_.on("mixer.setAutomationEnabled", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);
        session_.setAutomationEnabled(strip, p["enabled"].get<bool>());
        return stripJson(strip);
    });
    api_.on("mixer.setAutomationMode", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);
        AutomationMode mode = AutomationMode::Read;
        automationModeFrom(p["mode"].get<std::string>(), mode);
        std::string error;
        if (!session_.setAutomationMode(strip, mode, error)) throw ApiError(errc::InvalidValue, error);
        return stripJson(strip);
    });
    api_.on("mixer.reenableAutomation", [this](const json& p, CallContext&) {
        const std::string strip = p.value("strip", "");
        if (!strip.empty()) stripJson(strip);
        return json{{"reenabled", session_.reenableAutomation(strip, p.value("target", ""))}};
    });
    api_.on("mixer.touchControl", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);
        session_.touchControl(strip, p["target"].get<std::string>(), p["down"].get<bool>());
        return stripJson(strip);
    });
    api_.on("mixer.shiftAutomation", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);
        const double from = p["from"].get<double>(), to = p["to"].get<double>();
        if (!(to > from)) throw ApiError(errc::InvalidValue, "to must be after from");
        session_.shiftAutomation(strip, from, to, p["delta"].get<double>(), p.value("copy", false));
        return stripJson(strip);
    });
    api_.on("mixer.setAutomationFollowsClips", [this](const json& p, CallContext&) {
        session_.setAutomationFollowsClips(p["on"].get<bool>());
        return mixerJson();
    });
    api_.on("mixer.parameters", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);
        json list = json::array();
        for (const auto& v : session_.parameters(strip, p["slot"].get<int>())) {
            json j = parameterJson(v);
            if (const std::string text = session_.parameterText(strip, v.slot, v.info.id, v.value); !text.empty()) j["text"] = text;
            list.push_back(std::move(j));
        }
        return json{{"parameters", list}};
    });
    api_.on("mixer.readouts", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);
        json list = json::array();
        for (const auto& v : session_.readouts(strip, p["slot"].get<int>())) {
            json j{{"slot", v.slot},
                   {"id", v.info.id},
                   {"name", v.info.name},
                   {"min", static_cast<double>(v.info.min)},
                   {"max", static_cast<double>(v.info.max)},
                   {"value", std::round(static_cast<double>(v.value) * 1e4) / 1e4}};
            if (!v.info.unit.empty()) j["unit"] = v.info.unit;
            if (!v.info.names.empty()) {
                const auto at = static_cast<long>(std::lround(v.value - v.info.min));
                j["text"] = at >= 0 && at < static_cast<long>(v.info.names.size()) ? v.info.names[static_cast<size_t>(at)] : std::string();
            }
            list.push_back(std::move(j));
        }
        return json{{"readouts", list}};
    });
    api_.on("mixer.resetParameters", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);
        const int slot = p["slot"].get<int>();
        std::string error;
        if (session_.setParameters(strip, slot, {}, true, error) < 0)
            throw ApiError(errc::NotFound, error, json{{"strip", strip}, {"slot", slot}});
        json list = json::array();
        for (const auto& v : session_.parameters(strip, slot)) list.push_back(parameterJson(v));
        return json{{"parameters", list}};
    });
    api_.on("mixer.varyParameters", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);
        const int slot = p["slot"].get<int>();
        // Without a seed every call rolls differently.
        static std::uint32_t rolls = static_cast<std::uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count());
        const std::uint32_t seed = p.contains("seed") ? p["seed"].get<std::uint32_t>() : ++rolls * 7919u;
        std::string error;
        const int changed = session_.varyParameters(strip, slot, p.value("amount", 0.15f), seed, error);
        if (changed < 0) throw ApiError(errc::NotFound, error, json{{"strip", strip}, {"slot", slot}});
        json list = json::array();
        for (const auto& v : session_.parameters(strip, slot)) list.push_back(parameterJson(v));
        return json{{"changed", changed}, {"parameters", list}};
    });
    api_.on("mixer.setParameter", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);
        const int slot = p["slot"].get<int>();
        const std::string id = p["id"].get<std::string>();
        std::string error;
        if (!session_.setParameter(strip, slot, id, p["value"].get<float>(), error))
            throw ApiError(errc::NotFound, error, json{{"strip", strip}, {"slot", slot}, {"id", id}});
        for (const auto& v : session_.parameters(strip, slot))
            if (v.info.id == id) return parameterJson(v);
        throw ApiError(errc::NotFound, "The parameter went away", json{{"id", id}});
    });

    bindControls();
    bindClips();
    bindKinds();
    bindMarkers();
    bindCues();
    bindMidiFx();
    bindDrums();

    // ---- export
    api_.on("export.measure", [this](const json& p, CallContext&) {
        ExportOptions o;
        o.measureOnly = true;
        o.startSeconds = p.value("startSeconds", o.startSeconds);
        o.endSeconds = p.value("endSeconds", o.endSeconds);
        o.tailSeconds = p.value("tailSeconds", o.tailSeconds);
        std::string error;
        if (!session_.startExport(o, error)) throw ApiError(errc::InvalidValue, "Could not measure: " + error);
        return exportJson(session_.exportStatus());
    });
    api_.on("export.start", [this](const json& p, CallContext& ctx) {
        requireLocal(ctx, "Exporting audio files");
        ExportOptions o;
        o.folder = p["folder"].get<std::string>();
        o.name = p.value("name", o.name);
        o.format = p.value("format", o.format);
        o.mix = p.value("mix", o.mix);
        o.stems = p.value("stems", o.stems);
        for (const auto& g : p.value("groups", json::array())) o.groups.push_back(g.get<std::string>());
        o.startSeconds = p.value("startSeconds", o.startSeconds);
        o.endSeconds = p.value("endSeconds", o.endSeconds);
        o.tailSeconds = p.value("tailSeconds", o.tailSeconds);
        if (p.contains("normalize")) {
            o.normalize = true;
            o.normalizeDb = p["normalize"].get<double>();
        }
        if (p.contains("loudness")) {
            o.loudness = true;
            o.loudnessLufs = p["loudness"].get<double>();
        }
        std::string error;
        if (!session_.startExport(o, error)) throw ApiError(errc::InvalidValue, "Could not export: " + error);
        return exportJson(session_.exportStatus());
    });
    api_.on("export.get", [this](const json&, CallContext&) { return exportJson(session_.exportStatus()); });
    api_.on("export.cancel", [this](const json&, CallContext&) {
        session_.cancelExport();
        return exportJson(session_.exportStatus());
    });
}

SessionApi::~SessionApi() {
    session_.setPortSink(nullptr);
    session_.removeListener(listener_);
}

void SessionApi::requireLocal(const CallContext& ctx, const std::string& what) const {
    if (!ctx.local) throw ApiError(errc::LocalOnly, what + " is only allowed from programs on this computer");
}

const ClockInfo& SessionApi::clock(const SessionState& s, const json& id) const {
    const auto name = id.get<std::string>();
    for (const auto& c : s.clocks)
        if (c.id == name) return c;
    throw ApiError(errc::NotFound, "No clock with id '" + name + "'", json{{"clock", name}});
}

const TrackInfo& SessionApi::track(const SessionState& s, const json& id) const {
    const auto name = id.get<std::string>();
    for (const auto& t : s.tracks)
        if (t.id == name) return t;
    throw ApiError(errc::NotFound, "No track with id '" + name + "'", json{{"track", name}});
}

double SessionApi::clockBpm(const SessionState& s, const std::string& id) const {
    for (const auto& c : s.clocks)
        if (c.id == id) return c.bpm;
    return 120.0;
}

json SessionApi::clipById(const std::string& t, const std::string& c) const {
    const SessionState s = session_.state();
    const TrackInfo& ti = track(s, json(t));
    for (const auto& clip : ti.clips)
        if (clip.id == c) return clipJson(clip, s.sampleRate, clockBpm(s, ti.clock));
    throw ApiError(errc::NotFound, "No clip '" + c + "' on track '" + t + "'", json{{"track", t}, {"clip", c}});
}

json SessionApi::transportJson(const SessionState& s) const {
    const auto& t = s.transport;
    json j = {{"playing", t.playing},
            {"recording", t.recording},
            {"sampleRate", s.sampleRate},
            {"positionSamples", std::max<int64_t>(0, t.positionSamples)},
            {"positionSeconds", std::max(0.0, t.positionSeconds)},
            {"loop", {{"enabled", t.loopEnabled},
                      {"startSeconds", std::max(0.0, t.loopStartSeconds)},
                      {"endSeconds", std::max(0.0, t.loopEndSeconds)}}},
            {"quantize", session_.launchQuantize()},
            {"pending", pendingJson()},
            {"punch", {{"enabled", t.punchEnabled},
                       {"inSeconds", std::max(0.0, t.punchInSeconds)},
                       {"outSeconds", std::max(0.0, t.punchOutSeconds)}}},
            {"countInBars", t.countInBars},
            {"metronome", t.metronome},
            {"recordWaiting", t.recordWaiting},
            {"countInLeftSeconds", std::max(0.0, t.countInLeftSeconds)}};
    // Where the click goes, when it is not the usual place (outputs 1-2, full level, the first clock).
    if (t.clickOutput != 1 || t.clickLevelDb != 0.0 || !t.clickClock.empty()) {
        j["click"] = {{"output", t.clickOutput}, {"levelDb", t.clickLevelDb}};
        if (!t.clickClock.empty()) j["click"]["clock"] = t.clickClock;
    }
    return j;
}

json SessionApi::pendingJson() const {
    const auto p = session_.pendingTransport();
    if (p.kind.empty()) return nullptr;
    return {{"kind", p.kind},
            {"atSeconds", std::max(0.0, p.atSeconds)},
            {"targetSeconds", p.targetSeconds < 0 ? json(nullptr) : json(p.targetSeconds)}};
}

json SessionApi::projectJson(const SessionState& s, bool withDocument) const {
    json j = {{"path", s.projectPath}, {"dirty", s.dirty}, {"sampleRate", s.sampleRate}};
    if (withDocument) j["document"] = json::parse(session_.toJson(), nullptr, false);
    if (j.contains("document") && !j["document"].is_object()) j.erase("document");
    return j;
}

SlotSpec SessionApi::slotSpecFrom(const json& p, const CallContext& ctx) const {
    SlotSpec spec;
    spec.kind = p["kind"].get<std::string>();
    spec.name = p.value("name", std::string());
    spec.code = p.value("code", std::string());
    spec.path = p.value("path", std::string());
    spec.pluginId = p.value("pluginId", std::string());
    spec.sandbox = p.value("sandbox", false);
    auto has = [this](const char* cap) {
        return std::find(capabilities_.begin(), capabilities_.end(), cap) != capabilities_.end();
    };
    if (spec.kind == "faust") {
        if (!has("faust")) throw ApiError(errc::Unavailable, "This Signalbox was built without Faust");
        if (!spec.path.empty()) requireLocal(ctx, "Loading Faust from a file");
        if (spec.code.empty() && spec.path.empty()) throw ApiError(errc::InvalidValue, "Faust slots need code or a path");
    }
    if (spec.kind == "wasm") {
        if (!has("wasm")) throw ApiError(errc::Unavailable, "This Signalbox was built without WebAssembly modules");
        if (!spec.path.empty()) requireLocal(ctx, "Loading a WebAssembly module from a file");
        if (spec.code.empty() && spec.path.empty())
            throw ApiError(errc::InvalidValue, "WebAssembly slots need a path or code (the module in base64)");
    }
    if (spec.kind == "clap") {
        if (!has("clap")) throw ApiError(errc::Unavailable, "This Signalbox was built without CLAP plugin hosting");
        if (spec.path.empty()) throw ApiError(errc::InvalidValue, "CLAP slots need the path of a .clap file");
        // A plugin is a program with the run of the computer, so only the
        // person at it may point Signalbox at one, never an extension.
        requireLocal(ctx, "Loading a CLAP plugin from a file");
        if (!ctx.extension.empty())
            throw ApiError(errc::Forbidden, "Extensions cannot load a CLAP plugin by path. Plugins found by the app's scan load with kind \"plugin\".");
    }
    if (spec.kind == "rack" && !spec.code.empty()) {
        // Every device in it passes the same checks as a slot would.
        RackSpec rack;
        std::string error;
        if (!RackSpec::parse(spec.code, rack, error)) throw ApiError(errc::InvalidValue, "Not a rack: " + error);
        for (const auto& c : rack.chains)
            for (const auto& d : c.devices) {
                json dj = {{"kind", d.spec.kind},           {"name", d.spec.name}, {"code", d.spec.code},
                           {"path", d.spec.path},           {"pluginId", d.spec.pluginId},
                           {"sandbox", d.spec.sandbox}};
                slotSpecFrom(dj, ctx);
            }
    }
    if (spec.kind == "drums" && !spec.code.empty() && spec.code.front() == '{') {
        // So does every effect on a pad of a kit.
        DrumKit kit;
        std::string error;
        if (!DrumKit::parse(spec.code, kit, error)) throw ApiError(errc::InvalidValue, "Not a drum kit: " + error);
        for (const auto& pad : kit.pads)
            for (const auto& e : pad.effects) {
                json ej = {{"kind", e.kind}, {"name", e.name}, {"code", e.code},
                           {"path", e.path}, {"pluginId", e.pluginId}, {"sandbox", e.sandbox}};
                slotSpecFrom(ej, ctx);
            }
    }
    if (spec.kind == "plugin" && !has("plugins"))
        throw ApiError(errc::Unavailable, "Plugins are only available in the desktop app");
    if (spec.kind == "builtin" && spec.name.empty())
        throw ApiError(errc::InvalidValue, "Built-ins need a name: synth, sampler, click or tone; for MIDI effects "
                                           "arpeggiator, chord, scale or note-length");
    if (spec.kind == "builtin" && !spec.path.empty()) {
        if (spec.name != "sampler") throw ApiError(errc::InvalidValue, "Only the built-in sampler takes a path");
        requireLocal(ctx, "Loading samples from a file");
    }
    return spec;
}

json SessionApi::rackJson(const std::string& strip, int slot) const {
    RackSpec spec;
    if (!session_.rack(strip, slot, spec))
        throw ApiError(errc::NotFound, "Slot " + std::to_string(slot) + " of '" + strip + "' holds no rack",
                       json{{"strip", strip}, {"slot", slot}});
    json out = json::parse(spec.toJson());
    json errors = json::object();
    for (const auto& [id, e] : session_.rackErrors(strip, slot)) errors[id] = e;
    out["errors"] = errors;
    if (const auto* r = dynamic_cast<const Rack*>(session_.stripSlotProcessor(strip, slot))) {
        json macros = json::array(), mods = json::array();
        for (size_t i = 0; i < spec.macros.size(); ++i) macros.push_back(r->macroNow(static_cast<int>(i)));
        for (size_t i = 0; i < spec.modulators.size(); ++i) mods.push_back(r->modulatorNow(static_cast<int>(i)));
        out["now"] = {{"macros", macros}, {"modulators", mods}};
    }
    return out;
}

json SessionApi::busToJson(const BusInfo& b) {
    json slots = json::array();
    for (const auto& s : b.slots)
        slots.push_back({{"index", s.index}, {"kind", s.kind}, {"name", s.name}, {"loaded", s.loadedName}, {"error", s.error}});
    return {{"id", b.id},     {"name", b.name},           {"output", b.output}, {"gain", round6(b.gain)},
            {"pan", round6(b.pan)}, {"muted", b.muted},   {"clock", b.clock},
            {"peak", round6(std::max(0.0f, b.peak))},     {"slots", slots}};
}

json SessionApi::busJson(const std::string& idIn) const {
    GroupInfo g;
    const std::string id = session_.group(idIn, g) ? g.id : idIn;
    for (const auto& b : session_.buses())
        if (b.id == id) return busToJson(b);
    throw ApiError(errc::NotFound, "No group with its own audio called '" + idIn + "'", json{{"bus", idIn}});
}

json SessionApi::mixerJson() const {
    json buses = json::array();
    for (const auto& b : session_.buses()) buses.push_back(busToJson(b));
    json groups = json::array();
    for (const auto& g : session_.groups()) groups.push_back(groupToJson(g));
    return {{"latency", std::max(0, session_.mixLatency())}, {"mixTarget", session_.mixTarget()}, {"buses", buses},
            {"groups", groups}, {"automationFollowsClips", session_.automationFollowsClips()},
            {"automationOverridden", session_.automationOverridden()}};
}

json SessionApi::stripJson(const std::string& id) const {
    StripInfo info;
    if (!session_.stripInfo(id, info))
        throw ApiError(errc::NotFound, "No track or group with id '" + id + "'", json{{"strip", id}});
    json sends = json::array();
    for (size_t i = 0; i < info.sends.size(); ++i)
        sends.push_back({{"index", static_cast<int>(i)}, {"bus", info.sends[i].bus},
                         {"level", round6(info.sends[i].level)}, {"preFader", info.sends[i].preFader}});
    json lanes = json::array();
    for (const auto& l : info.automation) {
        json pts = json::array();
        for (const auto& pt : l.points) {
            json pj = {{"quarter", round6(pt.quarter)}, {"value", round6(pt.value)}, {"step", pt.step}};
            if (pt.curve != 0.0f) pj["curve"] = round6(pt.curve);
            pts.push_back(pj);
        }
        lanes.push_back({{"target", l.target}, {"points", pts}});
    }
    json mix = json::array();
    for (float m : info.slotMix) mix.push_back(round6(m));
    return {{"strip", info.id},     {"output", info.output},     {"sends", sends},
            {"automationEnabled", info.automationOn}, {"automationMode", automationModeName(info.automationMode)},
            {"overridden", info.overridden}, {"recording", info.recording}, {"automation", lanes},
            {"latency", std::max(0, info.latency)}, {"slotBypass", info.slotBypass}, {"slotMix", mix},
            {"slotSidechain", info.slotSidechain}, {"slotTakesSidechain", info.slotTakesSidechain}};
}

json SessionApi::parameterJson(const ParameterValueInfo& v) {
    json j = {{"slot", v.slot},          {"id", v.info.id},  {"name", v.info.name}, {"min", round6(v.info.min)},
              {"max", round6(v.info.max)}, {"default", round6(v.info.defaultValue)}, {"value", round6(v.value)}};
    if (!v.info.choices.empty()) j["choices"] = v.info.choices;
    if (!v.info.unit.empty()) j["unit"] = v.info.unit;
    if (v.info.skewed()) j["mid"] = round6(v.info.mid);
    return j;
}

json SessionApi::exportJson(const ExportStatus& s) {
    return {{"running", s.running}, {"finished", s.finished}, {"progress", round6(std::clamp(s.progress, 0.0, 1.0))},
            {"error", s.error},     {"files", s.files},       {"seconds", round6(std::max(0.0, s.seconds))},
            {"gainDb", round6(s.gainDb)}, {"lufs", s.measured ? json(round6(s.lufs)) : json(nullptr)},
            {"peakDb", s.measured ? json(round6(s.peakDb)) : json(nullptr)}};
}

void SessionApi::onSessionEvent(const SessionEvent& e) {
    using K = SessionEvent::Kind;
    switch (e.kind) {
        case K::Transport: transportChanged_ = true; break;
        case K::Clocks: clocksChanged_ = true; break;
        case K::Tracks: tracksChanged_ = true; break;
        case K::Track: addUnique(changedTracks_, e.trackId); break;
        case K::Clips: addUnique(changedClips_, e.trackId); break;
        case K::Slot: changedSlots_.emplace_back(e.trackId, e.slot); break;
        case K::Project:
            projectChanged_ = true;
            // Opening or creating a project replaces everything.
            tracksChanged_ = clocksChanged_ = transportChanged_ = true;
            break;
        case K::Recorded: addUnique(recorded_, e.trackId); break;
        case K::Mixer: addUnique(changedStrips_, e.trackId); break;
        case K::Export: exportChanged_ = true; break;
        case K::Show: break;  // publish() compares the whole show state
        case K::Error: {
            json err = {{"message", e.message}};
            if (!e.trackId.empty()) err["track"] = e.trackId;
            if (e.slot >= 0) err["slot"] = e.slot;
            errors_.push_back(err);
            break;
        }
    }
}

void SessionApi::flushPorts(Server& server) {
    if (pendingFrames_.empty()) return;
    const auto ports = session_.ports();
    for (const PortFrame& f : pendingFrames_) {
        auto it = std::find_if(ports.begin(), ports.end(), [&](const PortInfo& p) { return p.id == f.port; });
        if (it == ports.end() || it->owner.rfind("conn:", 0) != 0) continue;
        const uint64_t conn = std::stoull(it->owner.substr(5));
        json values = json::array();
        for (const auto& v : f.values)
            values.push_back({{"track", v.track}, {"lane", v.lane}, {"address", v.address}, {"value", v.value}});
        json cues = json::array();
        for (const auto& c : f.cues) {
            json cj = {{"track", c.track}, {"lane", c.lane}, {"address", c.address}, {"name", c.name}, {"quarter", c.quarter}};
            if (!c.data.empty()) {
                json d = json::parse(c.data, nullptr, false);
                cj["data"] = d.is_discarded() ? json(c.data) : d;
            }
            cues.push_back(cj);
        }
        server.sendEvent(conn, "ports.frame",
                         {{"port", f.port}, {"atMs", f.atMs}, {"sendAtMs", f.sendAtMs}, {"playing", f.playing},
                          {"values", values}, {"cues", cues}});
    }
    pendingFrames_.clear();
}

void SessionApi::connectionClosed(uint64_t connection) { session_.removeOwned("conn:" + std::to_string(connection)); }

json SessionApi::preloadJson() const {
    const auto info = session_.preloadInfo();
    if (info.path.empty()) return nullptr;
    return {{"path", info.path},           {"ready", info.ready},           {"slots", info.slots},
            {"slotsReady", info.slotsReady}, {"audioFiles", info.audioFiles}, {"errors", info.errors}};
}

json SessionApi::showJson() const { return {{"safe", session_.showSafe()}, {"preload", preloadJson()}}; }

void SessionApi::expectPlaying(bool playing) {
    expectedPlaying_ = playing ? 1 : 0;
    expectedSince_ = std::chrono::steady_clock::now();
}

void SessionApi::publish(Server& server) {
    const SessionState s = session_.state();

    // Controls that follow an OSC address tell the controller where they stand when something else moved
    // them (the mouse, automation, undo, another controller), so its faders show the truth.
    if (const auto positions = session_.oscControlPositions(); !positions.empty() || !oscSent_.empty()) {
        std::map<std::string, float> now;
        for (const auto& [address, pos] : positions) {
            now[address] = pos;
            const auto was = oscSent_.find(address);
            if (was == oscSent_.end() || std::fabs(was->second - pos) > 5e-4f) server.sendOscToControllers(address, pos);
        }
        oscSent_ = std::move(now);
    }

    // After play or stop the engine takes a block to start or stop: hold the
    // event until it has (or half a second passes), so its first
    // transport.changed already shows the new state.
    bool holdTransport = false;
    if (expectedPlaying_ >= 0) {
        const bool arrived = s.transport.playing == (expectedPlaying_ == 1);
        holdTransport = !arrived && std::chrono::steady_clock::now() - expectedSince_ < std::chrono::milliseconds(500);
        if (!holdTransport) expectedPlaying_ = -1;
    }
    if (json pend = pendingJson(); pend != lastPending_) {
        lastPending_ = pend;
        transportChanged_ = true;
    }
    if (!holdTransport && (transportChanged_ || s.transport.playing != lastPlaying_)) {
        transportChanged_ = false;
        lastPlaying_ = s.transport.playing;
        server.publish("transport.changed", transportJson(s));
    }
    if (projectChanged_) {
        projectChanged_ = false;
        server.publish("project.changed", projectJson(s, false));
    }
    if (session_.markersGeneration() != markersSent_) {
        markersSent_ = session_.markersGeneration();
        server.publish("markers.changed", {{"markers", markersJson()}});
    }
    if (session_.cuesGeneration() != cuesSent_ || (!session_.cues().empty() && session_.markersGeneration() != cueMarkersSent_)) {
        const bool first = cuesSent_ == ~0ull;
        cuesSent_ = session_.cuesGeneration();
        cueMarkersSent_ = session_.markersGeneration();
        if (!first) server.publish("cues.changed", {{"cues", cuesJson()}, {"state", cueStateJson()}});
    }
    if (!session_.cues().empty() || !lastCueState_.is_null()) {
        json st = cueStateJson();
        st.erase("positionSeconds");  // moves all the time; clocks.tick carries it
        if (st["waitLeft"].is_number()) st["waitLeft"] = std::ceil(st["waitLeft"].get<double>() * 10.0) / 10.0;
        if (st != lastCueState_) {
            const bool first = lastCueState_.is_null();
            lastCueState_ = st;
            if (!first || !st["current"].is_null()) server.publish("cues.state", cueStateJson());
        }
    }
    // Late callbacks or device dropouts: at most one event a second.
    {
        const PerformanceInfo p = session_.performance();
        const int64_t dropouts = std::max<int64_t>(0, p.dropouts);
        const auto now = std::chrono::steady_clock::now();
        if ((p.lateBlocks > lastLate_ || dropouts > lastDropouts_) && now - lastDropoutEvent_ >= std::chrono::seconds(1)) {
            lastLate_ = p.lateBlocks;
            lastDropouts_ = dropouts;
            lastDropoutEvent_ = now;
            server.publish("performance.dropout", performanceJson());
        } else if (p.lateBlocks < lastLate_ || dropouts < lastDropouts_) {  // reset from elsewhere
            lastLate_ = p.lateBlocks;
            lastDropouts_ = dropouts;
        }
    }
    if (json show = showJson(); show != lastShow_) {
        lastShow_ = show;
        server.publish("show.changed", show);
    }

    // Clock changes: from the API, the app, and links taking effect (which
    // the Session does not announce, so compare with what was last sent).
    std::map<std::string, json> now;
    for (const auto& c : s.clocks) {
        json j = clockJson(c);
        addClockMaps(j, c);
        json cmp = j;
        cmp.erase("quarter");
        cmp.erase("bar");
        cmp.erase("beat");
        auto it = lastClocks_.find(c.id);
        if (it == lastClocks_.end() || it->second != cmp) server.publish("clocks.changed", j);
        now[c.id] = cmp;
    }
    lastClocks_ = std::move(now);
    clocksChanged_ = false;

    if (tracksChanged_) {
        tracksChanged_ = false;
        json list = json::array();
        for (const auto& t : s.tracks) list.push_back(trackSummaryJson(t));
        server.publish("tracks.changed", {{"tracks", list}});
    }
    auto findTrack = [&](const std::string& id) -> const TrackInfo* {
        for (const auto& t : s.tracks)
            if (t.id == id) return &t;
        return nullptr;
    };
    for (const auto& id : changedTracks_) {
        if (const TrackInfo* t = findTrack(id)) {
            json j = trackJson(*t);
            for (const auto& c : t->clips) j["clips"].push_back(clipJson(c, s.sampleRate, clockBpm(s, t->clock)));
            server.publish("track.changed", j);
        }
    }
    changedTracks_.clear();
    for (const auto& id : changedClips_) {
        if (const TrackInfo* t = findTrack(id)) {
            json clips = json::array();
            for (const auto& c : t->clips) clips.push_back(clipJson(c, s.sampleRate, clockBpm(s, t->clock)));
            server.publish("clips.changed", {{"track", id}, {"clips", clips}});
        }
    }
    changedClips_.clear();
    for (const auto& [id, slot] : changedSlots_) {
        const TrackInfo* t = findTrack(id);
        if (!t || slot < 0 || slot >= static_cast<int>(t->slots.size())) continue;
        json j = slotJson(t->slots[static_cast<size_t>(slot)]);
        j["track"] = id;
        server.publish("slot.changed", j);
    }
    changedSlots_.clear();
    if (!recorded_.empty()) {
        server.publish("recording.finished", {{"tracks", recorded_}});
        recorded_.clear();
    }
    for (const auto& id : changedStrips_) {
        if (id.empty()) {  // the mix outputs (or something with no one strip)
            server.publish("mixer.changed", {{"strip", "mix"}});
            continue;
        }
        json j = {{"strip", id}};
        try {
            j["routing"] = stripJson(id);
            if (isGroup(id)) {
                j["group"] = groupJson(id);
                if (j["group"]["kind"] == "sum") j["bus"] = busJson(id);
            }
        } catch (const ApiError&) {
            j = {{"strip", id}, {"removed", true}};
        }
        server.publish("mixer.changed", j);
    }
    changedStrips_.clear();
    // A listen for levels started or ended (it may do both between two looks).
    if (const auto heard = session_.listenStatus(); heard.serial != listenSerial_) {
        listenSerial_ = heard.serial;
        json tracks = json::array();
        for (const auto& t : heard.tracks)
            tracks.push_back({{"id", t.id}, {"role", t.role}, {"loudness", std::round(t.loudness * 100.0) / 100.0},
                              {"gain", std::round(double(t.gain) * 1000.0) / 1000.0}, {"changed", t.changed}});
        server.publish("tracks.listening", json{{"running", heard.running}, {"finished", heard.finished}, {"progress", heard.progress},
                                                 {"error", heard.error}, {"tracks", tracks},
                                                 {"trim", heard.trim}, {"peak", heard.peak}});
    }
    if (exportChanged_) {
        exportChanged_ = false;
        server.publish("export.progress", exportJson(session_.exportStatus()));
    }
    publishDrumLights(server);
    for (const auto& e : errors_) server.publish("session.error", e);
    errors_.clear();

    if (s.transport.playing || !sentStopTick_) {
        sentStopTick_ = !s.transport.playing;
        if (server.hasSubscribers("clocks.tick")) {
            json clocks = json::array();
            for (const auto& c : s.clocks) {
                const auto [bar, beat] = barAndBeat(c.quarter, c.numerator, c.denominator);
                clocks.push_back({{"id", c.id}, {"bpm", round6(c.bpm)}, {"quarter", std::max(0.0, c.quarter)},
                                  {"bar", bar}, {"beat", beat}});
            }
            server.publish("clocks.tick",
                           {{"positionSamples", std::max<int64_t>(0, s.transport.positionSamples)}, {"clocks", clocks}});
        }
    }
}

}  // namespace signalbox::api
