// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Session: the controls each mixer strip shows (faders and knobs with their
// own units), groups, MIDI learn, and meters.
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <nlohmann/json.hpp>

#include "SessionInternal.h"

#include <cctype>
#include <cmath>

namespace signalbox {

using nlohmann::json;

namespace {

bool startsWith(const std::string& s, const char* prefix) { return s.rfind(prefix, 0) == 0; }

ControlSpec spec(const char* id, const std::string& label, const char* kind, const char* unit, float min, float max,
                 float def, float mid = kNoMid, bool main = false) {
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
    if (c.skewed()) j["mid"] = c.mid;
    if (c.plain) j["plain"] = true;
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
    c.mid = j.value("mid", kNoMid);
    c.plain = j.value("plain", false);
    c.target = j.value("target", "");
    c.main = j.value("main", false);
    return c;
}

bool validKind(const std::string& k) { return k == "fader" || k == "knob" || k == "toggle" || k == "meter"; }

// Fills in defaults (target, id, label, the main fader) and checks each control.
bool normaliseControls(std::vector<ControlSpec>& list, std::string& error) {
    int mains = 0;
    for (auto& c : list) {
        if (c.target.empty()) c.target = "value:" + c.id;
        if (c.id.empty()) c.id = c.target;
        if (c.label.empty()) c.label = c.id;
        if (!validKind(c.kind) || !(c.max > c.min)) {
            error = "control " + c.id + ": kind must be fader, knob, toggle or meter and max above min";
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
    enum class Kind { None, Track, Bus, Vca };

    static Kind kindOf(const Session& s, const std::string& id) {
        if (const BusModel* b = s.mixer_->group(id)) return b->mode == "vca" ? Kind::Vca : Kind::Bus;
        return s.engineTrack(id) >= 0 ? Kind::Track : Kind::None;
    }

    static BusModel* group(Session& s, const std::string& id) { return s.mixer_->group(id); }

    // "master" names the main group.
    static std::string canon(const Session& s, const std::string& id) {
        const BusModel* b = id == "master" ? s.mixer_->group(id) : nullptr;
        return b ? b->id : id;
    }

    static std::string busName(const Session& s, const std::string& id) {
        const BusModel* b = s.mixer_->group(id);
        return b ? (b->name.empty() ? b->id : b->name) : id;
    }

    // What the tracks inside a group hold, at any depth.
    static void holds(const Session& s, const std::string& g, bool& audio, bool& signal) {
        audio = signal = false;
        const BusModel* b = s.mixer_->group(g);
        if (!b) return;
        for (const auto& t : s.tracks_) {
            if (!s.mixer_->inside(t.id, b->id)) continue;
            (t.holdsSignal ? signal : audio) = true;
        }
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
        // Groups show what their contents need: a dB fader for sound, an
        // intensity for signals (lights, motors), both when they hold both.
        bool audio = true, signal = false;
        if (k == Kind::Bus || k == Kind::Vca) {
            holds(s, id, audio, signal);
            if (!audio && !signal) audio = true;  // empty: a return for sends
        }
        if (audio) {
            out.push_back(spec("gain", "Volume", "fader", "dB", 0.0f, 4.0f, k == Kind::Track ? 0.8f : 1.0f, 1.0f, true));
            if (k != Kind::Vca) out.push_back(spec("pan", "Pan", "knob", "", -1.0f, 1.0f, 0.0f));
        }
        if (signal) {
            out.push_back(spec("intensity", "Intensity", audio ? "knob" : "fader", "%", 0.0f, 1.0f, 1.0f, kNoMid, !audio));
        }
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
        SessionMixer::Ref r = SessionMixer::find(s, strip);
        bool lane = false;
        if (r.model && r.model->automationOn() && !r.model->overridden.count(t))
            for (const auto& l : r.model->lanes)
                if (l.target == t && !l.points.empty()) lane = true;
        if (automated) *automated = lane;
        // Lanes set from the message thread (intensity, mix, bypass, ports,
        // values) show what they last set.
        if (lane) {
            auto now = s.mixer_->autoNow.find(strip);
            if (now != s.mixer_->autoNow.end()) {
                auto v = now->second.find(t);
                if (v != now->second.end()) return v->second;
            }
        }
        if (k == Kind::Vca || k == Kind::Bus) {
            const BusModel* g = group(s, strip);
            if (t == "intensity") return g->intensity;
            if (k == Kind::Vca && t == "gain") return g->gain;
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
        if (startsWith(t, "param:")) {
            const auto colon = t.find(':', 6);
            if (colon == std::string::npos) return c.defaultValue;
            const int slot = std::atoi(t.substr(6, colon - 6).c_str());
            for (const auto& p : s.parameters(strip, slot))
                if (p.info.id == t.substr(colon + 1)) return p.value;
            return c.defaultValue;
        }
        if (startsWith(t, "midifx:")) {
            // A parameter of an effect in the track's MIDI-effect chain.
            const auto colon = t.find(':', 7);
            if (colon == std::string::npos) return c.defaultValue;
            const int index = std::atoi(t.substr(7, colon - 7).c_str());
            const auto chain = s.midiEffects(strip);
            if (index < 0 || index >= static_cast<int>(chain.size())) return c.defaultValue;
            for (const auto& p : chain[static_cast<size_t>(index)].params)
                if (p.info.id == t.substr(colon + 1)) return p.value;
            return c.defaultValue;
        }
        if (startsWith(t, "mod:")) {
            // A setting of one of the strip's own modulators.
            ParameterInfo info;
            float value = c.defaultValue;
            return s.modTarget(strip, t, info, value) ? value : c.defaultValue;
        }
        if (startsWith(t, "readout:")) {
            // What a device shows (a meter): read from the device, never set.
            const auto colon = t.find(':', 8);
            if (colon == std::string::npos) return c.defaultValue;
            for (const auto& m : s.readouts(strip, std::atoi(t.substr(8, colon - 8).c_str())))
                if (m.info.id == t.substr(colon + 1)) return std::clamp(m.value, c.min, c.max);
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
        if (k == Kind::Vca || k == Kind::Bus) {
            BusModel* g = group(s, strip);
            if (t == "intensity") {
                const float was = g->intensity;
                g->intensity = std::clamp(v, 0.0f, 1.0f);
                s.handMoved(g->id, t, g->intensity, was);
                s.markDirty();
                s.notify(SessionEvent::Kind::Mixer, g->id);
                return true;
            }
            if (k == Kind::Vca) {
                if (t == "gain") g->gain = std::clamp(v, 0.0f, 4.0f);
                else if (t == "mute") g->muted = v >= 0.5f;
                else return fail(error, "a vca group has only gain, intensity and mute");
                SessionMixer::pushRouting(s);
                s.markDirty();
                s.notify(SessionEvent::Kind::Mixer, g->id);
                return true;
            }
        }
        if (startsWith(t, "port:") || startsWith(t, "value:")) {
            if (s.controlHook_ && !s.controlHook_(strip, t, v)) return fail(error, "refused by " + t);
            auto& slotV = s.mixer_->values[strip];
            const float was = slotV.count(t) ? slotV[t] : v;
            slotV[t] = v;
            s.handMoved(strip, t, v, was);
            s.markDirty();
            s.notify(SessionEvent::Kind::Mixer, strip);
            return true;
        }
        if (startsWith(t, "param:")) {
            const auto colon = t.find(':', 6);
            if (colon == std::string::npos) return fail(error, "bad target " + t);
            return s.setParameter(strip, std::atoi(t.substr(6, colon - 6).c_str()), t.substr(colon + 1), v, error);
        }
        if (startsWith(t, "midifx:")) {
            const auto colon = t.find(':', 7);
            if (colon == std::string::npos) return fail(error, "bad target " + t);
            return s.setMidiEffectParameter(strip, std::atoi(t.substr(7, colon - 7).c_str()), t.substr(colon + 1), v, error);
        }
        if (startsWith(t, "mod:")) {
            const auto colon = t.find(':', 4);
            if (colon == std::string::npos) return fail(error, "bad target " + t);
            return s.setModulatorSetting(strip, t.substr(4, colon - 4), t.substr(colon + 1), v, error);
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
        } else if (k == Kind::Bus) {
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

std::vector<ControlInfo> Session::controls(const std::string& stripIn) const {
    const std::string strip = SessionControls::canon(*this, stripIn);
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
                info.learned = l.osc.empty() ? "ch" + std::to_string(l.channel) + " cc" + std::to_string(l.cc) : "osc " + l.osc;
        out.push_back(std::move(info));
    }
    return out;
}

bool Session::setControl(const std::string& stripIn, const std::string& control, float value, std::string& error) {
    const std::string strip = SessionControls::canon(*this, stripIn);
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
    if (c.kind == "meter") {
        error = control + " is a meter: it shows what a device reads and cannot be set";
        return false;
    }
    float v = std::clamp(value, std::min(c.min, c.max), std::max(c.min, c.max));
    if (c.kind == "toggle") v = v >= (c.min + c.max) * 0.5f ? c.max : c.min;
    const std::string& t = c.target;
    const char* label = t == "gain" ? "Volume" : t == "pan" ? "Pan" : startsWith(t, "send:") ? "Send"
                      : startsWith(t, "param:") || startsWith(t, "midifx:") ? "Parameter" : startsWith(t, "mod:") ? "Modulator" : t == "mute" ? "Mute" : t == "solo" ? "Solo"
                      : startsWith(t, "bypass:") ? "Bypass" : startsWith(t, "mix:") ? "Mix" : "Control";
    if (startsWith(t, "port:") || startsWith(t, "value:")) {
        // Ask the owner first, so a refused value leaves no undo step behind.
        if (controlHook_ && !controlHook_(strip, t, v)) {
            error = "refused by " + t;
            return false;
        }
        EditScope scope(*this, label);
        auto& slotV = mixer_->values[strip];
        const float was = slotV.count(t) ? slotV[t] : c.defaultValue;
        slotV[t] = v;
        handMoved(strip, t, v, was);
        markDirty();
        notify(SessionEvent::Kind::Mixer, strip);
        return true;
    }
    EditScope scope(*this, label);

    // Link groups: the other members follow gain (by the same dB), mute and solo.
    if (t == "gain" || t == "mute" || t == "solo") {
        const float before = SessionControls::value(*this, strip, c, nullptr);
        const BusModel* g = mixer_->group(mixer_->outputOf(strip));
        if (g && g->link) {
            for (const auto& other : mixer_->children(*this, g->id)) {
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

bool Session::pinControl(const std::string& stripIn, ControlSpec c, std::string& error) {
    const std::string strip = SessionControls::canon(*this, stripIn);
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
                        const bool own = c.skewed();
                        const float mid = c.mid;
                        c.rangeFrom(p.info);
                        c.max = p.info.max;
                        if (own) c.mid = mid;
                    }
                }
        if (!found) {
            error = "no parameter " + c.target + " on " + strip + " (see mixer.parameters)";
            return false;
        }
    } else if (startsWith(c.target, "midifx:")) {
        // A parameter of a MIDI effect (an arpeggiator's rate), by the effect's place in the chain.
        const auto colon = c.target.find(':', 7);
        const auto chain = midiEffects(strip);
        const std::string n = colon == std::string::npos ? std::string() : c.target.substr(7, colon - 7);
        const int index = n.empty() || n.find_first_not_of("0123456789") != std::string::npos ? -1 : std::atoi(n.c_str());
        bool found = false;
        if (index >= 0 && index < static_cast<int>(chain.size()))
            for (const auto& p : chain[static_cast<size_t>(index)].params)
                if (p.info.id == c.target.substr(colon + 1)) {
                    found = true;
                    if (c.label.empty()) c.label = p.info.name;
                    if (c.min == 0.0f && c.max == 1.0f) c.rangeFrom(p.info);
                }
        if (!found) {
            error = "no MIDI-effect parameter " + c.target + " on " + strip + " (see midifx.list)";
            return false;
        }
    } else if (startsWith(c.target, "mod:")) {
        // A setting of one of the strip's modulators (an LFO's rate).
        ParameterInfo info;
        float value = 0.0f;
        std::string mod;
        if (!modTarget(strip, c.target, info, value, &mod)) {
            error = "no modulator setting " + c.target + " on " + strip + " (see mixer.modulators)";
            return false;
        }
        if (c.label.empty()) c.label = mod + ": " + info.name;
        if (c.min == 0.0f && c.max == 1.0f) c.rangeFrom(info);
    } else if (startsWith(c.target, "readout:")) {
        // A meter: one of the readouts of the device in that slot.
        const auto colon = c.target.find(':', 8);
        bool found = false;
        if (colon != std::string::npos)
            for (const auto& m : readouts(strip, std::atoi(c.target.substr(8, colon - 8).c_str())))
                if (m.info.id == c.target.substr(colon + 1)) {
                    found = true;
                    if (c.label.empty()) c.label = m.info.name;
                    if (c.unit.empty()) c.unit = m.info.unit;
                    c.min = m.info.min;
                    c.max = m.info.max > m.info.min ? m.info.max : m.info.min + 1.0f;
                    c.defaultValue = c.min <= 0.0f && c.max >= 0.0f ? 0.0f : c.min;
                }
        if (!found) {
            error = "no readout " + c.target + " on " + strip + " (see mixer.readouts)";
            return false;
        }
        c.kind = "meter";
        c.main = false;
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
                 c.target == "intensity" || startsWith(c.target, "send:"))) {
        error = "unknown target " + c.target +
                " (param:SLOT:ID, midifx:INDEX:ID, mod:ID:SETTING, readout:SLOT:ID, bypass:SLOT, mix:SLOT, port:PORT:NAME, value:NAME, gain, pan, mute, solo, intensity, send:N)";
        return false;
    }
    if (c.id.empty()) c.id = c.target;
    if (c.label.empty()) c.label = c.target;
    if (c.kind == "meter" && !startsWith(c.target, "readout:")) {
        error = "a meter shows a readout: its target is readout:SLOT:ID";
        return false;
    }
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

bool Session::unpinControl(const std::string& stripIn, const std::string& control) {
    const std::string strip = SessionControls::canon(*this, stripIn);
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

bool Session::group(const std::string& id, GroupInfo& out) const {
    const BusModel* b = mixer_->group(id);
    if (!b) return false;
    out = {};
    out.id = b->id;
    out.name = b->name;
    out.kind = b->mode;
    out.link = b->link;
    out.members = mixer_->children(*this, b->id);
    out.output = b->strip.output.empty() ? "none" : b->strip.output;
    out.port = b->port;
    out.gain = b->gain;
    out.pan = b->pan;
    out.muted = b->muted;
    out.intensity = b->intensity;
    out.colour = b->colour;
    out.clock = b->clock.empty() && !clocks_.empty() ? clocks_.front().id : b->clock;
    SessionControls::holds(*this, b->id, out.holdsAudio, out.holdsSignal);
    return true;
}

std::vector<GroupInfo> Session::groups() const {
    // Parents before children: depth-first from the top-level groups.
    std::vector<GroupInfo> out;
    std::vector<std::string> done;
    std::function<void(const BusModel&)> visit = [&](const BusModel& b) {
        if (std::find(done.begin(), done.end(), b.id) != done.end()) return;
        done.push_back(b.id);
        GroupInfo g;
        if (group(b.id, g)) out.push_back(std::move(g));
        for (const auto& c : mixer_->buses)
            if (c.strip.output == b.id) visit(c);
    };
    for (const auto& b : mixer_->buses)
        if (!mixer_->group(b.strip.output)) visit(b);
    for (const auto& b : mixer_->buses) visit(b);  // anything left (should be nothing)
    return out;
}

std::string Session::addGroup(const std::string& name, const std::string& kind, const std::vector<std::string>& members,
                              std::string& error) {
    if (kind != "sum" && kind != "vca" && kind != "link") {
        error = "kind must be sum, vca or link";
        return {};
    }
    SessionMixer& mx = *mixer_;
    std::vector<std::string> ids;
    for (const auto& m : members) {
        const BusModel* b = mx.group(m);
        if (!b && !findModel(m)) {
            error = "no track or group " + m;
            return {};
        }
        ids.push_back(b ? b->id : m);
    }
    // It goes where the members went, if they agree; else to the main group.
    std::string output;
    for (const auto& m : ids) {
        const std::string o = mx.outputOf(m);
        if (output.empty()) output = o;
        else if (output != o) output = "\x01";
    }
    if (output.empty() || output == "\x01") output = mx.resolvedOutput("");
    EditScope scope(*this, "Add group");
    BusModel b;
    do {
        b.id = "g" + std::to_string(++mx.groupCounter);
    } while (findModel(b.id) || mx.group(b.id));
    const std::string label = kind == "vca" ? "VCA " : kind == "link" ? "Link " : "Group ";
    b.name = name.empty() ? label + std::to_string(mx.groupCounter) : name;
    b.mode = kind == "sum" ? "sum" : "vca";
    b.link = kind == "link";
    b.colour = (mx.groupCounter - 1) % 6;
    b.strip.output = output;
    if (b.mode == "sum") {
        b.key = engine_->mixer().addBus(b.id);
        if (b.key < 0) {
            error = "too many groups";
            return {};
        }
    }
    const std::string id = b.id;
    mx.buses.push_back(std::move(b));
    for (const auto& m : ids) {
        if (BusModel* g = mx.group(m)) g->strip.output = id;
        else mx.tracks[m].output = id;
    }
    SessionMixer::push(*this, id);
    SessionMixer::pushRouting(*this);
    markDirty();
    notify(SessionEvent::Kind::Mixer, id);
    return id;
}

std::string Session::duplicateGroup(const std::string& id, bool withClips, std::string& error) {
    SessionMixer& mx = *mixer_;
    const BusModel* root = mx.group(id);
    if (!root) {
        error = "no group " + id;
        return {};
    }
    const std::string rootId = root->id;
    // The group and every group inside it (parents first), and their tracks.
    std::vector<std::string> groupIds{rootId};
    std::vector<std::string> trackIds;
    for (size_t i = 0; i < groupIds.size(); ++i)
        for (const auto& c : mx.children(*this, groupIds[i])) {
            if (mx.group(c)) groupIds.push_back(c);
            else if (findModel(c)) trackIds.push_back(c);
        }

    // As duplicateTrack does: the copies are written into the project as it
    // stands and the project applied, so sounds, settings, sends, automation
    // and modulators come along.
    json j = json::parse(toJson());
    if (!j.contains("mixer") || !j["mixer"].contains("groups") || !j["mixer"]["groups"].is_array() || !j.contains("tracks")) {
        error = "the project holds no groups";
        return {};
    }
    EditScope editScope(*this, "Duplicate group");
    json& groups = j["mixer"]["groups"];
    json& tracks = j["tracks"];
    if (!j["mixer"].contains("tracks") || !j["mixer"]["tracks"].is_object()) j["mixer"]["tracks"] = json::object();
    json& strips = j["mixer"]["tracks"];

    // "Drums" becomes "Drums 2", and "Drums 2" becomes "Drums 3".
    std::set<std::string> names;
    for (const auto& t : tracks_) names.insert(t.name);
    for (const auto& b : mx.buses) names.insert(b.name);
    auto nextName = [&](std::string base) {
        if (const auto space = base.find_last_of(' '); space != std::string::npos && space + 1 < base.size() &&
                                                        std::all_of(base.begin() + static_cast<long>(space) + 1, base.end(),
                                                                    [](unsigned char c) { return std::isdigit(c) != 0; }))
            base.erase(space);
        int n = 2;
        while (names.count(base + " " + std::to_string(n))) ++n;
        names.insert(base + " " + std::to_string(n));
        return base + " " + std::to_string(n);
    };

    std::map<std::string, std::string> fresh;  // old id -> the copy's
    std::set<std::string> given;
    for (const auto& g : groupIds) {
        std::string made;
        do made = "g" + std::to_string(++mx.groupCounter);
        while (findModel(made) || mx.group(made) || given.count(made));
        given.insert(made);
        fresh[g] = made;
    }
    for (const auto& g : groupIds) {
        size_t at = 0;
        while (at < groups.size() && groups[at].value("id", "") != g) ++at;
        if (at >= groups.size()) continue;
        json copy = groups[at];
        copy["id"] = fresh[g];
        copy["name"] = nextName(copy.value("name", std::string("Group")));
        // The outer copy goes where its original goes; the ones inside go to their copied parent.
        if (g != rootId) copy["output"] = fresh[mx.outputOf(g)];
        groups.push_back(std::move(copy));
    }

    // The tracks' copies sit together after the last track of the group.
    size_t last = 0;
    std::vector<json> copies;
    for (size_t at = 0; at < tracks.size(); ++at) {
        const std::string tid = tracks[at].value("id", "");
        if (std::find(trackIds.begin(), trackIds.end(), tid) == trackIds.end()) continue;
        last = at;
        json copy = tracks[at];
        std::string made;
        do made = newId("t", trackCounter_, [this](const std::string& s) { return findModel(s) != nullptr; });
        while (given.count(made));
        given.insert(made);
        fresh[tid] = made;
        copy["id"] = made;
        copy["name"] = nextName(copy.value("name", std::string("Track")));
        copy.erase("frozen");
        if (!withClips) {
            copy["clips"] = json::array();
        } else if (copy.contains("clips") && copy["clips"].is_array()) {
            for (auto& c : copy["clips"]) {
                std::string cid;
                do cid = newClipId();
                while (given.count(cid));
                given.insert(cid);
                c["id"] = cid;
            }
        }
        json strip = strips.contains(tid) ? strips[tid] : json::object();
        strip["output"] = fresh[mx.outputOf(tid)];
        strips[made] = std::move(strip);
        copies.push_back(std::move(copy));
    }
    for (size_t i = 0; i < copies.size(); ++i) tracks.insert(tracks.begin() + static_cast<long>(last + 1 + i), copies[i]);

    applyProjectJson(j.dump());
    if (!mx.group(fresh[rootId])) {
        error = "the group could not be duplicated";
        return {};
    }
    notify(SessionEvent::Kind::Mixer, fresh[rootId]);
    return fresh[rootId];
}

bool Session::removeGroup(const std::string& id) {
    SessionMixer& mx = *mixer_;
    BusModel* b = mx.group(id);
    if (!b) return false;
    EditScope scope(*this, "Remove group");
    const std::string gid = b->id;
    const std::string to = b->strip.output;
    for (const auto& c : mx.children(*this, gid)) {
        if (BusModel* g = mx.group(c)) g->strip.output = to;
        else mx.tracks[c].output = to;
    }
    for (auto& [tid, m] : mx.tracks) {
        bool changed = false;
        for (auto& send : m.sends)
            if (send.bus == gid) {
                send = {};
                changed = true;
            }
        if (changed) SessionMixer::push(*this, tid);
    }
    // Modulators that moved its intensity lose that route.
    auto dropRoutes = [&](StripModel& m) {
        for (auto& mod : m.modulators)
            mod.routes.erase(std::remove_if(mod.routes.begin(), mod.routes.end(),
                                            [&](const ModRouteInfo& r) { return r.target == "intensity:" + gid; }),
                             mod.routes.end());
    };
    for (auto& [tid, m] : mx.tracks) dropRoutes(m);
    for (auto& x : mx.buses) dropRoutes(x.strip);
    // Nothing may keep listening to a group that is going away.
    SessionMixer::unhookGroupKey(*this, gid, true);
    auto it = std::find_if(mx.buses.begin(), mx.buses.end(), [&](const BusModel& x) { return x.id == gid; });
    if (it->key >= 0) engine_->mixer().removeBus(it->key);
    mx.buses.erase(it);
    mx.pinned.erase(gid);
    mx.values.erase(gid);
    mx.learned.erase(std::remove_if(mx.learned.begin(), mx.learned.end(), [&](const auto& l) { return l.strip == gid; }),
                     mx.learned.end());
    SessionMixer::pushRouting(*this);
    markDirty();
    notify(SessionEvent::Kind::Mixer, gid, -1, "removed");
    return true;
}

bool Session::updateGroup(const GroupInfo& in, std::string& error) {
    SessionMixer& mx = *mixer_;
    BusModel* b = mx.group(in.id);
    if (!b) {
        error = "no group " + in.id;
        return false;
    }
    const std::string gid = b->id;
    if (in.kind != "sum" && in.kind != "vca") {
        error = "kind must be sum or vca";
        return false;
    }
    if (!checkOutput(gid, in.output, error)) return false;
    std::vector<std::string> ids;
    for (const auto& m : in.members) {
        const BusModel* g = mx.group(m);
        if (!g && !findModel(m)) {
            error = "no track or group " + m;
            return false;
        }
        const std::string mid = g ? g->id : m;
        if (mid == gid || (g && mx.inside(gid, mid))) {
            error = mid + " holds " + gid + "; a group cannot go into itself";
            return false;
        }
        ids.push_back(mid);
    }
    if (mx.group(in.output) && std::find(ids.begin(), ids.end(), mx.group(in.output)->id) != ids.end()) {
        error = "a group cannot go into one of its own members";
        return false;
    }
    EditScope scope(*this, "Edit group");
    b->name = in.name.empty() ? b->name : in.name;
    b->link = in.link;
    b->gain = std::clamp(in.gain, 0.0f, 4.0f);
    b->pan = std::clamp(in.pan, -1.0f, 1.0f);
    b->muted = in.muted;
    b->intensity = std::clamp(in.intensity, 0.0f, 1.0f);
    b->colour = std::clamp(in.colour, 0, 5);
    b->port = in.port;
    b->strip.output = mx.group(in.output) ? mx.group(in.output)->id : in.output;
    if (in.kind != b->mode) {
        b->mode = in.kind;
        if (b->mode == "vca" && b->key >= 0) {
            SessionMixer::unhookGroupKey(*this, gid, true);
            engine_->mixer().removeBus(b->key);
            b->key = -1;
            b->slots.assign(Bus::kInsertSlots, {});
            b->fitSlots(Bus::kInsertSlots);
            for (auto& [tid, m] : mx.tracks)
                for (auto& send : m.sends)
                    if (send.bus == gid) send = {};
        } else if (b->mode == "sum") {
            b->key = engine_->mixer().addBus(gid);
        }
    }
    // Children not listed move out to where the group goes; listed ones move in.
    for (const auto& c : mx.children(*this, gid))
        if (std::find(ids.begin(), ids.end(), c) == ids.end()) {
            if (BusModel* g = mx.group(c)) g->strip.output = b->strip.output;
            else mx.tracks[c].output = b->strip.output;
        }
    for (const auto& m : ids) {
        if (BusModel* g = mx.group(m)) g->strip.output = gid;
        else mx.tracks[m].output = gid;
    }
    SessionMixer::pushAll(*this);
    markDirty();
    notify(SessionEvent::Kind::Mixer, gid);
    return true;
}

// ------------------------------------------------------------------ MIDI learn

void Session::learnControl(const std::string& stripIn, const std::string& control) {
    const std::string strip = SessionControls::canon(*this, stripIn);
    // A meter has nothing for a controller to move.
    for (const auto& c : SessionControls::all(*this, strip))
        if (c.id == control && c.kind == "meter") return;
    learning_ = strip.empty() ? std::pair<std::string, std::string>{} : std::make_pair(strip, control);
    notify(SessionEvent::Kind::Mixer, strip);
}

bool Session::unlearnControl(const std::string& stripIn, const std::string& control) {
    const std::string strip = SessionControls::canon(*this, stripIn);
    auto& l = mixer_->learned;
    const auto n = l.size();
    l.erase(std::remove_if(l.begin(), l.end(), [&](const auto& x) { return x.strip == strip && x.control == control; }),
            l.end());
    if (l.size() == n) return false;
    markDirty();
    notify(SessionEvent::Kind::Mixer, strip);
    return true;
}

// A learned source (a MIDI controller or an OSC address) arrived at `pos`
// (0 to 1): learn it if a control is waiting, else move what it is bound to.
static bool sameSource(const SessionMixer::Learned& x, int channel, int cc, const std::string& osc) {
    return osc.empty() ? (x.osc.empty() && x.channel == channel && x.cc == cc) : x.osc == osc;
}

bool Session::handleLearnedSource(int channel, int cc, const std::string& osc, float pos) {
    auto& l = mixer_->learned;
    if (!learning_.first.empty()) {
        // One control per source, one source per control.
        l.erase(std::remove_if(l.begin(), l.end(),
                               [&](const auto& x) {
                                   return sameSource(x, channel, cc, osc) ||
                                          (x.strip == learning_.first && x.control == learning_.second);
                               }),
                l.end());
        l.push_back({learning_.first, learning_.second, osc.empty() ? channel : 1, osc.empty() ? cc : 0, osc});
        const std::string strip = learning_.first;
        learning_ = {};
        markDirty();
        notify(SessionEvent::Kind::Mixer, strip);
        return true;
    }
    bool moved = false;
    pos = std::clamp(pos, 0.0f, 1.0f);
    for (const auto& x : std::vector<SessionMixer::Learned>(l)) {
        if (!sameSource(x, channel, cc, osc)) continue;
        for (const auto& c : SessionControls::all(*this, x.strip)) {
            if (c.id != x.control) continue;
            float v;
            if (c.kind == "toggle") {
                v = pos >= 0.5f ? c.max : c.min;
            } else {
                // Skewed ranges keep their middle at the middle of the knob.
                if (c.skewed()) {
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

// Where a control stands, as the 0..1 a learned source would send to put it there: the inverse of what
// handleLearnedSource does with a position.
static float sourcePosition(const ControlSpec& c, float value) {
    const float t = std::clamp((value - c.min) / (c.max - c.min), 0.0f, 1.0f);
    if (c.kind == "toggle") return t >= 0.5f ? 1.0f : 0.0f;
    if (c.skewed()) {
        const float k = std::log(0.5f) / std::log((c.mid - c.min) / (c.max - c.min));
        return std::pow(t, k);
    }
    return t;
}

std::vector<std::pair<std::string, float>> Session::oscControlPositions() const {
    std::vector<std::pair<std::string, float>> out;
    for (const auto& x : mixer_->learned) {
        if (x.osc.empty()) continue;
        for (const auto& v : controls(x.strip))
            if (v.spec.id == x.control && v.spec.max > v.spec.min) out.emplace_back(x.osc, sourcePosition(v.spec, v.value));
    }
    return out;
}

std::vector<Session::MidiControlPosition> Session::midiControlPositions() const {
    std::vector<MidiControlPosition> out;
    for (const auto& x : mixer_->learned) {
        if (!x.osc.empty()) continue;
        for (const auto& v : controls(x.strip))
            if (v.spec.id == x.control && v.spec.max > v.spec.min)
                out.push_back({x.channel, x.cc, static_cast<int>(std::lround(sourcePosition(v.spec, v.value) * 127.0f))});
    }
    return out;
}

bool Session::handleMidiControl(int channel, int cc, int value) {
    // 64 and up is "on" for a toggle: 64/127 is just past the middle.
    const int v = std::clamp(value, 0, 127);
    return handleLearnedSource(channel, cc, {}, static_cast<float>(v) / 127.0f);
}

bool Session::handleOscControl(const std::string& address, float value) {
    if (address.empty() || address[0] != '/' || address.size() > 200 || !std::isfinite(value)) return false;
    return handleLearnedSource(0, 0, address, value);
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
    return out;
}

namespace {
LoudnessInfo infoOf(const Loudness& l) {
    LoudnessInfo i;
    i.momentary = l.momentary();
    i.shortTerm = l.shortTerm();
    i.integrated = l.integrated();
    i.maxMomentary = l.maxMomentary();
    i.maxShortTerm = l.maxShortTerm();
    i.range = l.range();
    i.maxPeak = l.maxPeakDb();
    i.truePeak = l.truePeakDb();
    i.maxTruePeak = l.maxTruePeakDb();
    i.correlation = l.correlation();
    i.width = l.width();
    i.balance = l.balance();
    return i;
}
}  // namespace

LoudnessInfo Session::loudness() const { return infoOf(engine_->mixer().loudness()); }

// The loudness meter of the mix ("" or "mix") or of a sum group; null otherwise.
static Loudness* loudnessOf(Engine& engine, SessionMixer& mx, const std::string& strip) {
    if (strip.empty() || strip == "mix") return &engine.mixer().loudness();
    const BusModel* b = mx.group(strip);
    if (!b || b->key < 0) return nullptr;
    Bus* bus = engine.mixer().bus(b->key);
    return bus ? &bus->loudness : nullptr;
}

bool Session::loudness(const std::string& strip, LoudnessInfo& out) const {
    const Loudness* l = loudnessOf(*engine_, *mixer_, strip);
    if (!l) return false;
    out = infoOf(*l);
    return true;
}

bool Session::spectrum(const std::string& strip, int bands, SpectrumInfo& out) const {
    const Spectrum* sp = nullptr;
    if (strip.empty() || strip == "mix") {
        sp = &engine_->mixer().spectrum();
    } else if (const BusModel* b = mixer_->group(strip); b && b->key >= 0) {
        if (Bus* bus = engine_->mixer().bus(b->key)) sp = &bus->spectrum;
    } else if (const int idx = engineTrack(strip); idx >= 0) {
        // A track: after its inserts, before its fader, so the picture does not move with the volume.
        sp = &engine_->track(idx).spectrum;
    }
    if (!sp) return false;
    auto read = sp->read(std::clamp(bands, 8, 256));
    out.sampleRate = sp->sampleRate();
    out.frequencies = std::move(read.frequencies);
    out.levels = std::move(read.levels);
    return true;
}

bool Session::resetLoudness(const std::string& strip) {
    Loudness* l = loudnessOf(*engine_, *mixer_, strip);
    if (!l) return false;
    l->reset();
    return true;
}

void Session::resetMeters() {
    auto clear = [&](const std::string& id) {
        SessionMixer::Ref r = SessionMixer::find(*this, id);
        if (r.mix) r.mix->clipped.store(false);
    };
    for (const auto& t : tracks_) clear(t.id);
    for (const auto& b : mixer_->buses) {
        clear(b.id);
        resetLoudness(b.id);
    }
    engine_->mixer().loudness().reset();
}

// ------------------------------------------------------------------ saving

void Session::controlsToJson(json& j) const {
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
        if (l.osc.empty()) learned.push_back({{"strip", l.strip}, {"control", l.control}, {"channel", l.channel}, {"cc", l.cc}});
        else learned.push_back({{"strip", l.strip}, {"control", l.control}, {"osc", l.osc}});
    if (!learned.empty()) j["learn"] = learned;
}

void Session::controlsFromJson(const json& j) {
    SessionMixer& mx = *mixer_;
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
                                  std::clamp(l.value("cc", 0), 0, 127), l.value("osc", "")});
}


int Session::removeTracksAndGroups(const std::vector<std::string>& ids) {
    const auto all = groups();  // parents before their children
    std::map<std::string, const GroupInfo*> byId;
    for (const auto& g : all) byId[g.id] = &g;
    std::set<std::string> doomedTracks, doomedGroups;
    std::function<void(const std::string&)> mark = [&](const std::string& id) {
        auto it = byId.find(id);
        if (it == byId.end()) {
            if (engineTrack(id) >= 0) doomedTracks.insert(id);
            return;
        }
        if (!doomedGroups.insert(id).second) return;
        for (const auto& m : it->second->members) mark(m);
    };
    for (const auto& id : ids) mark(id);
    if (doomedTracks.empty() && doomedGroups.empty()) return 0;
    beginEdit(doomedGroups.empty() ? (doomedTracks.size() == 1 ? "Delete track" : "Delete tracks")
                                    : "Delete tracks and groups");
    int removed = 0;
    for (const auto& id : doomedTracks)
        if (removeTrack(id)) ++removed;
    // Children before their parents.
    for (auto it = all.rbegin(); it != all.rend(); ++it)
        if (doomedGroups.count(it->id) && removeGroup(it->id)) ++removed;
    endEdit();
    return removed;
}

std::vector<std::pair<std::string, float>> Session::spreadPans(const std::vector<std::string>& trackIds, double width,
                                                              std::string& error, bool apply) {
    std::vector<std::pair<std::string, float>> changed;
    if (!std::isfinite(width) || width < 0.1 || width > 1.0) {
        error = "width is 0.1 to 1";
        return changed;
    }
    for (const auto& id : trackIds)
        if (!findModel(id)) {
            error = "no track '" + id + "'";
            return changed;
        }
    const auto named = [](const std::string& name) {
        std::string lower;
        for (char ch : name) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        for (const char* w : {"bass", "sub", "kick", "snare", "drum", "kit", "lead", "vox", "vocal", "voice"})
            if (lower.find(w) != std::string::npos) return true;
        return false;
    };
    std::vector<std::pair<std::string, float>> wanted;  // id, pan
    std::vector<std::string> sides;
    for (const auto& t : state().tracks) {
        if (!trackIds.empty() && std::find(trackIds.begin(), trackIds.end(), t.id) == trackIds.end()) continue;
        if (t.holdsSignal) continue;
        bool middle = t.kind == "trigger" || (t.kind == "midi" && !transposesWithSong(t.id)) || named(t.name);
        if (!middle && t.kind == "midi") {
            double sum = 0.0;
            int count = 0;
            for (const auto& c : t.clips)
                for (const auto& n : c.notes) sum += n.pitch, ++count;
            middle = count > 0 && sum / count < 48.0;
        }
        if (middle) wanted.emplace_back(t.id, 0.0f);
        else sides.push_back(t.id);
    }
    if (sides.size() < 2) {
        error = "two tracks or more besides the drums, the bass and the lead are needed to pan apart";
        return changed;
    }
    // Places spread evenly from one side to the other, handed out from the middle outwards, left
    // first, so an odd track out stays in the middle and the picture balances.
    std::vector<double> places;
    for (size_t j = 0; j < sides.size(); ++j) places.push_back(-width + 2.0 * width * static_cast<double>(j) / static_cast<double>(sides.size() - 1));
    std::stable_sort(places.begin(), places.end(), [](double a, double b) { return std::abs(a) < std::abs(b) - 1e-9; });
    for (size_t k = 0; k < sides.size(); ++k) wanted.emplace_back(sides[k], static_cast<float>(std::abs(places[k]) < 1e-9 ? 0.0 : places[k]));
    bool any = false;
    for (const auto& [id, pan] : wanted)
        for (const auto& t : state().tracks)
            if (t.id == id && std::abs(t.pan - pan) > 1e-4f) any = true;
    if (!any) return changed;
    if (!apply) {  // a look only: what would move
        for (const auto& [id, pan] : wanted)
            for (const auto& t : state().tracks)
                if (t.id == id && std::abs(t.pan - pan) > 1e-4f) changed.emplace_back(id, pan);
        return changed;
    }
    EditScope editScope(*this, "Pan the tracks apart");
    for (const auto& [id, pan] : wanted)
        for (const auto& t : state().tracks)
            if (t.id == id && std::abs(t.pan - pan) > 1e-4f) {
                setPan(id, pan);
                changed.emplace_back(id, pan);
            }
    return changed;
}

std::string Session::balanceRole(const TrackInfo& t) const {
    const auto named = [](const std::string& name, std::initializer_list<const char*> words) {
        std::string lower;
        for (char ch : name) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        for (const char* w : words)
            if (lower.find(w) != std::string::npos) return true;
        return false;
    };
    const bool drums = t.kind == "trigger" || (t.kind == "midi" && !transposesWithSong(t.id)) || named(t.name, {"kick", "snare", "drum", "kit", "perc", "beat"});
    bool bass = named(t.name, {"bass", "sub"});
    if (!drums && !bass && t.kind == "midi") {
        double sum = 0.0;
        int count = 0;
        for (const auto& c : t.clips)
            for (const auto& n : c.notes) sum += n.pitch, ++count;
        bass = count > 0 && sum / count < 48.0;
    }
    if (drums) return "drums";
    if (bass) return "bass";
    if (named(t.name, {"lead", "vox", "vocal", "voice", "melody", "solo"})) return "lead";
    return "support";
}

std::vector<Session::RoughLevel> Session::roughLevels(const std::vector<std::string>& trackIds, std::string& error, bool apply) {
    std::vector<RoughLevel> changed;
    for (const auto& id : trackIds)
        if (!findModel(id)) {
            error = "no track '" + id + "'";
            return changed;
        }
    // A part's place in a first balance: the drums and what carries the tune in front, the bass just under
    // them, and everything that accompanies a step further back.
    std::vector<RoughLevel> wanted;
    int withClips = 0;
    for (const auto& t : state().tracks) {
        if (!trackIds.empty() && std::find(trackIds.begin(), trackIds.end(), t.id) == trackIds.end()) continue;
        if (t.holdsSignal || t.clips.empty()) continue;
        ++withClips;
        const std::string role = balanceRole(t);
        const RoughLevel level{t.id, role, role == "drums" ? 0.8f : role == "support" ? 0.5f : 0.7f};
        wanted.push_back(level);
    }
    if (withClips < 2) {
        error = "two tracks or more with clips are needed to balance";
        return changed;
    }
    for (const auto& w : wanted)
        for (const auto& t : state().tracks)
            if (t.id == w.id && std::abs(t.gain - w.gain) > 1e-4f) changed.push_back(w);
    if (changed.empty() || !apply) return changed;
    EditScope editScope(*this, "Rough levels");
    for (const auto& w : changed) setGain(w.id, w.gain);
    return changed;
}

}  // namespace signalbox
