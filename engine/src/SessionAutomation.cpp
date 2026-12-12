// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Session: automation modes (off, read, touch, latch, write), lanes that a
// hand move overrides until re-enabled, recording controls moved by hand
// while playing, lanes played from the message thread (anything a strip
// shows that the audio does not read: group intensity, slot mix and bypass,
// extension values and ports) and automation that follows moved clips.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <nlohmann/json.hpp>

#include "SessionInternal.h"

namespace signalbox {

namespace {

int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

bool startsWith(const std::string& s, const char* prefix) { return s.rfind(prefix, 0) == 0; }

std::string recKey(const std::string& strip, const std::string& target) { return strip + "\n" + target; }

// Targets the engine's mixer reads with the audio.
bool audioTarget(const std::string& t) {
    return t == "gain" || t == "pan" || t == "mute" || startsWith(t, "send:") || startsWith(t, "param:");
}

bool stepTarget(const std::string& t) { return t == "mute" || startsWith(t, "bypass:"); }

// Drops points a straight line through their neighbours already gives (to
// within `tolerance` of the value), keeping the first and last.
std::vector<AutomationPoint> thin(const std::vector<AutomationPoint>& in, float tolerance) {
    if (in.size() < 3) return in;
    std::vector<bool> keep(in.size(), false);
    keep.front() = keep.back() = true;
    std::vector<std::pair<size_t, size_t>> stack{{0, in.size() - 1}};
    while (!stack.empty()) {
        auto [a, b] = stack.back();
        stack.pop_back();
        if (b <= a + 1) continue;
        const auto& pa = in[a];
        const auto& pb = in[b];
        float worst = -1.0f;
        size_t at = a;
        for (size_t i = a + 1; i < b; ++i) {
            const double span = pb.quarter - pa.quarter;
            const double t = span > 0 ? (in[i].quarter - pa.quarter) / span : 0.0;
            const float line = static_cast<float>(pa.value + (pb.value - pa.value) * t);
            const float d = std::abs(in[i].value - line);
            if (d > worst) {
                worst = d;
                at = i;
            }
        }
        if (worst > tolerance) {
            keep[at] = true;
            stack.push_back({a, at});
            stack.push_back({at, b});
        }
    }
    std::vector<AutomationPoint> out;
    for (size_t i = 0; i < in.size(); ++i)
        if (keep[i]) out.push_back(in[i]);
    return out;
}

constexpr double kEdge = 1e-4;   // quarters between a boundary point and its neighbour
constexpr double kGlide = 0.25;  // quarters a released control takes to return to its lane
constexpr int64_t kReleaseMs = 600;  // a control that stops moving counts as let go

}  // namespace

struct SessionAutomation {
    using Ref = SessionMixer::Ref;
    using Recording = SessionMixer::Recording;

    static std::string idOf(const Ref& r, const std::string& id) { return r.bus ? r.bus->id : id; }

    static double quarterNow(Session& s, const Ref& r) {
        if (r.clockIndex < 0 || r.clockIndex >= s.engine_->numClocks()) return 0.0;
        return std::max(0.0, s.engine_->clockQuarter(r.clockIndex));
    }

    static AutomationLaneInfo* lane(StripModel& m, const std::string& target) {
        for (auto& l : m.lanes)
            if (l.target == target && !l.points.empty()) return &l;
        return nullptr;
    }

    // Whether a lane plays now (exists, the strip reads automation, not
    // overridden by hand and not being recorded over).
    static bool active(Session& s, const std::string& id, const StripModel& m, const std::string& target) {
        if (!m.automationOn() || m.overridden.count(target) || s.mixer_->recordings.count(recKey(id, target)))
            return false;
        for (const auto& l : m.lanes)
            if (l.target == target && !l.points.empty()) return true;
        return false;
    }

    static int slotOf(const std::string& t) { return std::atoi(t.c_str() + t.find(':') + 1); }

    // The value a control has by hand (what plays when no lane does).
    static float handValue(Session& s, const Ref& r, const std::string& id, const std::string& t) {
        StripModel& m = *r.model;
        if (startsWith(t, "port:") || startsWith(t, "value:")) {
            auto st = s.mixer_->values.find(id);
            if (st != s.mixer_->values.end()) {
                auto v = st->second.find(t);
                if (v != st->second.end()) return v->second;
            }
            return 0.0f;
        }
        if (startsWith(t, "midifx:")) return s.midiFxHand(id, t);
        if (startsWith(t, "mod:")) {
            ParameterInfo info;
            float value = 0.0f;
            return s.modTarget(id, t, info, value) ? value : 0.0f;
        }
        if (startsWith(t, "param:")) {
            const auto colon = t.find(':', 6);
            if (colon == std::string::npos) return 0.0f;
            const int slot = std::atoi(t.substr(6, colon - 6).c_str());
            for (const auto& p : s.parameters(id, slot))
                if (p.info.id == t.substr(colon + 1)) return p.value;
            return 0.0f;
        }
        const int slot = slotOf(t);
        if (startsWith(t, "mix:")) return slot >= 0 && slot < static_cast<int>(m.wet.size()) ? m.wet[static_cast<size_t>(slot)] : 1.0f;
        if (startsWith(t, "bypass:"))
            return slot >= 0 && slot < static_cast<int>(m.bypass.size()) && m.bypass[static_cast<size_t>(slot)] ? 1.0f : 0.0f;
        if (startsWith(t, "send:")) {
            const int i = std::atoi(t.c_str() + 5);
            return i >= 0 && i < kMaxSends ? m.sends[static_cast<size_t>(i)].level : 0.0f;
        }
        if (r.bus) {
            if (t == "gain") return r.bus->gain;
            if (t == "pan") return r.bus->pan;
            if (t == "mute") return r.bus->muted ? 1.0f : 0.0f;
            if (t == "intensity") return r.bus->intensity;
            return 0.0f;
        }
        const int idx = s.engineTrack(id);
        if (idx < 0) return 0.0f;
        Track& tr = s.engine_->track(idx);
        if (t == "gain") return tr.gain.load();
        if (t == "pan") return tr.pan.load();
        if (t == "mute") return tr.muted.load() ? 1.0f : 0.0f;
        return 0.0f;
    }

    // Sets a control's hand value without an undo step (a write pass starts
    // from where the lane was, so nothing jumps).
    static void quietSet(Session& s, const Ref& r, const std::string& id, const std::string& t, float v) {
        StripModel& m = *r.model;
        if (startsWith(t, "port:") || startsWith(t, "value:")) {
            s.mixer_->values[id][t] = v;
            return;
        }
        if (startsWith(t, "midifx:")) {
            int index = 0, param = 0;
            if (!s.midiFxTarget(id, t, index, param)) return;
            auto& fx = s.findModel(id)->midiFx[static_cast<size_t>(index)];
            fx.params[fx.paramInfos[static_cast<size_t>(param)].id] = v;
            s.playMidiFx(id, t, nullptr);
            return;
        }
        if (startsWith(t, "mod:")) {
            const auto colon = t.find(':', 4);
            ParameterInfo info;
            float was = 0.0f;
            if (colon == std::string::npos || !s.modTarget(id, t, info, was)) return;
            for (auto& mod : m.modulators)
                if (mod.id == t.substr(4, colon - 4)) mod.settings[t.substr(colon + 1)] = std::clamp(v, info.min, info.max);
            SessionMixer::push(s, id);
            return;
        }
        if (startsWith(t, "param:")) {
            m.params[t.substr(6)] = v;
        } else if (startsWith(t, "mix:")) {
            const int slot = slotOf(t);
            if (slot >= 0 && slot < static_cast<int>(m.wet.size())) m.wet[static_cast<size_t>(slot)] = std::clamp(v, 0.0f, 1.0f);
        } else if (startsWith(t, "bypass:")) {
            const int slot = slotOf(t);
            if (slot >= 0 && slot < static_cast<int>(m.bypass.size())) m.bypass[static_cast<size_t>(slot)] = v >= 0.5f;
        } else if (startsWith(t, "send:")) {
            const int i = std::atoi(t.c_str() + 5);
            if (i >= 0 && i < kMaxSends) m.sends[static_cast<size_t>(i)].level = std::clamp(v, 0.0f, 4.0f);
        } else if (r.bus) {
            if (t == "gain") r.bus->gain = std::clamp(v, 0.0f, 4.0f);
            else if (t == "pan") r.bus->pan = std::clamp(v, -1.0f, 1.0f);
            else if (t == "mute") r.bus->muted = v >= 0.5f;
            else if (t == "intensity") r.bus->intensity = std::clamp(v, 0.0f, 1.0f);
            SessionMixer::pushRouting(s);
        } else if (const int idx = s.engineTrack(id); idx >= 0) {
            Track& tr = s.engine_->track(idx);
            if (t == "gain") tr.gain.store(std::clamp(v, 0.0f, 4.0f));
            else if (t == "pan") tr.pan.store(std::clamp(v, -1.0f, 1.0f));
            else if (t == "mute") tr.muted.store(v >= 0.5f);
        }
        SessionMixer::push(s, id);
    }

    // Plays a message-thread lane's value.
    static void applyMessage(Session& s, const Ref& r, const std::string& id, const std::string& t, float v) {
        if (startsWith(t, "mix:") || startsWith(t, "bypass:")) {
            const int slot = slotOf(t);
            if (slot < 0 || slot >= static_cast<int>(r.slots.size()) || !r.slots[static_cast<size_t>(slot)]) return;
            if (t[0] == 'm') r.slots[static_cast<size_t>(slot)]->setMix(std::clamp(v, 0.0f, 1.0f));
            else r.slots[static_cast<size_t>(slot)]->setBypass(v >= 0.5f);
        } else if (startsWith(t, "port:") || startsWith(t, "value:")) {
            if (s.controlHook_) s.controlHook_(id, t, v);
            s.notify(SessionEvent::Kind::Mixer, id);
        } else if (startsWith(t, "midifx:")) {
            s.playMidiFx(id, t, &v);
        } else if (startsWith(t, "mod:")) {
            // The strip's modulation is built again with the lane's value (SessionMixer::modulation).
            SessionMixer::push(s, id);
        }
        // intensity: read through SessionMixer::intensityOf by the signal pump.
    }

    // Puts a recording into its lane: the recorded points replace what was
    // between where it started and `endQ`, then the lane glides back to what
    // it was (or to the hand value the control had, for a new lane).
    static void commit(Session& s, Recording& rec, double endQ) {
        Ref r = SessionMixer::find(s, rec.strip);
        if (!r.model) return;
        std::vector<AutomationPoint> pts = rec.points;
        if (pts.empty() || endQ > pts.back().quarter + kEdge) pts.push_back({endQ, rec.value, false, 0.0f});
        const bool step = stepTarget(rec.target);
        if (step) {
            std::vector<AutomationPoint> changes;
            for (auto p : pts) {
                p.step = true;
                if (changes.empty() || changes.back().value != p.value) changes.push_back(p);
            }
            pts = changes;
        } else {
            float lo = pts.front().value, hi = lo;
            for (const auto& p : pts) {
                lo = std::min(lo, p.value);
                hi = std::max(hi, p.value);
            }
            const float range = std::max({hi - lo, std::abs(hi), std::abs(lo), 1e-3f});
            pts = thin(pts, range * 0.004f);
        }
        const AutomationLaneInfo* existing = lane(*r.model, rec.target);
        const std::vector<AutomationPoint> old = existing ? existing->points : std::vector<AutomationPoint>{};
        auto oldAt = [&](double q) { return old.empty() ? rec.startValue : automationValueAt(old, q); };
        const double a = rec.startQ;
        const double b = std::max(endQ, a);
        const double back = step ? b + kEdge : b + kGlide;
        std::vector<AutomationPoint> out;
        for (const auto& p : old)
            if (p.quarter < a - kEdge) out.push_back(p);
        if (a - kEdge >= 0.0) out.push_back({a - kEdge, oldAt(a - kEdge), step, 0.0f});
        for (const auto& p : pts)
            if (p.quarter >= a - kEdge * 0.5) out.push_back(p);
        out.push_back({back, oldAt(back), step, 0.0f});
        for (const auto& p : old)
            if (p.quarter > back) out.push_back(p);

        Session::EditScope scope(s, "Record automation");
        std::string error;
        s.setAutomation(rec.strip, rec.target, out, error);
    }

    static Recording& start(Session& s, const Ref& r, const std::string& id, const std::string& t, float before,
                            double q) {
        SessionMixer& mx = *s.mixer_;
        Recording rec;
        rec.strip = id;
        rec.target = t;
        rec.startQ = rec.lastQ = q;
        const AutomationLaneInfo* l = lane(*r.model, t);
        rec.startValue = l && r.model->automationOn() && !r.model->overridden.count(t) ? automationValueAt(l->points, q)
                                                                                         : before;
        rec.value = rec.startValue;
        rec.held = mx.held.count(recKey(id, t)) > 0;
        rec.lastChangeMs = nowMs();
        Recording& out = mx.recordings[recKey(id, t)] = rec;
        SessionMixer::push(s, id);  // the lane stops playing while it records
        return out;
    }

    static void append(Recording& rec, double q, float v) {
        if (!rec.points.empty() && q < rec.points.back().quarter) return;
        if (!rec.points.empty() && q - rec.points.back().quarter < 1.0 / 64.0 && rec.points.back().value == v) return;
        rec.points.push_back({q, v, false, 0.0f});
        rec.lastQ = q;
    }

    // Ends a recording now (letting go of a touch, a stop, a mode change).
    static void finish(Session& s, const std::string& key, double endQ) {
        SessionMixer& mx = *s.mixer_;
        auto it = mx.recordings.find(key);
        if (it == mx.recordings.end()) return;
        Recording rec = std::move(it->second);
        mx.recordings.erase(it);
        if (rec.changed || !rec.points.empty()) commit(s, rec, endQ);
        SessionMixer::push(s, rec.strip);
        s.notify(SessionEvent::Kind::Mixer, rec.strip);
    }

    // Every strip id with a model.
    static std::vector<std::string> strips(Session& s) {
        std::vector<std::string> out;
        for (const auto& [id, m] : s.mixer_->tracks) out.push_back(id);
        for (const auto& b : s.mixer_->buses) out.push_back(b.id);
        return out;
    }

    static void playStarted(Session& s) {
        for (const auto& id : strips(s)) {
            Ref r = SessionMixer::find(s, id);
            if (!r.model) continue;
            const AutomationMode mode = r.model->mode;
            if (mode != AutomationMode::Touch && mode != AutomationMode::Latch && mode != AutomationMode::Write) continue;
            // A pass that may write starts from the lanes, not from what was
            // tried by hand while stopped.
            if (!r.model->overridden.empty()) {
                r.model->overridden.clear();
                SessionMixer::push(s, id);
                s.notify(SessionEvent::Kind::Mixer, id);
            }
            if (mode != AutomationMode::Write || s.showSafe_) continue;
            const double q = quarterNow(s, r);
            std::vector<std::string> targets;
            for (const auto& l : r.model->lanes)
                if (!l.points.empty()) targets.push_back(l.target);
            for (const auto& t : targets) {
                const AutomationLaneInfo* l = lane(*r.model, t);
                const float v = automationValueAt(l->points, q);
                quietSet(s, r, id, t, v);
                Recording& rec = start(s, r, id, t, v, q);
                rec.value = v;
                append(rec, q, v);
            }
        }
    }
};

// ------------------------------------------------------------------ modes

bool Session::setAutomationMode(const std::string& strip, AutomationMode mode, std::string& error) {
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model) {
        error = "no track or group " + strip;
        return false;
    }
    const std::string id = SessionAutomation::idOf(r, strip);
    if (r.model->mode == mode) return true;
    EditScope editScope(*this, "Automation mode");
    // Recordings on this strip end where they are.
    std::vector<std::string> keys;
    for (const auto& [key, rec] : mixer_->recordings)
        if (rec.strip == id) keys.push_back(key);
    for (const auto& k : keys) SessionAutomation::finish(*this, k, mixer_->recordings.at(k).lastQ);
    r.model->mode = mode;
    SessionMixer::push(*this, id);
    markDirty();
    notify(SessionEvent::Kind::Mixer, id);
    return true;
}

bool Session::reenableAutomation(const std::string& strip, const std::string& target) {
    std::vector<std::string> ids;
    if (strip.empty()) ids = SessionAutomation::strips(*this);
    else ids.push_back(strip);
    bool any = false;
    for (const auto& want : ids) {
        SessionMixer::Ref r = SessionMixer::find(*this, want);
        if (!r.model || r.model->overridden.empty()) continue;
        const std::string id = SessionAutomation::idOf(r, want);
        if (target.empty()) r.model->overridden.clear();
        else if (!r.model->overridden.erase(target)) continue;
        any = true;
        SessionMixer::push(*this, id);
        markDirty();
        notify(SessionEvent::Kind::Mixer, id);
    }
    return any;
}

bool Session::automationOverridden() const {
    for (const auto& [id, m] : mixer_->tracks)
        if (!m.overridden.empty() && findModel(id)) return true;
    for (const auto& b : mixer_->buses)
        if (!b.strip.overridden.empty()) return true;
    return false;
}

void Session::touchControl(const std::string& stripIn, const std::string& target, bool down) {
    SessionMixer::Ref r = SessionMixer::find(*this, stripIn);
    if (!r.model) return;
    const std::string id = SessionAutomation::idOf(r, stripIn);
    const std::string key = recKey(id, target);
    if (down) {
        mixer_->held.insert(key);
        auto it = mixer_->recordings.find(key);
        if (it != mixer_->recordings.end()) it->second.held = true;
        return;
    }
    mixer_->held.erase(key);
    auto it = mixer_->recordings.find(key);
    if (it == mixer_->recordings.end()) return;
    it->second.held = false;
    if (r.model->mode == AutomationMode::Touch)
        SessionAutomation::finish(*this, key, std::max(it->second.lastQ, SessionAutomation::quarterNow(*this, r)));
}

void Session::setAutomationFollowsClips(bool on) {
    if (mixer_->followClips == on) return;
    EditScope editScope(*this, "Automation follows clips");
    mixer_->followClips = on;
    markDirty();
    notify(SessionEvent::Kind::Mixer);
}

bool Session::automationFollowsClips() const { return mixer_->followClips; }

// ------------------------------------------------------------------ hand moves

void Session::handMoved(const std::string& stripIn, const std::string& target, float value, float before) {
    if (applying_) return;
    SessionMixer::Ref r = SessionMixer::find(*this, stripIn);
    if (!r.model || r.model->mode == AutomationMode::Off) return;
    const std::string id = SessionAutomation::idOf(r, stripIn);
    const AutomationMode mode = r.model->mode;
    const bool writes = mode == AutomationMode::Touch || mode == AutomationMode::Latch || mode == AutomationMode::Write;
    const std::string key = recKey(id, target);
    if (writes && engine_->isPlaying() && !showSafe_) {
        const double q = SessionAutomation::quarterNow(*this, r);
        auto it = mixer_->recordings.find(key);
        SessionMixer::Recording& rec =
            it != mixer_->recordings.end() ? it->second : SessionAutomation::start(*this, r, id, target, before, q);
        rec.value = value;
        rec.changed = true;
        rec.lastChangeMs = nowMs();
        SessionAutomation::append(rec, q, value);
        notify(SessionEvent::Kind::Mixer, id);
        return;
    }
    if (SessionAutomation::lane(*r.model, target) && !r.model->overridden.count(target)) {
        r.model->overridden.insert(target);
        if (auto now = mixer_->autoNow.find(id); now != mixer_->autoNow.end()) now->second.erase(target);
        SessionMixer::push(*this, id);
        notify(SessionEvent::Kind::Mixer, id);
    }
}

// ------------------------------------------------------------------ idle

void Session::automationIdle() {
    SessionMixer& mx = *mixer_;
    const bool playing = engine_->isPlaying();
    if (playing && !mx.wasPlaying) SessionAutomation::playStarted(*this);
    const int64_t now = nowMs();

    // Recordings.
    if (!mx.recordings.empty()) {
        std::vector<std::string> keys;
        for (const auto& [key, rec] : mx.recordings) keys.push_back(key);
        std::set<std::string> wrote;  // strips that finished a write pass
        for (const auto& key : keys) {
            auto it = mx.recordings.find(key);
            if (it == mx.recordings.end()) continue;
            SessionMixer::Recording& rec = it->second;
            SessionMixer::Ref r = SessionMixer::find(*this, rec.strip);
            if (!r.model) {
                mx.recordings.erase(it);
                continue;
            }
            const AutomationMode mode = r.model->mode;
            if (!playing) {
                if (mode == AutomationMode::Write) wrote.insert(rec.strip);
                SessionAutomation::finish(*this, key, rec.lastQ);
                continue;
            }
            const double q = SessionAutomation::quarterNow(*this, r);
            if (q + 1e-6 < rec.lastQ) {
                // The loop jumped back (or the playhead moved): this pass is
                // done; latch and write go on recording from here.
                const bool goOn = mode != AutomationMode::Touch || rec.held;
                const std::string strip = rec.strip, target = rec.target;
                const float v = rec.value;
                const bool held = rec.held;
                SessionAutomation::finish(*this, key, rec.lastQ);
                if (goOn) {
                    SessionMixer::Ref r2 = SessionMixer::find(*this, strip);
                    SessionMixer::Recording& next = SessionAutomation::start(*this, r2, strip, target, v, q);
                    next.value = v;
                    next.held = held;
                    next.changed = true;
                    SessionAutomation::append(next, q, v);
                }
                continue;
            }
            if (mode == AutomationMode::Touch && !rec.held && now - rec.lastChangeMs > kReleaseMs) {
                SessionAutomation::finish(*this, key, q);
                continue;
            }
            SessionAutomation::append(rec, q, rec.value);
            rec.lastQ = std::max(rec.lastQ, q);
        }
        for (const auto& id : wrote) {
            // After a write pass the strip latches, so the next play doesn't
            // wipe the pass just written.
            SessionMixer::Ref r = SessionMixer::find(*this, id);
            if (r.model && r.model->mode == AutomationMode::Write) {
                r.model->mode = AutomationMode::Latch;
                notify(SessionEvent::Kind::Mixer, id);
            }
        }
    }
    mx.wasPlaying = playing;

    // Lanes played from here: intensity, slot mix and bypass, ports, values.
    for (const auto& id : SessionAutomation::strips(*this)) {
        SessionMixer::Ref r = SessionMixer::find(*this, id);
        if (!r.model || r.model->lanes.empty()) continue;
        double q = -1.0;
        for (const auto& l : r.model->lanes) {
            if (audioTarget(l.target) || l.points.empty()) continue;
            auto& last = mx.autoNow[id];
            if (!SessionAutomation::active(*this, id, *r.model, l.target)) {
                if (last.erase(l.target)) {
                    // The hand values again.
                    if (startsWith(l.target, "mix:") || startsWith(l.target, "bypass:") || startsWith(l.target, "mod:"))
                        SessionMixer::push(*this, id);
                    else if (startsWith(l.target, "midifx:")) playMidiFx(id, l.target, nullptr);
                }
                continue;
            }
            if (q < 0) q = SessionAutomation::quarterNow(*this, r);
            const float v = automationValueAt(l.points, q);
            auto had = last.find(l.target);
            if (had != last.end() && std::abs(had->second - v) < 1e-6f) continue;
            last[l.target] = v;
            SessionAutomation::applyMessage(*this, r, id, l.target, v);
        }
    }
}

float SessionMixer::intensityOf(const BusModel& b) const {
    if (b.strip.automationOn() && !b.strip.overridden.count("intensity")) {
        auto now = autoNow.find(b.id);
        if (now != autoNow.end()) {
            auto v = now->second.find("intensity");
            if (v != now->second.end()) return v->second;
        }
    }
    return b.intensity;
}

// ------------------------------------------------------------------ follow clips

bool Session::shiftAutomation(const std::string& strip, double from, double to, double delta, bool copy) {
    SessionMixer::Ref r = SessionMixer::find(*this, strip);
    if (!r.model || !(to > from) || !std::isfinite(delta) || !std::isfinite(from) || !std::isfinite(to)) return false;
    if (delta == 0.0 && !copy) return true;
    const std::string id = SessionAutomation::idOf(r, strip);
    // Clears [a, b] of a list, keeping the values just outside it.
    auto cut = [](std::vector<AutomationPoint> pts, double a, double b) {
        if (pts.empty()) return pts;
        const float va = automationValueAt(pts, a - kEdge), vb = automationValueAt(pts, b + kEdge);
        std::vector<AutomationPoint> out;
        for (const auto& p : pts)
            if (p.quarter < a - kEdge || p.quarter > b + kEdge) out.push_back(p);
        if (a - kEdge >= 0) out.push_back({a - kEdge, va, false, 0.0f});
        out.push_back({b + kEdge, vb, false, 0.0f});
        std::sort(out.begin(), out.end(), [](const auto& x, const auto& y) { return x.quarter < y.quarter; });
        return out;
    };
    std::vector<std::pair<std::string, std::vector<AutomationPoint>>> changes;
    for (const auto& l : r.model->lanes) {
        const auto& pts = l.points;
        const bool inside = std::any_of(pts.begin(), pts.end(), [&](const auto& p) { return p.quarter >= from && p.quarter < to; });
        if (!inside) continue;
        // What the range holds, with its edges.
        std::vector<AutomationPoint> seg{{from, automationValueAt(pts, from), false, 0.0f}};
        for (const auto& p : pts)
            if (p.quarter > from && p.quarter < to - kEdge) seg.push_back(p);
        seg.push_back({to - kEdge, automationValueAt(pts, to - kEdge), false, 0.0f});
        std::vector<AutomationPoint> next = copy ? pts : cut(pts, from, to - kEdge);
        next = cut(next, from + delta, to + delta - kEdge);
        for (auto p : seg) {
            p.quarter += delta;
            if (p.quarter >= 0) next.push_back(p);
        }
        std::sort(next.begin(), next.end(), [](const auto& x, const auto& y) { return x.quarter < y.quarter; });
        changes.push_back({l.target, std::move(next)});
    }
    if (changes.empty()) return true;
    EditScope editScope(*this, copy ? "Duplicate clip" : "Move clip");
    for (auto& [target, pts] : changes) {
        std::string error;
        setAutomation(id, target, std::move(pts), error);
    }
    return true;
}

}  // namespace signalbox
