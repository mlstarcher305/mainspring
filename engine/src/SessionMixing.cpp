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
};

ParsedTarget parseTarget(const std::string& t, int numSlots) {
    ParsedTarget p;
    if (t == "gain") p = {AutomationTarget::Gain, 0, {}, true};
    else if (t == "pan") p = {AutomationTarget::Pan, 0, {}, true};
    else if (t == "mute") p = {AutomationTarget::Mute, 0, {}, true};
    else if (t.rfind("send:", 0) == 0 && t.size() == 6 && t[5] >= '0' && t[5] < '0' + kMaxSends)
        p = {AutomationTarget::Send, t[5] - '0', {}, true};
    else if (t.rfind("param:", 0) == 0) {
        const auto colon = t.find(':', 6);
        if (colon != std::string::npos && colon > 6 && colon + 1 < t.size()) {
            const std::string slot = t.substr(6, colon - 6);
            if (std::all_of(slot.begin(), slot.end(), ::isdigit)) {
                const int s = std::atoi(slot.c_str());
                if (s >= 0 && s < numSlots) p = {AutomationTarget::Param, s, t.substr(colon + 1), true};
            }
        }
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
    j["automationOn"] = m.automationOn;
    json lanes = json::array();
    for (const auto& l : m.lanes) {
        json pts = json::array();
        for (const auto& p : l.points) {
            json pj = {{"quarter", p.quarter}, {"value", p.value}};
            if (p.step) pj["step"] = true;
            pts.push_back(pj);
        }
        lanes.push_back({{"target", l.target}, {"points", pts}});
    }
    j["automation"] = lanes;
    j["parameters"] = m.params;
    if (std::any_of(m.bypass.begin(), m.bypass.end(), [](bool b) { return b; })) j["slotBypass"] = m.bypass;
    if (std::any_of(m.wet.begin(), m.wet.end(), [](float w) { return w < 1.0f; })) j["slotMix"] = m.wet;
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
    m.automationOn = j.value("automationOn", true);
    m.lanes.clear();
    if (j.contains("automation") && j["automation"].is_array())
        for (const auto& l : j["automation"]) {
            AutomationLaneInfo lane;
            lane.target = l.value("target", "");
            if (l.contains("points") && l["points"].is_array())
                for (const auto& p : l["points"])
                    lane.points.push_back({p.value("quarter", 0.0), p.value("value", 0.0f), p.value("step", false)});
            std::sort(lane.points.begin(), lane.points.end(),
                      [](const auto& a, const auto& b) { return a.quarter < b.quarter; });
            if (!lane.target.empty()) m.lanes.push_back(std::move(lane));
        }
    m.bypass = {};
    m.wet = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    if (j.contains("slotBypass") && j["slotBypass"].is_array())
        for (size_t i = 0; i < j["slotBypass"].size() && i < m.bypass.size(); ++i)
            m.bypass[i] = j["slotBypass"][i].is_boolean() && j["slotBypass"][i].get<bool>();
    if (j.contains("slotMix") && j["slotMix"].is_array())
        for (size_t i = 0; i < j["slotMix"].size() && i < m.wet.size(); ++i)
            if (j["slotMix"][i].is_number()) m.wet[i] = std::clamp(j["slotMix"][i].get<float>(), 0.0f, 1.0f);
    m.params.clear();
    if (j.contains("parameters") && j["parameters"].is_object())
        for (const auto& [k, v] : j["parameters"].items())
            if (v.is_number()) m.params[k] = v.get<float>();
}

}  // namespace

// ------------------------------------------------------------------ resolving and pushing

SessionMixer::Ref SessionMixer::find(Session& s, const std::string& id) {
    Ref r;
    SessionMixer& mx = *s.mixer_;
    Mixer& engineMixer = s.engine_->mixer();
    auto busRef = [&](BusModel& b) {
        Bus* bus = engineMixer.bus(b.key);
        if (!bus) return;
        r.bus = &b;
        r.model = &b.strip;
        r.mix = &bus->mix;
        for (int i = 0; i < Bus::kInsertSlots; ++i) r.slots.push_back(&bus->insert(i));
        r.clockIndex = b.clock.empty() ? 0 : std::max(0, s.engineClock(b.clock));
    };
    if (id == "master") {
        busRef(mx.master);
        return r;
    }
    for (auto& b : mx.buses)
        if (b.id == id) {
            busRef(b);
            return r;
        }
    const int idx = s.engineTrack(id);
    if (idx < 0) return r;
    Track& t = s.engine_->track(idx);
    r.model = &mx.tracks[id];
    r.mix = &t.mix;
    r.isTrack = true;
    r.slots.push_back(&t.instrument());
    for (int i = 0; i < Track::kInsertSlots; ++i) r.slots.push_back(&t.insert(i));
    r.clockIndex = t.clockIndex();
    return r;
}

void SessionMixer::push(Session& s, const std::string& id) {
    Ref r = find(s, id);
    if (!r.model || !r.mix) return;
    SessionMixer& mx = *s.mixer_;
    Mixer& engineMixer = s.engine_->mixer();
    auto keyOf = [&](const std::string& bus) {
        if (bus == "master" || bus.empty()) return bus.empty() ? -1 : kMasterBus;
        for (const auto& b : mx.buses)
            if (b.id == bus) return b.key;
        return -1;
    };
    StripModel& m = *r.model;
    if (r.isTrack) {
        r.mix->output.store(std::max(kMasterBus, keyOf(m.output)));
        for (int i = 0; i < kMaxSends; ++i) {
            const auto& send = m.sends[static_cast<size_t>(i)];
            const int key = send.bus.empty() || send.bus == "master" ? -1 : keyOf(send.bus);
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
    r.mix->automationOn.store(m.automationOn);
    const int numSlots = static_cast<int>(r.slots.size());
    for (int i = 0; i < numSlots && i < 5; ++i) {
        r.slots[static_cast<size_t>(i)]->setBypass(m.bypass[static_cast<size_t>(i)]);
        r.slots[static_cast<size_t>(i)]->setMix(m.wet[static_cast<size_t>(i)]);
    }
    auto paramIndex = [&](int slot, const std::string& pid) {
        const auto& infos = m.paramInfos[static_cast<size_t>(slot)];
        for (size_t i = 0; i < infos.size(); ++i)
            if (infos[i].id == pid) return static_cast<int>(i);
        return -1;
    };
    auto set = std::make_unique<AutomationSet>();
    for (const auto& lane : m.lanes) {
        const ParsedTarget t = parseTarget(lane.target, numSlots);
        if (!t.ok || lane.points.empty()) continue;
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
}

void SessionMixer::pushAll(Session& s) {
    push(s, "master");
    for (const auto& b : s.mixer_->buses) push(s, b.id);
    for (const auto& t : s.tracks_) push(s, t.id);
}

bool SessionMixer::loadBusSlot(Session& s, BusModel& b, int slot, const SlotSpec& spec, std::string& error) {
    Bus* bus = s.engine_->mixer().bus(b.key);
    if (!bus || slot < 0 || slot >= Bus::kInsertSlots) {
        error = "no such bus slot";
        return false;
    }
    const auto i = static_cast<size_t>(slot);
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
    if (slot < 0 || slot >= kNumSlots) return;
    auto& m = mixer_->tracks[trackId];
    m.paramInfos[static_cast<size_t>(slot)] = p ? p->parameters() : std::vector<ParameterInfo>{};
    SessionMixer::push(*this, trackId);
}

std::string Session::mixerJson() const {
    json j;
    auto busJson = [&](const BusModel& b) {
        json bj = stripJson(b.strip, false);
        bj["id"] = b.id;
        bj["name"] = b.name;
        bj["gain"] = b.gain;
        bj["pan"] = b.pan;
        bj["muted"] = b.muted;
        if (!b.clock.empty()) bj["clock"] = b.clock;
        json slots = json::array();
        for (const auto& s : b.slots) slots.push_back(specJson(s));
        bj["slots"] = slots;
        return bj;
    };
    j["master"] = busJson(mixer_->master);
    j["buses"] = json::array();
    for (const auto& b : mixer_->buses) j["buses"].push_back(busJson(b));
    j["tracks"] = json::object();
    for (const auto& t : tracks_) {
        auto it = mixer_->tracks.find(t.id);
        if (it != mixer_->tracks.end()) j["tracks"][t.id] = stripJson(it->second, true);
    }
    controlsToJson(j);
    return j.dump();
}

void Session::applyMixerJson(const std::string& text) {
    const json j = json::parse(text, nullptr, false);
    SessionMixer& mx = *mixer_;
    Mixer& engineMixer = engine_->mixer();
    const bool freshEngine = mx.appliedTo != engine_.get();
    mx.appliedTo = engine_.get();
    if (freshEngine)
        for (auto& b : mx.buses) b.key = -1;

    auto applyBus = [&](BusModel& b, const json& bj, bool isMaster) {
        b.name = bj.value("name", b.name.empty() ? b.id : b.name);
        b.gain = bj.value("gain", 1.0f);
        b.pan = bj.value("pan", 0.0f);
        b.muted = bj.value("muted", false);
        b.clock = bj.value("clock", "");
        auto keepInfos = b.strip.paramInfos;
        stripFrom(b.strip, bj, false);
        b.strip.paramInfos = keepInfos;
        if (!isMaster) b.strip.output = "master";
        for (int i = 0; i < Bus::kInsertSlots; ++i) {
            SlotSpec spec;
            if (bj.contains("slots") && bj["slots"].is_array() && static_cast<size_t>(i) < bj["slots"].size())
                spec = specFrom(bj["slots"][static_cast<size_t>(i)]);
            if (freshEngine || !sameSpec(spec, b.slots[static_cast<size_t>(i)])) {
                std::string error;
                if (!spec.empty() || !b.slots[static_cast<size_t>(i)].empty()) {
                    if (!SessionMixer::loadBusSlot(*this, b, i, spec, error)) {
                        b.slots[static_cast<size_t>(i)] = spec;  // keep it, with its error
                        notify(SessionEvent::Kind::Error, b.id, i, error);
                    }
                }
            }
        }
    };

    // Buses: keep those still listed, add new ones, drop the rest.
    std::vector<BusModel> next;
    if (j.is_object() && j.contains("buses") && j["buses"].is_array()) {
        for (const auto& bj : j["buses"]) {
            const std::string id = bj.value("id", "");
            if (id.empty() || id == "master") continue;
            auto it = std::find_if(mx.buses.begin(), mx.buses.end(), [&](const BusModel& b) { return b.id == id; });
            BusModel b;
            if (it != mx.buses.end()) {
                b = std::move(*it);
                mx.buses.erase(it);
            } else {
                b.id = id;
            }
            next.push_back(std::move(b));
        }
    }
    for (auto& gone : mx.buses)
        if (gone.key > 0) engineMixer.removeBus(gone.key);
    mx.buses = std::move(next);
    for (auto& b : mx.buses) {
        if (b.key < 0 || !engineMixer.bus(b.key)) {
            b.key = engineMixer.addBus(b.id);
            b.slots = {};
        }
    }
    // Ids like b3: continue numbering after the highest.
    for (const auto& b : mx.buses)
        if (b.id.size() > 1 && b.id[0] == 'b' && std::all_of(b.id.begin() + 1, b.id.end(), ::isdigit))
            mx.busCounter = std::max(mx.busCounter, std::atoi(b.id.c_str() + 1));
    if (freshEngine) mx.master.slots = {};
    applyBus(mx.master, j.is_object() && j.contains("master") ? j["master"] : json::object(), true);
    if (j.is_object() && j.contains("buses") && j["buses"].is_array())
        for (const auto& bj : j["buses"])
            for (auto& b : mx.buses)
                if (b.id == bj.value("id", "")) applyBus(b, bj, false);

    // Tracks.
    std::map<std::string, StripModel> tracks;
    for (const auto& t : tracks_) {
        StripModel m;
        auto old = mx.tracks.find(t.id);
        if (old != mx.tracks.end() && !freshEngine) m.paramInfos = old->second.paramInfos;
        if (j.is_object() && j.contains("tracks") && j["tracks"].contains(t.id)) stripFrom(m, j["tracks"][t.id], true);
        tracks[t.id] = std::move(m);
    }
    mx.tracks = std::move(tracks);
    SessionMixer::pushAll(*this);
    controlsFromJson(j.is_object() ? j : json::object());
}

// ------------------------------------------------------------------ public mixer methods

std::vector<BusInfo> Session::buses() const {
    std::vector<BusInfo> out;
    auto& self = const_cast<Session&>(*this);
    auto info = [&](const BusModel& b) {
        BusInfo i;
        i.id = b.id;
        i.name = b.name;
        i.gain = b.gain;
        i.pan = b.pan;
        i.muted = b.muted;
        i.clock = b.clock.empty() && !clocks_.empty() ? clocks_.front().id : b.clock;
        if (Bus* bus = self.engine_->mixer().bus(b.key)) i.peak = bus->peak.load();
        for (int s = 0; s < Bus::kInsertSlots; ++s) {
            const auto& spec = b.slots[static_cast<size_t>(s)];
            i.slots.push_back({s, spec.kind, spec.name, spec.path, spec.code, spec.pluginId,
                               b.loadedNames[static_cast<size_t>(s)], b.errors[static_cast<size_t>(s)]});
        }
        return i;
    };
    out.push_back(info(mixer_->master));
    for (const auto& b : mixer_->buses) out.push_back(info(b));
    return out;
}

std::string Session::addBus(const std::string& name) {
    EditScope editScope(*this, "Add bus");
    SessionMixer& mx = *mixer_;
    std::string id;
    do {
        id = "b" + std::to_string(++mx.busCounter);
    } while (findModel(id) || std::any_of(mx.buses.begin(), mx.buses.end(), [&](const auto& b) { return b.id == id; }));
    const int key = engine_->mixer().addBus(id);
    if (key < 0) return {};
    BusModel b;
    b.id = id;
    b.name = name.empty() ? "Bus " + std::to_string(mx.busCounter) : name;
    b.key = key;
    mx.buses.push_back(std::move(b));
    SessionMixer::push(*this, id);
    markDirty();
    notify(SessionEvent::Kind::Mixer, id);
    return id;
}

bool Session::removeBus(const std::string& id) {
    EditScope editScope(*this, "Remove bus");
    SessionMixer& mx = *mixer_;
    auto it = std::find_if(mx.buses.begin(), mx.buses.end(), [&](const auto& b) { return b.id == id; });
    if (it == mx.buses.end()) return false;
    engine_->mixer().removeBus(it->key);
    mx.buses.erase(it);
    for (auto& [tid, m] : mx.tracks) {
        bool changed = false;
        if (m.output == id) {
            m.output = "master";
            changed = true;
        }
        for (auto& s : m.sends)
            if (s.bus == id) {
                s = {};
                changed = true;
            }
        if (changed) SessionMixer::push(*this, tid);
    }
    markDirty();
    notify(SessionEvent::Kind::Mixer, id);
    return true;
}

namespace {
BusModel* findBusModel(SessionMixer& mx, const std::string& id) {
    if (id == "master") return &mx.master;
    for (auto& b : mx.buses)
        if (b.id == id) return &b;
    return nullptr;
}
}  // namespace

bool Session::renameBus(const std::string& id, const std::string& name) {
    EditScope editScope(*this, "Rename bus");
    BusModel* b = findBusModel(*mixer_, id);
    if (!b || name.empty()) return false;
    b->name = name;
    markDirty();
    notify(SessionEvent::Kind::Mixer, id);
    return true;
}

bool Session::setBusGain(const std::string& id, float gain) {
    EditScope editScope(*this, "Volume");
    BusModel* b = findBusModel(*mixer_, id);
    if (!b || !(gain >= 0.0f && gain <= 4.0f)) return false;
    b->gain = gain;
    SessionMixer::push(*this, id);
    markDirty();
    notify(SessionEvent::Kind::Mixer, id);
    return true;
}

bool Session::setBusPan(const std::string& id, float pan) {
    EditScope editScope(*this, "Pan");
    BusModel* b = findBusModel(*mixer_, id);
    if (!b || !(pan >= -1.0f && pan <= 1.0f)) return false;
    b->pan = pan;
    SessionMixer::push(*this, id);
    markDirty();
    notify(SessionEvent::Kind::Mixer, id);
    return true;
}

bool Session::setBusMuted(const std::string& id, bool muted) {
    EditScope editScope(*this, "Mute");
    BusModel* b = findBusModel(*mixer_, id);
    if (!b) return false;
    b->muted = muted;
    SessionMixer::push(*this, id);
    markDirty();
    notify(SessionEvent::Kind::Mixer, id);
    return true;
}

bool Session::setBusClock(const std::string& id, const std::string& clock) {
    EditScope editScope(*this, "Bus clock");
    BusModel* b = findBusModel(*mixer_, id);
    if (!b || engineClock(clock) < 0) return false;
    b->clock = clock;
    SessionMixer::push(*this, id);
    markDirty();
    notify(SessionEvent::Kind::Mixer, id);
    return true;
}

bool Session::setBusSlot(const std::string& id, int slot, const SlotSpec& spec, std::string& error) {
    EditScope editScope(*this, "Bus effect");
    BusModel* b = findBusModel(*mixer_, id);
    if (!b) {
        error = "no bus " + id;
        return false;
    }
    if (!SessionMixer::loadBusSlot(*this, *b, slot, spec, error)) return false;
    markDirty();
    notify(SessionEvent::Kind::Mixer, id, slot);
    return true;
}

bool Session::setOutput(const std::string& trackId, const std::string& bus) {
    EditScope editScope(*this, "Output");
    if (!findModel(trackId)) return false;
    if (bus != "master" && !findBusModel(*mixer_, bus)) return false;
    mixer_->tracks[trackId].output = bus;
    SessionMixer::push(*this, trackId);
    markDirty();
    notify(SessionEvent::Kind::Mixer, trackId);
    return true;
}

bool Session::setSend(const std::string& trackId, int index, const std::string& bus, float level, bool preFader) {
    EditScope editScope(*this, "Send");
    if (!findModel(trackId) || index < 0 || index >= kMaxSends) return false;
    if (!bus.empty() && (bus == "master" || !findBusModel(*mixer_, bus))) return false;
    if (!(level >= 0.0f && level <= 4.0f)) return false;
    mixer_->tracks[trackId].sends[static_cast<size_t>(index)] = {bus, level, preFader};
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
    out.id = id;
    out.output = r.isTrack ? r.model->output : (id == "master" ? "" : "master");
    if (r.isTrack) out.sends.assign(r.model->sends.begin(), r.model->sends.end());
    out.automationOn = r.model->automationOn;
    out.automation = r.model->lanes;
    if (r.mix) {
        out.latency = r.mix->latency.load();
        out.gainNow = r.mix->gainNow.load();
        out.panNow = r.mix->panNow.load();
    }
    for (size_t i = 0; i < r.slots.size() && i < 5; ++i) {
        out.slotBypass.push_back(r.model->bypass[i]);
        out.slotMix.push_back(r.model->wet[i]);
    }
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
    r.model->bypass[static_cast<size_t>(slot)] = bypass;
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
    r.model->wet[static_cast<size_t>(slot)] = std::clamp(mix, 0.0f, 1.0f);
    SessionMixer::push(*this, strip);
    markDirty();
    notify(SessionEvent::Kind::Mixer, strip, slot);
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
    EditScope editScope(*this, "Move effect");

    // The new order: the slot at `from` goes to `to`, the ones between shift.
    std::vector<int> order;  // order[newIndex] = oldIndex
    for (int i = 0; i <= last; ++i) order.push_back(i);
    const int moving = order[static_cast<size_t>(from)];
    order.erase(order.begin() + from);
    order.insert(order.begin() + to, moving);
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
    const auto oldInfos = m.paramInfos;
    for (int i = 0; i <= last; ++i) {
        const auto o = static_cast<size_t>(order[static_cast<size_t>(i)]);
        m.bypass[static_cast<size_t>(i)] = oldBypass[o];
        m.wet[static_cast<size_t>(i)] = oldWet[o];
        m.paramInfos[static_cast<size_t>(i)] = oldInfos[o];
    }
    // Parameter values, automation lanes and pinned controls follow their slot.
    auto remap = [&](const std::string& t) -> std::string {
        for (const char* prefix : {"param:", "bypass:", "mix:"}) {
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
        error = "unknown automation target " + target + " (gain, pan, mute, send:N or param:SLOT:ID)";
        return false;
    }
    if (t.target == AutomationTarget::Send && !r.isTrack) {
        error = "only tracks have sends";
        return false;
    }
    float lo = -1e9f, hi = 1e9f;
    switch (t.target) {
        case AutomationTarget::Gain:
        case AutomationTarget::Send: lo = 0.0f; hi = 4.0f; break;
        case AutomationTarget::Pan: lo = -1.0f; hi = 1.0f; break;
        case AutomationTarget::Mute: lo = 0.0f; hi = 1.0f; break;
        case AutomationTarget::Param: break;
    }
    for (const auto& p : points) {
        if (!(p.value >= lo && p.value <= hi) || !std::isfinite(p.quarter) || p.quarter < 0) {
            error = "automation values for " + target + " must be between " + std::to_string(lo) + " and " +
                    std::to_string(hi) + ", at quarters from 0";
            return false;
        }
    }
    std::sort(points.begin(), points.end(), [](const auto& a, const auto& b) { return a.quarter < b.quarter; });
    auto& lanes = r.model->lanes;
    lanes.erase(std::remove_if(lanes.begin(), lanes.end(), [&](const auto& l) { return l.target == target; }),
                lanes.end());
    if (!points.empty()) lanes.push_back({target, std::move(points)});
    SessionMixer::push(*this, strip);
    markDirty();
    notify(SessionEvent::Kind::Mixer, strip);
    return true;
}

bool Session::setAutomationEnabled(const std::string& strip, bool on) {
    EditScope editScope(*this, "Automation on/off");
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model) return false;
    r.model->automationOn = on;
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
    r.model->params[paramKey(slot, paramId)] = std::clamp(value, std::min(it->min, it->max), std::max(it->min, it->max));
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
    bus(mixer_->master);
    for (auto& b : mixer_->buses) bus(b);
}

int Session::mixLatency() const { return engine_->mixer().latency(); }

}  // namespace signalbox
