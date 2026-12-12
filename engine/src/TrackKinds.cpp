// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/TrackKinds.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>

#include "BundledKinds.h"  // generated from kinds/*/signalbox-kind.json

namespace signalbox {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

bool has(const std::vector<std::string>& v, const char* s) { return std::find(v.begin(), v.end(), s) != v.end(); }

bool oneOf(const std::string& s, std::initializer_list<const char*> options) {
    for (const char* o : options)
        if (s == o) return true;
    return false;
}

}  // namespace

bool TrackKindDef::holdsSignal() const { return has(holds, "signal"); }
bool TrackKindDef::holdsAudio() const { return has(holds, "audio"); }
bool TrackKindDef::holdsMidi() const { return has(holds, "midi"); }

bool TrackKinds::validId(const std::string& id) {
    if (id.empty() || id.size() > 200) return false;
    return std::all_of(id.begin(), id.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' ||
               c == '_' || c == '/';
    });
}

bool TrackKinds::parse(const json& j, TrackKindDef& out, std::string& error) {
    try {
        if (!j.is_object()) {
            error = "a track kind is a JSON object";
            return false;
        }
        TrackKindDef d;
        d.id = j.value("id", "");
        if (!validId(d.id)) {
            error = "a track kind needs an id of letters, digits and . - _ / (got '" + d.id + "')";
            return false;
        }
        d.name = j.value("name", d.id);
        d.description = j.value("description", "");
        for (const auto& h : j.value("holds", json::array())) {
            const std::string s = h.get<std::string>();
            if (!oneOf(s, {"audio", "midi", "signal"})) {
                error = "kind " + d.id + ": holds can list audio, midi and signal, not '" + s + "'";
                return false;
            }
            if (!has(d.holds, s.c_str())) d.holds.push_back(s);
        }
        if (d.holdsSignal() && (d.holdsAudio() || d.holdsMidi())) {
            error = "kind " + d.id + ": a track holds signal lanes or clips, not both";
            return false;
        }
        if (j.contains("inputs") && j["inputs"].is_object()) {
            d.audioInput = j["inputs"].value("audio", false);
            d.midiInput = j["inputs"].value("midi", false);
        }
        d.monitor = j.value("monitor", "auto");
        if (!oneOf(d.monitor, {"off", "auto", "on"})) {
            error = "kind " + d.id + ": monitor is off, auto or on";
            return false;
        }
        d.player = j.value("player", "stretch");
        if (!oneOf(d.player, {"stretch", "varispeed"})) {
            error = "kind " + d.id + ": player is stretch or varispeed";
            return false;
        }
        d.gain = j.value("gain", 0.8f);
        if (!(d.gain >= 0.0f && d.gain <= 4.0f)) {
            error = "kind " + d.id + ": gain is 0 to 4";
            return false;
        }
        for (const auto& s : j.value("slots", json::array())) {
            TrackKindDef::StartSlot ss;
            ss.slot = s.value("slot", 0);
            if (ss.slot < 0 || ss.slot > 127) {
                error = "kind " + d.id + ": slots are 0 (instrument) to 127";
                return false;
            }
            ss.kind = s.value("kind", "");
            ss.name = s.value("name", "");
            ss.path = s.value("path", "");
            ss.code = s.value("code", "");
            ss.pluginId = s.value("pluginId", "");
            if (ss.kind.empty()) {
                error = "kind " + d.id + ": each starting slot needs a kind";
                return false;
            }
            d.slots.push_back(ss);
        }
        d.midiEffectChain = d.holdsMidi();
        if (j.contains("midiEffects")) {
            const auto& mj = j["midiEffects"];
            if (mj.is_boolean()) {
                d.midiEffectChain = mj.get<bool>();
            } else if (mj.is_array()) {
                d.midiEffectChain = true;
                for (const auto& s : mj) {
                    TrackKindDef::StartSlot ss;
                    ss.kind = s.value("kind", "");
                    ss.name = s.value("name", "");
                    ss.path = s.value("path", "");
                    ss.code = s.value("code", "");
                    ss.pluginId = s.value("pluginId", "");
                    if (ss.kind.empty()) {
                        error = "kind " + d.id + ": each starting MIDI effect needs a kind";
                        return false;
                    }
                    d.midiEffects.push_back(ss);
                }
            } else {
                error = "kind " + d.id + ": midiEffects is true, false or a list of effects";
                return false;
            }
        }
        if (j.contains("signal") && j["signal"].is_object()) d.signal = signalTrackFromJson(j["signal"]);
        d.editor = j.value("editor", "");
        d.lane = j.value("lane", "");
        d.colour = j.value("colour", "");
        if (!d.colour.empty() && (d.colour.size() != 7 || d.colour[0] != '#')) {
            error = "kind " + d.id + ": colour is #rrggbb";
            return false;
        }
        if (j.contains("controls") && !j["controls"].is_null()) {
            if (!j["controls"].is_array()) {
                error = "kind " + d.id + ": controls is a list";
                return false;
            }
            d.controls = j["controls"].dump();
        }
        out = std::move(d);
        return true;
    } catch (const std::exception& e) {
        error = std::string("track kind: ") + e.what();
        return false;
    }
}

json TrackKinds::toJson(const TrackKindDef& d) {
    json slots = json::array();
    for (const auto& s : d.slots) {
        json sj = {{"slot", s.slot}, {"kind", s.kind}};
        if (!s.name.empty()) sj["name"] = s.name;
        if (!s.path.empty()) sj["path"] = s.path;
        if (!s.code.empty()) sj["code"] = s.code;
        if (!s.pluginId.empty()) sj["pluginId"] = s.pluginId;
        slots.push_back(sj);
    }
    json midiFx = json::array();
    for (const auto& s : d.midiEffects) {
        json sj = {{"kind", s.kind}};
        if (!s.name.empty()) sj["name"] = s.name;
        if (!s.path.empty()) sj["path"] = s.path;
        if (!s.code.empty()) sj["code"] = s.code;
        if (!s.pluginId.empty()) sj["pluginId"] = s.pluginId;
        midiFx.push_back(sj);
    }
    json j = {{"id", d.id},
              {"name", d.name},
              {"description", d.description},
              {"holds", d.holds},
              {"inputs", {{"audio", d.audioInput}, {"midi", d.midiInput}}},
              {"monitor", d.monitor},
              {"gain", d.gain},
              {"player", d.player},
              {"slots", slots},
              {"midiEffects", d.midiEffectChain ? json(midiFx) : json(false)},
              {"editor", d.editor},
              {"lane", d.lane},
              {"colour", d.colour},
              {"owner", d.owner},
              {"folder", d.folder}};
    if (d.holdsSignal()) j["signal"] = signalTrackToJson(d.signal);
    if (!d.controls.empty()) {
        json c = json::parse(d.controls, nullptr, false);
        if (!c.is_discarded()) j["controls"] = c;
    }
    return j;
}

namespace {

// The editor a kind's tracks open when the package names none.
std::string editorOf(const TrackKindDef& d) {
    if (!d.editor.empty()) return d.editor;
    if (d.holdsSignal()) return "signal-lanes";
    if (d.holdsMidi()) return "piano-roll";
    if (d.holdsAudio()) return "audio";
    return "none";
}

std::vector<std::string> sortedHolds(const TrackKindDef& d) {
    auto h = d.holds;
    std::sort(h.begin(), h.end());
    return h;
}

}  // namespace

std::string TrackKinds::misfit(const TrackKindDef& def) const {
    if (def.owner == "bundled") return "";
    // A package with a bundled kind's own id replaces it: allowed.
    if (auto own = layers_.find(def.id); own != layers_.end() && !own->second.empty() && own->second.front().owner == "bundled")
        return "";
    for (const auto& [id, stack] : layers_) {
        if (stack.empty() || stack.front().owner != "bundled") continue;
        const TrackKindDef& b = stack.front();
        if (sortedHolds(b) != sortedHolds(def) || editorOf(b) != editorOf(def)) continue;
        // Signal kinds differ by their lanes: "RGB light" and "Stepper axis"
        // are different things to draw and send.
        if (def.holdsSignal() && !def.signal.lanes.empty()) return "";

        std::string parts;
        auto part = [&](const std::string& text) { parts += " " + text; };
        bool instrument = false, effect = false;
        for (const auto& s : def.slots) (s.slot == 0 ? instrument : effect) = true;
        if (instrument)
            part("Ship what is in slot 0 as an instrument (a Faust or WebAssembly file in modules/instruments, or in an "
                 "extension's \"modules\").");
        if (effect)
            part("Ship what is in its insert slots as an audio effect (a Faust or WebAssembly file in modules/effects, or in "
                 "an extension's \"modules\").");
        if (!def.midiEffects.empty()) part("Ship its MIDI effects as MIDI-effect modules (modules/midi-effects).");
        if (!def.controls.empty()) part("A strip for one track is mixer.declareControls; a module's own knobs show on any track that loads it.");
        if (def.player != b.player) part("The clip player is a setting of any track (tracks.update with player).");
        if (def.holdsSignal()) part("Give a signal kind its own lanes, or offer a preset with signals.registerType.");
        return "kind " + def.id + ": this is the " + b.name + " track type with a different starting setup, not a new type of track. " +
               "A track type is only for a new sort of content or a new editor." + parts +
               " Instruments and effects load on any track. See docs/EXTENDING.md.";
    }
    return "";
}

TrackKinds::TrackKinds() {
    for (const char* text : bundledKinds) {
        TrackKindDef d;
        std::string error;
        // The bundled files are checked by the tests; a broken one is a build bug.
        if (!parse(json::parse(text), d, error)) continue;
        d.owner = "bundled";
        add(std::move(d), error);
    }
}

bool TrackKinds::add(TrackKindDef def, std::string& error) {
    if (!validId(def.id)) {
        error = "a track kind needs an id of letters, digits and . - _ /";
        return false;
    }
    if (def.name.empty()) def.name = def.id;
    if (std::string why = misfit(def); !why.empty()) {
        error = std::move(why);
        return false;
    }
    auto& stack = layers_[def.id];
    if (stack.empty()) order_.push_back(def.id);
    auto same = std::find_if(stack.begin(), stack.end(), [&](const TrackKindDef& d) {
        return d.owner == def.owner && d.folder == def.folder;
    });
    if (same != stack.end())
        *same = std::move(def);
    else
        stack.push_back(std::move(def));
    ++revision_;
    return true;
}

bool TrackKinds::removeOwned(const std::string& owner) {
    if (owner.empty()) return false;
    bool changed = false;
    for (auto it = layers_.begin(); it != layers_.end();) {
        auto& stack = it->second;
        const size_t before = stack.size();
        std::erase_if(stack, [&](const TrackKindDef& d) { return d.owner == owner; });
        changed = changed || stack.size() != before;
        if (stack.empty()) {
            std::erase(order_, it->first);
            it = layers_.erase(it);
        } else {
            ++it;
        }
    }
    if (changed) ++revision_;
    return changed;
}

bool TrackKinds::remove(const std::string& id, const std::string& owner) {
    auto it = layers_.find(id);
    if (it == layers_.end()) return false;
    const size_t before = it->second.size();
    std::erase_if(it->second, [&](const TrackKindDef& d) { return d.owner == owner; });
    const bool changed = it->second.size() != before;
    if (it->second.empty()) {
        std::erase(order_, id);
        layers_.erase(it);
    }
    if (changed) ++revision_;
    return changed;
}

int TrackKinds::loadFolder(const std::string& dir, std::vector<std::string>& errors) {
    // Drop what this folder gave last time, so removed packages go away.
    for (auto it = layers_.begin(); it != layers_.end();) {
        auto& stack = it->second;
        std::erase_if(stack, [&](const TrackKindDef& d) {
            return d.owner == "folder" && fs::path(d.folder).parent_path() == fs::path(dir);
        });
        if (stack.empty()) {
            std::erase(order_, it->first);
            it = layers_.erase(it);
        } else {
            ++it;
        }
    }
    ++revision_;
    refused_.clear();
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) return 0;
    std::vector<fs::path> folders;
    for (const auto& e : fs::directory_iterator(dir, ec))
        if (e.is_directory() && fs::exists(e.path() / "signalbox-kind.json")) folders.push_back(e.path());
    std::sort(folders.begin(), folders.end());
    int n = 0;
    for (const auto& f : folders) {
        auto refuse = [&](const std::string& id, const std::string& name, const std::string& why) {
            errors.push_back((f / "signalbox-kind.json").string() + ": " + why);
            refused_.push_back({f.string(), id.empty() ? f.filename().string() : id, name.empty() ? f.filename().string() : name, why});
        };
        std::ifstream in(f / "signalbox-kind.json");
        std::stringstream ss;
        ss << in.rdbuf();
        const json j = json::parse(ss.str(), nullptr, false);
        TrackKindDef d;
        std::string error;
        if (j.is_discarded()) {
            refuse("", "", "not valid JSON");
            continue;
        }
        if (!parse(j, d, error)) {
            refuse("", j.is_object() && j.contains("name") && j["name"].is_string() ? j["name"].get<std::string>() : "", error);
            continue;
        }
        d.owner = "folder";
        d.folder = f.string();
        const std::string id = d.id, name = d.name;
        if (add(std::move(d), error))
            ++n;
        else
            refuse(id, name, error);
    }
    return n;
}

const TrackKindDef* TrackKinds::find(const std::string& id) const {
    auto it = layers_.find(id);
    return it == layers_.end() || it->second.empty() ? nullptr : &it->second.back();
}

const TrackKindDef* TrackKinds::replaced(const std::string& id) const {
    auto it = layers_.find(id);
    return it == layers_.end() || it->second.size() < 2 ? nullptr : &it->second[it->second.size() - 2];
}

std::vector<TrackKindDef> TrackKinds::list() const {
    std::vector<TrackKindDef> out;
    for (const auto& id : order_)
        if (const TrackKindDef* d = find(id)) out.push_back(*d);
    return out;
}

bool TrackKinds::setEnabled(const std::string& id, bool on) {
    if (!find(id)) return false;
    const bool changed = on ? disabled_.erase(id) > 0 : disabled_.insert(id).second;
    if (changed) ++revision_;
    return true;
}

}  // namespace signalbox
