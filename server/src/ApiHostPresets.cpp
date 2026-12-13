// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Presets for sound modules (mixer.presets, mixer.applyPreset, mixer.stepPreset,
// mixer.savePreset, mixer.removePreset): named sets of parameter values for
// the Faust or WebAssembly module in a slot.
//
// Two places hold them. Presets that come with a module sit beside it in
// NAME.presets.json (for organ.dsp, organ.presets.json), so whoever writes
// a module can ship its sounds with it. Presets a person saves go to
// ~/.signalbox/presets/NAME/PRESET.json, one file each, and win over a
// module's own preset of the same name. See docs/PRESETS.md.
//
// MIDI effects have the same (midifx.presets, midifx.applyPreset,
// midifx.savePreset, midifx.removePreset): a WebAssembly effect's own sit
// beside its file, a built-in effect's in the bundled modules folder under
// midi-effects/NAME.presets.json, and a person's go to
// ~/.signalbox/presets/midi-effects/NAME/PRESET.json.
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

#include "signalbox/api/ApiHost.h"

namespace signalbox::api {

namespace fs = std::filesystem;

namespace {

using Preset = ModulePreset;

json readJson(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return nullptr;
    std::stringstream ss;
    ss << in.rdbuf();
    return json::parse(ss.str(), nullptr, false);
}

std::map<std::string, float> valuesFrom(const json& j) {
    std::map<std::string, float> out;
    if (!j.is_object()) return out;
    for (auto it = j.begin(); it != j.end(); ++it)
        if (it.value().is_number()) out[it.key()] = it.value().get<float>();
    return out;
}

// A preset's name is also its file's name, so it must be safe as one.
bool nameOk(const std::string& name) {
    if (name.empty() || name.size() > 80 || name.front() == '.' || name.front() == ' ' || name.back() == ' ') return false;
    for (unsigned char c : name)
        if (c < 32 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
            return false;
    return true;
}

// Sorted by name without regard to case, a module's own before a person's of the same name.
void sortPresets(std::vector<Preset>& list) {
    auto lower = [](std::string s) {
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    };
    std::stable_sort(list.begin(), list.end(), [&](const Preset& a, const Preset& b) { return lower(a.name) < lower(b.name); });
}

}  // namespace

// What a slot's presets hang on: the module file in it. Empty when the slot
// holds something else (a built-in, a plugin, code typed in).
static fs::path presetModule(Session& session, const std::string& strip, int slot) {
    DeviceCopy copy;
    if (!session.copyDevice(strip, slot, copy)) return {};
    if ((copy.spec.kind != "faust" && copy.spec.kind != "wasm") || copy.spec.path.empty()) return {};
    return fs::path(copy.spec.path);
}

static fs::path userPresetFolder(const std::string& modulesDir, const fs::path& module, const std::string& group = {}) {
    if (modulesDir.empty() || module.empty()) return {};
    const fs::path presets = fs::path(modulesDir).parent_path() / "presets";
    return (group.empty() ? presets : presets / group) / module.stem();
}

// What a MIDI effect's presets hang on. A WebAssembly effect: its file. A
// built-in one has no file, so it gets a name for one in the bundled
// modules folder, midi-effects/NAME, and its own presets are in
// midi-effects/NAME.presets.json there. Empty for a plugin.
static fs::path midiEffectModule(const std::string& bundledModulesDir, const MidiEffectInfo& fx) {
    if (fx.spec.kind == "wasm" && !fx.spec.path.empty()) return fs::path(fx.spec.path);
    if (fx.spec.kind == "builtin" && !fx.spec.name.empty() && !bundledModulesDir.empty())
        return fs::path(bundledModulesDir) / "midi-effects" / ((fx.spec.name == "arp" ? std::string("arpeggiator") : fx.spec.name) + ".builtin");
    return {};
}

static const char* const kMidiGroup = "midi-effects";

// Writes a person's preset file and says where.
static fs::path writePreset(const fs::path& folder, const fs::path& module, const std::string& name, const json& values) {
    if (folder.empty()) throw ApiError(errc::Unavailable, "This Signalbox has no folder to keep presets in");
    if (!nameOk(name))
        throw ApiError(errc::InvalidValue, "A preset's name is also its file's name: up to 80 characters, without / \\ : * ? \" < > |",
                       json{{"name", name}});
    std::error_code ec;
    fs::create_directories(folder, ec);
    const fs::path file = folder / (name + ".json");
    std::ofstream out(file, std::ios::trunc);
    out << json{{"format", "signalbox-preset"}, {"name", name}, {"module", module.stem().string()}, {"values", values}}.dump(2) << "\n";
    if (!out) throw ApiError(errc::Failed, "Could not write " + file.string());
    return file;
}

std::vector<ModulePreset> modulePresets(const std::string& modulesDir, const fs::path& module, const std::string& group) {
    std::vector<Preset> list;
    if (module.empty()) return list;
    // A person's own, one file each.
    std::error_code ec;
    const fs::path folder = userPresetFolder(modulesDir, module, group);
    if (!folder.empty() && fs::is_directory(folder, ec))
        for (const auto& f : fs::directory_iterator(folder, ec)) {
            if (f.path().extension() != ".json") continue;
            const json j = readJson(f.path());
            if (!j.is_object() || !j.contains("values")) continue;
            Preset p;
            p.name = j.value("name", f.path().stem().string());
            if (!nameOk(p.name)) p.name = f.path().stem().string();
            p.user = true;
            p.values = valuesFrom(j["values"]);
            p.file = f.path();
            list.push_back(std::move(p));
        }
    // The module's own, unless a person's has the same name.
    fs::path beside = module;
    beside.replace_extension(".presets.json");
    const json j = readJson(beside);
    if (j.is_object() && j.contains("presets") && j["presets"].is_array())
        for (const auto& one : j["presets"]) {
            if (!one.is_object() || !one.contains("name") || !one["name"].is_string()) continue;
            Preset p;
            p.name = one["name"].get<std::string>();
            if (!nameOk(p.name)) continue;
            if (std::any_of(list.begin(), list.end(), [&](const Preset& u) { return u.name == p.name; })) continue;
            p.values = valuesFrom(one.value("values", json::object()));
            list.push_back(std::move(p));
        }
    sortPresets(list);
    return list;
}

std::string currentPreset(const std::vector<ModulePreset>& presets, const std::vector<ParameterValueInfo>& now) {
    if (now.empty()) return {};
    for (const auto& preset : presets) {
        bool same = true;
        for (const auto& v : now) {
            const auto named = preset.values.find(v.info.id);
            const float want = std::clamp(named != preset.values.end() ? named->second : v.info.defaultValue, v.info.min, v.info.max);
            if (std::abs(v.value - want) > 0.0005f * (v.info.max - v.info.min) + 1e-6f) {
                same = false;
                break;
            }
        }
        if (same) return preset.name;
    }
    return {};
}

void ApiHost::bindPresets() {
    auto slotOf = [this](const json& p, std::string& strip, int& slot) {
        strip = p["strip"].get<std::string>();
        slot = p["slot"].get<int>();
        // Says "no such strip" or "no such slot" the way the other mixer calls do.
        std::string error;
        if (session_.setParameters(strip, slot, {}, false, error) < 0)
            throw ApiError(errc::NotFound, error, json{{"strip", strip}, {"slot", slot}});
        return presetModule(session_, strip, slot);
    };
    auto presetJson = [](const Preset& p) { return json{{"name", p.name}, {"source", p.user ? "user" : "module"}}; };
    auto find = [this](const fs::path& module, const std::string& name) {
        for (auto& p : modulePresets(options_.modulesDir, module))
            if (p.name == name) return p;
        throw ApiError(errc::NotFound, "No preset named " + name, json{{"name", name}});
    };

    api_->on("mixer.presets", [this, slotOf, presetJson](const json& p, CallContext&) {
        std::string strip;
        int slot = 0;
        const fs::path module = slotOf(p, strip, slot);
        json list = json::array();
        const auto presets = modulePresets(options_.modulesDir, module);
        // Two presets can hold the same values; only the first is marked.
        const std::string on = currentPreset(presets, session_.parameters(strip, slot));
        for (const auto& one : presets) {
            json j = presetJson(one);
            if (!on.empty() && one.name == on) j["current"] = true;
            list.push_back(std::move(j));
        }
        return json{{"presets", list}, {"canSave", !userPresetFolder(options_.modulesDir, module).empty()}};
    });

    api_->on("mixer.applyPreset", [this, slotOf, presetJson, find](const json& p, CallContext&) {
        std::string strip;
        int slot = 0;
        const fs::path module = slotOf(p, strip, slot);
        const Preset preset = find(module, p["name"].get<std::string>());
        std::string error;
        // Part of the way: every knob moves that much of its travel towards the preset.
        const float amount = p.value("amount", 1.0f);
        const int set = amount < 1.0f ? session_.setParameters(strip, slot, blendedParameters(session_.parameters(strip, slot), preset.values, amount), false, error)
                                      : session_.setParameters(strip, slot, preset.values, true, error);
        if (set < 0) throw ApiError(errc::NotFound, error);
        json out = presetJson(preset);
        out["set"] = set;
        return out;
    });

    api_->on("mixer.stepPreset", [this, slotOf, presetJson](const json& p, CallContext&) {
        std::string strip;
        int slot = 0;
        const fs::path module = slotOf(p, strip, slot);
        const auto presets = modulePresets(options_.modulesDir, module);
        if (presets.empty()) throw ApiError(errc::NotFound, "This slot has no presets to step through", json{{"strip", strip}, {"slot", slot}});
        const int n = static_cast<int>(presets.size());
        const int by = p.value("by", 1);
        // Presets that hold the same values sound the same, so they count as one place in the list:
        // forward leaves from the last of them and back from the first, or a step would never get past them.
        const auto now = session_.parameters(strip, slot);
        int at = -1;
        for (int i = 0; i < n; ++i) {
            if (currentPreset({presets[static_cast<size_t>(i)]}, now).empty()) continue;
            if (at < 0 || by >= 0) at = i;
        }
        // From no preset, one step forward lands on the first and one back on the last.
        if (at < 0) at = by >= 0 ? -1 : 0;
        const Preset& preset = presets[static_cast<size_t>((((at + by) % n) + n) % n)];
        std::string error;
        const int set = session_.setParameters(strip, slot, preset.values, true, error);
        if (set < 0) throw ApiError(errc::NotFound, error);
        json out = presetJson(preset);
        out["set"] = set;
        return out;
    });

    api_->on("mixer.savePreset", [this, slotOf, presetJson](const json& p, CallContext&) {
        std::string strip;
        int slot = 0;
        const fs::path module = slotOf(p, strip, slot);
        const std::string name = p["name"].get<std::string>();
        if (module.empty())
            throw ApiError(errc::InvalidValue, "Presets are for sound modules (Faust and WebAssembly files); this slot holds something else");
        json values = json::object();
        for (const auto& v : session_.parameters(strip, slot)) values[v.info.id] = v.value;
        const fs::path file = writePreset(userPresetFolder(options_.modulesDir, module), module, name, values);
        Preset saved;
        saved.name = name;
        saved.user = true;
        json out = presetJson(saved);
        out["path"] = file.string();
        return out;
    });

    api_->on("mixer.removePreset", [this, slotOf, find](const json& p, CallContext&) {
        std::string strip;
        int slot = 0;
        const fs::path module = slotOf(p, strip, slot);
        const Preset preset = find(module, p["name"].get<std::string>());
        if (!preset.user)
            throw ApiError(errc::InvalidValue, preset.name + " comes with the module; only presets you saved can be removed",
                           json{{"name", preset.name}});
        return json{{"removed", preset.name}, {"movedTo", removeToTrash(preset.file.string())}};
    });

    // ---- The same for the effects of a track's MIDI-effect chain. ----
    // The effect at that place, or "no such track" and "no such effect" as the other midifx calls say them.
    auto effectOf = [this](const json& p, std::string& track, int& index) {
        track = p["track"].get<std::string>();
        index = p["index"].get<int>();
        std::string error;
        if (session_.setMidiEffectParameters(track, index, {}, false, error) < 0)
            throw ApiError(errc::NotFound, error, json{{"track", track}, {"index", index}});
        return session_.midiEffects(track)[static_cast<size_t>(index)];
    };
    auto midiPresets = [this](const MidiEffectInfo& fx) {
        return modulePresets(options_.modulesDir, midiEffectModule(options_.bundledModulesDir, fx), kMidiGroup);
    };
    auto midiFind = [midiPresets](const MidiEffectInfo& fx, const std::string& name) {
        for (auto& p : midiPresets(fx))
            if (p.name == name) return p;
        throw ApiError(errc::NotFound, "No preset named " + name, json{{"name", name}});
    };
    auto nowOf = [](const MidiEffectInfo& fx) {
        std::vector<ParameterValueInfo> now;
        for (const auto& p : fx.params) {
            ParameterValueInfo v;
            v.info = p.info;
            v.value = p.value;
            now.push_back(std::move(v));
        }
        return now;
    };

    api_->on("midifx.presets", [this, effectOf, midiPresets, nowOf, presetJson](const json& p, CallContext&) {
        std::string track;
        int index = 0;
        const MidiEffectInfo fx = effectOf(p, track, index);
        const fs::path module = midiEffectModule(options_.bundledModulesDir, fx);
        const auto presets = midiPresets(fx);
        const std::string on = currentPreset(presets, nowOf(fx));
        json list = json::array();
        for (const auto& one : presets) {
            json j = presetJson(one);
            if (!on.empty() && one.name == on) j["current"] = true;
            list.push_back(std::move(j));
        }
        return json{{"presets", list}, {"canSave", !userPresetFolder(options_.modulesDir, module, kMidiGroup).empty()}};
    });

    api_->on("midifx.applyPreset", [this, effectOf, midiFind, presetJson](const json& p, CallContext&) {
        std::string track;
        int index = 0;
        const MidiEffectInfo fx = effectOf(p, track, index);
        const Preset preset = midiFind(fx, p["name"].get<std::string>());
        std::string error;
        const int set = session_.setMidiEffectParameters(track, index, preset.values, true, error);
        if (set < 0) throw ApiError(errc::NotFound, error);
        json out = presetJson(preset);
        out["set"] = set;
        return out;
    });

    api_->on("midifx.savePreset", [this, effectOf, presetJson](const json& p, CallContext&) {
        std::string track;
        int index = 0;
        const MidiEffectInfo fx = effectOf(p, track, index);
        const fs::path module = midiEffectModule(options_.bundledModulesDir, fx);
        if (module.empty())
            throw ApiError(errc::InvalidValue, "Presets are for built-in and WebAssembly MIDI effects; a plugin keeps its own");
        json values = json::object();
        for (const auto& v : fx.params) values[v.info.id] = v.value;
        const fs::path file = writePreset(userPresetFolder(options_.modulesDir, module, kMidiGroup), module, p["name"].get<std::string>(), values);
        Preset saved;
        saved.name = p["name"].get<std::string>();
        saved.user = true;
        json out = presetJson(saved);
        out["path"] = file.string();
        return out;
    });

    api_->on("midifx.removePreset", [this, effectOf, midiFind](const json& p, CallContext&) {
        std::string track;
        int index = 0;
        const MidiEffectInfo fx = effectOf(p, track, index);
        const Preset preset = midiFind(fx, p["name"].get<std::string>());
        if (!preset.user)
            throw ApiError(errc::InvalidValue, preset.name + " comes with the effect; only presets you saved can be removed",
                           json{{"name", preset.name}});
        return json{{"removed", preset.name}, {"movedTo", removeToTrash(preset.file.string())}};
    });
}

}  // namespace signalbox::api
