// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Rack.h"

#include "signalbox/Modulator.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <nlohmann/json.hpp>
#include <set>

namespace signalbox {

using nlohmann::json;

namespace {

constexpr int kMaxChannels = 8;
constexpr size_t kMaxMidi = 2048;

int clampMidi(int v, int lo) { return std::clamp(v, lo, 127); }

json slotSpecJson(const SlotSpec& s) {
    json j = {{"kind", s.kind}};
    if (!s.name.empty()) j["name"] = s.name;
    if (!s.path.empty()) j["path"] = s.path;
    if (!s.code.empty()) j["code"] = s.code;
    if (!s.pluginId.empty()) j["pluginId"] = s.pluginId;
    if (s.sandbox) j["sandbox"] = true;
    if (!s.state.empty()) j["state"] = s.state;
    return j;
}

SlotSpec slotSpecFrom(const json& j) {
    SlotSpec s;
    if (!j.is_object()) return s;
    auto str = [&](const char* k) { return j.contains(k) && j[k].is_string() ? j[k].get<std::string>() : std::string(); };
    s.kind = str("kind");
    s.name = str("name");
    s.path = str("path");
    s.code = str("code");
    s.pluginId = str("pluginId");
    s.state = str("state");
    s.sandbox = j.contains("sandbox") && j["sandbox"].is_boolean() && j["sandbox"].get<bool>();
    return s;
}

bool sameSource(const SlotSpec& a, const SlotSpec& b) {
    return a.kind == b.kind && a.name == b.name && a.path == b.path && a.code == b.code && a.pluginId == b.pluginId &&
           a.sandbox == b.sandbox;
}

std::string deviceTitle(const RackSpec::Device& d, const Processor* p) {
    if (!d.spec.name.empty()) return d.spec.name;
    if (p) return p->name();
    return d.spec.kind;
}

ParameterInfo param(std::string id, std::string name, float min, float max, float def) {
    ParameterInfo p;
    p.id = std::move(id);
    p.name = std::move(name);
    p.min = min;
    p.max = max;
    p.defaultValue = def;
    return p;
}

}  // namespace

// ------------------------------------------------------------------ RackSpec

const std::vector<std::string>& RackSpec::modulatorTypes() { return modTypeNames(); }

const RackSpec::Modulator* RackSpec::modulator(const std::string& id) const {
    for (const auto& m : modulators)
        if (m.id == id) return &m;
    return nullptr;
}

RackSpec RackSpec::empty(const std::string& type) {
    RackSpec s;
    s.type = type == "instrument" ? "instrument" : "audio";
    Chain c;
    c.id = s.newId("c");
    c.name = "Chain 1";
    s.chains.push_back(c);
    s.macros.resize(8);
    return s;
}

std::string RackSpec::newId(const char* prefix) {
    std::string id;
    do {
        id = std::string(prefix) + std::to_string(nextId++);
    } while (chain(id) || device(id) || modulator(id));
    return id;
}

const RackSpec::Chain* RackSpec::chain(const std::string& id) const {
    for (const auto& c : chains)
        if (c.id == id) return &c;
    return nullptr;
}
RackSpec::Chain* RackSpec::chain(const std::string& id) {
    return const_cast<Chain*>(static_cast<const RackSpec*>(this)->chain(id));
}
const RackSpec::Device* RackSpec::device(const std::string& id) const {
    for (const auto& c : chains)
        for (const auto& d : c.devices)
            if (d.id == id) return &d;
    return nullptr;
}
RackSpec::Device* RackSpec::device(const std::string& id) {
    return const_cast<Device*>(static_cast<const RackSpec*>(this)->device(id));
}

bool RackSpec::parse(const std::string& text, RackSpec& out, std::string& error) {
    const json j = json::parse(text, nullptr, false);
    if (!j.is_object()) {
        error = "a rack is a JSON object";
        return false;
    }
    RackSpec s;
    s.type = j.contains("type") && j["type"].is_string() ? j["type"].get<std::string>() : std::string("audio");
    if (s.type != "audio" && s.type != "instrument") {
        error = "rack type must be \"audio\" or \"instrument\"";
        return false;
    }
    if (j.contains("nextId") && j["nextId"].is_number_integer()) s.nextId = std::max(1, j["nextId"].get<int>());
    std::set<std::string> ids;
    auto newIdOk = [&](const std::string& id, char prefix) {
        if (id.size() < 2 || id[0] != prefix || id.find_first_not_of("0123456789", 1) != std::string::npos) return false;
        return ids.insert(id).second;
    };
    auto range = [](const json& c, const char* key, int& lo, int& hi, int min) {
        if (!c.contains(key) || !c[key].is_array() || c[key].size() != 2) return;
        if (!c[key][0].is_number() || !c[key][1].is_number()) return;
        lo = clampMidi(c[key][0].get<int>(), min);
        hi = clampMidi(c[key][1].get<int>(), min);
        if (lo > hi) std::swap(lo, hi);
    };
    if (j.contains("chains") && j["chains"].is_array()) {
        if (j["chains"].size() > static_cast<size_t>(kMaxChains)) {
            error = "a rack holds at most " + std::to_string(kMaxChains) + " chains";
            return false;
        }
        for (const auto& cj : j["chains"]) {
            if (!cj.is_object()) continue;
            Chain c;
            c.id = cj.value("id", std::string());
            if (!newIdOk(c.id, 'c')) {
                error = "chain id '" + c.id + "' is missing, repeated or not like c1";
                return false;
            }
            c.name = cj.contains("name") && cj["name"].is_string() ? cj["name"].get<std::string>() : std::string();
            range(cj, "keys", c.keyLo, c.keyHi, 0);
            range(cj, "velocities", c.velLo, c.velHi, 1);
            range(cj, "select", c.selectLo, c.selectHi, 0);
            if (cj.contains("devices") && cj["devices"].is_array()) {
                if (cj["devices"].size() > static_cast<size_t>(kMaxDevices)) {
                    error = "a chain holds at most " + std::to_string(kMaxDevices) + " devices";
                    return false;
                }
                for (const auto& dj : cj["devices"]) {
                    if (!dj.is_object()) continue;
                    Device d;
                    d.id = dj.value("id", std::string());
                    if (!newIdOk(d.id, 'd')) {
                        error = "device id '" + d.id + "' is missing, repeated or not like d1";
                        return false;
                    }
                    d.spec = slotSpecFrom(dj.contains("spec") ? dj["spec"] : json());
                    if (d.spec.empty()) {
                        error = "device " + d.id + " has no kind";
                        return false;
                    }
                    if (d.spec.kind == "rack") {
                        error = "racks inside racks are not supported yet";
                        return false;
                    }
                    c.devices.push_back(std::move(d));
                }
            }
            s.chains.push_back(std::move(c));
        }
    }
    if (j.contains("macros") && j["macros"].is_array()) {
        if (j["macros"].size() > static_cast<size_t>(kMaxMacros)) {
            error = "a rack has at most " + std::to_string(kMaxMacros) + " macros";
            return false;
        }
        for (const auto& mj : j["macros"]) {
            Macro m;
            if (mj.is_object()) {
                m.name = mj.contains("name") && mj["name"].is_string() ? mj["name"].get<std::string>() : std::string();
                if (mj.contains("maps") && mj["maps"].is_array())
                    for (const auto& pj : mj["maps"]) {
                        if (!pj.is_object()) continue;
                        Mapping p;
                        p.device = pj.value("device", std::string());
                        p.param = pj.value("param", std::string());
                        if (pj.contains("min") && pj["min"].is_number()) p.min = pj["min"].get<float>();
                        if (pj.contains("max") && pj["max"].is_number()) p.max = pj["max"].get<float>();
                        if (!std::isfinite(p.min) || !std::isfinite(p.max)) {
                            error = "macro ranges must be numbers";
                            return false;
                        }
                        if (!p.device.empty() && !p.param.empty()) m.maps.push_back(p);
                    }
            }
            s.macros.push_back(std::move(m));
        }
    } else {
        s.macros.resize(8);
    }
    if (s.macros.empty()) s.macros.resize(1);
    if (j.contains("modulators") && j["modulators"].is_array()) {
        if (j["modulators"].size() > static_cast<size_t>(kMaxModulators)) {
            error = "a rack has at most " + std::to_string(kMaxModulators) + " modulators";
            return false;
        }
        for (const auto& mj : j["modulators"]) {
            if (!mj.is_object()) continue;
            Modulator m;
            m.id = mj.value("id", std::string());
            if (!newIdOk(m.id, 'm')) {
                error = "modulator id '" + m.id + "' is missing, repeated or not like m1";
                return false;
            }
            m.type = mj.contains("type") && mj["type"].is_string() ? mj["type"].get<std::string>() : std::string();
            ModType t;
            if (!modTypeFrom(m.type, t)) {
                error = "modulator " + m.id + ": type must be lfo, random, steps, envelope, follower or signal";
                return false;
            }
            m.name = mj.contains("name") && mj["name"].is_string() ? mj["name"].get<std::string>() : std::string();
            if (mj.contains("steps") && mj["steps"].is_number_integer()) m.steps = std::clamp(mj["steps"].get<int>(), 1, kMaxSteps);
            if (mj.contains("targets") && mj["targets"].is_array())
                for (const auto& tj : mj["targets"]) {
                    if (!tj.is_object() || !tj.contains("macro") || !tj["macro"].is_number_integer()) continue;
                    ModTarget mt;
                    mt.macro = tj["macro"].get<int>() - 1;
                    if (mt.macro < 0 || static_cast<size_t>(mt.macro) >= s.macros.size()) {
                        error = "modulator " + m.id + " targets macro " + std::to_string(mt.macro + 1) + ", which the rack doesn't have";
                        return false;
                    }
                    if (tj.contains("amount") && tj["amount"].is_number()) mt.amount = tj["amount"].get<float>();
                    if (!std::isfinite(mt.amount)) {
                        error = "modulator amounts must be numbers";
                        return false;
                    }
                    mt.amount = std::clamp(mt.amount, -1.0f, 1.0f);
                    bool dup = false;
                    for (auto& existing : m.targets)
                        if (existing.macro == mt.macro) {
                            existing.amount = mt.amount;
                            dup = true;
                        }
                    if (!dup) m.targets.push_back(mt);
                }
            s.modulators.push_back(std::move(m));
        }
    }
    // Keep nextId past every id in use.
    for (const auto& id : ids) s.nextId = std::max(s.nextId, std::atoi(id.c_str() + 1) + 1);
    out = std::move(s);
    return true;
}

std::string RackSpec::toJson() const {
    json j = {{"type", type}, {"nextId", nextId}};
    json cs = json::array();
    for (const auto& c : chains) {
        json cj = {{"id", c.id}, {"name", c.name}};
        if (c.keyLo != 0 || c.keyHi != 127) cj["keys"] = {c.keyLo, c.keyHi};
        if (c.velLo != 1 || c.velHi != 127) cj["velocities"] = {c.velLo, c.velHi};
        if (c.selectLo != 0 || c.selectHi != 127) cj["select"] = {c.selectLo, c.selectHi};
        json ds = json::array();
        for (const auto& d : c.devices) ds.push_back({{"id", d.id}, {"spec", slotSpecJson(d.spec)}});
        cj["devices"] = ds;
        cs.push_back(cj);
    }
    j["chains"] = cs;
    json ms = json::array();
    for (const auto& m : macros) {
        json mj = json::object();
        if (!m.name.empty()) mj["name"] = m.name;
        if (!m.maps.empty()) {
            json maps = json::array();
            for (const auto& p : m.maps) maps.push_back({{"device", p.device}, {"param", p.param}, {"min", p.min}, {"max", p.max}});
            mj["maps"] = maps;
        }
        ms.push_back(mj);
    }
    j["macros"] = ms;
    if (!modulators.empty()) {
        json mods = json::array();
        for (const auto& m : modulators) {
            json mj = {{"id", m.id}, {"type", m.type}};
            if (!m.name.empty()) mj["name"] = m.name;
            if (m.type == "steps") mj["steps"] = m.steps;
            json ts = json::array();
            for (const auto& t : m.targets) ts.push_back({{"macro", t.macro + 1}, {"amount", t.amount}});
            mj["targets"] = ts;
            mods.push_back(mj);
        }
        j["modulators"] = mods;
    }
    return j.dump();
}

// ------------------------------------------------------------------ Rack

// What the audio thread plays: built whole on the message thread, swapped in
// with one pointer, and freed once no audio callback can still be using it.
struct Rack::Layout {
    enum class Kind { Macro, Select, ChainVol, ChainPan, ChainOn, DevOn, Inner, Mod };
    struct Route {
        Kind kind = Kind::Inner;
        int a = -1;      // chain index, or macro index
        int b = -1;      // device index in the chain
        int child = -1;  // the device's parameter index
    };
    struct Target {
        int chain, dev, child;
        float min, max;
    };
    struct Dev {
        Processor* p = nullptr;
        int on = -1;  // value index of "<device>.on"
    };
    struct Chain {
        std::vector<Dev> devs;
        int keyLo = 0, keyHi = 127, velLo = 1, velHi = 127, selectLo = 0, selectHi = 127;
        int vol = -1, pan = -1, on = -1;  // value indexes
        float gainL = -1.0f, gainR = -1.0f;  // audio thread: last gains, for smooth changes
    };

    // A modulator: its settings' value indexes and what it moves. The rest
    // is audio-thread state.
    struct Mod {
        ModType type = ModType::Lfo;
        int on = -1, depth = -1, shape = -1, sync = -1, rate = -1, division = -1, phase = -1, smooth = -1, glide = -1;
        int attack = -1, decay = -1, sustain = -1, release = -1, gain = -1, value = -1;
        std::vector<int> steps;
        std::vector<RackSpec::ModTarget> targets;
        // Audio thread.
        ModState st;
        float out = 0.0f;  // last output
    };

    std::vector<Chain> chains;
    std::vector<Mod> mods;
    std::vector<float> macroOffset;  // audio thread: the modulation on each macro now
    std::vector<float> macroApplied; // audio thread: what each macro last sent its targets
    std::vector<int> macroIndex;     // value index of each macro
    std::vector<Route> routes;
    std::unique_ptr<std::atomic<float>[]> values;  // one per parameter, by index
    size_t numValues = 0;
    std::vector<std::vector<Target>> macroTargets;
    int select = -1;
    int latency = 0;
    bool instrument = false;

    float value(int i) const {
        return i >= 0 && static_cast<size_t>(i) < numValues ? values[static_cast<size_t>(i)].load(std::memory_order_relaxed) : 0.0f;
    }
};

Rack::Rack() = default;

Rack::~Rack() {
    // The audio thread is done with this rack by the time it is deleted.
    delete layout_.exchange(nullptr);
    retired_.freeAll();
}

Processor* Rack::device(const std::string& id) const {
    auto it = devices_.find(id);
    return it == devices_.end() ? nullptr : it->second.get();
}

std::vector<ReadoutInfo> Rack::readouts() const {
    std::vector<ReadoutInfo> out;
    for (const auto& c : spec_.chains)
        for (const auto& d : c.devices) {
            const Processor* p = device(d.id);
            if (!p) continue;
            for (auto info : p->readouts()) {
                info.id = d.id + "." + info.id;
                info.name = std::string(p->name()) + ": " + info.name;
                out.push_back(std::move(info));
            }
        }
    return out;
}

float Rack::readout(int index) const {
    if (index < 0) return 0.0f;
    for (const auto& c : spec_.chains)
        for (const auto& d : c.devices) {
            const Processor* p = device(d.id);
            if (!p) continue;
            const int count = static_cast<int>(p->readouts().size());
            if (index < count) return p->readout(index);
            index -= count;
        }
    return 0.0f;
}

bool Rack::apply(const RackSpec& spec, const Load& load, std::string& error) {
    // Check the spec (it may come straight from the API).
    std::string why;
    RackSpec checked;
    if (!RackSpec::parse(spec.toJson(), checked, why)) {
        error = why;
        return false;
    }
    if (layout_.load(std::memory_order_acquire) && checked.type != spec_.type) {
        error = "a rack can't change between audio and instrument; load a new rack";
        return false;
    }
    // Devices: keep the ones that stay, load the new ones.
    std::map<std::string, std::unique_ptr<Processor>> keep;
    std::map<std::string, SlotSpec> keepFrom;
    std::map<std::string, std::string> errors;
    for (const auto& c : spec.chains)
        for (const auto& d : c.devices) {
            auto old = devices_.find(d.id);
            if (old != devices_.end() && old->second && sameSource(loadedFrom_[d.id], d.spec)) {
                keep[d.id] = std::move(old->second);
                keepFrom[d.id] = loadedFrom_[d.id];
                devices_.erase(old);
                continue;
            }
            SlotLoadResult r;
            try {
                r = load ? load(d.spec) : SlotLoadResult{};
            } catch (const std::exception& e) {
                r.error = e.what();
            }
            if (!r.processor) {
                errors[d.id] = r.error.empty() ? "could not load" : r.error;
                continue;
            }
            if (!d.spec.state.empty()) r.processor->loadState(d.spec.state);
            if (prepared_) r.processor->prepare(sampleRate_, maxBlock_);
            keep[d.id] = std::move(r.processor);
            keepFrom[d.id] = d.spec;
        }
    std::vector<std::unique_ptr<Processor>> removed;
    for (auto& [id, p] : devices_)
        if (p) removed.push_back(std::move(p));
    devices_ = std::move(keep);
    loadedFrom_ = std::move(keepFrom);
    errors_ = std::move(errors);

    // Parameters and the audio layout, in the order described in Rack.h.
    auto next = std::make_unique<Layout>();
    std::vector<ParameterInfo> infos;
    std::map<std::string, int> indexOf;
    auto add = [&](ParameterInfo info, Layout::Route route) {
        indexOf[info.id] = static_cast<int>(infos.size());
        infos.push_back(std::move(info));
        next->routes.push_back(route);
        return static_cast<int>(infos.size()) - 1;
    };
    for (size_t m = 0; m < spec.macros.size(); ++m) {
        ParameterInfo p;
        p.id = "macro" + std::to_string(m + 1);
        p.name = spec.macros[m].name.empty() ? "Macro " + std::to_string(m + 1) : spec.macros[m].name;
        p.min = 0.0f;
        p.max = 1.0f;
        p.defaultValue = 0.0f;
        add(p, {Layout::Kind::Macro, static_cast<int>(m)});
    }
    next->select = add(param("select", "Chain select", 0.0f, 127.0f, 0.0f), {Layout::Kind::Select});
    for (size_t m = 0; m < spec.macros.size(); ++m) next->macroIndex.push_back(static_cast<int>(m));
    for (size_t mi = 0; mi < spec.modulators.size(); ++mi) {
        const auto& m = spec.modulators[mi];
        Layout::Mod lm;
        if (!modTypeFrom(m.type, lm.type)) continue;
        lm.targets = m.targets;
        lm.st.seed ^= static_cast<uint32_t>(mi * 2654435761u + 1u);
        const std::string title = m.name.empty() ? std::string(modTypeTitle(lm.type)) + " " + m.id.substr(1) : m.name;
        for (auto& info : modSettings(lm.type, m.steps)) {
            const std::string key = info.id;
            info.id = m.id + "." + key;
            info.name = title + ": " + info.name;
            const int i = add(info, {Layout::Kind::Mod, static_cast<int>(mi)});
            if (key == "on") lm.on = i;
            else if (key == "depth") lm.depth = i;
            else if (key == "shape") lm.shape = i;
            else if (key == "sync") lm.sync = i;
            else if (key == "rate") lm.rate = i;
            else if (key == "division") lm.division = i;
            else if (key == "phase") lm.phase = i;
            else if (key == "smooth") lm.smooth = i;
            else if (key == "glide") lm.glide = i;
            else if (key == "attack") lm.attack = i;
            else if (key == "decay") lm.decay = i;
            else if (key == "sustain") lm.sustain = i;
            else if (key == "release") lm.release = i;
            else if (key == "gain") lm.gain = i;
            else if (key == "value") lm.value = i;
            else if (key[0] == 's') lm.steps.push_back(i);
        }
        next->mods.push_back(std::move(lm));
    }
    next->macroOffset.assign(spec.macros.size(), 0.0f);
    next->macroApplied.assign(spec.macros.size(), -1.0f);
    int latency = 0;
    for (size_t ci = 0; ci < spec.chains.size(); ++ci) {
        const auto& c = spec.chains[ci];
        const int chainIndex = static_cast<int>(ci);
        const std::string cname = c.name.empty() ? "Chain " + std::to_string(ci + 1) : c.name;
        Layout::Chain lc;
        lc.keyLo = c.keyLo;
        lc.keyHi = c.keyHi;
        lc.velLo = c.velLo;
        lc.velHi = c.velHi;
        lc.selectLo = c.selectLo;
        lc.selectHi = c.selectHi;
        lc.vol = add(param(c.id + ".vol", cname + " volume", 0.0f, 2.0f, 1.0f), {Layout::Kind::ChainVol, chainIndex});
        lc.pan = add(param(c.id + ".pan", cname + " pan", -1.0f, 1.0f, 0.0f), {Layout::Kind::ChainPan, chainIndex});
        lc.on = add(param(c.id + ".on", cname + " on", 0.0f, 1.0f, 1.0f), {Layout::Kind::ChainOn, chainIndex});
        int chainLatency = 0;
        for (const auto& d : c.devices) {
            Processor* p = device(d.id);
            if (!p) continue;  // failed to load: the chain passes audio through
            const int devIndex = static_cast<int>(lc.devs.size());
            const std::string title = deviceTitle(d, p);
            Layout::Dev ld;
            ld.p = p;
            ld.on = add(param(d.id + ".on", title + " on", 0.0f, 1.0f, 1.0f), {Layout::Kind::DevOn, chainIndex, devIndex});
            const auto params = p->parameters();
            for (size_t k = 0; k < params.size(); ++k) {
                ParameterInfo info = params[k];
                info.id = d.id + "." + params[k].id;
                info.name = title + ": " + params[k].name;
                add(info, {Layout::Kind::Inner, chainIndex, devIndex, static_cast<int>(k)});
            }
            chainLatency += p->latencySamples();
            lc.devs.push_back(ld);
        }
        latency = std::max(latency, chainLatency);
        next->chains.push_back(std::move(lc));
    }
    next->latency = latency;
    // Macro targets: the device parameters each macro moves.
    next->macroTargets.resize(spec.macros.size());
    for (size_t m = 0; m < spec.macros.size(); ++m)
        for (const auto& map : spec.macros[m].maps) {
            auto it = indexOf.find(map.device + "." + map.param);
            if (it == indexOf.end()) continue;  // device or parameter gone
            const auto& r = next->routes[static_cast<size_t>(it->second)];
            if (r.kind != Layout::Kind::Inner) continue;
            next->macroTargets[m].push_back({r.a, r.b, r.child, map.min, map.max});
        }
    // Values: defaults, then whatever the old layout had for the same ids, so
    // a chain's volume doesn't jump while the mixer catches up.
    next->numValues = infos.size();
    next->values = std::make_unique<std::atomic<float>[]>(infos.size());
    for (size_t i = 0; i < infos.size(); ++i) next->values[i].store(infos[i].defaultValue, std::memory_order_relaxed);
    if (const Layout* old = layout_.load(std::memory_order_acquire))
        for (size_t i = 0; i < infos_.size() && i < old->numValues; ++i) {
            auto it = indexOf.find(infos_[i].id);
            if (it != indexOf.end())
                next->values[static_cast<size_t>(it->second)].store(old->values[i].load(std::memory_order_relaxed),
                                                                     std::memory_order_relaxed);
        }
    spec_ = spec;
    instrument_.store(spec.type == "instrument", std::memory_order_relaxed);
    bool keyed = false;
    for (const auto& c : next->chains)
        for (const auto& d : c.devs) keyed = keyed || (d.p && d.p->takesSidechain());
    takesKey_.store(keyed, std::memory_order_relaxed);
    next->instrument = spec.type == "instrument";
    infos_ = std::move(infos);
    publish(std::move(next), std::move(removed));
    return true;
}

void Rack::publish(std::unique_ptr<Layout> next, std::vector<std::unique_ptr<Processor>> removed) {
    Layout* old = layout_.exchange(next.release(), std::memory_order_acq_rel);
    if (old) retired_.retire(old);
    for (auto& p : removed) retired_.retire(p.release());
    retired_.collect();
}

void Rack::prepare(double sampleRate, int maxBlockSize) {
    sampleRate_ = sampleRate;
    maxBlock_ = std::max(1, maxBlockSize);
    prepared_ = true;
    for (auto& [id, p] : devices_)
        if (p) p->prepare(sampleRate_, maxBlock_);
    chain_.assign(static_cast<size_t>(kMaxChannels), std::vector<float>(static_cast<size_t>(maxBlock_)));
    dry_ = chain_;
    sum_ = chain_;
    midi_.reserve(kMaxMidi);
}

void Rack::reset() {
    for (auto& [id, p] : devices_)
        if (p) p->reset();
}

int Rack::latencySamples() const {
    const Layout* l = layout_.load(std::memory_order_acquire);
    return l ? l->latency : 0;
}

void Rack::applyMacro(Layout& l, int macro, float value) {
    if (macro < 0 || static_cast<size_t>(macro) >= l.macroTargets.size()) return;
    for (const auto& t : l.macroTargets[static_cast<size_t>(macro)]) {
        if (t.chain < 0 || static_cast<size_t>(t.chain) >= l.chains.size()) continue;
        const auto& c = l.chains[static_cast<size_t>(t.chain)];
        if (t.dev < 0 || static_cast<size_t>(t.dev) >= c.devs.size()) continue;
        c.devs[static_cast<size_t>(t.dev)].p->setParameter(t.child, t.min + value * (t.max - t.min));
    }
}

void Rack::setParameter(int index, float value) {
    epoch_.enter();
    Layout* l = layout_.load(std::memory_order_acquire);
    if (l && index >= 0 && static_cast<size_t>(index) < l->numValues) {
        l->values[static_cast<size_t>(index)].store(value, std::memory_order_relaxed);
        const auto& r = l->routes[static_cast<size_t>(index)];
        if (r.kind == Layout::Kind::Macro) {
            const size_t m = static_cast<size_t>(r.a);
            const float offset = m < l->macroOffset.size() ? l->macroOffset[m] : 0.0f;
            const float now = std::clamp(value + offset, 0.0f, 1.0f);
            if (m < l->macroApplied.size()) l->macroApplied[m] = now;
            if (m < static_cast<size_t>(RackSpec::kMaxMacros)) macroNow_[m].store(now, std::memory_order_relaxed);
            applyMacro(*l, r.a, now);
        } else if (r.kind == Layout::Kind::Inner && r.a >= 0 && static_cast<size_t>(r.a) < l->chains.size()) {
            const auto& c = l->chains[static_cast<size_t>(r.a)];
            if (r.b >= 0 && static_cast<size_t>(r.b) < c.devs.size()) c.devs[static_cast<size_t>(r.b)].p->setParameter(r.child, value);
        }
    }
    epoch_.leave();
}

void Rack::process(float* const* audio, int numChannels, int numFrames, std::span<const MidiEvent> midi,
                   const TimeInfo& time) {
    epoch_.enter();
    Layout* l = layout_.load(std::memory_order_acquire);
    const int nch = std::min(numChannels, kMaxChannels);
    const int n = std::min(numFrames, maxBlock_);
    if (!l || chain_.empty() || n <= 0 || nch <= 0) {
        epoch_.leave();
        return;
    }
    const bool instrument = l->instrument;
    // An audio rack with no chains is a wire.
    if (l->chains.empty()) {
        epoch_.leave();
        return;
    }
    if (!l->mods.empty()) runModulators(*l, audio, nch, n, midi, time);
    float* chainPtr[kMaxChannels];
    for (int ch = 0; ch < nch; ++ch) {
        chainPtr[ch] = chain_[static_cast<size_t>(ch)].data();
        std::fill_n(sum_[static_cast<size_t>(ch)].data(), n, 0.0f);
        if (!instrument) std::copy_n(audio[ch], n, dry_[static_cast<size_t>(ch)].data());
    }
    const float select = l->value(l->select);
    for (auto& c : l->chains) {
        const bool on = l->value(c.on) >= 0.5f && select >= static_cast<float>(c.selectLo) - 0.5f &&
                        select <= static_cast<float>(c.selectHi) + 0.5f;
        if (!on) {
            c.gainL = c.gainR = 0.0f;  // fades in when it comes back
            continue;
        }
        for (int ch = 0; ch < nch; ++ch) {
            if (instrument) std::fill_n(chainPtr[ch], n, 0.0f);
            else std::copy_n(dry_[static_cast<size_t>(ch)].data(), n, chainPtr[ch]);
        }
        // An instrument chain only hears the notes in its zones.
        std::span<const MidiEvent> chainMidi = midi;
        if (instrument && (c.keyLo > 0 || c.keyHi < 127 || c.velLo > 1 || c.velHi < 127)) {
            midi_.clear();
            for (const auto& e : midi) {
                if (midi_.size() >= kMaxMidi) break;
                const int type = e.status & 0xF0;
                if (type == 0x80 || type == 0x90 || type == 0xA0) {
                    if (e.data1 < c.keyLo || e.data1 > c.keyHi) continue;
                    if (e.isNoteOn() && (e.data2 < c.velLo || e.data2 > c.velHi)) continue;
                }
                midi_.push_back(e);
            }
            chainMidi = {midi_.data(), midi_.size()};
        }
        for (const auto& d : c.devs) {
            if (l->value(d.on) < 0.5f) continue;  // off: an effect passes audio on, an instrument stays silent
            d.p->setSidechain(key_, keyChannels_);
            d.p->process(chainPtr, nch, n, chainMidi, time);
        }
        // Volume and pan (balance), gliding over the block.
        const float vol = std::max(0.0f, l->value(c.vol));
        const float pan = std::clamp(l->value(c.pan), -1.0f, 1.0f);
        const float gl = vol * (pan > 0.0f ? 1.0f - pan : 1.0f);
        const float gr = vol * (pan < 0.0f ? 1.0f + pan : 1.0f);
        const float startL = c.gainL < 0.0f ? gl : c.gainL, startR = c.gainR < 0.0f ? gr : c.gainR;
        for (int ch = 0; ch < nch; ++ch) {
            const float g0 = nch == 1 ? (startL + startR) * 0.5f : ch % 2 == 0 ? startL : startR;
            const float g1 = nch == 1 ? (gl + gr) * 0.5f : ch % 2 == 0 ? gl : gr;
            float* out = sum_[static_cast<size_t>(ch)].data();
            const float* in = chainPtr[ch];
            const float step = (g1 - g0) / static_cast<float>(n);
            for (int i = 0; i < n; ++i) out[i] += in[i] * (g0 + step * static_cast<float>(i));
        }
        c.gainL = gl;
        c.gainR = gr;
    }
    if (!l->mods.empty()) {
        float peak = 0.0f;
        for (int ch = 0; ch < nch; ++ch)
            for (int i = 0; i < n; ++i) peak = std::max(peak, std::abs(sum_[static_cast<size_t>(ch)][static_cast<size_t>(i)]));
        lastOut_ = peak;
    }
    for (int ch = 0; ch < nch; ++ch) {
        if (instrument) {
            // Instruments add into what is there.
            const float* s = sum_[static_cast<size_t>(ch)].data();
            for (int i = 0; i < n; ++i) audio[ch][i] += s[i];
        } else {
            std::copy_n(sum_[static_cast<size_t>(ch)].data(), n, audio[ch]);
        }
    }
    epoch_.leave();
}

float Rack::macroNow(int macro) const {
    return macro >= 0 && macro < RackSpec::kMaxMacros ? macroNow_[macro].load(std::memory_order_relaxed) : 0.0f;
}

float Rack::modulatorNow(int modulator) const {
    return modulator >= 0 && modulator < RackSpec::kMaxModulators ? modNow_[modulator].load(std::memory_order_relaxed) : 0.0f;
}

// Control rate: once a block. Each modulator makes one value; the macros
// they target move by value * amount * depth on top of their knobs.
void Rack::runModulators(Layout& l, const float* const* in, int nch, int n, std::span<const MidiEvent> midi, const TimeInfo& time) {
    const double sr = time.sampleRate > 0.0 ? time.sampleRate : sampleRate_;
    const double seconds = static_cast<double>(n) / sr;
    const double bpm = time.bpm > 1e-6 ? time.bpm : 120.0;
    const double quarters = seconds * bpm / 60.0;
    // The input level, for followers: the rack's input (audio racks) or what
    // it played last block (instrument racks).
    float level = 0.0f;
    bool levelDone = false;
    auto inputLevel = [&] {
        if (levelDone) return level;
        levelDone = true;
        if (l.instrument) return level = lastOut_;
        for (int ch = 0; ch < nch; ++ch)
            for (int i = 0; i < n; ++i) level = std::max(level, std::abs(in[ch][i]));
        return level;
    };
    ModTime mt;
    mt.seconds = seconds;
    mt.quarters = quarters;
    mt.playing = time.playing;
    mt.quarterPosition = time.quarterPosition;
    mt.meter = time.meter;
    auto val = [&](int i, float fallback) { return i >= 0 ? l.value(i) : fallback; };

    for (size_t mi = 0; mi < l.mods.size(); ++mi) {
        auto& m = l.mods[mi];
        ModValues v;
        v.shape = val(m.shape, v.shape);
        v.sync = val(m.sync, v.sync);
        v.rate = val(m.rate, v.rate);
        v.division = val(m.division, v.division);
        v.phase = val(m.phase, v.phase);
        v.smooth = val(m.smooth, v.smooth);
        v.glide = val(m.glide, v.glide);
        v.attack = val(m.attack, v.attack);
        v.decay = val(m.decay, v.decay);
        v.sustain = val(m.sustain, v.sustain);
        v.release = val(m.release, v.release);
        v.gain = val(m.gain, v.gain);
        v.value = val(m.value, v.value);
        v.numSteps = static_cast<int>(std::min<size_t>(m.steps.size(), kMaxModSteps));
        for (int k = 0; k < v.numSteps; ++k) v.steps[k] = l.value(m.steps[static_cast<size_t>(k)]);
        if (m.type == ModType::Envelope) {
            for (const auto& e : midi) {
                if (e.isNoteOn()) m.st.noteOn();
                else if ((e.status & 0xF0) == 0x80 || ((e.status & 0xF0) == 0x90 && e.data2 == 0)) m.st.noteOff();
            }
        } else if (m.type == ModType::Follower) {
            mt.level = inputLevel();
        }
        const float out = runModulator(m.type, v, m.st, mt);
        m.out = out;
        if (mi < static_cast<size_t>(RackSpec::kMaxModulators)) modNow_[mi].store(out, std::memory_order_relaxed);
    }
    // Sum onto the macros, and send the ones that moved.
    std::fill(l.macroOffset.begin(), l.macroOffset.end(), 0.0f);
    for (const auto& m : l.mods) {
        if (l.value(m.on) < 0.5f) continue;
        const float depth = std::clamp(l.value(m.depth), 0.0f, 1.0f);
        for (const auto& t : m.targets)
            if (t.macro >= 0 && static_cast<size_t>(t.macro) < l.macroOffset.size())
                l.macroOffset[static_cast<size_t>(t.macro)] += m.out * t.amount * depth;
    }
    for (size_t k = 0; k < l.macroOffset.size(); ++k) {
        const float now = std::clamp(l.value(l.macroIndex[k]) + l.macroOffset[k], 0.0f, 1.0f);
        if (k < static_cast<size_t>(RackSpec::kMaxMacros)) macroNow_[k].store(now, std::memory_order_relaxed);
        if (std::abs(now - l.macroApplied[k]) < 1e-5f) continue;
        l.macroApplied[k] = now;
        applyMacro(l, static_cast<int>(k), now);
    }
}

std::string Rack::saveState() const {
    json j = json::object();
    for (const auto& [id, p] : devices_)
        if (p) {
            std::string s = p->saveState();
            if (!s.empty()) j[id] = s;
        }
    return j.empty() ? std::string() : j.dump();
}

void Rack::loadState(const std::string& state) {
    const json j = json::parse(state, nullptr, false);
    if (!j.is_object()) return;
    for (const auto& [id, p] : devices_)
        if (p && j.contains(id) && j[id].is_string()) p->loadState(j[id].get<std::string>());
}

}  // namespace signalbox
