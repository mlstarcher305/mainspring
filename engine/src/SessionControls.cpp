// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Session: the controls each mixer strip shows (faders and knobs with their
// own units), VCA and link groups, MIDI learn, and meters.
#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>

#include "SessionInternal.h"

namespace signalbox {

using nlohmann::json;

namespace {

bool startsWith(const std::string& s, const char* prefix) { return s.rfind(prefix, 0) == 0; }

ControlSpec spec(const char* id, const std::string& label, const char* kind, const char* unit, float min, float max,
                 float def, float mid = -1.0f, bool main = false) {
    ControlSpec c;
    c.id = id;
    c.label = label;
    c.kind = kind;
    c.unit = unit;
    c.min = min;
    c.max = max;
    c.defaultValue = def;
    c.mid = mid;
    c.target = id;
    c.main = main;
    return c;
}

json specToJson(const ControlSpec& c) {
    json j = {{"id", c.id}, {"label", c.label}, {"kind", c.kind}, {"unit", c.unit}, {"min", c.min}, {"max", c.max},
              {"default", c.defaultValue}, {"target", c.target}};
    if (c.mid >= c.min) j["mid"] = c.mid;
    if (c.main) j["main"] = true;
    return j;
}

ControlSpec specFromJson(const json& j) {
    ControlSpec c;
    c.id = j.value("id", "");
    c.label = j.value("label", "");
    c.kind = j.value("kind", "knob");
    c.unit = j.value("unit", "");
    c.min = j.value("min", 0.0f);
    c.max = j.value("max", 1.0f);
    c.defaultValue = j.value("default", c.min);
    c.mid = j.value("mid", c.min - 1.0f);
    c.target = j.value("target", "");
    c.main = j.value("main", false);
    return c;
}

bool validKind(const std::string& k) { return k == "fader" || k == "knob" || k == "toggle"; }

// Fills in defaults (target, id, label, the main fader) and checks each control.
bool normaliseControls(std::vector<ControlSpec>& list, std::string& error) {
    int mains = 0;
    for (auto& c : list) {
        if (c.target.empty()) c.target = "value:" + c.id;
        if (c.id.empty()) c.id = c.target;
        if (c.label.empty()) c.label = c.id;
        if (!validKind(c.kind) || !(c.max > c.min)) {
            error = "control " + c.id + ": kind must be fader, knob or toggle and max above min";
            return false;
        }
        mains += c.main ? 1 : 0;
    }
    if (mains == 0)
        for (auto& c : list)
            if (c.kind == "fader") {
                c.main = true;
                break;
            }
    return true;
}

}  // namespace

// Private helpers with access to Session's insides.
struct SessionControls {
    enum class Kind { None, Track, Bus, Master, Vca };

    static Kind kindOf(const Session& s, const std::string& id) {
        if (id == "master") return Kind::Master;
        for (const auto& b : s.mixer_->buses)
            if (b.id == id) return Kind::Bus;
        for (const auto& g : s.mixer_->groups)
            if (g.id == id) return g.kind == "vca" ? Kind::Vca : Kind::None;
        return s.engineTrack(id) >= 0 ? Kind::Track : Kind::None;
    }

    static GroupInfo* group(Session& s, const std::string& id) {
        for (auto& g : s.mixer_->groups)
            if (g.id == id) return &g;
        return nullptr;
    }

    static std::string busName(const Session& s, const std::string& id) {
        for (const auto& b : s.mixer_->buses)
            if (b.id == id) return b.name.empty() ? b.id : b.name;
        return id;
    }

    // The controls a track's kind gives its strip, if it declares any.
    static std::vector<ControlSpec> kindControls(const Session& s, const std::string& id) {
        const auto* m = s.findModel(id);
        const TrackKindDef* k = m ? s.kinds_.find(m->kind) : nullptr;
        if (!k || k->controls.empty()) return {};
        const json j = json::parse(k->controls, nullptr, false);
        if (!j.is_array()) return {};
        std::vector<ControlSpec> out;
        for (const auto& c : j) out.push_back(specFromJson(c));
        std::string error;
        if (!normaliseControls(out, error)) return {};
        return out;
    }

    // The controls a strip has before anything is pinned: what code declared
    // for it, else what its track kind declares, else the standard set.
    static std::vector<ControlSpec> base(const Session& s, const std::string& id, Kind k) {
        auto it = s.mixer_->declared.find(id);
        if (it != s.mixer_->declared.end() && !it->second.empty()) return it->second;
        if (k == Kind::Track) {
            auto fromKind = kindControls(s, id);
            if (!fromKind.empty()) return fromKind;
        }
        std::vector<ControlSpec> out;
        out.push_back(spec("gain", "Volume", "fader", "dB", 0.0f, 4.0f, k == Kind::Track ? 0.8f : 1.0f, 1.0f, true));
        if (k != Kind::Vca) out.push_back(spec("pan", "Pan", "knob", "", -1.0f, 1.0f, 0.0f));
        out.push_back(spec("mute", "Mute", "toggle", "", 0.0f, 1.0f, 0.0f));
        if (k == Kind::Track) {
            out.push_back(spec("solo", "Solo", "toggle", "", 0.0f, 1.0f, 0.0f));
            auto m = s.mixer_->tracks.find(id);
            if (m != s.mixer_->tracks.end())
                for (int i = 0; i < kMaxSends; ++i) {
                    const auto& send = m->second.sends[static_cast<size_t>(i)];
                    if (send.bus.empty()) continue;
                    const std::string t = "send:" + std::to_string(i);
                    out.push_back(spec("", "Send " + busName(s, send.bus), "knob", "dB", 0.0f, 4.0f, 1.0f, 1.0f));
                    out.back().id = out.back().target = t;
                }
        }
        return out;
    }

    static std::vector<ControlSpec> all(const Session& s, const std::string& id) {
        const Kind k = kindOf(s, id);
        if (k == Kind::None) return {};
        auto out = base(s, id, k);
        auto p = s.mixer_->pinned.find(id);
        if (p != s.mixer_->pinned.end()) out.insert(out.end(), p->second.begin(), p->second.end());
        return out;
    }

    static const TrackInfo* trackInfo(const SessionState& st, const std::string& id) {
        for (const auto& t : st.tracks)
            if (t.id == id) return &t;
        return nullptr;
    }

    // A control's value now, and whether automation is moving it.
    static float value(Session& s, const std::string& strip, const ControlSpec& c, bool* automated) {
        if (automated) *automated = false;
        const Kind k = kindOf(s, strip);
        const std::string& t = c.target;
        if (k == Kind::Vca) {
            const GroupInfo* g = group(s, strip);
            if (t == "gain") return g->gain;
            if (t == "mute") return g->muted ? 1.0f : 0.0f;
        }
        if (startsWith(t, "port:") || startsWith(t, "value:")) {
            auto st = s.mixer_->values.find(strip);
            if (st != s.mixer_->values.end()) {
                auto v = st->second.find(t);
                if (v != st->second.end()) return v->second;
            }
            return c.defaultValue;
        }
        SessionMixer::Ref r = SessionMixer::find(s, strip);
        bool lane = false;
        if (r.model && r.model->automationOn)
            for (const auto& l : r.model->lanes)
                if (l.target == t && !l.points.empty()) lane = true;
        if (automated) *automated = lane;
        if (startsWith(t, "param:")) {
            const auto colon = t.find(':', 6);
            if (colon == std::string::npos) return c.defaultValue;
            const int slot = std::atoi(t.substr(6, colon - 6).c_str());
            for (const auto& p : s.parameters(strip, slot))
                if (p.info.id == t.substr(colon + 1)) return p.value;
            return c.defaultValue;
        }
        if ((startsWith(t, "bypass:") || startsWith(t, "mix:")) && r.model) {
            const int slot = std::atoi(t.c_str() + t.find(':') + 1);
            if (slot < 0 || slot >= static_cast<int>(r.slots.size())) return c.defaultValue;
            if (t[0] == 'b') return r.model->bypass[static_cast<size_t>(slot)] ? 1.0f : 0.0f;
            return r.model->wet[static_cast<size_t>(slot)];
        }
        if (k == Kind::Track) {
            const int idx = s.engineTrack(strip);
            Track& tr = s.engine_->track(idx);
            if (t == "gain") return lane && r.mix ? r.mix->gainNow.load() : tr.gain.load();
            if (t == "pan") return lane && r.mix ? r.mix->panNow.load() : tr.pan.load();
            if (t == "mute") return tr.muted.load() ? 1.0f : 0.0f;
            if (t == "solo") return tr.solo.load() ? 1.0f : 0.0f;
            if (startsWith(t, "send:") && r.model) {
                const int i = std::atoi(t.c_str() + 5);
                if (i >= 0 && i < kMaxSends) return r.model->sends[static_cast<size_t>(i)].level;
            }
        } else if (r.bus) {
            if (t == "gain") return lane && r.mix ? r.mix->gainNow.load() : r.bus->gain;
            if (t == "pan") return lane && r.mix ? r.mix->panNow.load() : r.bus->pan;
            if (t == "mute") return r.bus->muted ? 1.0f : 0.0f;
        }
        return c.defaultValue;
    }

    // Sets one strip's target, without following groups.
    static bool apply(Session& s, const std::string& strip, const std::string& t, float v, std::string& error) {
        const Kind k = kindOf(s, strip);
        if (k == Kind::Vca) {
            GroupInfo* g = group(s, strip);
            if (t == "gain") g->gain = std::clamp(v, 0.0f, 4.0f);
            else if (t == "mute") g->muted = v >= 0.5f;
            else return fail(error, "a VCA has only gain and mute");
            s.pushVca();
            s.markDirty();
            s.notify(SessionEvent::Kind::Mixer, strip);
            return true;
        }
        if (startsWith(t, "port:") || startsWith(t, "value:")) {
            if (s.controlHook_ && !s.controlHook_(strip, t, v)) return fail(error, "refused by " + t);
            s.mixer_->values[strip][t] = v;
            s.markDirty();
            s.notify(SessionEvent::Kind::Mixer, strip);
            return true;
        }
        if (startsWith(t, "param:")) {
            const auto colon = t.find(':', 6);
            if (colon == std::string::npos) return fail(error, "bad target " + t);
            return s.setParameter(strip, std::atoi(t.substr(6, colon - 6).c_str()), t.substr(colon + 1), v, error);
        }
        if (startsWith(t, "bypass:")) return s.setSlotBypass(strip, std::atoi(t.c_str() + 7), v >= 0.5f, error);
        if (startsWith(t, "mix:")) return s.setSlotMix(strip, std::atoi(t.c_str() + 4), v, error);
        if (k == Kind::Track) {
            if (t == "gain") return s.setGain(strip, v);
            if (t == "pan") return s.setPan(strip, v);
            if (t == "mute") return s.setMuted(strip, v >= 0.5f);
            if (t == "solo") return s.setSolo(strip, v >= 0.5f);
            if (startsWith(t, "send:")) {
                const int i = std::atoi(t.c_str() + 5);
                StripInfo info;
                if (i < 0 || i >= kMaxSends || !s.stripInfo(strip, info) || info.sends[static_cast<size_t>(i)].bus.empty())
                    return fail(error, "send " + t.substr(5) + " is off");
                const auto& send = info.sends[static_cast<size_t>(i)];
                return s.setSend(strip, i, send.bus, std::clamp(v, 0.0f, 4.0f), send.preFader);
            }
        } else if (k == Kind::Bus || k == Kind::Master) {
            if (t == "gain") return s.setBusGain(strip, v);
            if (t == "pan") return s.setBusPan(strip, v);
            if (t == "mute") return s.setBusMuted(strip, v >= 0.5f);
        }
        return fail(error, "this strip has no target " + t);
    }

    static bool fail(std::string& error, const std::string& why) {
        error = why;
        return false;
    }
};

// ------------------------------------------------------------------ controls

std::vector<ControlInfo> Session::controls(const std::string& strip) const {
    auto& self = const_cast<Session&>(*this);
    std::vector<ControlInfo> out;
    const auto specs = SessionControls::all(*this, strip);
    const auto& pinned = mixer_->pinned;
    const auto pin = pinned.find(strip);
    const bool declared = mixer_->declared.count(strip) && !mixer_->declared.at(strip).empty();
    const bool fromKind = !declared && !SessionControls::kindControls(*this, strip).empty();
    for (const auto& c : specs) {
        ControlInfo info;
        info.spec = c;
        info.value = SessionControls::value(self, strip, c, &info.automated);
        info.source = "built-in";
        if (declared) info.source = "declared";
        if (fromKind) info.source = "kind";
        if (pin != pinned.end())
            for (const auto& p : pin->second)
                if (p.id == c.id) info.source = "pinned";
        for (const auto& l : mixer_->learned)
            if (l.strip == strip && l.control == c.id)
                info.learned = "ch" + std::to_string(l.channel) + " cc" + std::to_string(l.cc);
        out.push_back(std::move(info));
    }
    return out;
}

bool Session::setControl(const std::string& strip, const std::string& control, float value, std::string& error) {
    const auto specs = SessionControls::all(*this, strip);
    auto it = std::find_if(specs.begin(), specs.end(), [&](const ControlSpec& c) { return c.id == control; });
    if (it == specs.end()) {
        error = specs.empty() ? "no strip " + strip : "strip " + strip + " has no control " + control;
        return false;
    }
    if (!std::isfinite(value)) {
        error = "not a number";
        return false;
    }
    const ControlSpec& c = *it;
    float v = std::clamp(value, std::min(c.min, c.max), std::max(c.min, c.max));
    if (c.kind == "toggle") v = v >= (c.min + c.max) * 0.5f ? c.max : c.min;
    const std::string& t = c.target;
    const char* label = t == "gain" ? "Volume" : t == "pan" ? "Pan" : startsWith(t, "send:") ? "Send"
                      : startsWith(t, "param:") ? "Parameter" : t == "mute" ? "Mute" : t == "solo" ? "Solo"
                      : startsWith(t, "bypass:") ? "Bypass" : startsWith(t, "mix:") ? "Mix" : "Control";
    if (startsWith(t, "port:") || startsWith(t, "value:")) {
        // Ask the owner first, so a refused value leaves no undo step behind.
        if (controlHook_ && !controlHook_(strip, t, v)) {
            error = "refused by " + t;
            return false;
        }
        EditScope scope(*this, label);
        mixer_->values[strip][t] = v;
        markDirty();
        notify(SessionEvent::Kind::Mixer, strip);
        return true;
    }
    EditScope scope(*this, label);

    // Link groups: the other members follow gain (by the same dB), mute and solo.
    if (t == "gain" || t == "mute" || t == "solo") {
        const float before = SessionControls::value(*this, strip, c, nullptr);
        for (const auto& g : mixer_->groups) {
            if (g.kind != "link" || std::find(g.members.begin(), g.members.end(), strip) == g.members.end()) continue;
            for (const auto& other : g.members) {
                if (other == strip) continue;
                const auto os = SessionControls::all(*this, other);
                auto oc = std::find_if(os.begin(), os.end(), [&](const ControlSpec& x) { return x.target == t; });
                if (oc == os.end()) continue;
                float nv = v;
                if (t == "gain") {
                    const float cur = SessionControls::value(*this, other, *oc, nullptr);
                    if (before <= 1e-6f) continue;  // no ratio from silence
                    nv = std::clamp(cur * v / before, 0.0f, 4.0f);
                }
                std::string ignored;
                SessionControls::apply(*this, other, t, nv, ignored);
            }
        }
    }
    if (!SessionControls::apply(*this, strip, t, v, error)) return false;
    notify(SessionEvent::Kind::Mixer, strip);  // a strip's controls changed, whatever they move
    return true;
}

bool Session::pinControl(const std::string& strip, ControlSpec c, std::string& error) {
    if (SessionControls::kindOf(*this, strip) == SessionControls::Kind::None) {
        error = "no strip " + strip;
        return false;
    }
    if (c.target.empty()) {
        error = "a control needs a target";
        return false;
    }
    if (startsWith(c.target, "param:")) {
        const auto colon = c.target.find(':', 6);
        bool found = false;
        if (colon != std::string::npos)
            for (const auto& p : parameters(strip, std::atoi(c.target.substr(6, colon - 6).c_str())))
                if (p.info.id == c.target.substr(colon + 1)) {
                    found = true;
                    if (c.label.empty()) c.label = p.info.name;
                    if (c.min == 0.0f && c.max == 1.0f) {
                        c.min = p.info.min;
                        c.max = p.info.max;
                        c.defaultValue = p.info.defaultValue;
                    }
                }
        if (!found) {
            error = "no parameter " + c.target + " on " + strip + " (see mixer.parameters)";
            return false;
        }
    } else if (startsWith(c.target, "bypass:") || startsWith(c.target, "mix:")) {
        const bool bypass = c.target[0] == 'b';
        const std::string n = c.target.substr(c.target.find(':') + 1);
        StripInfo info;
        if (!stripInfo(strip, info) || n.empty() || n.find_first_not_of("0123456789") != std::string::npos ||
            std::atoi(n.c_str()) >= static_cast<int>(info.slotMix.size())) {
            error = "no slot " + n + " on " + strip;
            return false;
        }
        if (c.label.empty()) c.label = (bypass ? "Bypass " : "Mix ") + n;
        if (bypass && c.kind == "knob") c.kind = "toggle";
        if (!bypass && c.min == 0.0f && c.max == 1.0f && c.defaultValue == 0.0f) c.defaultValue = 1.0f;
    } else if (!startsWith(c.target, "port:") && !startsWith(c.target, "value:") &&
               !(c.target == "gain" || c.target == "pan" || c.target == "mute" || c.target == "solo" ||
                 startsWith(c.target, "send:"))) {
        error = "unknown target " + c.target +
                " (param:SLOT:ID, bypass:SLOT, mix:SLOT, port:PORT:NAME, value:NAME, gain, pan, mute, solo, send:N)";
        return false;
    }
    if (c.id.empty()) c.id = c.target;
    if (c.label.empty()) c.label = c.target;
    if (!validKind(c.kind)) {
        error = "kind must be fader, knob or toggle";
        return false;
    }
    if (!(c.max > c.min) || !std::isfinite(c.min) || !std::isfinite(c.max)) {
        error = "max must be above min";
        return false;
    }
    c.defaultValue = std::clamp(c.defaultValue, c.min, c.max);
    for (const auto& x : SessionControls::all(*this, strip))
        if (x.id == c.id) {
            error = "strip " + strip + " already has a control " + c.id;
            return false;
        }
    EditScope scope(*this, "Add control");
    mixer_->pinned[strip].push_back(std::move(c));
    markDirty();
    notify(SessionEvent::Kind::Mixer, strip);
    return true;
}

bool Session::unpinControl(const std::string& strip, const std::string& control) {
    auto it = mixer_->pinned.find(strip);
    if (it == mixer_->pinned.end()) return false;
    auto& list = it->second;
    auto c = std::find_if(list.begin(), list.end(), [&](const ControlSpec& x) { return x.id == control; });
    if (c == list.end()) return false;
    EditScope scope(*this, "Remove control");
    list.erase(c);
    if (list.empty()) mixer_->pinned.erase(it);
    markDirty();
    notify(SessionEvent::Kind::Mixer, strip);
    return true;
}

bool Session::declareControls(const std::string& strip, std::vector<ControlSpec> list, std::string& error) {
    if (engineTrack(strip) < 0) {
        error = "only tracks can declare their controls; no track " + strip;
        return false;
    }
    if (!normaliseControls(list, error)) return false;
    mixer_->declared[strip] = std::move(list);
    notify(SessionEvent::Kind::Mixer, strip);
    return true;
}

// ------------------------------------------------------------------ groups

std::vector<GroupInfo> Session::groups() const {
    std::vector<GroupInfo> out = mixer_->groups;
    // Members that no longer exist drop out of the answer.
    for (auto& g : out)
        g.members.erase(std::remove_if(g.members.begin(), g.members.end(),
                                       [&](const std::string& m) {
                                           const auto k = SessionControls::kindOf(*this, m);
                                           return k != SessionControls::Kind::Track && k != SessionControls::Kind::Bus;
                                       }),
                        g.members.end());
    return out;
}

std::string Session::addGroup(const std::string& name, const std::string& kind, const std::vector<std::string>& members,
                              std::string& error) {
    if (kind != "vca" && kind != "link") {
        error = "kind must be vca or link";
        return {};
    }
    for (const auto& m : members) {
        const auto k = SessionControls::kindOf(*this, m);
        if (k != SessionControls::Kind::Track && k != SessionControls::Kind::Bus) {
            error = "no track or bus " + m;
            return {};
        }
    }
    EditScope scope(*this, "Add group");
    GroupInfo g;
    g.id = "g" + std::to_string(++mixer_->groupCounter);
    g.name = name.empty() ? (kind == "vca" ? "VCA " : "Group ") + std::to_string(mixer_->groupCounter) : name;
    g.kind = kind;
    g.members = members;
    g.colour = (mixer_->groupCounter - 1) % 6;
    mixer_->groups.push_back(g);
    pushVca();
    markDirty();
    notify(SessionEvent::Kind::Mixer, g.id);
    return g.id;
}

bool Session::removeGroup(const std::string& id) {
    auto& gs = mixer_->groups;
    auto it = std::find_if(gs.begin(), gs.end(), [&](const GroupInfo& g) { return g.id == id; });
    if (it == gs.end()) return false;
    EditScope scope(*this, "Remove group");
    gs.erase(it);
    mixer_->pinned.erase(id);
    mixer_->learned.erase(std::remove_if(mixer_->learned.begin(), mixer_->learned.end(),
                                         [&](const auto& l) { return l.strip == id; }),
                          mixer_->learned.end());
    pushVca();
    markDirty();
    notify(SessionEvent::Kind::Mixer, id, -1, "removed");
    return true;
}

bool Session::updateGroup(const GroupInfo& in, std::string& error) {
    GroupInfo* g = SessionControls::group(*this, in.id);
    if (!g) {
        error = "no group " + in.id;
        return false;
    }
    for (const auto& m : in.members) {
        const auto k = SessionControls::kindOf(*this, m);
        if (k != SessionControls::Kind::Track && k != SessionControls::Kind::Bus) {
            error = "no track or bus " + m;
            return false;
        }
    }
    EditScope scope(*this, "Edit group");
    g->name = in.name.empty() ? g->name : in.name;
    g->members = in.members;
    g->gain = std::clamp(in.gain, 0.0f, 4.0f);
    g->muted = in.muted;
    g->colour = std::clamp(in.colour, 0, 5);
    pushVca();
    markDirty();
    notify(SessionEvent::Kind::Mixer, in.id);
    return true;
}

void Session::pushVca() {
    auto setFor = [&](const std::string& id) {
        float g = 1.0f;
        for (const auto& grp : mixer_->groups)
            if (grp.kind == "vca" && std::find(grp.members.begin(), grp.members.end(), id) != grp.members.end())
                g *= grp.muted ? 0.0f : grp.gain;
        SessionMixer::Ref r = SessionMixer::find(*this, id);
        if (r.mix) r.mix->vcaGain.store(g);
    };
    for (const auto& t : tracks_) setFor(t.id);
    for (const auto& b : mixer_->buses) setFor(b.id);
}

// ------------------------------------------------------------------ MIDI learn

void Session::learnControl(const std::string& strip, const std::string& control) {
    learning_ = strip.empty() ? std::pair<std::string, std::string>{} : std::make_pair(strip, control);
    notify(SessionEvent::Kind::Mixer, strip);
}

bool Session::unlearnControl(const std::string& strip, const std::string& control) {
    auto& l = mixer_->learned;
    const auto n = l.size();
    l.erase(std::remove_if(l.begin(), l.end(), [&](const auto& x) { return x.strip == strip && x.control == control; }),
            l.end());
    if (l.size() == n) return false;
    markDirty();
    notify(SessionEvent::Kind::Mixer, strip);
    return true;
}

bool Session::handleMidiControl(int channel, int cc, int value) {
    auto& l = mixer_->learned;
    if (!learning_.first.empty()) {
        // One control per CC, one CC per control.
        l.erase(std::remove_if(l.begin(), l.end(),
                               [&](const auto& x) {
                                   return (x.channel == channel && x.cc == cc) ||
                                          (x.strip == learning_.first && x.control == learning_.second);
                               }),
                l.end());
        l.push_back({learning_.first, learning_.second, channel, cc});
        const std::string strip = learning_.first;
        learning_ = {};
        markDirty();
        notify(SessionEvent::Kind::Mixer, strip);
        return true;
    }
    bool moved = false;
    for (const auto& x : std::vector<SessionMixer::Learned>(l)) {
        if (x.channel != channel || x.cc != cc) continue;
        for (const auto& c : SessionControls::all(*this, x.strip)) {
            if (c.id != x.control) continue;
            float v;
            if (c.kind == "toggle") {
                v = value >= 64 ? c.max : c.min;
            } else {
                // Skewed ranges keep their middle at the middle of the knob.
                const float pos = static_cast<float>(std::clamp(value, 0, 127)) / 127.0f;
                if (c.mid > c.min && c.mid < c.max) {
                    const float k = std::log(0.5f) / std::log((c.mid - c.min) / (c.max - c.min));
                    v = c.min + (c.max - c.min) * std::pow(pos, 1.0f / k);
                } else {
                    v = c.min + (c.max - c.min) * pos;
                }
            }
            std::string error;
            moved = setControl(x.strip, x.control, v, error) || moved;
        }
    }
    return moved;
}

// ------------------------------------------------------------------ meters

std::vector<StripMeter> Session::meters() const {
    auto& self = const_cast<Session&>(*this);
    std::vector<StripMeter> out;
    auto add = [&](const std::string& id) {
        SessionMixer::Ref r = SessionMixer::find(self, id);
        if (!r.mix) return;
        StripMeter m;
        m.id = id;
        for (size_t c = 0; c < 2; ++c) {
            m.peak[c] = r.mix->meterPeak[c].load(std::memory_order_relaxed);
            m.rms[c] = r.mix->meterRms[c].load(std::memory_order_relaxed);
        }
        m.clipped = r.mix->clipped.load(std::memory_order_relaxed);
        out.push_back(m);
    };
    for (const auto& t : tracks_) add(t.id);
    for (const auto& b : mixer_->buses) add(b.id);
    add("master");
    return out;
}

LoudnessInfo Session::loudness() const {
    const Loudness& l = engine_->mixer().loudness();
    return {l.momentary(), l.shortTerm(), l.integrated(), l.maxMomentary(), l.maxPeakDb()};
}

void Session::resetMeters() {
    auto clear = [&](const std::string& id) {
        SessionMixer::Ref r = SessionMixer::find(*this, id);
        if (r.mix) r.mix->clipped.store(false);
    };
    for (const auto& t : tracks_) clear(t.id);
    for (const auto& b : mixer_->buses) clear(b.id);
    clear("master");
    engine_->mixer().loudness().reset();
}

// ------------------------------------------------------------------ saving

void Session::controlsToJson(json& j) const {
    json groups = json::array();
    for (const auto& g : mixer_->groups)
        groups.push_back({{"id", g.id}, {"name", g.name}, {"kind", g.kind}, {"members", g.members}, {"gain", g.gain},
                          {"muted", g.muted}, {"colour", g.colour}});
    if (!groups.empty()) j["groups"] = groups;
    json pinned = json::object();
    for (const auto& [strip, list] : mixer_->pinned) {
        json a = json::array();
        for (const auto& c : list) a.push_back(specToJson(c));
        pinned[strip] = a;
    }
    if (!pinned.empty()) j["controls"] = pinned;
    if (!mixer_->values.empty()) j["values"] = mixer_->values;
    json learned = json::array();
    for (const auto& l : mixer_->learned)
        learned.push_back({{"strip", l.strip}, {"control", l.control}, {"channel", l.channel}, {"cc", l.cc}});
    if (!learned.empty()) j["learn"] = learned;
}

void Session::controlsFromJson(const json& j) {
    SessionMixer& mx = *mixer_;
    mx.groups.clear();
    if (j.contains("groups") && j["groups"].is_array())
        for (const auto& gj : j["groups"]) {
            GroupInfo g;
            g.id = gj.value("id", "");
            if (g.id.empty()) continue;
            g.name = gj.value("name", g.id);
            g.kind = gj.value("kind", "vca") == "link" ? "link" : "vca";
            if (gj.contains("members") && gj["members"].is_array())
                for (const auto& m : gj["members"])
                    if (m.is_string()) g.members.push_back(m.get<std::string>());
            g.gain = std::clamp(gj.value("gain", 1.0f), 0.0f, 4.0f);
            g.muted = gj.value("muted", false);
            g.colour = std::clamp(gj.value("colour", 0), 0, 5);
            if (g.id.size() > 1 && g.id[0] == 'g') mx.groupCounter = std::max(mx.groupCounter, std::atoi(g.id.c_str() + 1));
            mx.groups.push_back(std::move(g));
        }
    mx.pinned.clear();
    if (j.contains("controls") && j["controls"].is_object())
        for (const auto& [strip, list] : j["controls"].items())
            if (list.is_array())
                for (const auto& c : list) mx.pinned[strip].push_back(specFromJson(c));
    mx.values.clear();
    if (j.contains("values") && j["values"].is_object())
        for (const auto& [strip, vals] : j["values"].items())
            if (vals.is_object())
                for (const auto& [t, v] : vals.items())
                    if (v.is_number()) mx.values[strip][t] = v.get<float>();
    mx.learned.clear();
    if (j.contains("learn") && j["learn"].is_array())
        for (const auto& l : j["learn"])
            mx.learned.push_back({l.value("strip", ""), l.value("control", ""), std::clamp(l.value("channel", 1), 1, 16),
                                  std::clamp(l.value("cc", 0), 0, 127)});
    pushVca();
}

}  // namespace signalbox
