// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Modulators on mixer strips: the model (kept with the strip and saved in
// the project), its checks, and what it comes to in the engine's mixer.
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "SessionInternal.h"
#include "signalbox/Modulator.h"

using nlohmann::json;

namespace signalbox {

namespace {

// "gain", "pan", "send:N", "param:SLOT:ID" (the slot need not exist yet) or
// "intensity:GROUP" (the intensity of a group of lights, on any strip).
bool routeTargetOk(const std::string& t) {
    if (t == "gain" || t == "pan") return true;
    if (t.rfind("intensity:", 0) == 0) return t.size() > 10 && t.size() <= 26;
    if (t.rfind("send:", 0) == 0) return t.size() == 6 && t[5] >= '0' && t[5] < '0' + kMaxSends;
    if (t.rfind("param:", 0) == 0) {
        const auto colon = t.find(':', 6);
        if (colon == std::string::npos || colon == 6 || colon + 1 >= t.size()) return false;
        return std::all_of(t.begin() + 6, t.begin() + static_cast<long>(colon), ::isdigit) && colon - 6 <= 4;
    }
    return false;
}

bool modIdOk(const std::string& id) {
    return id.size() >= 2 && id.size() <= 6 && id[0] == 'm' && std::all_of(id.begin() + 1, id.end(), ::isdigit);
}

// Checks one modulator and tidies it: settings it does not have are dropped,
// the rest are kept within range.
bool tidy(ModulatorInfo& m, std::string& error) {
    ModType type;
    if (!modTypeFrom(m.type, type)) {
        error = "modulator type must be lfo, random, steps, envelope, follower or signal";
        return false;
    }
    m.steps = std::clamp(m.steps, 1, kMaxModSteps);
    const auto infos = modSettings(type, m.steps);
    std::map<std::string, float> kept;
    for (const auto& [id, value] : m.settings) {
        const auto it = std::find_if(infos.begin(), infos.end(), [&](const ParameterInfo& p) { return p.id == id; });
        if (it == infos.end()) continue;
        if (!std::isfinite(value)) {
            error = "modulator setting " + id + " is not a number";
            return false;
        }
        kept[id] = std::clamp(value, it->min, it->max);
    }
    m.settings = std::move(kept);
    if (type != ModType::Follower && type != ModType::Signal) m.source.clear();
    std::vector<ModRouteInfo> routes;
    for (auto& r : m.routes) {
        if (!routeTargetOk(r.target)) {
            error = "a modulator can move gain, pan, send:N, param:SLOT:ID or intensity:GROUP, not '" + r.target + "'";
            return false;
        }
        if (!std::isfinite(r.amount)) {
            error = "a route's amount is a number from -1 to 1";
            return false;
        }
        r.amount = std::clamp(r.amount, -1.0f, 1.0f);
        const auto same = std::find_if(routes.begin(), routes.end(), [&](const ModRouteInfo& o) { return o.target == r.target; });
        if (same != routes.end()) *same = r;  // one route per target
        else if (r.amount != 0.0f) routes.push_back(r);
    }
    m.routes = std::move(routes);
    return true;
}

}  // namespace

json modulatorsJson(const std::vector<ModulatorInfo>& mods) {
    json out = json::array();
    for (const auto& m : mods) {
        json j = {{"id", m.id}, {"type", m.type}};
        if (!m.name.empty()) j["name"] = m.name;
        if (m.type == "steps") j["steps"] = m.steps;
        if (!m.settings.empty()) j["settings"] = m.settings;
        if (!m.source.empty()) j["source"] = m.source;
        json routes = json::array();
        for (const auto& r : m.routes) routes.push_back({{"target", r.target}, {"amount", r.amount}});
        j["routes"] = routes;
        out.push_back(j);
    }
    return out;
}

bool modulatorsFrom(const json& j, std::vector<ModulatorInfo>& out, int& nextId, std::string& error) {
    out.clear();
    if (!j.is_array()) {
        error = "modulators is a list";
        return false;
    }
    auto str = [](const json& o, const char* k) { return o.contains(k) && o[k].is_string() ? o[k].get<std::string>() : std::string(); };
    for (const auto& mj : j) {
        if (!mj.is_object()) continue;
        if (out.size() >= static_cast<size_t>(kMaxStripMods)) {
            error = "a strip takes at most " + std::to_string(kMaxStripMods) + " modulators";
            return false;
        }
        ModulatorInfo m;
        m.id = str(mj, "id");
        m.type = str(mj, "type");
        m.name = str(mj, "name");
        m.source = str(mj, "source");
        if (mj.contains("steps") && mj["steps"].is_number()) m.steps = static_cast<int>(mj["steps"].get<double>());
        if (mj.contains("settings") && mj["settings"].is_object())
            for (const auto& [k, v] : mj["settings"].items())
                if (v.is_number()) m.settings[k] = v.get<float>();
                else if (v.is_boolean()) m.settings[k] = v.get<bool>() ? 1.0f : 0.0f;
        if (mj.contains("routes") && mj["routes"].is_array())
            for (const auto& rj : mj["routes"])
                if (rj.is_object()) m.routes.push_back({str(rj, "target"), rj.contains("amount") && rj["amount"].is_number() ? rj["amount"].get<float>() : 0.5f});
        if (!m.id.empty() && (!modIdOk(m.id) || std::any_of(out.begin(), out.end(), [&](const ModulatorInfo& o) { return o.id == m.id; }))) {
            error = "modulator id '" + m.id + "' is repeated or not like m1";
            return false;
        }
        if (!tidy(m, error)) return false;
        out.push_back(std::move(m));
    }
    for (const auto& m : out)
        if (!m.id.empty()) nextId = std::max(nextId, std::atoi(m.id.c_str() + 1) + 1);
    for (auto& m : out)
        if (m.id.empty()) m.id = "m" + std::to_string(nextId++);
    return true;
}

std::unique_ptr<ModulationSet> SessionMixer::modulation(Session& s, const Ref& r, const std::string& id) {
    const StripModel& m = *r.model;
    if (m.modulators.empty()) return nullptr;
    auto set = std::make_unique<ModulationSet>();
    const int numSlots = static_cast<int>(r.slots.size());
    for (const auto& info : m.modulators) {
        ModulationSet::Mod mod;
        if (!modTypeFrom(info.type, mod.type)) continue;
        // Defaults, then what the modulator sets.
        mod.values.numSteps = mod.type == ModType::Steps ? info.steps : 0;
        // A setting an automation lane is playing takes the lane's value.
        const auto now = s.mixer_->autoNow.find(id);
        for (const auto& p : modSettings(mod.type, info.steps)) {
            const auto it = info.settings.find(p.id);
            float v = it != info.settings.end() ? it->second : p.defaultValue;
            if (now != s.mixer_->autoNow.end())
                if (const auto lane = now->second.find("mod:" + info.id + ":" + p.id); lane != now->second.end())
                    v = std::clamp(lane->second, p.min, p.max);
            if (p.id == "on") mod.on = v >= 0.5f;
            else if (p.id == "depth") mod.depth = v;
            else mod.values.set(p.id, v);
        }
        if (mod.type == ModType::Follower) {
            const Ref src = info.source.empty() || info.source == id ? r : find(s, info.source);
            if (src.mix) mod.level = src.mix->level;
        } else if (mod.type == ModType::Signal && !info.source.empty()) {
            const auto colon = info.source.find(':');
            const auto* tm = s.findModel(info.source.substr(0, colon));
            const int et = tm ? s.engineTrack(tm->id) : -1;
            if (tm && tm->holdsSignal && et >= 0 && colon != std::string::npos) {
                for (const auto& lane : tm->signal.lanes) {
                    if (lane.id != info.source.substr(colon + 1) || lane.kind != SignalLaneKind::Curve) continue;
                    for (const auto& p : lane.points)
                        mod.curve.push_back({p.quarter, static_cast<float>(p.value), p.step, 0.0f});
                    if (mod.curve.empty()) mod.curve.push_back({0.0, static_cast<float>(lane.defaultValue), true, 0.0f});
                    mod.curveClock = s.engine_->track(et).clockIndex();
                    mod.curveLoop = tm->signal.loop;
                    mod.curveMin = static_cast<float>(lane.min);
                    mod.curveMax = static_cast<float>(lane.max);
                }
            }
        }
        for (const auto& route : info.routes) {
            // A group's intensity is not audio: the signal pump reads this
            // modulator's output (SessionMixer::intensityShifts).
            if (route.target.rfind("intensity:", 0) == 0) continue;
            ModulationSet::Target t;
            t.amount = route.amount;
            if (route.target == "gain") t.target = AutomationTarget::Gain;
            else if (route.target == "pan") t.target = AutomationTarget::Pan;
            else if (route.target.rfind("send:", 0) == 0) {
                if (!r.isTrack) continue;
                t.target = AutomationTarget::Send;
                t.index = route.target[5] - '0';
            } else {
                const auto colon = route.target.find(':', 6);
                const int slot = std::atoi(route.target.substr(6, colon - 6).c_str());
                if (slot < 0 || slot >= numSlots || static_cast<size_t>(slot) >= m.paramInfos.size()) continue;  // nothing there (yet)
                const std::string pid = route.target.substr(colon + 1);
                const auto& infos = m.paramInfos[static_cast<size_t>(slot)];
                const auto it = std::find_if(infos.begin(), infos.end(), [&](const ParameterInfo& p) { return p.id == pid; });
                if (it == infos.end()) continue;
                const int param = static_cast<int>(it - infos.begin());
                int entry = -1;
                for (size_t k = 0; k < set->params.size(); ++k)
                    if (set->params[k].slot == slot && set->params[k].param == param) entry = static_cast<int>(k);
                if (entry < 0) {
                    if (set->params.size() >= static_cast<size_t>(StripMix::kMaxModParams)) continue;
                    const auto hand = m.params.find(std::to_string(slot) + ":" + pid);
                    set->params.push_back({slot, param, hand != m.params.end() ? hand->second : it->defaultValue, it->min, it->max});
                    entry = static_cast<int>(set->params.size()) - 1;
                }
                t.target = AutomationTarget::Param;
                t.index = entry;
            }
            mod.targets.push_back(t);
        }
        set->mods.push_back(std::move(mod));
    }
    return set;
}

void SessionMixer::pushModulationOf(Session& s, const std::string& source) {
    auto uses = [&](const StripModel& m) {
        return std::any_of(m.modulators.begin(), m.modulators.end(), [&](const ModulatorInfo& mod) {
            return mod.source == source || mod.source.rfind(source + ":", 0) == 0;
        });
    };
    for (const auto& t : s.tracks_)
        if (auto it = s.mixer_->tracks.find(t.id); it != s.mixer_->tracks.end() && uses(it->second)) push(s, t.id);
    for (const auto& b : s.mixer_->buses)
        if (uses(b.strip)) push(s, b.id);
}

std::map<std::string, float> SessionMixer::intensityShifts(Session& s) {
    std::map<std::string, float> out;
    auto add = [&](const std::string& id, const StripModel& m) {
        if (m.modulators.empty()) return;
        const StripMix* mix = nullptr;
        bool looked = false;
        for (size_t i = 0; i < m.modulators.size() && i < static_cast<size_t>(kMaxStripMods); ++i) {
            const ModulatorInfo& mod = m.modulators[i];
            for (const auto& route : mod.routes) {
                if (route.target.rfind("intensity:", 0) != 0) continue;
                if (!looked) {
                    mix = find(s, id).mix;
                    looked = true;
                }
                if (!mix) return;  // a vca group: nothing runs its modulators
                const auto on = mod.settings.find("on");
                if (on != mod.settings.end() && on->second < 0.5f) continue;
                const auto depth = mod.settings.find("depth");
                const float d = depth != mod.settings.end() ? std::clamp(depth->second, 0.0f, 1.0f) : 1.0f;
                out[route.target.substr(10)] += mix->modNow[i].load(std::memory_order_relaxed) * d * route.amount;
            }
        }
    };
    for (const auto& t : s.tracks_)
        if (auto it = s.mixer_->tracks.find(t.id); it != s.mixer_->tracks.end()) add(t.id, it->second);
    for (const auto& b : s.mixer_->buses) add(b.id, b.strip);
    return out;
}

// ------------------------------------------------------------------ Session

std::vector<ModulatorInfo> Session::modulators(const std::string& strip) const {
    SessionMixer::Ref r = SessionMixer::find(const_cast<Session&>(*this), strip);
    if (!r.model) return {};
    std::vector<ModulatorInfo> out = r.model->modulators;
    for (size_t i = 0; i < out.size() && i < static_cast<size_t>(kMaxStripMods); ++i)
        if (r.mix) out[i].now = r.mix->modNow[i].load(std::memory_order_relaxed);
    return out;
}

bool Session::setModulators(const std::string& strip, std::vector<ModulatorInfo> mods, std::string& error) {
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model) {
        error = "no track or group " + strip;
        return false;
    }
    int nextId = r.model->nextModId;
    std::vector<ModulatorInfo> tidied;
    if (!modulatorsFrom(modulatorsJson(mods), tidied, nextId, error)) return false;
    const std::string self = r.bus ? r.bus->id : strip;
    for (const auto& m : tidied)
        for (const auto& route : m.routes) {
            if (route.target.rfind("intensity:", 0) != 0) continue;
            if (!mixer_->group(route.target.substr(10))) {
                error = "no group " + route.target.substr(10) + " (intensity:GROUP moves the intensity of a group of lights)";
                return false;
            }
            if (!r.mix) {
                error = "a vca group runs no modulators; put this one on a track or a group that carries sound";
                return false;
            }
        }
    for (const auto& m : tidied) {
        if (m.source.empty()) continue;
        if (m.type == "follower") {
            if (!SessionMixer::find(*this, m.source).mix) {
                error = "no track or group " + m.source + " for the follower to listen to";
                return false;
            }
        } else {
            const auto colon = m.source.find(':');
            const TrackModel* tm = findModel(m.source.substr(0, colon));
            const bool lane = tm && tm->holdsSignal && colon != std::string::npos &&
                              std::any_of(tm->signal.lanes.begin(), tm->signal.lanes.end(), [&](const SignalLane& l) {
                                  return l.id == m.source.substr(colon + 1) && l.kind == SignalLaneKind::Curve;
                              });
            if (!lane) {
                error = "no curve lane '" + m.source + "' (a signal modulator follows TRACK:LANE of a signal track)";
                return false;
            }
        }
    }
    EditScope editScope(*this, "Modulation");
    r.model->modulators = std::move(tidied);
    r.model->nextModId = nextId;
    // Lanes and strip controls of a modulator that is gone go with it.
    auto gone = [&](const std::string& target) {
        if (target.rfind("mod:", 0) != 0) return false;
        ParameterInfo info;
        float value = 0.0f;
        return !modTarget(strip, target, info, value);
    };
    std::erase_if(r.model->lanes, [&](const auto& l) { return gone(l.target); });
    std::erase_if(r.model->overridden, [&](const auto& t) { return gone(t); });
    if (auto now = mixer_->autoNow.find(self); now != mixer_->autoNow.end())
        std::erase_if(now->second, [&](const auto& v) { return gone(v.first); });
    if (auto pinned = mixer_->pinned.find(self); pinned != mixer_->pinned.end())
        std::erase_if(pinned->second, [&](const auto& c) { return gone(c.target); });
    SessionMixer::push(*this, strip);
    markDirty();
    notify(SessionEvent::Kind::Mixer, self);
    return true;
}

std::string Session::addModulator(const std::string& strip, const std::string& type, std::string& error) {
    auto mods = modulators(strip);
    ModulatorInfo m;
    m.type = type;
    mods.push_back(m);
    if (!setModulators(strip, std::move(mods), error)) return {};
    return modulators(strip).back().id;
}

bool Session::removeModulator(const std::string& strip, const std::string& id, std::string& error) {
    auto mods = modulators(strip);
    const auto it = std::find_if(mods.begin(), mods.end(), [&](const ModulatorInfo& m) { return m.id == id; });
    if (it == mods.end()) {
        error = "no modulator " + id + " on " + strip;
        return false;
    }
    mods.erase(it);
    return setModulators(strip, std::move(mods), error);
}

bool Session::setModulatorSetting(const std::string& strip, const std::string& id, const std::string& setting, float value,
                                  std::string& error) {
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model) {
        error = "no track or group " + strip;
        return false;
    }
    const auto it = std::find_if(r.model->modulators.begin(), r.model->modulators.end(), [&](const ModulatorInfo& m) { return m.id == id; });
    if (it == r.model->modulators.end()) {
        error = "no modulator " + id + " on " + strip;
        return false;
    }
    ModType type = ModType::Lfo;
    modTypeFrom(it->type, type);
    const auto infos = modSettings(type, it->steps);
    const auto info = std::find_if(infos.begin(), infos.end(), [&](const ParameterInfo& p) { return p.id == setting; });
    if (info == infos.end() || !std::isfinite(value)) {
        error = "a " + it->type + " modulator has no setting '" + setting + "'";
        return false;
    }
    // Like a device's parameter: no undo step of its own.
    const auto had = it->settings.find(setting);
    const float was = had != it->settings.end() ? had->second : info->defaultValue;
    it->settings[setting] = std::clamp(value, info->min, info->max);
    // A lane of this setting is written to, or steps back until re-enabled, as for any control moved by hand.
    handMoved(strip, "mod:" + id + ":" + setting, it->settings[setting], was);
    SessionMixer::push(*this, strip);
    markDirty();
    notify(SessionEvent::Kind::Mixer, r.bus ? r.bus->id : strip);
    return true;
}

bool Session::modTarget(const std::string& strip, const std::string& target, ParameterInfo& info, float& value,
                        std::string* modName) const {
    if (target.rfind("mod:", 0) != 0) return false;
    const auto colon = target.find(':', 4);
    if (colon == std::string::npos || colon == 4 || colon + 1 >= target.size()) return false;
    const std::string id = target.substr(4, colon - 4), setting = target.substr(colon + 1);
    const SessionMixer::Ref r = SessionMixer::find(const_cast<Session&>(*this), strip);
    if (!r.model) return false;
    const auto it = std::find_if(r.model->modulators.begin(), r.model->modulators.end(), [&](const ModulatorInfo& m) { return m.id == id; });
    if (it == r.model->modulators.end()) return false;
    ModType type = ModType::Lfo;
    if (!modTypeFrom(it->type, type)) return false;
    for (const auto& p : modSettings(type, it->steps))
        if (p.id == setting) {
            info = p;
            const auto v = it->settings.find(setting);
            value = v != it->settings.end() ? v->second : p.defaultValue;
            if (modName) *modName = !it->name.empty() ? it->name : it->type + " " + it->id.substr(1);
            return true;
        }
    return false;
}

bool Session::routeModulator(const std::string& strip, const std::string& id, const std::string& target, float amount,
                             std::string& error) {
    auto mods = modulators(strip);
    const auto it = std::find_if(mods.begin(), mods.end(), [&](const ModulatorInfo& m) { return m.id == id; });
    if (it == mods.end()) {
        error = "no modulator " + id + " on " + strip;
        return false;
    }
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (target.rfind("send:", 0) == 0 && !r.isTrack) {
        error = "groups have no sends";
        return false;
    }
    if (target.rfind("param:", 0) == 0 && amount != 0.0f) {
        const auto colon = target.find(':', 6);
        const int slot = colon == std::string::npos ? -1 : std::atoi(target.substr(6, colon - 6).c_str());
        const bool found = slot >= 0 && static_cast<size_t>(slot) < r.model->paramInfos.size() &&
                           std::any_of(r.model->paramInfos[static_cast<size_t>(slot)].begin(), r.model->paramInfos[static_cast<size_t>(slot)].end(),
                                       [&](const ParameterInfo& p) { return p.id == target.substr(colon + 1); });
        if (!found) {
            error = "no parameter " + target + " on " + strip;
            return false;
        }
    }
    const auto route = std::find_if(it->routes.begin(), it->routes.end(), [&](const ModRouteInfo& o) { return o.target == target; });
    if (route != it->routes.end()) it->routes.erase(route);
    it->routes.push_back({target, amount});  // amount 0 is dropped by the check
    return setModulators(strip, std::move(mods), error);
}

}  // namespace signalbox
