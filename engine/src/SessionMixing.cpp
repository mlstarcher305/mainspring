// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Session: buses, sends, automation and parameters. The model here is what
// the project saves; push() hands it to the engine's mixer.
#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>

#include "SessionInternal.h"

namespace signalbox {

using nlohmann::json;

namespace {

std::string paramKey(int slot, const std::string& id) { return std::to_string(slot) + ":" + id; }

struct ParsedTarget {
    AutomationTarget target = AutomationTarget::Gain;
    int index = 0;
    std::string paramId;
    bool ok = false;
    // Set from the message thread (SessionAutomation.cpp) rather than with
    // the audio: intensity, mix:SLOT, bypass:SLOT, port:..., value:...
    bool message = false;
};

bool slotNumber(const std::string& digits, int numSlots, int& out) {
    if (digits.empty() || !std::all_of(digits.begin(), digits.end(), ::isdigit) || digits.size() > 4) return false;
    out = std::atoi(digits.c_str());
    return out >= 0 && out < numSlots;
}

ParsedTarget parseTarget(const std::string& t, int numSlots) {
    ParsedTarget p;
    int s = 0;
    if (t == "gain") p = {AutomationTarget::Gain, 0, {}, true};
    else if (t == "pan") p = {AutomationTarget::Pan, 0, {}, true};
    else if (t == "mute") p = {AutomationTarget::Mute, 0, {}, true};
    else if (t.rfind("send:", 0) == 0 && t.size() == 6 && t[5] >= '0' && t[5] < '0' + kMaxSends)
        p = {AutomationTarget::Send, t[5] - '0', {}, true};
    else if (t.rfind("param:", 0) == 0) {
        const auto colon = t.find(':', 6);
        if (colon != std::string::npos && colon > 6 && colon + 1 < t.size() && slotNumber(t.substr(6, colon - 6), numSlots, s))
            p = {AutomationTarget::Param, s, t.substr(colon + 1), true};
    } else if (t == "intensity") {
        p.ok = p.message = true;
    } else if (t.rfind("midifx:", 0) == 0) {
        // A MIDI effect's parameter; the caller checks that the effect has it.
        const auto colon = t.find(':', 7);
        p.ok = p.message = colon != std::string::npos && colon > 7 && colon + 1 < t.size();
    } else if (t.rfind("mod:", 0) == 0) {
        // A setting of one of the strip's modulators; the caller checks that it has it.
        const auto colon = t.find(':', 4);
        p.ok = p.message = colon != std::string::npos && colon > 4 && colon + 1 < t.size();
    } else if (t.rfind("mix:", 0) == 0 && slotNumber(t.substr(4), numSlots, s)) {
        p.ok = p.message = true;
        p.index = s;
    } else if (t.rfind("bypass:", 0) == 0 && slotNumber(t.substr(7), numSlots, s)) {
        p.ok = p.message = true;
        p.index = s;
    } else if ((t.rfind("port:", 0) == 0 && t.size() > 5) || (t.rfind("value:", 0) == 0 && t.size() > 6)) {
        p.ok = p.message = true;
    }
    return p;
}

json specJson(const SlotSpec& s) {
    json j = {{"kind", s.kind}};
    if (!s.name.empty()) j["name"] = s.name;
    if (!s.path.empty()) j["path"] = s.path;
    if (!s.code.empty()) j["code"] = s.code;
    if (!s.pluginId.empty()) j["pluginId"] = s.pluginId;
    if (!s.state.empty()) j["state"] = s.state;
    return j;
}

SlotSpec specFrom(const json& j) {
    SlotSpec s;
    if (!j.is_object()) return s;
    s.kind = j.value("kind", "");
    s.name = j.value("name", "");
    s.path = j.value("path", "");
    s.code = j.value("code", "");
    s.pluginId = j.value("pluginId", "");
    s.state = j.value("state", "");
    return s;
}

bool sameSpec(const SlotSpec& a, const SlotSpec& b) {
    return a.kind == b.kind && a.name == b.name && a.path == b.path && a.code == b.code && a.pluginId == b.pluginId;
}

json stripJson(const StripModel& m, bool track) {
    json j = json::object();
    if (track) {
        j["output"] = m.output;
        json sends = json::array();
        for (const auto& s : m.sends) sends.push_back({{"bus", s.bus}, {"level", s.level}, {"preFader", s.preFader}});
        j["sends"] = sends;
    }
    j["automationOn"] = m.automationOn();
    if (m.mode != AutomationMode::Read) j["automationMode"] = automationModeName(m.mode);
    json lanes = json::array();
    for (const auto& l : m.lanes) {
        json pts = json::array();
        for (const auto& p : l.points) {
            json pj = {{"quarter", p.quarter}, {"value", p.value}};
            if (p.step) pj["step"] = true;
            if (p.curve != 0.0f) pj["curve"] = p.curve;
            pts.push_back(pj);
        }
        lanes.push_back({{"target", l.target}, {"points", pts}});
    }
    j["automation"] = lanes;
    if (!m.overridden.empty()) j["automationOverridden"] = m.overridden;
    j["parameters"] = m.params;
    if (std::any_of(m.bypass.begin(), m.bypass.end(), [](char b) { return b != 0; })) {
        json b = json::array();
        for (char v : m.bypass) b.push_back(v != 0);
        j["slotBypass"] = b;
    }
    if (std::any_of(m.wet.begin(), m.wet.end(), [](float w) { return w < 1.0f; })) j["slotMix"] = m.wet;
    if (std::any_of(m.key.begin(), m.key.end(), [](const std::string& k) { return !k.empty(); })) j["slotSidechain"] = m.key;
    if (!m.modulators.empty()) j["modulators"] = modulatorsJson(m.modulators);
    return j;
}

void stripFrom(StripModel& m, const json& j, bool track) {
    if (!j.is_object()) return;
    if (track) {
        m.output = j.value("output", "master");
        m.sends = {};
        if (j.contains("sends") && j["sends"].is_array())
            for (size_t i = 0; i < j["sends"].size() && i < m.sends.size(); ++i) {
                const auto& s = j["sends"][i];
                m.sends[i] = {s.value("bus", ""), s.value("level", 0.0f), s.value("preFader", false)};
            }
    }
    m.mode = j.value("automationOn", true) ? AutomationMode::Read : AutomationMode::Off;
    if (j.contains("automationMode") && j["automationMode"].is_string()) {
        AutomationMode mode;
        if (automationModeFrom(j["automationMode"].get<std::string>(), mode)) m.mode = mode;
    }
    m.overridden.clear();
    if (j.contains("automationOverridden") && j["automationOverridden"].is_array())
        for (const auto& t : j["automationOverridden"])
            if (t.is_string()) m.overridden.insert(t.get<std::string>());
    m.lanes.clear();
    if (j.contains("automation") && j["automation"].is_array())
        for (const auto& l : j["automation"]) {
            AutomationLaneInfo lane;
            lane.target = l.value("target", "");
            if (l.contains("points") && l["points"].is_array())
                for (const auto& p : l["points"])
                    lane.points.push_back({p.value("quarter", 0.0), p.value("value", 0.0f), p.value("step", false),
                                           std::clamp(p.value("curve", 0.0f), -1.0f, 1.0f)});
            std::sort(lane.points.begin(), lane.points.end(),
                      [](const auto& a, const auto& b) { return a.quarter < b.quarter; });
            if (!lane.target.empty()) m.lanes.push_back(std::move(lane));
        }
    m.modulators.clear();
    m.nextModId = 1;
    if (j.contains("modulators")) {
        std::string ignored;
        modulatorsFrom(j["modulators"], m.modulators, m.nextModId, ignored);
    }
    m.bypass.clear();
    m.wet.clear();
    if (j.contains("slotBypass") && j["slotBypass"].is_array()) {
        m.fit(std::max(m.bypass.size(), std::min<size_t>(j["slotBypass"].size(), kMaxStripSlots)));
        for (size_t i = 0; i < j["slotBypass"].size() && i < m.bypass.size(); ++i)
            m.bypass[i] = j["slotBypass"][i].is_boolean() && j["slotBypass"][i].get<bool>();
    }
    if (j.contains("slotMix") && j["slotMix"].is_array()) {
        m.fit(std::max(m.wet.size(), std::min<size_t>(j["slotMix"].size(), kMaxStripSlots)));
        for (size_t i = 0; i < j["slotMix"].size() && i < m.wet.size(); ++i)
            if (j["slotMix"][i].is_number()) m.wet[i] = std::clamp(j["slotMix"][i].get<float>(), 0.0f, 1.0f);
    }
    m.key.clear();
    if (j.contains("slotSidechain") && j["slotSidechain"].is_array()) {
        m.fit(std::max(m.wet.size(), std::min<size_t>(j["slotSidechain"].size(), kMaxStripSlots)));
        for (size_t i = 0; i < j["slotSidechain"].size() && i < m.key.size(); ++i)
            if (j["slotSidechain"][i].is_string()) m.key[i] = j["slotSidechain"][i].get<std::string>();
    }
    m.params.clear();
    if (j.contains("parameters") && j["parameters"].is_object())
        for (const auto& [k, v] : j["parameters"].items())
            if (v.is_number()) m.params[k] = v.get<float>();
}

}  // namespace

// ------------------------------------------------------------------ the group tree

namespace {
// "out:1-2" -> 0, "out:3-4" -> 1, ...; -1 for anything else.
int outputPair(const std::string& o) {
    if (o.rfind("out:", 0) != 0) return -1;
    const std::string rest = o.substr(4);
    const auto dash = rest.find('-');
    const std::string first = rest.substr(0, dash);
    if (first.empty() || first.find_first_not_of("0123456789") != std::string::npos) return -1;
    const int n = std::atoi(first.c_str());
    if (n < 1 || n % 2 == 0 || (n - 1) / 2 >= kMaxOutputPairs) return -1;
    if (dash != std::string::npos && rest.substr(dash + 1) != std::to_string(n + 1)) return -1;
    return (n - 1) / 2;
}
std::string pairName(int pair) { return "out:" + std::to_string(pair * 2 + 1) + "-" + std::to_string(pair * 2 + 2); }
}  // namespace

BusModel* SessionMixer::group(const std::string& id) {
    return const_cast<BusModel*>(static_cast<const SessionMixer&>(*this).group(id));
}

const BusModel* SessionMixer::group(const std::string& id) const {
    const std::string want = id == "master" ? mainGroup() : id;
    for (const auto& b : buses)
        if (b.id == want) return &b;
    return nullptr;
}

std::string SessionMixer::mainGroup() const {
    for (const auto& b : buses)
        if (b.strip.output == mixTarget) return b.id;
    for (const auto& b : buses)
        if (outputPair(b.strip.output) >= 0) return b.id;
    return {};
}

std::string SessionMixer::resolvedOutput(const std::string& output) const {
    if (output.empty() || output == "master") {
        const std::string m = mainGroup();
        return m.empty() ? mixTarget : m;
    }
    return output;
}

std::string SessionMixer::outputOf(const std::string& strip) const {
    if (const BusModel* b = group(strip)) return b->strip.output;
    auto it = tracks.find(strip);
    return resolvedOutput(it == tracks.end() ? std::string() : it->second.output);
}

bool SessionMixer::inside(const std::string& child, const std::string& g) const {
    std::string at = outputOf(child);
    for (size_t hops = 0; hops <= buses.size(); ++hops) {
        if (at == g) return true;
        const BusModel* b = group(at);
        if (!b) return false;
        at = b->strip.output;
    }
    return false;
}

std::vector<std::string> SessionMixer::children(const Session& s, const std::string& g) const {
    const BusModel* b = group(g);
    std::vector<std::string> out;
    if (!b) return out;
    for (const auto& t : s.tracks_)
        if (outputOf(t.id) == b->id) out.push_back(t.id);
    for (const auto& c : buses)
        if (c.strip.output == b->id) out.push_back(c.id);
    return out;
}

// ------------------------------------------------------------------ resolving and pushing

SessionMixer::Ref SessionMixer::find(Session& s, const std::string& id) {
    Ref r;
    SessionMixer& mx = *s.mixer_;
    Mixer& engineMixer = s.engine_->mixer();
    if (BusModel* b = mx.group(id)) {
        r.bus = b;
        r.model = &b->strip;
        r.clockIndex = b->clock.empty() ? 0 : std::max(0, s.engineClock(b->clock));
        if (Bus* bus = b->key >= 0 ? engineMixer.bus(b->key) : nullptr) {  // vca groups have no audio
            r.mix = &bus->mix;
            for (int i = 0; i < bus->inserts().size(); ++i) r.slots.push_back(&bus->insert(i));
        }
        b->fitSlots(r.slots.empty() ? b->slots.size() : r.slots.size());
        r.model->fit(b->slots.size());
        return r;
    }
    const int idx = s.engineTrack(id);
    if (idx < 0) return r;
    Track& t = s.engine_->track(idx);
    r.model = &mx.tracks[id];
    r.mix = &t.mix;
    r.isTrack = true;
    r.slots.push_back(&t.instrument());
    for (int i = 0; i < t.inserts().size(); ++i) r.slots.push_back(&t.insert(i));
    r.model->fit(r.slots.size());
    r.clockIndex = t.clockIndex();
    return r;
}

void SessionMixer::push(Session& s, const std::string& id) {
    Ref r = find(s, id);
    if (!r.model || !r.mix) return;
    SessionMixer& mx = *s.mixer_;
    Mixer& engineMixer = s.engine_->mixer();
    auto keyOf = [&](const std::string& bus) {
        const BusModel* b = bus.empty() ? nullptr : mx.group(bus);
        return b ? b->key : -1;
    };
    StripModel& m = *r.model;
    SessionMixer::routeOne(s, id, *r.mix);
    if (r.isTrack) {
        for (int i = 0; i < kMaxSends; ++i) {
            const auto& send = m.sends[static_cast<size_t>(i)];
            const int key = keyOf(send.bus);
            r.mix->sends[static_cast<size_t>(i)].bus.store(key);
            r.mix->sends[static_cast<size_t>(i)].level.store(send.level);
            r.mix->sends[static_cast<size_t>(i)].preFader.store(send.preFader);
        }
    }
    if (r.bus) {
        Bus* bus = engineMixer.bus(r.bus->key);
        bus->gain.store(r.bus->gain);
        bus->pan.store(r.bus->pan);
        bus->muted.store(r.bus->muted);
        bus->clockIndex.store(r.clockIndex);
    }
    r.mix->automationOn.store(m.automationOn());
    const int numSlots = static_cast<int>(r.slots.size());
    // Slot mix and bypass lanes (played from the message thread) keep what they last set.
    const std::string canonId = r.bus ? r.bus->id : id;
    const auto autoNow = mx.autoNow.find(canonId);
    auto laneValue = [&](const std::string& t, float hand) {
        if (autoNow == mx.autoNow.end() || !m.automationOn() || m.overridden.count(t) ||
            mx.recordings.count(canonId + "\n" + t))
            return hand;
        auto v = autoNow->second.find(t);
        return v != autoNow->second.end() ? v->second : hand;
    };
    for (int i = 0; i < numSlots; ++i) {
        const std::string n = std::to_string(i);
        r.slots[static_cast<size_t>(i)]->setBypass(laneValue("bypass:" + n, m.bypass[static_cast<size_t>(i)] ? 1.0f : 0.0f) >= 0.5f);
        r.slots[static_cast<size_t>(i)]->setMix(laneValue("mix:" + n, m.wet[static_cast<size_t>(i)]));
        // Sidechain key: the source track's signal, if it is still there.
        const std::string& source = m.key[static_cast<size_t>(i)];
        if (const int input = Session::keyInput(source); input > 0) {
            r.slots[static_cast<size_t>(i)]->setKey(s.engine_->inputKeyTap(input));
            continue;
        }
        // A sum group: its signal after its effects (one block late for a track).
        if (const BusModel* g = source.empty() || source == canonId ? nullptr : mx.group(source)) {
            Bus* from = g->key >= 0 ? engineMixer.bus(g->key) : nullptr;
            r.slots[static_cast<size_t>(i)]->setKey(from ? from->keyTap() : nullptr);
            continue;
        }
        const int from = source.empty() || source == id ? -1 : s.engineTrack(source);
        r.slots[static_cast<size_t>(i)]->setKey(from >= 0 ? s.engine_->track(from).keyTap() : nullptr);
    }
    pushRenderOrder(s);
    auto paramIndex = [&](int slot, const std::string& pid) {
        const auto& infos = m.paramInfos[static_cast<size_t>(slot)];
        for (size_t i = 0; i < infos.size(); ++i)
            if (infos[i].id == pid) return static_cast<int>(i);
        return -1;
    };
    auto set = std::make_unique<AutomationSet>();
    for (const auto& lane : m.lanes) {
        const ParsedTarget t = parseTarget(lane.target, numSlots);
        if (!t.ok || t.message || lane.points.empty()) continue;
        // Overridden by hand, or being recorded: the control's own value plays.
        if (m.overridden.count(lane.target) || mx.recordings.count((r.bus ? r.bus->id : id) + "\n" + lane.target)) continue;
        AutomationLane l;
        l.target = t.target;
        l.index = t.index;
        if (t.target == AutomationTarget::Param) {
            l.param = paramIndex(t.index, t.paramId);
            if (l.param < 0) continue;  // not loaded (yet)
        }
        l.points = lane.points;
        set->lanes.push_back(std::move(l));
    }
    engineMixer.setAutomation(*r.mix, set->lanes.empty() ? nullptr : std::move(set));
    auto params = std::make_unique<ParameterSet>();
    for (const auto& [key, value] : m.params) {
        const auto colon = key.find(':');
        if (colon == std::string::npos) continue;
        const int slot = std::atoi(key.substr(0, colon).c_str());
        if (slot < 0 || slot >= numSlots) continue;
        const int p = paramIndex(slot, key.substr(colon + 1));
        if (p >= 0) params->values.push_back({slot, p, value});
    }
    engineMixer.setParameters(*r.mix, params->values.empty() ? nullptr : std::move(params));
    engineMixer.setModulation(*r.mix, modulation(s, r, canonId));
}

void SessionMixer::pushAll(Session& s) {
    for (const auto& b : s.mixer_->buses) push(s, b.id);
    for (const auto& t : s.tracks_) push(s, t.id);
    pushRouting(s);
}

void SessionMixer::unhookGroupKey(Session& s, const std::string& group, bool forget) {
    SessionMixer& mx = *s.mixer_;
    auto unhook = [&](const std::string& strip, StripModel& m) {
        if (std::find(m.key.begin(), m.key.end(), group) == m.key.end()) return;
        const Ref r = find(s, strip);
        for (size_t i = 0; i < m.key.size(); ++i) {
            if (m.key[i] != group) continue;
            if (i < r.slots.size()) r.slots[i]->setKey(nullptr);
            if (forget) m.key[i].clear();
        }
    };
    for (auto& [tid, m] : mx.tracks) unhook(tid, m);
    for (auto& b : mx.buses) unhook(b.id, b.strip);
}

bool SessionMixer::keyLoop(const std::string& listener, const std::string& source) const {
    // Follow what `source` listens to; a loop comes back to `listener`.
    std::vector<std::string> todo{source};
    std::set<std::string> seen;
    while (!todo.empty()) {
        const std::string at = todo.back();
        todo.pop_back();
        if (at == listener) return true;
        if (!seen.insert(at).second) continue;
        auto it = tracks.find(at);
        if (it == tracks.end()) continue;
        for (const auto& k : it->second.key)
            if (!k.empty()) todo.push_back(k);
    }
    return false;
}

void SessionMixer::pushRenderOrder(Session& s) {
    const SessionMixer& mx = *s.mixer_;
    // A track's pass is one more than the deepest track it listens to.
    std::map<std::string, int> pass;
    std::function<int(const std::string&, int)> depth = [&](const std::string& id, int hops) -> int {
        if (auto it = pass.find(id); it != pass.end()) return it->second;
        int d = 0;
        auto m = mx.tracks.find(id);
        if (m != mx.tracks.end() && hops < Engine::kMaxRenderPasses)
            for (const auto& k : m->second.key)
                if (!k.empty() && k != id && s.engineTrack(k) >= 0) d = std::max(d, depth(k, hops + 1) + 1);
        return pass[id] = d;
    };
    for (const auto& t : s.tracks_) {
        const int idx = s.engineTrack(t.id);
        if (idx >= 0) s.engine_->track(idx).renderPass.store(std::min(depth(t.id, 0), Engine::kMaxRenderPasses - 1));
    }
}

void SessionMixer::routeOne(Session& s, const std::string& id, StripMix& mix) {
    const SessionMixer& mx = *s.mixer_;
    std::string at = mx.outputOf(id);
    float vca = 1.0f;
    int key = -1, pair = -1;
    for (size_t hops = 0; hops <= mx.buses.size(); ++hops) {
        const BusModel* b = mx.group(at);
        if (!b) {
            pair = outputPair(at);
            break;
        }
        if (b->mode != "vca") {
            key = b->key;
            break;
        }
        vca *= b->muted ? 0.0f : b->gain;
        at = b->strip.output;
    }
    mix.output.store(key);
    mix.hwOut.store(key >= 0 ? -1 : pair);
    mix.vcaGain.store(vca);
}

void SessionMixer::pushRouting(Session& s) {
    SessionMixer& mx = *s.mixer_;
    for (const auto& t : s.tracks_) {
        const int idx = s.engineTrack(t.id);
        if (idx >= 0) routeOne(s, t.id, s.engine_->track(idx).mix);
    }
    for (const auto& b : mx.buses)
        if (Bus* bus = b.key >= 0 ? s.engine_->mixer().bus(b.key) : nullptr) routeOne(s, b.id, bus->mix);
    s.engine_->mixer().setMixPair(std::max(0, outputPair(mx.mixTarget)));
}

std::pair<int, int> slotListChange(const std::vector<SlotSpec>& from, const std::vector<SlotSpec>& to, int first) {
    auto used = [](const std::vector<SlotSpec>& v) {
        size_t n = v.size();
        while (n > 0 && v[n - 1].empty()) --n;
        return n;
    };
    const size_t a = used(from), b = used(to);
    auto same = [](const SlotSpec& x, const SlotSpec& y) {
        return x.kind == y.kind && x.name == y.name && x.path == y.path && x.code == y.code &&
               x.pluginId == y.pluginId && x.sandbox == y.sandbox;
    };
    // `longer` without slot k is `shorter`?
    auto findGap = [&](const std::vector<SlotSpec>& longer, size_t nl, const std::vector<SlotSpec>& shorter) {
        for (size_t k = static_cast<size_t>(first); k < nl; ++k) {
            bool ok = true;
            for (size_t i = 0, j = 0; i < nl && ok; ++i) {
                if (i == k) continue;
                const SlotSpec& want = j < shorter.size() ? shorter[j] : SlotSpec{};
                ok = same(longer[i], want);
                ++j;
            }
            if (ok) return static_cast<int>(k);
        }
        return -1;
    };
    if (b == a + 1)
        if (const int k = findGap(to, b, from); k >= 0) return {1, k};
    if (a == b + 1)
        if (const int k = findGap(from, a, to); k >= 0) return {-1, k};
    return {0, 0};
}

void SessionMixer::fitBusSlots(Session& s, BusModel& b, int n) {
    n = std::clamp(n, 0, static_cast<int>(kMaxStripSlots));
    if (Bus* bus = b.key >= 0 ? s.engine_->mixer().bus(b.key) : nullptr) bus->inserts().resize(n);
    b.fitSlots(static_cast<size_t>(n));
    b.strip.fit(static_cast<size_t>(n));
}

bool SessionMixer::loadBusSlot(Session& s, BusModel& b, int slot, const SlotSpec& spec, std::string& error, bool inPlace) {
    Bus* bus = s.engine_->mixer().bus(b.key);
    if (!bus || slot < 0 || slot >= static_cast<int>(kMaxStripSlots)) {
        error = "no such bus slot";
        return false;
    }
    if (slot >= bus->inserts().size()) fitBusSlots(s, b, slot + 1);
    const auto i = static_cast<size_t>(slot);
    // A rack changing shape stays loaded: only its new devices load.
    if (inPlace && spec.kind == "rack" && b.slots[i].kind == "rack" && b.processors[i]) {
        std::string why;
        if (s.reconcileRack(b.processors[i], spec, why)) {
            b.slots[i] = spec;
            b.errors[i].clear();
            b.strip.paramInfos[i] = b.processors[i]->parameters();
            push(s, b.id);
            return true;
        }
    }
    std::unique_ptr<Processor> p;
    if (!spec.empty()) {
        auto it = s.loaders_.find(spec.kind);
        if (it == s.loaders_.end()) {
            error = "nothing can load slot kind '" + spec.kind + "'";
            b.errors[i] = error;
            return false;
        }
        SlotLoadResult r;
        try {
            r = it->second.loader(spec, s.sampleRate_, s.maxBlock_);
        } catch (const std::exception& e) {
            r.error = e.what();
        }
        if (!r.processor) {
            error = r.error.empty() ? "could not load" : r.error;
            b.errors[i] = error;
            return false;
        }
        p = std::move(r.processor);
        if (!spec.state.empty()) p->loadState(spec.state);
    }
    Processor* raw = p.get();
    b.slots[i] = spec;
    b.errors[i].clear();
    b.loadedNames[i] = p ? p->name() : "";
    b.strip.fit(b.slots.size());
    b.strip.paramInfos[i] = p ? p->parameters() : std::vector<ParameterInfo>{};
    bus->insert(slot).setCpuBudget(isLiveModule(spec.kind) ? 0.5 : 0.0);
    if (!bus->insert(slot).requestSwap(std::move(p), 30.0)) {
        error = "too many changes waiting; try again";
        b.errors[i] = error;
        return false;
    }
    b.processors[i] = raw;
    push(s, b.id);
    return true;
}

// ------------------------------------------------------------------ hooks

void Session::onSlotInstalled(const std::string& trackId, int slot, Processor* p) {
    if (slot < 0 || slot >= static_cast<int>(kMaxStripSlots)) return;
    auto& m = mixer_->tracks[trackId];
    if (static_cast<size_t>(slot) >= m.paramInfos.size()) m.fit(static_cast<size_t>(slot) + 1);
    m.paramInfos[static_cast<size_t>(slot)] = p ? p->parameters() : std::vector<ParameterInfo>{};
    SessionMixer::push(*this, trackId);
}

namespace {

json groupJson(const BusModel& b) {
    json bj = stripJson(b.strip, false);
    bj["id"] = b.id;
    bj["name"] = b.name;
    bj["mode"] = b.mode;
    if (b.link) bj["link"] = true;
    bj["output"] = b.strip.output.empty() ? "none" : b.strip.output;
    if (!b.port.empty()) bj["port"] = b.port;
    bj["gain"] = b.gain;
    bj["pan"] = b.pan;
    bj["muted"] = b.muted;
    if (b.intensity != 1.0f) bj["intensity"] = b.intensity;
    bj["colour"] = b.colour;
    if (!b.clock.empty()) bj["clock"] = b.clock;
    if (b.mode == "sum") {
        json slots = json::array();
        for (const auto& s : b.slots) slots.push_back(specJson(s));
        bj["slots"] = slots;
    }
    return bj;
}

// Projects saved before nested groups had a master bus, buses feeding it and
// separate vca/link groups. They become: a group "Main" (the old master)
// going to outputs 1-2, groups feeding Main (the old buses), and groups with
// mode vca (link on for old link groups) holding the old members.
json migrateMixer(json j) {
    json out = json::object();
    out["routing"] = 2;
    out["mixTarget"] = "out:1-2";
    json groups = json::array();
    json master = j.contains("master") && j["master"].is_object() ? j["master"] : json::object();
    master["id"] = "main";
    master["name"] = "Main";
    master["mode"] = "sum";
    master["output"] = "out:1-2";
    groups.push_back(master);
    std::map<std::string, size_t> groupAt;  // id -> index in groups
    if (j.contains("buses") && j["buses"].is_array())
        for (auto b : j["buses"]) {
            const std::string id = b.value("id", "");
            if (id.empty() || id == "master" || id == "main" || groupAt.count(id)) continue;
            b["mode"] = "sum";
            b["output"] = "main";
            groupAt[id] = groups.size();
            groups.push_back(b);
        }
    json tracks = j.contains("tracks") && j["tracks"].is_object() ? j["tracks"] : json::object();
    for (auto& [id, t] : tracks.items()) {
        const std::string o = t.value("output", "master");
        t["output"] = o == "master" || !groupAt.count(o) ? "main" : o;
    }
    auto outputOf = [&](const std::string& m) -> std::string {
        if (tracks.contains(m)) return tracks[m].value("output", "main");
        if (groupAt.count(m)) return groups[groupAt[m]].value("output", "main");
        return {};
    };
    if (j.contains("groups") && j["groups"].is_array())
        for (const auto& g : j["groups"]) {
            const std::string id = g.value("id", "");
            if (id.empty() || id == "main" || groupAt.count(id)) continue;
            std::vector<std::string> members;
            if (g.contains("members") && g["members"].is_array())
                for (const auto& m : g["members"])
                    if (m.is_string() && !outputOf(m.get<std::string>()).empty()) members.push_back(m.get<std::string>());
            const bool link = g.value("kind", "vca") == "link";
            json ng = {{"id", id},
                       {"name", g.value("name", id)},
                       {"mode", "vca"},
                       {"link", link},
                       {"gain", link ? 1.0f : g.value("gain", 1.0f)},
                       {"muted", link ? false : g.value("muted", false)},
                       {"colour", g.value("colour", 0)},
                       {"output", members.empty() ? std::string("main") : outputOf(members.front())}};
            groupAt[id] = groups.size();
            groups.push_back(ng);
            for (const auto& m : members) {
                if (tracks.contains(m)) tracks[m]["output"] = id;
                else groups[groupAt[m]]["output"] = id;
            }
        }
    out["groups"] = groups;
    out["tracks"] = tracks;
    // Controls, values and MIDI learn kept on the old master.
    auto rename = [](json& obj) {
        if (obj.is_object() && obj.contains("master")) {
            obj["main"] = obj["master"];
            obj.erase("master");
        }
    };
    for (const char* k : {"controls", "values"})
        if (j.contains(k)) {
            out[k] = j[k];
            rename(out[k]);
        }
    if (j.contains("learn") && j["learn"].is_array()) {
        out["learn"] = j["learn"];
        for (auto& l : out["learn"])
            if (l.value("strip", "") == "master") l["strip"] = "main";
    }
    return out;
}

}  // namespace

std::string Session::mixerJson() const {
    json j;
    j["routing"] = 2;
    j["mixTarget"] = mixer_->mixTarget;
    if (!mixer_->followClips) j["automationFollowsClips"] = false;
    j["groups"] = json::array();
    for (const auto& b : mixer_->buses) j["groups"].push_back(groupJson(b));
    j["tracks"] = json::object();
    for (const auto& t : tracks_) {
        auto it = mixer_->tracks.find(t.id);
        if (it == mixer_->tracks.end()) continue;
        StripModel m = it->second;
        m.output = mixer_->resolvedOutput(m.output);
        j["tracks"][t.id] = stripJson(m, true);
    }
    controlsToJson(j);
    return j.dump();
}

void Session::applyMixerJson(const std::string& text) {
    json j = json::parse(text, nullptr, false);
    if (!j.is_object()) j = json::object();
    if (j.value("routing", 0) < 2) j = migrateMixer(std::move(j));
    SessionMixer& mx = *mixer_;
    Mixer& engineMixer = engine_->mixer();
    const bool freshEngine = mx.appliedTo != engine_.get();
    mx.appliedTo = engine_.get();
    if (freshEngine)
        for (auto& b : mx.buses) b.key = -1;
    mx.mixTarget = j.value("mixTarget", "out:1-2");
    mx.followClips = j.value("automationFollowsClips", true);
    if (outputPair(mx.mixTarget) < 0) mx.mixTarget = "out:1-2";

    // Devices that listen to a group let go while groups come and go; the
    // push at the end connects them again.
    if (!freshEngine) {
        std::vector<std::string> ids;
        for (const auto& b : mx.buses) ids.push_back(b.id);
        for (const auto& id : ids) SessionMixer::unhookGroupKey(*this, id, false);
    }

    // Groups: keep those still listed, add new ones, drop the rest.
    std::vector<BusModel> next;
    if (j.contains("groups") && j["groups"].is_array()) {
        for (const auto& gj : j["groups"]) {
            const std::string id = gj.value("id", "");
            if (id.empty() || id == "master" || findModel(id) ||
                std::any_of(next.begin(), next.end(), [&](const BusModel& b) { return b.id == id; }))
                continue;
            auto it = std::find_if(mx.buses.begin(), mx.buses.end(), [&](const BusModel& b) { return b.id == id; });
            BusModel b;
            if (it != mx.buses.end()) {
                b = std::move(*it);
                mx.buses.erase(it);
            } else {
                b.id = id;
            }
            b.mode = gj.value("mode", "sum") == "vca" ? "vca" : "sum";
            next.push_back(std::move(b));
        }
    }
    for (auto& gone : mx.buses)
        if (gone.key >= 0) engineMixer.removeBus(gone.key);
    mx.buses = std::move(next);
    for (auto& b : mx.buses) {
        const bool wantsBus = b.mode == "sum";
        if (!wantsBus && b.key >= 0) {
            engineMixer.removeBus(b.key);
            b.key = -1;
            b.slots.assign(Bus::kInsertSlots, {});
            b.fitSlots(Bus::kInsertSlots);
        } else if (wantsBus && (b.key < 0 || !engineMixer.bus(b.key))) {
            b.key = engineMixer.addBus(b.id);
            b.slots.assign(Bus::kInsertSlots, {});
            b.fitSlots(Bus::kInsertSlots);
        }
    }
    // Ids like b3 and g3: continue numbering after the highest.
    for (const auto& b : mx.buses) {
        if (b.id.size() < 2 || !std::all_of(b.id.begin() + 1, b.id.end(), ::isdigit)) continue;
        if (b.id[0] == 'b') mx.busCounter = std::max(mx.busCounter, std::atoi(b.id.c_str() + 1));
        if (b.id[0] == 'g') mx.groupCounter = std::max(mx.groupCounter, std::atoi(b.id.c_str() + 1));
    }
    for (const auto& gj : j.value("groups", json::array())) {
        BusModel* b = nullptr;
        for (auto& x : mx.buses)
            if (x.id == gj.value("id", "")) b = &x;
        if (!b) continue;
        b->name = gj.value("name", b->name.empty() ? b->id : b->name);
        b->link = gj.value("link", false);
        b->gain = std::clamp(gj.value("gain", 1.0f), 0.0f, 4.0f);
        b->pan = std::clamp(gj.value("pan", 0.0f), -1.0f, 1.0f);
        b->muted = gj.value("muted", false);
        b->intensity = std::clamp(gj.value("intensity", 1.0f), 0.0f, 1.0f);
        b->colour = std::clamp(gj.value("colour", 0), 0, 5);
        b->port = gj.value("port", "");
        b->clock = gj.value("clock", "");
        auto keepInfos = b->strip.paramInfos;
        stripFrom(b->strip, gj, false);
        b->strip.paramInfos = keepInfos;
        b->strip.output = gj.value("output", "none");
        if (b->mode != "sum") continue;
        {
            size_t want = Bus::kInsertSlots;
            if (gj.contains("slots") && gj["slots"].is_array()) want = std::max(want, gj["slots"].size());
            want = std::min(want, kMaxStripSlots);
            // As for tracks: a slot that went in or out goes in or out again.
            std::vector<SlotSpec> wanted(want);
            if (gj.contains("slots") && gj["slots"].is_array())
                for (size_t i = 0; i < want && i < gj["slots"].size(); ++i) wanted[i] = specFrom(gj["slots"][i]);
            Bus* bus = b->key >= 0 ? engineMixer.bus(b->key) : nullptr;
            if (const auto [dir, k] = slotListChange(b->slots, wanted, 0); dir != 0 && bus && !freshEngine) {
                const auto at = static_cast<long>(k);
                if (dir > 0) {
                    if (static_cast<int>(b->slots.size()) < k) SessionMixer::fitBusSlots(*this, *b, k);
                    bus->inserts().insert(k);
                    b->slots.insert(b->slots.begin() + at, SlotSpec{});
                    b->errors.insert(b->errors.begin() + at, std::string());
                    b->loadedNames.insert(b->loadedNames.begin() + at, std::string());
                    b->processors.insert(b->processors.begin() + at, nullptr);
                    keepInfos.insert(keepInfos.begin() + std::min(at, static_cast<long>(keepInfos.size())), {});
                } else {
                    bus->inserts().erase(k);
                    b->slots.erase(b->slots.begin() + at);
                    b->errors.erase(b->errors.begin() + at);
                    b->loadedNames.erase(b->loadedNames.begin() + at);
                    b->processors.erase(b->processors.begin() + at);
                    if (static_cast<size_t>(k) < keepInfos.size()) keepInfos.erase(keepInfos.begin() + at);
                }
                b->strip.paramInfos = keepInfos;
            }
            SessionMixer::fitBusSlots(*this, *b, static_cast<int>(want));
        }
        for (int i = 0; i < static_cast<int>(b->slots.size()); ++i) {
            SlotSpec spec;
            if (gj.contains("slots") && gj["slots"].is_array() && static_cast<size_t>(i) < gj["slots"].size())
                spec = specFrom(gj["slots"][static_cast<size_t>(i)]);
            if (freshEngine || !sameSpec(spec, b->slots[static_cast<size_t>(i)])) {
                std::string error;
                if (!spec.empty() || !b->slots[static_cast<size_t>(i)].empty()) {
                    if (!SessionMixer::loadBusSlot(*this, *b, i, spec, error, !freshEngine)) {
                        b->slots[static_cast<size_t>(i)] = spec;  // keep it, with its error
                        notify(SessionEvent::Kind::Error, b->id, i, error);
                    }
                }
            }
        }
    }
    // Outputs must name a group, a pair of outputs or nothing, and never loop.
    for (auto& b : mx.buses) {
        std::string& o = b.strip.output;
        if (o == "master") o = mx.mainGroup();
        if (o != "none" && outputPair(o) < 0 && (!mx.group(o) || o == b.id)) o = "none";
    }
    for (auto& b : mx.buses)
        if (mx.group(b.strip.output) && mx.inside(b.strip.output, b.id)) b.strip.output = "none";

    // Tracks.
    std::map<std::string, StripModel> tracks;
    for (const auto& t : tracks_) {
        StripModel m;
        auto old = mx.tracks.find(t.id);
        if (old != mx.tracks.end() && !freshEngine) m.paramInfos = old->second.paramInfos;
        if (j.contains("tracks") && j["tracks"].contains(t.id)) stripFrom(m, j["tracks"][t.id], true);
        if (m.output != "none" && outputPair(m.output) < 0 && !mx.group(m.output)) m.output.clear();
        tracks[t.id] = std::move(m);
    }
    mx.tracks = std::move(tracks);
    SessionMixer::pushAll(*this);
    controlsFromJson(j);
}

// ------------------------------------------------------------------ public mixer methods

std::vector<BusInfo> Session::buses() const {
    std::vector<BusInfo> out;
    auto& self = const_cast<Session&>(*this);
    for (const auto& b : mixer_->buses) {
        if (b.mode != "sum") continue;
        BusInfo i;
        i.id = b.id;
        i.name = b.name;
        i.output = b.strip.output;
        i.gain = b.gain;
        i.pan = b.pan;
        i.muted = b.muted;
        i.clock = b.clock.empty() && !clocks_.empty() ? clocks_.front().id : b.clock;
        if (Bus* bus = b.key >= 0 ? self.engine_->mixer().bus(b.key) : nullptr) i.peak = bus->peak.load();
        for (int s = 0; s < static_cast<int>(b.slots.size()); ++s) {
            const auto& spec = b.slots[static_cast<size_t>(s)];
            i.slots.push_back({s, spec.kind, spec.name, spec.path, spec.code, spec.pluginId,
                               b.loadedNames[static_cast<size_t>(s)], b.errors[static_cast<size_t>(s)]});
        }
        out.push_back(std::move(i));
    }
    return out;
}

std::string Session::addBus(const std::string& name) {
    std::string error;
    return addGroup(name, "sum", {}, error);
}

bool Session::removeBus(const std::string& id) { return removeGroup(id); }

bool Session::renameBus(const std::string& id, const std::string& name) {
    EditScope editScope(*this, "Rename group");
    BusModel* b = mixer_->group(id);
    if (!b || name.empty()) return false;
    b->name = name;
    markDirty();
    notify(SessionEvent::Kind::Mixer, b->id);
    return true;
}

bool Session::setBusGain(const std::string& id, float gain) {
    EditScope editScope(*this, "Volume");
    BusModel* b = mixer_->group(id);
    if (!b || !(gain >= 0.0f && gain <= 4.0f)) return false;
    const float was = b->gain;
    b->gain = gain;
    handMoved(b->id, "gain", gain, was);
    SessionMixer::push(*this, b->id);
    SessionMixer::pushRouting(*this);
    markDirty();
    notify(SessionEvent::Kind::Mixer, b->id);
    return true;
}

bool Session::setBusPan(const std::string& id, float pan) {
    EditScope editScope(*this, "Pan");
    BusModel* b = mixer_->group(id);
    if (!b || !(pan >= -1.0f && pan <= 1.0f)) return false;
    const float was = b->pan;
    b->pan = pan;
    handMoved(b->id, "pan", pan, was);
    SessionMixer::push(*this, b->id);
    markDirty();
    notify(SessionEvent::Kind::Mixer, b->id);
    return true;
}

bool Session::setBusMuted(const std::string& id, bool muted) {
    EditScope editScope(*this, "Mute");
    BusModel* b = mixer_->group(id);
    if (!b) return false;
    const bool was = b->muted;
    b->muted = muted;
    handMoved(b->id, "mute", muted ? 1.0f : 0.0f, was ? 1.0f : 0.0f);
    SessionMixer::push(*this, b->id);
    SessionMixer::pushRouting(*this);
    markDirty();
    notify(SessionEvent::Kind::Mixer, b->id);
    return true;
}

bool Session::setBusClock(const std::string& id, const std::string& clock) {
    EditScope editScope(*this, "Group clock");
    BusModel* b = mixer_->group(id);
    if (!b || engineClock(clock) < 0) return false;
    b->clock = clock;
    SessionMixer::push(*this, b->id);
    markDirty();
    notify(SessionEvent::Kind::Mixer, b->id);
    return true;
}

bool Session::setBusSlot(const std::string& id, int slot, const SlotSpec& spec, std::string& error) {
    EditScope editScope(*this, "Group effect");
    BusModel* b = mixer_->group(id);
    if (!b) {
        error = "no group " + id;
        return false;
    }
    if (b->mode != "sum") {
        error = "a vca group has no audio of its own, so no effects";
        return false;
    }
    if (!SessionMixer::loadBusSlot(*this, *b, slot, spec, error)) return false;
    markDirty();
    notify(SessionEvent::Kind::Mixer, b->id, slot);
    return true;
}

bool Session::checkOutput(const std::string& strip, const std::string& output, std::string& error) const {
    const SessionMixer& mx = *mixer_;
    const BusModel* self = mx.group(strip);
    if (!self && !findModel(strip)) {
        error = "no track or group " + strip;
        return false;
    }
    if (output == "none" || outputPair(output) >= 0) return true;
    const BusModel* g = mx.group(output);
    if (!g) {
        error = "no group " + output + " (outputs are a group id, out:1-2, out:3-4, ... or none)";
        return false;
    }
    if (self && (g == self || mx.inside(g->id, self->id))) {
        error = g->id + " is inside " + self->id + "; a group cannot go into itself";
        return false;
    }
    return true;
}

bool Session::setOutput(const std::string& strip, const std::string& output) {
    std::string error;
    return setOutput(strip, output, error);
}

bool Session::setOutput(const std::string& strip, const std::string& output, std::string& error) {
    if (!checkOutput(strip, output, error)) return false;
    EditScope editScope(*this, "Output");
    SessionMixer& mx = *mixer_;
    const std::string o = mx.group(output) ? mx.group(output)->id : output;
    if (BusModel* b = mx.group(strip)) b->strip.output = o;
    else mx.tracks[strip].output = o;
    SessionMixer::pushRouting(*this);
    markDirty();
    notify(SessionEvent::Kind::Mixer, mx.group(strip) ? mx.group(strip)->id : strip);
    return true;
}

bool Session::setMixTarget(const std::string& output, std::string& error) {
    if (outputPair(output) < 0) {
        error = "the mix target is a pair of outputs: out:1-2, out:3-4, ...";
        return false;
    }
    EditScope editScope(*this, "Mix outputs");
    mixer_->mixTarget = output;
    SessionMixer::pushRouting(*this);
    engine_->mixer().loudness().reset();
    markDirty();
    notify(SessionEvent::Kind::Mixer);
    return true;
}

std::string Session::mixTarget() const { return mixer_->mixTarget; }

bool Session::setSend(const std::string& trackId, int index, const std::string& bus, float level, bool preFader) {
    EditScope editScope(*this, "Send");
    if (!findModel(trackId) || index < 0 || index >= kMaxSends) return false;
    const BusModel* b = bus.empty() ? nullptr : mixer_->group(bus);
    if (!bus.empty() && (!b || b->mode != "sum")) return false;
    if (!(level >= 0.0f && level <= 4.0f)) return false;
    const float was = mixer_->tracks[trackId].sends[static_cast<size_t>(index)].level;
    mixer_->tracks[trackId].sends[static_cast<size_t>(index)] = {b ? b->id : std::string(), level, preFader};
    if (b && level != was) handMoved(trackId, "send:" + std::to_string(index), level, was);
    SessionMixer::push(*this, trackId);
    markDirty();
    notify(SessionEvent::Kind::Mixer, trackId);
    return true;
}

bool Session::stripInfo(const std::string& id, StripInfo& out) const {
    auto& self = const_cast<Session&>(*this);
    SessionMixer::Ref r = SessionMixer::find(self, id);
    if (!r.model) return false;
    out = {};
    out.id = r.bus ? r.bus->id : id;
    out.output = mixer_->outputOf(out.id);
    if (r.isTrack) out.sends.assign(r.model->sends.begin(), r.model->sends.end());
    out.automationOn = r.model->automationOn();
    out.automationMode = r.model->mode;
    out.automation = r.model->lanes;
    out.overridden.assign(r.model->overridden.begin(), r.model->overridden.end());
    for (const auto& [key, rec] : mixer_->recordings)
        if (rec.strip == out.id) out.recording.push_back(rec.target);
    if (r.mix) {
        out.latency = r.mix->latency.load();
        out.gainNow = r.mix->gainNow.load();
        out.panNow = r.mix->panNow.load();
    }
    for (size_t i = 0; i < r.slots.size() && i < r.model->bypass.size(); ++i) {
        out.slotBypass.push_back(r.model->bypass[i]);
        out.slotMix.push_back(r.model->wet[i]);
        out.slotSidechain.push_back(r.model->key[i]);
        const Processor* p = stripSlotProcessor(out.id, static_cast<int>(i));
        out.slotTakesSidechain.push_back(p && p->takesSidechain());
    }
    out.modulators = modulators(out.id);
    return true;
}

// ------------------------------------------------------------------ device chain

bool Session::setSlotBypass(const std::string& strip, int slot, bool bypass, std::string& error) {
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model) {
        error = "no track or bus " + strip;
        return false;
    }
    if (slot < 0 || slot >= static_cast<int>(r.slots.size())) {
        error = "no slot " + std::to_string(slot);
        return false;
    }
    EditScope editScope(*this, "Bypass");
    const bool was = r.model->bypass[static_cast<size_t>(slot)];
    r.model->bypass[static_cast<size_t>(slot)] = bypass;
    handMoved(strip, "bypass:" + std::to_string(slot), bypass ? 1.0f : 0.0f, was ? 1.0f : 0.0f);
    SessionMixer::push(*this, strip);
    markDirty();
    notify(SessionEvent::Kind::Mixer, strip, slot);
    return true;
}

// "in:3" -> 3; anything else, or an input out of range -> 0.
int Session::keyInput(const std::string& source) {
    if (source.rfind("in:", 0) != 0 || source.size() < 4 || source.size() > 5) return 0;
    int n = 0;
    for (size_t i = 3; i < source.size(); ++i) {
        if (source[i] < '0' || source[i] > '9') return 0;
        n = n * 10 + (source[i] - '0');
    }
    return n >= 1 && n <= Engine::kMaxKeyInputs && source[3] != '0' ? n : 0;
}

bool Session::setSlotSidechain(const std::string& strip, int slot, const std::string& source, std::string& error) {
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model) {
        error = "no track or group " + strip;
        return false;
    }
    if (slot < 0 || slot >= static_cast<int>(r.slots.size())) {
        error = "no slot " + std::to_string(slot);
        return false;
    }
    const std::string self = r.bus ? r.bus->id : strip;
    std::string key = source;  // a group goes by its own id, whatever name it was asked by
    if (source.rfind("in:", 0) == 0) {
        if (keyInput(source) == 0) {
            error = "a hardware input is written in:1 to in:" + std::to_string(Engine::kMaxKeyInputs);
            return false;
        }
    } else if (const BusModel* g = source.empty() ? nullptr : mixer_->group(source)) {
        if (g->mode != "sum") {
            error = g->id + " is a VCA group and has no audio of its own; pick a group that sums its tracks";
            return false;
        }
        if (g->id == self) {
            error = "a device already hears its own group; pick another one to listen to";
            return false;
        }
        key = g->id;
    } else if (!source.empty()) {
        if (!findModel(source)) {
            error = "no track or group " + source +
                    " (a sidechain listens to a track, a group, or a hardware input written in:1)";
            return false;
        }
        if (source == self) {
            error = "a device already hears its own track; pick another track to listen to";
            return false;
        }
        if (r.isTrack && mixer_->keyLoop(self, source)) {
            error = source + " already listens to " + self + ", so this would make a loop";
            return false;
        }
    }
    if (r.model->key[static_cast<size_t>(slot)] == key) return true;
    EditScope editScope(*this, "Sidechain");
    r.model->key[static_cast<size_t>(slot)] = key;
    SessionMixer::push(*this, strip);
    markDirty();
    notify(SessionEvent::Kind::Mixer, strip, slot);
    return true;
}

bool Session::setSlotMix(const std::string& strip, int slot, float mix, std::string& error) {
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model) {
        error = "no track or bus " + strip;
        return false;
    }
    if (slot < 0 || slot >= static_cast<int>(r.slots.size())) {
        error = "no slot " + std::to_string(slot);
        return false;
    }
    if (!std::isfinite(mix)) {
        error = "not a number";
        return false;
    }
    EditScope editScope(*this, "Mix");
    const float was = r.model->wet[static_cast<size_t>(slot)];
    r.model->wet[static_cast<size_t>(slot)] = std::clamp(mix, 0.0f, 1.0f);
    handMoved(strip, "mix:" + std::to_string(slot), r.model->wet[static_cast<size_t>(slot)], was);
    SessionMixer::push(*this, strip);
    markDirty();
    notify(SessionEvent::Kind::Mixer, strip, slot);
    return true;
}

bool Session::removeSlot(const std::string& strip, int slot, std::string& error) {
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model || (r.bus && r.bus->mode != "sum")) {
        error = "no track or sum group " + strip;
        return false;
    }
    const int first = r.isTrack ? 1 : 0;  // the instrument slot can be emptied, not removed
    const int last = static_cast<int>(r.slots.size()) - 1;
    if (slot < first || slot > last) {
        error = "slots " + std::to_string(first) + ".." + std::to_string(last) + " can be removed";
        return false;
    }
    EditScope editScope(*this, "Remove effect");

    // References to slot numbers: the removed slot's go, later ones move up.
    // Returns "" for a reference to the removed slot.
    auto renumber = [&](const std::string& t) -> std::string {
        for (const char* prefix : {"param:", "readout:", "bypass:", "mix:"}) {
            const std::string p = prefix;
            if (t.rfind(p, 0) != 0) continue;
            const auto rest = t.substr(p.size());
            const auto colon = rest.find(':');
            const int old = std::atoi(rest.substr(0, colon).c_str());
            if (old == slot) return {};
            return p + std::to_string(old > slot ? old - 1 : old) + (colon == std::string::npos ? "" : rest.substr(colon));
        }
        return t;
    };
    StripModel& m = *r.model;
    std::map<std::string, float> params;
    for (const auto& [key, value] : m.params) {
        const auto colon = key.find(':');
        const int old = std::atoi(key.substr(0, colon).c_str());
        if (old == slot) continue;
        params[std::to_string(old > slot ? old - 1 : old) + key.substr(colon)] = value;
    }
    m.params = params;
    std::vector<AutomationLaneInfo> lanes;
    for (auto& lane : m.lanes) {
        lane.target = renumber(lane.target);
        if (!lane.target.empty()) lanes.push_back(std::move(lane));
    }
    m.lanes = std::move(lanes);
    for (auto& mod : m.modulators) {
        std::vector<ModRouteInfo> routes;
        for (auto& route : mod.routes)
            if (auto n = renumber(route.target); !n.empty()) routes.push_back({n, route.amount});
        mod.routes = std::move(routes);
    }
    std::set<std::string> overridden;
    for (const auto& t : m.overridden)
        if (auto n = renumber(t); !n.empty()) overridden.insert(n);
    m.overridden = std::move(overridden);
    if (auto now = mixer_->autoNow.find(r.bus ? r.bus->id : strip); now != mixer_->autoNow.end()) {
        std::map<std::string, float> kept;
        for (const auto& [t, v] : now->second)
            if (auto n = renumber(t); !n.empty()) kept[n] = v;
        now->second = std::move(kept);
    }
    for (auto* list : {&mixer_->pinned, &mixer_->declared}) {
        auto it = list->find(strip);
        if (it == list->end()) continue;
        std::vector<ControlSpec> kept;
        for (auto c : it->second) {
            const std::string target = renumber(c.target);
            if (target.empty()) continue;
            if (c.id == c.target) c.id = target;
            c.target = target;
            kept.push_back(std::move(c));
        }
        it->second = std::move(kept);
    }
    std::vector<SessionMixer::Learned> learned;
    for (auto l : mixer_->learned) {
        if (l.strip == strip) {
            l.control = renumber(l.control);
            if (l.control.empty()) continue;
        }
        learned.push_back(std::move(l));
    }
    mixer_->learned = std::move(learned);
    m.eraseSlot(static_cast<size_t>(slot));

    // Take the slot out; what the others hold keeps running. A strip keeps
    // at least the slots it started with, so an empty one goes on the end.
    const auto at = static_cast<size_t>(slot);
    if (r.isTrack) {
        TrackModel* tm = findModel(strip);
        Track& t = engine_->track(engineTrack(strip));
        t.inserts().erase(slot - 1);
        for (auto* v : {&tm->slots}) v->erase(v->begin() + static_cast<long>(at));
        tm->slotErrors.erase(tm->slotErrors.begin() + static_cast<long>(at));
        tm->loadedNames.erase(tm->loadedNames.begin() + static_cast<long>(at));
        tm->processors.erase(tm->processors.begin() + static_cast<long>(at));
        tm->loading.erase(tm->loading.begin() + static_cast<long>(at));
        tm->fileTimes.erase(tm->fileTimes.begin() + static_cast<long>(at));
        tm->slotIds.erase(tm->slotIds.begin() + static_cast<long>(at));
        fitTrackSlots(*tm, std::max(tm->numSlots(), kNumSlots));
        notify(SessionEvent::Kind::Slot, strip, slot);
    } else {
        BusModel& b = *r.bus;
        if (Bus* bus = engine_->mixer().bus(b.key)) bus->inserts().erase(slot);
        b.slots.erase(b.slots.begin() + static_cast<long>(at));
        b.errors.erase(b.errors.begin() + static_cast<long>(at));
        b.loadedNames.erase(b.loadedNames.begin() + static_cast<long>(at));
        b.processors.erase(b.processors.begin() + static_cast<long>(at));
        SessionMixer::fitBusSlots(*this, b, std::max(static_cast<int>(b.slots.size()), static_cast<int>(Bus::kInsertSlots)));
    }
    SessionMixer::push(*this, strip);
    markDirty();
    notify(SessionEvent::Kind::Mixer, strip);
    return true;
}

bool Session::moveSlot(const std::string& strip, int from, int to, std::string& error) {
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model) {
        error = "no track or bus " + strip;
        return false;
    }
    const int first = r.isTrack ? 1 : 0;  // the instrument slot stays put
    const int last = static_cast<int>(r.slots.size()) - 1;
    if (from < first || from > last || to < first || to > last) {
        error = "slots " + std::to_string(first) + ".." + std::to_string(last) + " can move";
        return false;
    }
    if (from == to) return true;
    // The new order: the slot at `from` goes to `to`, the ones between shift.
    std::vector<int> order;  // order[newIndex] = oldIndex
    for (int i = 0; i <= last; ++i) order.push_back(i);
    const int moving = order[static_cast<size_t>(from)];
    order.erase(order.begin() + from);
    order.insert(order.begin() + to, moving);
    return reorderSlots(strip, order, error);
}

bool Session::reorderSlots(const std::string& strip, const std::vector<int>& order, std::string& error) {
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model) {
        error = "no track or bus " + strip;
        return false;
    }
    const int first = r.isTrack ? 1 : 0;  // the instrument slot stays put
    const int last = static_cast<int>(r.slots.size()) - 1;
    if (static_cast<int>(order.size()) != last + 1) {
        error = "the order must list all " + std::to_string(last + 1) + " slots";
        return false;
    }
    {
        std::vector<int> sorted = order;
        std::sort(sorted.begin(), sorted.end());
        for (int i = 0; i <= last; ++i)
            if (sorted[static_cast<size_t>(i)] != i) {
                error = "the order must list each slot once";
                return false;
            }
        for (int i = 0; i < first; ++i)
            if (order[static_cast<size_t>(i)] != i) {
                error = "the instrument slot stays where it is";
                return false;
            }
    }
    bool same = true;
    for (int i = 0; i <= last; ++i) same = same && order[static_cast<size_t>(i)] == i;
    if (same) return true;
    EditScope editScope(*this, "Move effect");
    captureSlotStates();  // what moves keeps its settings (a plugin's state too)
    auto newIndexOf = [&](int old) {
        for (size_t i = 0; i < order.size(); ++i)
            if (order[i] == old) return static_cast<int>(i);
        return old;
    };

    StripModel& m = *r.model;
    std::vector<SlotSpec> specs;
    if (r.isTrack) {
        const TrackModel* tm = findModel(strip);
        for (int i = 0; i <= last; ++i) specs.push_back(tm->slots[static_cast<size_t>(i)]);
    } else {
        for (int i = 0; i <= last; ++i) specs.push_back(r.bus->slots[static_cast<size_t>(i)]);
    }
    const auto oldBypass = m.bypass;
    const auto oldWet = m.wet;
    const auto oldKey = m.key;
    const auto oldInfos = m.paramInfos;
    for (int i = 0; i <= last; ++i) {
        const auto o = static_cast<size_t>(order[static_cast<size_t>(i)]);
        m.bypass[static_cast<size_t>(i)] = oldBypass[o];
        m.wet[static_cast<size_t>(i)] = oldWet[o];
        m.key[static_cast<size_t>(i)] = oldKey[o];
        m.paramInfos[static_cast<size_t>(i)] = oldInfos[o];
    }
    // Parameter values, automation lanes and pinned controls follow their slot.
    auto remap = [&](const std::string& t) -> std::string {
        for (const char* prefix : {"param:", "readout:", "bypass:", "mix:"}) {
            const std::string p = prefix;
            if (t.rfind(p, 0) != 0) continue;
            const auto rest = t.substr(p.size());
            const auto colon = rest.find(':');
            const int old = std::atoi(rest.substr(0, colon).c_str());
            return p + std::to_string(newIndexOf(old)) + (colon == std::string::npos ? "" : rest.substr(colon));
        }
        return t;
    };
    std::map<std::string, float> params;
    for (const auto& [key, value] : m.params) {
        const auto colon = key.find(':');
        params[std::to_string(newIndexOf(std::atoi(key.substr(0, colon).c_str()))) + key.substr(colon)] = value;
    }
    m.params = params;
    for (auto& lane : m.lanes) lane.target = remap(lane.target);
    for (auto& mod : m.modulators)
        for (auto& route : mod.routes) route.target = remap(route.target);
    std::set<std::string> overridden;
    for (const auto& t : m.overridden) overridden.insert(remap(t));
    m.overridden = overridden;
    if (auto now = mixer_->autoNow.find(strip); now != mixer_->autoNow.end()) {
        std::map<std::string, float> moved;
        for (const auto& [t, v] : now->second) moved[remap(t)] = v;
        now->second = moved;
    }
    for (auto* list : {&mixer_->pinned, &mixer_->declared}) {
        auto it = list->find(strip);
        if (it == list->end()) continue;
        for (auto& c : it->second) {
            if (c.id == c.target) c.id = remap(c.id);
            c.target = remap(c.target);
        }
    }

    // Reload the slots whose contents changed.
    for (int i = first; i <= last; ++i) {
        const SlotSpec& want = specs[static_cast<size_t>(order[static_cast<size_t>(i)])];
        if (order[static_cast<size_t>(i)] == i) continue;
        if (r.isTrack) {
            setSlot(strip, i, want);
        } else {
            std::string e;
            if (!SessionMixer::loadBusSlot(*this, *r.bus, i, want, e)) notify(SessionEvent::Kind::Error, strip, i, e);
        }
    }
    SessionMixer::push(*this, strip);
    markDirty();
    notify(SessionEvent::Kind::Mixer, strip);
    return true;
}

bool Session::setAutomation(const std::string& strip, const std::string& target, std::vector<AutomationPoint> points,
                            std::string& error) {
    EditScope editScope(*this, "Automation");
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model) {
        error = "no track or bus " + strip;
        return false;
    }
    const ParsedTarget t = parseTarget(target, static_cast<int>(r.slots.size()));
    if (!t.ok) {
        error = "unknown automation target " + target +
                " (gain, pan, mute, send:N, param:SLOT:ID, midifx:INDEX:ID, mod:ID:SETTING, intensity, mix:SLOT, bypass:SLOT, port:..., value:...)";
        return false;
    }
    if (!t.message && t.target == AutomationTarget::Send && !r.isTrack) {
        error = "only tracks have sends";
        return false;
    }
    if (target == "intensity" && r.isTrack) {
        error = "only groups have an intensity";
        return false;
    }
    float lo = -1e9f, hi = 1e9f;
    const bool midiFx = target.rfind("midifx:", 0) == 0;
    if (midiFx && !points.empty()) {
        int index = 0, param = 0;
        if (!r.isTrack || !midiFxTarget(strip, target, index, param)) {
            error = "no MIDI effect parameter " + target + " on " + strip + " (midifx:INDEX:ID, as midifx.list gives them)";
            return false;
        }
        const auto& info = findModel(strip)->midiFx[static_cast<size_t>(index)].paramInfos[static_cast<size_t>(param)];
        lo = std::min(info.min, info.max);
        hi = std::max(info.min, info.max);
    }
    if (target.rfind("mod:", 0) == 0 && !points.empty()) {
        ParameterInfo info;
        float value = 0.0f;
        if (!modTarget(strip, target, info, value)) {
            error = "no modulator setting " + target + " on " + strip + " (mod:ID:SETTING, as mixer.modulators gives them)";
            return false;
        }
        lo = std::min(info.min, info.max);
        hi = std::max(info.min, info.max);
    }
    if (t.message) {
        if (target == "intensity" || target.rfind("mix:", 0) == 0 || target.rfind("bypass:", 0) == 0) {
            lo = 0.0f;
            hi = 1.0f;
        }
    } else {
        switch (t.target) {
            case AutomationTarget::Gain:
            case AutomationTarget::Send: lo = 0.0f; hi = 4.0f; break;
            case AutomationTarget::Pan: lo = -1.0f; hi = 1.0f; break;
            case AutomationTarget::Mute: lo = 0.0f; hi = 1.0f; break;
            case AutomationTarget::Param: break;
        }
    }
    for (auto& p : points) {
        if (!std::isfinite(p.curve)) p.curve = 0.0f;
        p.curve = std::clamp(p.curve, -1.0f, 1.0f);
        if (!(p.value >= lo && p.value <= hi) || !std::isfinite(p.quarter) || p.quarter < 0) {
            error = "automation values for " + target + " must be between " + std::to_string(lo) + " and " +
                    std::to_string(hi) + ", at quarters from 0";
            return false;
        }
    }
    std::sort(points.begin(), points.end(), [](const auto& a, const auto& b) { return a.quarter < b.quarter; });
    auto& lanes = r.model->lanes;
    auto at = std::find_if(lanes.begin(), lanes.end(), [&](const auto& l) { return l.target == target; });
    if (points.empty()) {
        if (at != lanes.end()) lanes.erase(at);
        r.model->overridden.erase(target);
        const std::string id = r.bus ? r.bus->id : strip;
        if (auto now = mixer_->autoNow.find(id); now != mixer_->autoNow.end()) now->second.erase(target);
        if (midiFx) playMidiFx(id, target, nullptr);  // the knob's own value again
    } else if (at != lanes.end()) {
        at->points = std::move(points);
    } else {
        lanes.push_back({target, std::move(points)});
    }
    SessionMixer::push(*this, strip);
    markDirty();
    notify(SessionEvent::Kind::Mixer, strip);
    return true;
}

bool Session::setAutomationEnabled(const std::string& strip, bool on) {
    EditScope editScope(*this, "Automation on/off");
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model) return false;
    if (on == r.model->automationOn()) return true;
    r.model->mode = on ? AutomationMode::Read : AutomationMode::Off;
    SessionMixer::push(*this, strip);
    markDirty();
    notify(SessionEvent::Kind::Mixer, strip);
    return true;
}

std::vector<ParameterValueInfo> Session::parameters(const std::string& strip, int slot) const {
    std::vector<ParameterValueInfo> out;
    SessionMixer::Ref r = SessionMixer::find(const_cast<Session&>(*this), strip);
    if (!r.model || slot < 0 || slot >= static_cast<int>(r.slots.size())) return out;
    for (const auto& info : r.model->paramInfos[static_cast<size_t>(slot)]) {
        auto it = r.model->params.find(paramKey(slot, info.id));
        out.push_back({slot, info, it != r.model->params.end() ? it->second : info.defaultValue});
    }
    return out;
}

std::string Session::parameterText(const std::string& strip, int slot, const std::string& paramId, float value) const {
    const Processor* p = stripSlotProcessor(strip, slot);
    if (!p || !std::isfinite(value)) return {};
    const auto infos = p->parameters();
    for (size_t i = 0; i < infos.size(); ++i)
        if (infos[i].id == paramId) return p->parameterText(static_cast<int>(i), std::clamp(value, infos[i].min, infos[i].max));
    return {};
}

std::vector<ReadoutValueInfo> Session::readouts(const std::string& strip, int slot) const {
    std::vector<ReadoutValueInfo> out;
    const Processor* p = stripSlotProcessor(strip, slot);
    if (!p) return out;
    const auto infos = p->readouts();
    for (size_t i = 0; i < infos.size(); ++i) {
        const float v = p->readout(static_cast<int>(i));
        out.push_back({slot, infos[i], std::isfinite(v) ? v : infos[i].min});
    }
    return out;
}

bool Session::setParameter(const std::string& strip, int slot, const std::string& paramId, float value,
                           std::string& error) {
    EditScope editScope(*this, "Parameter");
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model) {
        error = "no track or bus " + strip;
        return false;
    }
    if (slot < 0 || slot >= static_cast<int>(r.slots.size())) {
        error = "no slot " + std::to_string(slot);
        return false;
    }
    const auto& infos = r.model->paramInfos[static_cast<size_t>(slot)];
    auto it = std::find_if(infos.begin(), infos.end(), [&](const auto& i) { return i.id == paramId; });
    if (it == infos.end()) {
        error = "slot " + std::to_string(slot) + " has no parameter " + paramId;
        return false;
    }
    if (!std::isfinite(value)) {
        error = "not a number";
        return false;
    }
    const auto key = paramKey(slot, paramId);
    const float was = r.model->params.count(key) ? r.model->params[key] : it->defaultValue;
    r.model->params[key] = std::clamp(value, std::min(it->min, it->max), std::max(it->min, it->max));
    handMoved(strip, "param:" + key, r.model->params[key], was);
    SessionMixer::push(*this, strip);
    markDirty();
    notify(SessionEvent::Kind::Mixer, strip, slot);
    return true;
}

int Session::setParameters(const std::string& strip, int slot, const std::map<std::string, float>& values,
                           bool othersToDefault, std::string& error) {
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model) {
        error = "no track or bus " + strip;
        return -1;
    }
    if (slot < 0 || slot >= static_cast<int>(r.slots.size())) {
        error = "no slot " + std::to_string(slot);
        return -1;
    }
    // A device that was just put in the slot may still be loading: the list
    // of parameters is not here yet (or is the last device's). The values
    // are kept with the slot by id and are there when the device arrives.
    if (r.isTrack) {
        const TrackModel* tm = findModel(strip);
        if (tm && static_cast<size_t>(slot) < tm->loading.size() && tm->loading[static_cast<size_t>(slot)] > 0) {
            if (values.empty() && !othersToDefault) return 0;
            EditScope editScope(*this, "Preset");
            const std::string prefix = std::to_string(slot) + ":";
            auto& params = r.model->params;
            if (othersToDefault)
                for (auto it = params.begin(); it != params.end();) it = it->first.rfind(prefix, 0) == 0 ? params.erase(it) : std::next(it);
            int kept = 0;
            for (const auto& [id, value] : values) {
                if (!std::isfinite(value)) continue;
                params[prefix + id] = value;
                ++kept;
            }
            SessionMixer::push(*this, strip);
            markDirty();
            notify(SessionEvent::Kind::Mixer, strip, slot);
            return kept;
        }
    }
    // A copy: setting a parameter may refresh the list it came from.
    const std::vector<ParameterInfo> infos = r.model->paramInfos[static_cast<size_t>(slot)];
    // Nothing to set is no edit: no undo step for it.
    if (infos.empty() || (values.empty() && !othersToDefault)) return 0;
    EditScope editScope(*this, "Preset");
    int named = 0;
    for (const auto& info : infos) {
        const auto it = values.find(info.id);
        if (it == values.end() && !othersToDefault) continue;
        if (it != values.end() && !std::isfinite(it->second)) continue;
        std::string ignored;
        if (setParameter(strip, slot, info.id, it != values.end() ? it->second : info.defaultValue, ignored) && it != values.end())
            ++named;
    }
    return named;
}

namespace {

// Where a value is along its knob's travel, 0..1 (a curved knob by its curve), and back.
float skewOf(const ParameterInfo& info) {
    return info.skewed() ? std::log(0.5f) / std::log((info.mid - info.min) / (info.max - info.min)) : 1.0f;
}
float travelOf(const ParameterInfo& info, float value) {
    return std::pow(std::clamp((value - info.min) / (info.max - info.min), 0.0f, 1.0f), skewOf(info));
}
float valueAt(const ParameterInfo& info, float travel) {
    return info.min + (info.max - info.min) * std::pow(std::clamp(travel, 0.0f, 1.0f), 1.0f / skewOf(info));
}

}  // namespace

std::map<std::string, float> blendedParameters(const std::vector<ParameterValueInfo>& now, const std::map<std::string, float>& preset, float amount) {
    std::map<std::string, float> out;
    amount = std::isfinite(amount) ? std::clamp(amount, 0.0f, 1.0f) : 1.0f;
    for (const auto& p : now) {
        const auto& info = p.info;
        const auto named = preset.find(info.id);
        const float to = named != preset.end() && std::isfinite(named->second) ? std::clamp(named->second, info.min, info.max) : info.defaultValue;
        if (!info.choices.empty() || !(info.max > info.min)) {
            out[info.id] = amount >= 0.5f ? to : p.value;
            continue;
        }
        const float from = travelOf(info, p.value);
        out[info.id] = amount >= 1.0f ? to : valueAt(info, from + (travelOf(info, to) - from) * amount);
    }
    return out;
}

std::map<std::string, float> variedParameters(const std::vector<ParameterValueInfo>& now, float amount, std::uint32_t seed) {
    std::map<std::string, float> out;
    amount = std::isfinite(amount) ? std::clamp(amount, 0.0f, 1.0f) : 0.0f;
    if (amount <= 0.0f) return out;
    // A small generator of its own, so a seed gives the same result everywhere.
    std::uint32_t state = seed * 2654435761u + 0x9e3779b9u;
    auto next = [&state] {  // -1..1
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<float>(state >> 8) / 8388608.0f - 1.0f;
    };
    static const char* const kLoudness[] = {"volume", "level", "gain", "output", "mix"};
    for (const auto& p : now) {
        const auto& info = p.info;
        if (!info.choices.empty() || !(info.max > info.min)) continue;
        std::string name = info.name + " " + info.id;
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        bool loudness = false;
        for (const char* word : kLoudness) loudness = loudness || name.find(word) != std::string::npos;
        if (loudness) continue;
        out[info.id] = valueAt(info, travelOf(info, p.value) + next() * amount);
    }
    return out;
}

int Session::varyParameters(const std::string& strip, int slot, float amount, std::uint32_t seed, std::string& error) {
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model) {
        error = "no track or bus " + strip;
        return -1;
    }
    if (slot < 0 || slot >= static_cast<int>(r.slots.size())) {
        error = "no slot " + std::to_string(slot);
        return -1;
    }
    return setParameters(strip, slot, variedParameters(parameters(strip, slot), amount, seed), false, error);
}

bool Session::copyDevice(const std::string& strip, int slot, DeviceCopy& out) const {
    SessionMixer::Ref r = SessionMixer::find(const_cast<Session&>(*this), strip);
    if (!r.model || slot < 0 || slot >= static_cast<int>(r.slots.size())) return false;
    const auto s = static_cast<size_t>(slot);
    out = {};
    if (r.isTrack) {
        const TrackModel* tm = findModel(strip);
        if (!tm || s >= tm->slots.size()) return false;
        out.spec = tm->slots[s];
    } else {
        out.spec = r.bus->slots[s];
    }
    if (out.spec.empty()) return false;
    if (const Processor* p = stripSlotProcessor(strip, slot)) {
        std::string st = p->saveState();
        if (!st.empty()) out.spec.state = std::move(st);
        out.instrument = p->isInstrument();
    } else {
        out.instrument = r.isTrack && slot == kInstrumentSlot;
    }
    const std::string prefix = std::to_string(slot) + ":";
    for (const auto& [key, value] : r.model->params)
        if (key.rfind(prefix, 0) == 0) out.params[key.substr(prefix.size())] = value;
    if (s < r.model->bypass.size()) out.bypass = r.model->bypass[s];
    if (s < r.model->wet.size()) out.mix = r.model->wet[s];
    return true;
}

bool Session::pasteDevice(const std::string& strip, int slot, const DeviceCopy& copy, std::string& error) {
    if (copy.spec.empty()) {
        error = "nothing to paste";
        return false;
    }
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model) {
        error = "no track or bus " + strip;
        return false;
    }
    if (slot < 0 || slot >= kMaxSlots) {
        error = "slots go up to " + std::to_string(kMaxSlots - 1);
        return false;
    }
    EditScope editScope(*this, "Paste device");
    if (r.isTrack) {
        setSlot(strip, slot, copy.spec);
    } else if (!setBusSlot(strip, slot, copy.spec, error)) {
        return false;
    }
    r = SessionMixer::find(*this, strip);
    StripModel& m = *r.model;
    if (static_cast<size_t>(slot) >= m.bypass.size()) m.fit(static_cast<size_t>(slot) + 1);
    const std::string prefix = std::to_string(slot) + ":";
    for (auto it = m.params.begin(); it != m.params.end();) it = it->first.rfind(prefix, 0) == 0 ? m.params.erase(it) : std::next(it);
    for (const auto& [id, value] : copy.params) m.params[prefix + id] = value;
    m.bypass[static_cast<size_t>(slot)] = copy.bypass;
    m.wet[static_cast<size_t>(slot)] = copy.mix;
    SessionMixer::push(*this, strip);
    markDirty();
    notify(SessionEvent::Kind::Mixer, strip, slot);
    return true;
}

void Session::captureSlotStates() {
    for (auto& m : tracks_)
        for (size_t i = 0; i < m.slots.size(); ++i)
            if (m.processors[i] && !m.slots[i].empty()) {
                std::string st = m.processors[i]->saveState();
                if (!st.empty()) m.slots[i].state = std::move(st);
            }
    auto bus = [](BusModel& b) {
        for (size_t i = 0; i < b.slots.size(); ++i)
            if (b.processors[i] && !b.slots[i].empty()) {
                std::string st = b.processors[i]->saveState();
                if (!st.empty()) b.slots[i].state = std::move(st);
            }
    };
    for (auto& b : mixer_->buses) bus(b);
}

int Session::mixLatency() const { return engine_->mixer().latency(); }

}  // namespace signalbox
