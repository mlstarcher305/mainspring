// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A track's MIDI-effect chain: the model side (what is saved and shown) of
// Track::midiEffects() in the engine. Effects load through the same slot
// loaders as instruments and inserts (built-in, wasm, plugin), so anything
// that can load a slot can load a MIDI effect once it says it is one.
#include <functional>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <nlohmann/json.hpp>

#include "SessionInternal.h"
#include "signalbox/MidiEffects.h"
#include "signalbox/Session.h"

namespace signalbox {
namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;

constexpr int kMaxMidiEffects = 64;

bool sameMidiSource(const SlotSpec& a, const SlotSpec& b) {
    return a.kind == b.kind && a.name == b.name && a.path == b.path && a.code == b.code && a.pluginId == b.pluginId &&
           a.sandbox == b.sandbox;
}

int64_t modifiedTime(const std::string& path) {
    std::error_code ec;
    const auto t = fs::last_write_time(path, ec);
    if (ec) return 0;
    return static_cast<int64_t>(t.time_since_epoch().count());
}

}  // namespace

// ------------------------------------------------------------------ loading

bool Session::loadMidiFx(TrackModel& m, size_t index, std::string& error) {
    auto& fx = m.midiFx[index];
    fx.error.clear();
    if (isLiveModule(fx.spec.kind) && !fx.spec.path.empty()) fx.fileTime = modifiedTime(fx.spec.path);
    auto it = loaders_.find(fx.spec.kind);
    if (it == loaders_.end()) {
        fx.error = error = "nothing can load slot kind '" + fx.spec.kind + "'";
        return false;
    }
    if (it->second.onMessageThread) {
        SlotLoadResult r;
        try {
            r = it->second.loader(fx.spec, sampleRate_, maxBlock_);
        } catch (const std::exception& e) {
            r.error = e.what();
        }
        installMidiFx(m, fx.uid, std::move(r.processor), r.error);
        error = m.midiFx[index].error;
        return error.empty();
    }
    auto job = std::make_unique<LoadJob>();
    job->generation = generation_;
    job->trackId = m.id;
    job->midiFx = fx.uid;
    job->spec = fx.spec;
    job->loader = it->second.loader;
    job->sampleRate = sampleRate_;
    job->maxBlock = maxBlock_;
    ++fx.loading;
    {
        std::lock_guard<std::mutex> lock(jobMutex_);
        jobs_.push_back(std::move(job));
    }
    jobCv_.notify_one();
    return true;
}

void Session::installMidiFx(TrackModel& m, int uid, std::unique_ptr<Processor> p, const std::string& error) {
    auto it = std::find_if(m.midiFx.begin(), m.midiFx.end(), [&](const auto& f) { return f.uid == uid; });
    if (it == m.midiFx.end()) return;
    const int index = static_cast<int>(it - m.midiFx.begin());
    const int ti = engineTrack(m.id);
    if (ti < 0) return;
    if (p && !p->isMidiEffect()) {
        it->error = std::string(p->name()) + " is not a MIDI effect: it changes " +
                    (p->isInstrument() ? "nothing (it is an instrument)" : "audio, so it goes in an insert slot");
        p.reset();
    } else if (!p) {
        it->error = error.empty() ? "could not load" : error;
    }
    if (!p) {
        notify(SessionEvent::Kind::Error, m.id, -1, it->error);
        engine_->track(ti).midiEffects().replace(index, nullptr);
        it->processor = nullptr;
        it->loadedName.clear();
        notify(SessionEvent::Kind::Track, m.id);
        return;
    }
    if (!it->spec.state.empty()) p->loadState(it->spec.state);
    it->paramInfos = p->parameters();
    // Saved values first, then defaults for the rest; drop values for
    // parameters this version no longer has.
    for (auto pi = it->params.begin(); pi != it->params.end();) {
        const bool known = std::any_of(it->paramInfos.begin(), it->paramInfos.end(),
                                       [&](const ParameterInfo& i) { return i.id == pi->first; });
        pi = known ? std::next(pi) : it->params.erase(pi);
    }
    for (size_t i = 0; i < it->paramInfos.size(); ++i) {
        const auto& info = it->paramInfos[i];
        auto v = it->params.find(info.id);
        p->setParameter(static_cast<int>(i), v != it->params.end() ? v->second : info.defaultValue);
    }
    it->processor = p.get();
    it->loadedName = p->name();
    it->error.clear();
    engine_->track(ti).midiEffects().replace(index, std::move(p));
    notify(SessionEvent::Kind::Track, m.id);
}

void Session::finishMidiFxJob(LoadJob& job) {
    TrackModel* m = findModel(job.trackId);
    if (!m) return;
    auto it = std::find_if(m->midiFx.begin(), m->midiFx.end(), [&](const auto& f) { return f.uid == job.midiFx; });
    if (it == m->midiFx.end()) return;  // removed since
    it->loading = std::max(0, it->loading - 1);
    if (!sameMidiSource(it->spec, job.spec)) return;  // replaced since
    installMidiFx(*m, job.midiFx, std::move(job.result.processor), job.result.error);
}

void Session::watchMidiFxFiles() {
    for (auto& m : tracks_)
        for (size_t i = 0; i < m.midiFx.size(); ++i) {
            auto& fx = m.midiFx[i];
            if (!isLiveModule(fx.spec.kind) || fx.spec.path.empty() || !fx.spec.watch) continue;
            const int64_t t = modifiedTime(fx.spec.path);
            if (t != 0 && fx.fileTime != 0 && t != fx.fileTime) {
                std::string error;
                loadMidiFx(m, i, error);  // reload; records the new time
                return;
            }
            if (fx.fileTime == 0) fx.fileTime = t;
        }
}

// ------------------------------------------------------------------ edits

bool Session::addMidiEffect(const std::string& trackId, int index, const SlotSpec& spec, std::string& error) {
    TrackModel* m = findModel(trackId);
    if (!m) {
        error = "no track " + trackId;
        return false;
    }
    if (spec.empty()) {
        error = "a MIDI effect needs a kind";
        return false;
    }
    if (m->midiFx.size() >= static_cast<size_t>(kMaxMidiEffects)) {
        error = "a track holds up to " + std::to_string(kMaxMidiEffects) + " MIDI effects";
        return false;
    }
    EditScope editScope(*this, "Add MIDI effect");
    const int ti = engineTrack(trackId);
    if (ti < 0) {
        error = "no track " + trackId;
        return false;
    }
    const int size = static_cast<int>(m->midiFx.size());
    if (index < 0 || index > size) index = size;
    TrackModel::MidiFx fx;
    fx.uid = ++midiFxCounter_;
    fx.spec = spec;
    m->midiFx.insert(m->midiFx.begin() + index, fx);
    midiEffectsMoved(trackId, [index](int i) { return i >= index ? i + 1 : i; });
    engine_->track(ti).midiEffects().insert(index, nullptr);
    markDirty();
    loadMidiFx(*m, static_cast<size_t>(index), error);
    error.clear();  // the effect stays, showing its error, as a slot does
    notify(SessionEvent::Kind::Track, trackId);
    return true;
}

bool Session::setMidiEffect(const std::string& trackId, int index, const SlotSpec& spec, std::string& error) {
    TrackModel* m = findModel(trackId);
    if (!m || index < 0 || index >= static_cast<int>(m->midiFx.size())) {
        error = m ? "no MIDI effect " + std::to_string(index) : "no track " + trackId;
        return false;
    }
    if (spec.empty()) return removeMidiEffect(trackId, index, error);
    EditScope editScope(*this, "Change MIDI effect");
    auto& fx = m->midiFx[static_cast<size_t>(index)];
    const bool same = sameMidiSource(fx.spec, spec);
    fx.spec = spec;
    if (!same) {
        fx.params.clear();
        fx.paramInfos.clear();
        // Knobs pinned or learned for the effect that was here go with it.
        midiEffectsMoved(trackId, [index](int i) { return i == index ? -1 : i; });
    }
    markDirty();
    loadMidiFx(*m, static_cast<size_t>(index), error);
    error.clear();
    notify(SessionEvent::Kind::Track, trackId);
    return true;
}

// Pinned controls and learned MIDI controls name a MIDI effect by its place
// in the chain ("midifx:INDEX:ID"), so they follow when places change.
// `newIndexOf` gives the new place, or -1 for an effect that is gone.
static std::string renumberMidiFx(const std::string& t, const std::function<int(int)>& newIndexOf) {
    if (t.rfind("midifx:", 0) != 0) return t;
    const auto colon = t.find(':', 7);
    if (colon == std::string::npos) return t;
    const int now = newIndexOf(std::atoi(t.substr(7, colon - 7).c_str()));
    return now < 0 ? std::string() : "midifx:" + std::to_string(now) + t.substr(colon);
}

bool Session::midiFxTarget(const std::string& trackId, const std::string& target, int& index, int& param) const {
    if (target.rfind("midifx:", 0) != 0) return false;
    const auto colon = target.find(':', 7);
    if (colon == std::string::npos || colon == 7 || colon + 1 >= target.size()) return false;
    for (size_t i = 7; i < colon; ++i)
        if (target[i] < '0' || target[i] > '9') return false;
    const TrackModel* m = findModel(trackId);
    index = std::atoi(target.substr(7, colon - 7).c_str());
    if (!m || index >= static_cast<int>(m->midiFx.size())) return false;
    const auto& infos = m->midiFx[static_cast<size_t>(index)].paramInfos;
    const std::string id = target.substr(colon + 1);
    const auto it = std::find_if(infos.begin(), infos.end(), [&](const auto& i) { return i.id == id; });
    if (it == infos.end()) return false;
    param = static_cast<int>(it - infos.begin());
    return true;
}

float Session::midiFxHand(const std::string& trackId, const std::string& target) const {
    int index = 0, param = 0;
    if (!midiFxTarget(trackId, target, index, param)) return 0.0f;
    const auto& fx = findModel(trackId)->midiFx[static_cast<size_t>(index)];
    const auto& info = fx.paramInfos[static_cast<size_t>(param)];
    const auto v = fx.params.find(info.id);
    return v != fx.params.end() ? v->second : info.defaultValue;
}

void Session::playMidiFx(const std::string& trackId, const std::string& target, const float* lane) {
    int index = 0, param = 0;
    if (!midiFxTarget(trackId, target, index, param)) return;
    const auto& info = findModel(trackId)->midiFx[static_cast<size_t>(index)].paramInfos[static_cast<size_t>(param)];
    float v = lane ? *lane : midiFxHand(trackId, target);
    v = std::clamp(v, std::min(info.min, info.max), std::max(info.min, info.max));
    if (!info.choices.empty()) v = std::round(v);
    if (const int ti = engineTrack(trackId); ti >= 0) engine_->track(ti).midiEffects().setParameter(index, param, v);
    notify(SessionEvent::Kind::Track, trackId);
}

void Session::midiEffectsMoved(const std::string& trackId, const std::function<int(int)>& newIndexOf) {
    // Automation lanes follow too; the lanes of an effect that is gone go with it.
    if (auto strip = mixer_->tracks.find(trackId); strip != mixer_->tracks.end()) {
        auto& lanes = strip->second.lanes;
        for (auto& l : lanes) l.target = renumberMidiFx(l.target, newIndexOf);
        std::erase_if(lanes, [](const auto& l) { return l.target.empty(); });
        std::set<std::string> overridden;
        for (const auto& t : strip->second.overridden)
            if (const std::string now = renumberMidiFx(t, newIndexOf); !now.empty()) overridden.insert(now);
        strip->second.overridden = std::move(overridden);
        // What the lanes last sent is sent again from the new places.
        if (auto now = mixer_->autoNow.find(trackId); now != mixer_->autoNow.end())
            std::erase_if(now->second, [](const auto& v) { return v.first.rfind("midifx:", 0) == 0; });
    }
    if (auto it = mixer_->pinned.find(trackId); it != mixer_->pinned.end()) {
        std::vector<ControlSpec> kept;
        for (auto c : it->second) {
            const std::string target = renumberMidiFx(c.target, newIndexOf);
            if (target.empty()) continue;
            if (c.id == c.target) c.id = target;
            c.target = target;
            kept.push_back(std::move(c));
        }
        it->second = std::move(kept);
    }
    std::vector<SessionMixer::Learned> learned;
    for (auto l : mixer_->learned) {
        if (l.strip == trackId) {
            l.control = renumberMidiFx(l.control, newIndexOf);
            if (l.control.empty()) continue;
        }
        learned.push_back(std::move(l));
    }
    mixer_->learned = std::move(learned);
}

bool Session::removeMidiEffect(const std::string& trackId, int index, std::string& error) {
    TrackModel* m = findModel(trackId);
    if (!m || index < 0 || index >= static_cast<int>(m->midiFx.size())) {
        error = m ? "no MIDI effect " + std::to_string(index) : "no track " + trackId;
        return false;
    }
    EditScope editScope(*this, "Remove MIDI effect");
    m->midiFx.erase(m->midiFx.begin() + index);
    midiEffectsMoved(trackId, [index](int i) { return i == index ? -1 : i > index ? i - 1 : i; });
    const int ti = engineTrack(trackId);
    if (ti >= 0) engine_->track(ti).midiEffects().remove(index);
    markDirty();
    notify(SessionEvent::Kind::Track, trackId);
    return true;
}

bool Session::moveMidiEffect(const std::string& trackId, int from, int to, std::string& error) {
    TrackModel* m = findModel(trackId);
    const int size = m ? static_cast<int>(m->midiFx.size()) : 0;
    if (!m || from < 0 || from >= size || to < 0 || to >= size) {
        error = m ? "MIDI effect positions are 0 to " + std::to_string(size - 1) : "no track " + trackId;
        return false;
    }
    if (from == to) return true;
    EditScope editScope(*this, "Move MIDI effect");
    auto fx = std::move(m->midiFx[static_cast<size_t>(from)]);
    m->midiFx.erase(m->midiFx.begin() + from);
    m->midiFx.insert(m->midiFx.begin() + to, std::move(fx));
    midiEffectsMoved(trackId, [from, to](int i) {
        if (i == from) return to;
        if (from < to) return i > from && i <= to ? i - 1 : i;
        return i >= to && i < from ? i + 1 : i;
    });
    const int ti = engineTrack(trackId);
    if (ti >= 0) engine_->track(ti).midiEffects().move(from, to);
    markDirty();
    notify(SessionEvent::Kind::Track, trackId);
    return true;
}

bool Session::copyMidiEffect(const std::string& trackId, int index, DeviceCopy& out) const {
    const TrackModel* m = findModel(trackId);
    if (!m || index < 0 || index >= static_cast<int>(m->midiFx.size())) return false;
    const auto& fx = m->midiFx[static_cast<size_t>(index)];
    out = {};
    out.spec = fx.spec;
    if (fx.processor) {
        std::string st = fx.processor->saveState();
        if (!st.empty()) out.spec.state = std::move(st);
    }
    out.params = fx.params;
    out.bypass = fx.bypass;
    return !out.spec.empty();
}

bool Session::pasteMidiEffect(const std::string& trackId, int index, const DeviceCopy& copy, std::string& error) {
    TrackModel* m = findModel(trackId);
    if (!m) {
        error = "no track " + trackId;
        return false;
    }
    if (copy.spec.empty()) {
        error = "nothing to paste";
        return false;
    }
    if (m->midiFx.size() >= static_cast<size_t>(kMaxMidiEffects)) {
        error = "a track holds up to " + std::to_string(kMaxMidiEffects) + " MIDI effects";
        return false;
    }
    const int ti = engineTrack(trackId);
    if (ti < 0) {
        error = "no track " + trackId;
        return false;
    }
    EditScope editScope(*this, "Paste MIDI effect");
    const int size = static_cast<int>(m->midiFx.size());
    if (index < 0 || index > size) index = size;
    TrackModel::MidiFx fx;
    fx.uid = ++midiFxCounter_;
    fx.spec = copy.spec;
    fx.params = copy.params;  // applied as it loads
    fx.bypass = copy.bypass;
    m->midiFx.insert(m->midiFx.begin() + index, fx);
    engine_->track(ti).midiEffects().insert(index, nullptr);
    if (copy.bypass) engine_->track(ti).midiEffects().setBypass(index, true);
    markDirty();
    loadMidiFx(*m, static_cast<size_t>(index), error);
    error.clear();
    notify(SessionEvent::Kind::Track, trackId);
    return true;
}

bool Session::setMidiEffectBypass(const std::string& trackId, int index, bool bypass, std::string& error) {
    TrackModel* m = findModel(trackId);
    if (!m || index < 0 || index >= static_cast<int>(m->midiFx.size())) {
        error = m ? "no MIDI effect " + std::to_string(index) : "no track " + trackId;
        return false;
    }
    EditScope editScope(*this, "Bypass MIDI effect");
    m->midiFx[static_cast<size_t>(index)].bypass = bypass;
    const int ti = engineTrack(trackId);
    if (ti >= 0) engine_->track(ti).midiEffects().setBypass(index, bypass);
    markDirty();
    notify(SessionEvent::Kind::Track, trackId);
    return true;
}

bool Session::setMidiEffectParameter(const std::string& trackId, int index, const std::string& paramId, float value,
                                     std::string& error) {
    TrackModel* m = findModel(trackId);
    if (!m || index < 0 || index >= static_cast<int>(m->midiFx.size())) {
        error = m ? "no MIDI effect " + std::to_string(index) : "no track " + trackId;
        return false;
    }
    auto& fx = m->midiFx[static_cast<size_t>(index)];
    auto it = std::find_if(fx.paramInfos.begin(), fx.paramInfos.end(), [&](const auto& i) { return i.id == paramId; });
    if (it == fx.paramInfos.end()) {
        error = "MIDI effect " + std::to_string(index) + " has no parameter " + paramId;
        return false;
    }
    if (!std::isfinite(value)) {
        error = "not a number";
        return false;
    }
    EditScope editScope(*this, "Parameter");
    value = std::clamp(value, std::min(it->min, it->max), std::max(it->min, it->max));
    if (!it->choices.empty()) value = std::round(value);
    const auto had = fx.params.find(paramId);
    const float was = had != fx.params.end() ? had->second : it->defaultValue;
    fx.params[paramId] = value;
    const int ti = engineTrack(trackId);
    if (ti >= 0)
        engine_->track(ti).midiEffects().setParameter(index, static_cast<int>(it - fx.paramInfos.begin()), value);
    // A lane on this parameter: the move is recorded, or takes over from the lane.
    handMoved(trackId, "midifx:" + std::to_string(index) + ":" + paramId, value, was);
    markDirty();
    notify(SessionEvent::Kind::Track, trackId);
    return true;
}

int Session::setMidiEffectParameters(const std::string& trackId, int index, const std::map<std::string, float>& values,
                                     bool othersToDefault, std::string& error) {
    const TrackModel* m = findModel(trackId);
    if (!m || index < 0 || index >= static_cast<int>(m->midiFx.size())) {
        error = m ? "no MIDI effect " + std::to_string(index) : "no track " + trackId;
        return -1;
    }
    // A copy: setting a parameter tells listeners, who may change the list.
    const std::vector<ParameterInfo> infos = m->midiFx[static_cast<size_t>(index)].paramInfos;
    // Nothing to set is no edit: no undo step for it.
    if (infos.empty() || (values.empty() && !othersToDefault)) return 0;
    EditScope editScope(*this, "Preset");
    int named = 0;
    for (const auto& info : infos) {
        const auto it = values.find(info.id);
        if (it == values.end() && !othersToDefault) continue;
        if (it != values.end() && !std::isfinite(it->second)) continue;
        std::string ignored;
        if (setMidiEffectParameter(trackId, index, info.id, it != values.end() ? it->second : info.defaultValue, ignored) && it != values.end())
            ++named;
    }
    return named;
}

std::vector<MidiEffectInfo> Session::midiEffects(const std::string& trackId) const {
    std::vector<MidiEffectInfo> out;
    const TrackModel* m = findModel(trackId);
    if (!m) return out;
    for (size_t i = 0; i < m->midiFx.size(); ++i) {
        const auto& fx = m->midiFx[i];
        MidiEffectInfo info;
        info.index = static_cast<int>(i);
        info.spec = fx.spec;
        info.bypass = fx.bypass;
        info.loadedName = fx.loadedName;
        info.error = fx.error;
        info.loading = fx.loading > 0;
        const auto playing = mixer_->autoNow.find(trackId);
        for (const auto& p : fx.paramInfos) {
            auto v = fx.params.find(p.id);
            float value = v != fx.params.end() ? v->second : p.defaultValue;
            // While a lane plays the parameter, its value is the one to show.
            if (playing != mixer_->autoNow.end())
                if (auto lane = playing->second.find("midifx:" + std::to_string(i) + ":" + p.id); lane != playing->second.end())
                    value = p.choices.empty() ? lane->second : std::round(lane->second);
            info.params.push_back({p, value});
        }
        out.push_back(std::move(info));
    }
    return out;
}

Processor* Session::midiEffectProcessor(const std::string& trackId, int index) const {
    const TrackModel* m = findModel(trackId);
    if (!m || index < 0 || index >= static_cast<int>(m->midiFx.size())) return nullptr;
    return m->midiFx[static_cast<size_t>(index)].processor;
}

// ------------------------------------------------------------------ project file

json Session::midiFxToJson(const TrackModel& m) const {
    json list = json::array();
    for (const auto& fx : m.midiFx) {
        const SlotSpec& s = fx.spec;
        json j = {{"kind", s.kind}};
        if (!s.name.empty()) j["name"] = s.name;
        if (!s.path.empty()) j["path"] = s.path;
        if (!s.code.empty()) j["code"] = s.code;
        if (!s.pluginId.empty()) j["plugin"] = s.pluginId;
        if (s.sandbox) j["sandbox"] = true;
        if (isLiveModule(s.kind)) j["watch"] = s.watch;
        std::string state = s.state;
        if (fx.processor) {
            const std::string now = fx.processor->saveState();
            if (!now.empty()) state = now;
        }
        if (!state.empty()) j["state"] = state;
        if (fx.bypass) j["bypass"] = true;
        if (!fx.params.empty()) j["params"] = fx.params;
        list.push_back(j);
    }
    return list;
}

std::vector<Session::TrackModel::MidiFx> Session::midiFxFromJson(const json& t) {
    std::vector<TrackModel::MidiFx> out;
    if (!t.contains("midiEffects") || !t["midiEffects"].is_array()) return out;
    for (const auto& j : t["midiEffects"]) {
        if (!j.is_object()) throw std::runtime_error("a MIDI effect is an object");
        TrackModel::MidiFx fx;
        fx.spec.kind = j.at("kind").get<std::string>();
        fx.spec.name = j.value("name", "");
        fx.spec.path = j.value("path", "");
        fx.spec.code = j.value("code", "");
        fx.spec.pluginId = j.value("plugin", "");
        fx.spec.sandbox = j.value("sandbox", false);
        fx.spec.watch = j.value("watch", true);
        fx.spec.state = j.value("state", "");
        fx.bypass = j.value("bypass", false);
        if (j.contains("params") && j["params"].is_object())
            for (const auto& [id, v] : j["params"].items())
                if (v.is_number() && std::isfinite(v.get<double>())) fx.params[id] = v.get<float>();
        out.push_back(std::move(fx));
        if (out.size() >= static_cast<size_t>(kMaxMidiEffects)) break;
    }
    return out;
}

// Makes a track's chain match `want` (after open, undo or redo): effects
// with the same source keep their instance and just take the new bypass and
// values; the rest load again.
void Session::applyMidiFx(TrackModel& m, const std::vector<TrackModel::MidiFx>& want) {
    const int ti = engineTrack(m.id);
    if (ti < 0) return;
    MidiChain& chain = engine_->track(ti).midiEffects();
    bool changed = false;
    // Drop extra effects from the end.
    while (m.midiFx.size() > want.size()) {
        chain.remove(static_cast<int>(m.midiFx.size()) - 1);
        m.midiFx.pop_back();
        changed = true;
    }
    for (size_t i = 0; i < want.size(); ++i) {
        const auto& w = want[i];
        if (i >= m.midiFx.size()) {
            TrackModel::MidiFx fx = w;
            fx.uid = ++midiFxCounter_;
            m.midiFx.push_back(fx);
            chain.insert(static_cast<int>(i), nullptr);
            chain.setBypass(static_cast<int>(i), w.bypass);
            std::string error;
            loadMidiFx(m, i, error);
            changed = true;
            continue;
        }
        auto& have = m.midiFx[i];
        if (!sameMidiSource(have.spec, w.spec)) {
            have.spec = w.spec;
            have.params = w.params;
            have.bypass = w.bypass;
            have.paramInfos.clear();
            chain.setBypass(static_cast<int>(i), w.bypass);
            std::string error;
            loadMidiFx(m, i, error);
            changed = true;
            continue;
        }
        if (have.bypass != w.bypass) {
            have.bypass = w.bypass;
            chain.setBypass(static_cast<int>(i), w.bypass);
            changed = true;
        }
        if (have.params != w.params) {
            have.params = w.params;
            for (size_t p = 0; p < have.paramInfos.size(); ++p) {
                const auto& info = have.paramInfos[p];
                auto v = have.params.find(info.id);
                chain.setParameter(static_cast<int>(i), static_cast<int>(p),
                                   v != have.params.end() ? v->second : info.defaultValue);
            }
            changed = true;
        }
    }
    if (changed) notify(SessionEvent::Kind::Track, m.id);
}

}  // namespace signalbox
