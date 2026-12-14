// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The mixer.* methods for strip controls, groups, MIDI learn and meters.
#include <cmath>

#include "signalbox/Modulator.h"
#include "signalbox/api/Api.h"
#include "signalbox/api/SessionApi.h"

namespace signalbox::api {

namespace {

json specJson(const ControlSpec& c) {
    json j = {{"id", c.id},     {"label", c.label}, {"kind", c.kind},           {"unit", c.unit},
              {"min", c.min},   {"max", c.max},     {"default", c.defaultValue}, {"target", c.target},
              {"main", c.main}};
    if (c.skewed()) j["mid"] = c.mid;
    if (c.plain) j["plain"] = true;
    return j;
}

ControlSpec specFrom(const json& j) {
    ControlSpec c;
    c.id = j.value("id", "");
    c.label = j.value("label", "");
    c.kind = j.value("kind", "knob");
    c.unit = j.value("unit", "");
    c.min = j.value("min", 0.0f);
    c.max = j.value("max", 1.0f);
    c.defaultValue = j.value("default", c.min);
    c.mid = j.value("mid", kNoMid);
    c.plain = j.value("plain", false);
    c.target = j.value("target", "");
    c.main = j.value("main", false);
    return c;
}

float db(float linear) { return linear <= 1e-7f ? -144.0f : 20.0f * std::log10(linear); }

json loudnessJson(const LoudnessInfo& l) {
    auto r = [](float v) { return std::round(static_cast<double>(v) * 100.0) / 100.0; };
    return {{"momentary", r(l.momentary)},     {"shortTerm", r(l.shortTerm)},       {"integrated", r(l.integrated)},
            {"maxMomentary", r(l.maxMomentary)}, {"maxShortTerm", r(l.maxShortTerm)}, {"range", r(l.range)},
            {"maxPeak", r(l.maxPeak)},         {"truePeak", r(l.truePeak)},         {"maxTruePeak", r(l.maxTruePeak)},
            {"correlation", r(l.correlation)}, {"width", r(l.width)},               {"balance", r(l.balance)}};
}

}  // namespace

bool SessionApi::isGroup(const std::string& id) const {
    GroupInfo g;
    return session_.group(id, g);
}

namespace {
double roundTo6(double v) { return std::round(v * 1e6) / 1e6; }
}  // namespace

json SessionApi::groupToJson(const GroupInfo& g) {
    return {{"id", g.id},
            {"name", g.name},
            {"kind", g.kind},
            {"link", g.link},
            {"members", g.members},
            {"output", g.output},
            {"port", g.port},
            {"gain", roundTo6(g.gain)},
            {"pan", roundTo6(g.pan)},
            {"muted", g.muted},
            {"intensity", roundTo6(g.intensity)},
            {"colour", g.colour},
            {"holdsAudio", g.holdsAudio},
            {"holdsSignal", g.holdsSignal},
            {"clock", g.clock}};
}

json SessionApi::groupJson(const std::string& id) const {
    GroupInfo g;
    if (!session_.group(id, g)) throw ApiError(errc::NotFound, "No group " + id, json{{"group", id}});
    return groupToJson(g);
}

json SessionApi::controlsJson(const std::string& strip) const {
    const auto list = session_.controls(strip);
    if (list.empty()) throw ApiError(errc::NotFound, "No strip " + strip, json{{"strip", strip}});
    json out = json::array();
    for (const auto& c : list) {
        json j = specJson(c.spec);
        j["value"] = c.value;
        j["automated"] = c.automated;
        j["source"] = c.source;
        j["learned"] = c.learned;
        out.push_back(j);
    }
    return {{"strip", strip}, {"controls", out}};
}

namespace {
double r6(double v) { return std::round(v * 1e6) / 1e6; }

json modulatorsOut(const Session& session, const std::string& strip, const std::string& newId = {}) {
    StripInfo info;
    if (!session.stripInfo(strip, info)) throw ApiError(errc::NotFound, "No track or group with id '" + strip + "'", json{{"strip", strip}});
    json list = json::array();
    for (const auto& m : info.modulators) {
        json j = {{"id", m.id}, {"type", m.type}, {"now", r6(m.now)}};
        if (!m.name.empty()) j["name"] = m.name;
        if (m.type == "steps") j["steps"] = m.steps;
        json settings = json::object();
        for (const auto& [k, v] : m.settings) settings[k] = r6(v);
        j["settings"] = settings;
        if (!m.source.empty()) j["source"] = m.source;
        json routes = json::array();
        for (const auto& r : m.routes) routes.push_back({{"target", r.target}, {"amount", r6(r.amount)}});
        j["routes"] = routes;
        list.push_back(j);
    }
    json out = {{"strip", info.id}, {"modulators", list}};
    if (!newId.empty()) out["id"] = newId;
    return out;
}

ModulatorInfo modulatorFrom(const json& j) {
    ModulatorInfo m;
    m.id = j.value("id", std::string());
    m.type = j.value("type", std::string());
    m.name = j.value("name", std::string());
    m.source = j.value("source", std::string());
    m.steps = j.value("steps", 8);
    if (j.contains("settings"))
        for (const auto& [k, v] : j["settings"].items()) m.settings[k] = v.get<float>();
    if (j.contains("routes"))
        for (const auto& r : j["routes"]) m.routes.push_back({r.value("target", std::string()), r.value("amount", 0.5f)});
    return m;
}
}  // namespace

void SessionApi::bindControls() {
    // ---- modulation
    api_.on("mixer.modulatorTypes", [](const json&, CallContext&) {
        json types = json::array();
        for (const auto& name : modTypeNames()) {
            ModType t = ModType::Lfo;
            modTypeFrom(name, t);
            json settings = json::array();
            for (const auto& p : modSettings(t, t == ModType::Steps ? 8 : 0)) {
                json sj = {{"id", p.id}, {"name", p.name}, {"min", r6(p.min)}, {"max", r6(p.max)}, {"default", r6(p.defaultValue)}};
                if (!p.choices.empty()) sj["choices"] = p.choices;
                if (!p.unit.empty()) sj["unit"] = p.unit;
                if (p.skewed()) sj["mid"] = r6(p.mid);
                settings.push_back(sj);
            }
            types.push_back({{"type", name}, {"name", modTypeTitle(t)}, {"settings", settings}});
        }
        return json{{"types", types}};
    });
    api_.on("mixer.modulators", [this](const json& p, CallContext&) { return modulatorsOut(session_, p["strip"].get<std::string>()); });
    api_.on("mixer.setModulators", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        modulatorsOut(session_, strip);  // NotFound
        std::vector<ModulatorInfo> mods;
        for (const auto& mj : p["modulators"]) mods.push_back(modulatorFrom(mj));
        std::string error;
        if (!session_.setModulators(strip, std::move(mods), error)) throw ApiError(errc::InvalidValue, error);
        return modulatorsOut(session_, strip);
    });
    api_.on("mixer.addModulator", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        modulatorsOut(session_, strip);
        auto mods = session_.modulators(strip);
        ModulatorInfo m;
        m.type = p["type"].get<std::string>();
        m.name = p.value("name", std::string());
        m.source = p.value("source", std::string());
        mods.push_back(m);
        std::string error;
        if (!session_.setModulators(strip, std::move(mods), error)) throw ApiError(errc::InvalidValue, error);
        return modulatorsOut(session_, strip, session_.modulators(strip).back().id);
    });
    api_.on("mixer.removeModulator", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        modulatorsOut(session_, strip);
        std::string error;
        if (!session_.removeModulator(strip, p["id"].get<std::string>(), error)) throw ApiError(errc::InvalidValue, error);
        return modulatorsOut(session_, strip);
    });
    api_.on("mixer.setModulatorSetting", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        modulatorsOut(session_, strip);
        std::string error;
        if (!session_.setModulatorSetting(strip, p["id"].get<std::string>(), p["setting"].get<std::string>(), p["value"].get<float>(), error))
            throw ApiError(errc::InvalidValue, error);
        return modulatorsOut(session_, strip);
    });
    api_.on("mixer.routeModulator", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        modulatorsOut(session_, strip);
        std::string error;
        if (!session_.routeModulator(strip, p["id"].get<std::string>(), p["target"].get<std::string>(), p["amount"].get<float>(), error))
            throw ApiError(errc::InvalidValue, error);
        return modulatorsOut(session_, strip);
    });
    api_.on("mixer.controls", [this](const json& p, CallContext&) { return controlsJson(p["strip"].get<std::string>()); });
    // ---- the device chain
    api_.on("mixer.setSlotBypass", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);  // NotFound
        std::string error;
        if (!session_.setSlotBypass(strip, p["slot"].get<int>(), p["bypass"].get<bool>(), error))
            throw ApiError(errc::InvalidValue, error);
        return stripJson(strip);
    });
    api_.on("mixer.setSlotSidechain", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);
        std::string error;
        if (!session_.setSlotSidechain(strip, p["slot"].get<int>(), p["source"].get<std::string>(), error))
            throw ApiError(errc::InvalidValue, error);
        return stripJson(strip);
    });
    api_.on("mixer.setSlotMix", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);
        std::string error;
        if (!session_.setSlotMix(strip, p["slot"].get<int>(), p["mix"].get<float>(), error))
            throw ApiError(errc::InvalidValue, error);
        return stripJson(strip);
    });
    api_.on("mixer.moveSlot", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);
        std::string error;
        if (!session_.moveSlot(strip, p["from"].get<int>(), p["to"].get<int>(), error))
            throw ApiError(errc::InvalidValue, error);
        return stripJson(strip);
    });

    api_.on("mixer.removeSlot", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        stripJson(strip);
        std::string error;
        if (!session_.removeSlot(strip, p["slot"].get<int>(), error)) throw ApiError(errc::InvalidValue, error);
        return stripJson(strip);
    });

    api_.on("mixer.setControl", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        controlsJson(strip);  // NotFound
        std::string error;
        if (!session_.setControl(strip, p["control"].get<std::string>(), p["value"].get<float>(), error))
            throw ApiError(error.find("has no control") != std::string::npos ? errc::NotFound : errc::InvalidValue, error);
        return controlsJson(strip);
    });
    api_.on("mixer.pinControl", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        controlsJson(strip);
        std::string error;
        if (!session_.pinControl(strip, specFrom(p["control"]), error)) throw ApiError(errc::InvalidValue, error);
        return controlsJson(strip);
    });
    api_.on("mixer.unpinControl", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        controlsJson(strip);
        if (!session_.unpinControl(strip, p["control"].get<std::string>()))
            throw ApiError(errc::NotFound, "No pinned control " + p["control"].get<std::string>() + " on " + strip);
        return controlsJson(strip);
    });
    api_.on("mixer.declareControls", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        track(session_.state(), p["strip"]);  // NotFound
        std::vector<ControlSpec> list;
        for (const auto& c : p["controls"]) list.push_back(specFrom(c));
        std::string error;
        if (!session_.declareControls(strip, std::move(list), error)) throw ApiError(errc::InvalidValue, error);
        return controlsJson(strip);
    });
    api_.on("mixer.groups", [this](const json&, CallContext&) {
        json list = json::array();
        for (const auto& g : session_.groups()) list.push_back(groupJson(g.id));
        return json{{"groups", list}};
    });
    api_.on("mixer.addGroup", [this](const json& p, CallContext&) {
        std::vector<std::string> members;
        for (const auto& m : p.value("members", json::array())) members.push_back(m.get<std::string>());
        std::string error;
        const std::string id = session_.addGroup(p.value("name", std::string()), p.value("kind", std::string("sum")),
                                                 members, error);
        if (id.empty()) throw ApiError(errc::InvalidValue, error);
        return groupJson(id);
    });
    api_.on("mixer.updateGroup", [this](const json& p, CallContext&) {
        const std::string id = groupJson(p["group"].get<std::string>())["id"].get<std::string>();  // NotFound
        GroupInfo g;
        session_.group(id, g);
        if (p.contains("name")) g.name = p["name"].get<std::string>();
        if (p.contains("kind")) g.kind = p["kind"].get<std::string>();
        if (p.contains("link")) g.link = p["link"].get<bool>();
        if (p.contains("output")) g.output = p["output"].get<std::string>();
        if (p.contains("port")) g.port = p["port"].get<std::string>();
        if (p.contains("pan")) g.pan = p["pan"].get<float>();
        if (p.contains("intensity")) g.intensity = p["intensity"].get<float>();
        if (p.contains("members")) {
            g.members.clear();
            for (const auto& m : p["members"]) g.members.push_back(m.get<std::string>());
        }
        if (p.contains("gain")) g.gain = p["gain"].get<float>();
        if (p.contains("muted")) g.muted = p["muted"].get<bool>();
        if (p.contains("colour")) g.colour = p["colour"].get<int>();
        std::string error;
        if (!session_.updateGroup(g, error)) throw ApiError(errc::InvalidValue, error);
        return groupJson(id);
    });
    api_.on("mixer.duplicateGroup", [this](const json& p, CallContext&) {
        const std::string id = groupJson(p["group"].get<std::string>())["id"].get<std::string>();  // NotFound
        std::string error;
        const std::string made = session_.duplicateGroup(id, p.value("clips", true), error);
        if (made.empty()) throw ApiError(errc::Limit, "The group could not be duplicated: " + error);
        return groupJson(made);
    });
    api_.on("mixer.removeGroup", [this](const json& p, CallContext&) {
        const std::string id = groupJson(p["group"].get<std::string>())["id"].get<std::string>();
        session_.removeGroup(id);
        return json{{"removed", true}};
    });
    api_.on("mixer.learn", [this](const json& p, CallContext&) {
        const std::string strip = p.value("strip", std::string());
        if (strip.empty()) {
            session_.learnControl({}, {});
            return json{{"learning", false}};
        }
        const auto c = controlsJson(strip);
        const std::string control = p.value("control", std::string());
        bool found = false;
        for (const auto& x : c["controls"]) found = found || x["id"] == control;
        if (!found) throw ApiError(errc::NotFound, "Strip " + strip + " has no control " + control);
        session_.learnControl(strip, control);
        return json{{"learning", true}, {"strip", strip}, {"control", control}};
    });
    api_.on("mixer.oscControl", [this](const json& p, CallContext&) {
        const std::string address = p["address"].get<std::string>();
        const bool learning = !session_.learning().first.empty();
        const float value = p.value("value", 1.0f);
        const bool took = session_.handleOscControl(address, value);
        // The controller already shows this value: only a different outcome is sent back.
        if (took && !learning) oscSent_[address] = std::clamp(value, 0.0f, 1.0f);
        return json{{"address", address}, {"learned", learning && took}, {"moved", !learning && took}};
    });
    api_.on("mixer.unlearn", [this](const json& p, CallContext&) {
        const std::string strip = p["strip"].get<std::string>();
        if (!session_.unlearnControl(strip, p["control"].get<std::string>()))
            throw ApiError(errc::NotFound, "That control has no MIDI control learned");
        return controlsJson(strip);
    });
    api_.on("mixer.meters", [this](const json&, CallContext&) {
        json strips = json::array();
        for (const auto& m : session_.meters()) {
            json strip{{"strip", m.id},
                       {"peak", {db(m.peak[0]), db(m.peak[1])}},
                       {"rms", {db(m.rms[0]), db(m.rms[1])}},
                       {"clipped", m.clipped}};
            LoudnessInfo l;
            if (session_.loudness(m.id, l)) strip["loudness"] = loudnessJson(l);
            strips.push_back(std::move(strip));
        }
        return json{{"strips", strips}, {"loudness", loudnessJson(session_.loudness())}};
    });
    api_.on("mixer.resetMeters", [this](const json& p, CallContext&) {
        if (p.contains("strip")) {
            const std::string strip = p["strip"].get<std::string>();
            if (!session_.resetLoudness(strip))
                throw ApiError(errc::NotFound, "No loudness meter: " + strip + " is not the mix or a sum group");
        } else {
            session_.resetMeters();
        }
        return json{{"reset", true}};
    });
    api_.on("mixer.loudness", [this](const json& p, CallContext&) {
        const std::string strip = p.value("strip", std::string("mix"));
        LoudnessInfo l;
        if (!session_.loudness(strip, l))
            throw ApiError(errc::NotFound, "No loudness meter: " + strip + " is not the mix or a sum group");
        return json{{"strip", strip.empty() ? std::string("mix") : strip}, {"loudness", loudnessJson(l)}};
    });
    api_.on("mixer.spectrum", [this](const json& p, CallContext&) {
        const std::string strip = p.value("strip", std::string("mix"));
        Session::SpectrumInfo sp;
        if (!session_.spectrum(strip, p.value("bands", 64), sp))
            throw ApiError(errc::NotFound, "No spectrum: " + strip + " is not the mix, a track or a sum group");
        json freqs = json::array(), levels = json::array();
        for (float f : sp.frequencies) freqs.push_back(std::round(static_cast<double>(f) * 10.0) / 10.0);
        for (float l : sp.levels) levels.push_back(std::round(static_cast<double>(l) * 10.0) / 10.0);
        return json{{"strip", strip.empty() ? std::string("mix") : strip}, {"sampleRate", sp.sampleRate}, {"frequencies", freqs}, {"levels", levels}};
    });
    api_.on("performance.get", [this](const json&, CallContext&) { return performanceJson(); });
    api_.on("performance.reset", [this](const json&, CallContext&) {
        session_.resetPerformance();
        lastLate_ = 0;
        lastDropouts_ = 0;
        return performanceJson();
    });
}

json SessionApi::performanceJson() const {
    PerformanceInfo p = session_.performance();
    std::stable_sort(p.tracks.begin(), p.tracks.end(),
                     [](const auto& a, const auto& b) { return a.load > b.load; });
    auto r = [](double v) { return std::round(std::max(0.0, v) * 1e4) / 1e4; };
    json tracks = json::array();
    for (const auto& t : p.tracks) tracks.push_back({{"track", t.id}, {"load", r(t.load)}, {"peakLoad", r(t.peakLoad)}});
    return {{"sampleRate", p.sampleRate}, {"blockSize", p.blockSize}, {"load", r(p.load)},
            {"peakLoad", r(p.peakLoad)},  {"blocks", p.blocks},       {"lateBlocks", p.lateBlocks},
            {"dropouts", p.dropouts},     {"tracks", tracks}};
}

}  // namespace signalbox::api
