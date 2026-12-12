// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The drums.* methods: drum racks (slot kind "drums"), their pads, hitting
// pads, and the drums.pads event for pad controller lights.
#include <algorithm>
#include <cmath>

#include "signalbox/DrumRack.h"
#include "signalbox/api/Api.h"
#include "signalbox/api/Server.h"
#include "signalbox/api/SessionApi.h"

namespace signalbox::api {

namespace {

double round4(double v) { return std::round(v * 1e4) / 1e4; }

std::string lightOf(const Session::PadInfo& p) {
    if (p.pad.source == "empty") return "empty";
    if (!p.error.empty()) return "error";
    if (p.pad.mute) return "muted";
    return p.playing > 0 ? "playing" : "ready";
}

json lightJson(const Session::PadInfo& p) {
    return {{"index", p.index}, {"light", lightOf(p)}, {"hits", p.hits}, {"playing", p.playing}, {"shade", p.pad.displayColour()}};
}

}  // namespace

json SessionApi::drumPadJson(const Session::PadInfo& info) {
    const DrumPad& p = info.pad;
    const int inBank = info.index % DrumKit::kPadsPerBank;
    json j = {{"index", info.index},
              {"bank", info.index / DrumKit::kPadsPerBank},
              {"row", inBank / 4},
              {"column", inBank % 4},
              {"note", p.note},
              {"name", p.name},
              {"label", p.displayName()},
              {"colour", p.colour},
              {"shade", p.displayColour()},
              {"source", p.source},
              {"choke", p.choke},
              {"mode", p.mode},
              {"mute", p.mute},
              {"error", info.error},
              {"light", lightOf(info)},
              {"hits", info.hits},
              {"playing", info.playing}};
    if (p.source == "synth") {
        j["model"] = p.model;
        j["character"] = p.character;
    }
    if (p.source == "sample") j["path"] = p.path;
    for (const auto& n : DrumKit::padParams()) j[n] = round4(DrumKit::padValue(p, n));
    if (!p.effects.empty()) {
        json fx = json::array();
        for (const auto& e : p.effects) {
            json ej = {{"kind", e.kind}};
            if (!e.name.empty()) ej["name"] = e.name;
            if (!e.code.empty()) ej["code"] = e.code;
            if (!e.path.empty()) ej["path"] = e.path;
            if (!e.pluginId.empty()) ej["pluginId"] = e.pluginId;
            if (e.sandbox) ej["sandbox"] = true;
            fx.push_back(std::move(ej));
        }
        j["effects"] = std::move(fx);
    }
    return j;
}

void SessionApi::bindDrums() {
    // The track's drum rack slot: the one asked for, else its first.
    auto slotOf = [this](const json& p) {
        const SessionState s = session_.state();
        const TrackInfo& t = track(s, p["track"]);
        const int slot = p.contains("slot") ? p["slot"].get<int>() : session_.drumSlot(t.id);
        DrumKit k;
        if (slot < 0 || !session_.drumKit(t.id, slot, k))
            throw ApiError(errc::NotFound, "Track '" + t.id + "' has no drum rack" +
                                               (p.contains("slot") ? " in slot " + std::to_string(slot) : std::string()),
                           json{{"track", t.id}});
        return std::pair<std::string, int>(t.id, slot);
    };
    auto kitJson = [this](const std::string& track, int slot) {
        DrumKit k;
        session_.drumKit(track, slot, k);
        json pads = json::array();
        for (const auto& p : session_.pads(track, slot)) pads.push_back(drumPadJson(p));
        return json{{"track", track}, {"slot", slot}, {"name", k.name}, {"banks", k.banks}, {"volume", round4(k.volume)}, {"pads", pads}};
    };
    auto padJson = [this](const std::string& track, int slot, int index) {
        const auto all = session_.pads(track, slot);
        if (index < 0 || index >= static_cast<int>(all.size()))
            throw ApiError(errc::NotFound, "The drum rack on '" + track + "' has no pad " + std::to_string(index));
        return drumPadJson(all[static_cast<size_t>(index)]);
    };
    // Applies a pad change (DrumPadChange) to `pad`; true if it changes more than sound values.
    auto change = [](DrumPad& pad, const json& c, const CallContext& ctx, SessionApi& self) {
        bool structural = false;
        const std::string source = c.value("source", pad.source);
        const bool newVoice = (c.contains("source") && source != pad.source) || (c.contains("model") && source == "synth") ||
                              (c.contains("path") && source == "sample");
        if (newVoice) {
            const int note = pad.note;
            const std::string name = pad.name, colour = pad.colour;
            const int choke = pad.choke;
            const std::vector<PadEffect> effects = pad.effects;
            if (source == "synth") {
                const std::string model = c.value("model", pad.model);
                if (!drumModel(model)) throw ApiError(errc::InvalidValue, "No drum voice called '" + model + "' (see drums.catalog)");
                pad = DrumKit::voicePad(model, c.value("character", pad.character));
                pad.choke = c.contains("choke") ? pad.choke : choke;
            } else if (source == "sample") {
                const std::string path = c.value("path", pad.path);
                if (path.empty()) throw ApiError(errc::InvalidValue, "A sample pad needs a path");
                pad = DrumKit::samplePad(path);
                pad.choke = choke;
            } else {
                pad = DrumPad{};
            }
            pad.note = note;
            pad.name = name;
            pad.colour = colour;
            pad.effects = effects;
            structural = true;
        }
        if (c.contains("effects")) {
            pad.effects.clear();
            for (const auto& ej : c["effects"]) {
                // Each passes the checks a slot would.
                const SlotSpec spec = self.slotSpecFrom(ej, ctx);
                pad.effects.push_back({spec.kind, spec.name, spec.path, spec.code, spec.pluginId, spec.sandbox});
            }
            structural = true;
        }
        if (c.contains("path")) self.requireLocal(ctx, "Loading samples from a file");
        if (c.contains("note")) pad.note = c["note"].get<int>(), structural = true;
        if (c.contains("name")) pad.name = c["name"].get<std::string>(), structural = true;
        if (c.contains("colour")) {
            const std::string col = c["colour"].get<std::string>();
            if (!col.empty() && (col.size() != 7 || col[0] != '#'))
                throw ApiError(errc::InvalidValue, "Colours are #rrggbb, or empty for the voice's");
            pad.colour = col;
            structural = true;
        }
        if (c.contains("character") && !newVoice) pad.character = c["character"].get<std::string>(), structural = true;
        if (c.contains("model") && !newVoice) pad.model = c["model"].get<std::string>(), structural = true;
        if (c.contains("choke")) pad.choke = c["choke"].get<int>(), structural = true;
        if (c.contains("mode")) pad.mode = c["mode"].get<std::string>(), structural = true;
        if (c.contains("mute")) pad.mute = c["mute"].get<bool>(), structural = true;
        for (const auto& n : DrumKit::padParams())
            if (c.contains(n)) DrumKit::setPadValue(pad, n, c[n].get<float>());
        return structural;
    };

    api_.on("drums.get", [slotOf, kitJson](const json& p, CallContext&) {
        const auto [track, slot] = slotOf(p);
        return kitJson(track, slot);
    });

    api_.on("drums.set", [this, kitJson, change](const json& p, CallContext& ctx) {
        const SessionState s = session_.state();
        const TrackInfo& t = track(s, p["track"]);
        int slot = p.contains("slot") ? p["slot"].get<int>() : session_.drumSlot(t.id);
        if (slot < 0) slot = 0;
        const int given = static_cast<int>(p.contains("preset")) + static_cast<int>(p.contains("folder")) +
                          static_cast<int>(p.contains("kit"));
        if (given != 1) throw ApiError(errc::InvalidValue, "Give one of preset, folder or kit");
        DrumKit kit;
        bool reset = p.value("reset", false);
        std::string error;
        if (p.contains("preset")) {
            if (!DrumKit::preset(p["preset"].get<std::string>(), kit))
                throw ApiError(errc::InvalidValue, "No built-in kit called '" + p["preset"].get<std::string>() + "' (see drums.catalog)");
            reset = true;
        } else if (p.contains("folder")) {
            requireLocal(ctx, "Loading samples from a folder");
            if (!DrumKit::fromFolder(p["folder"].get<std::string>(), kit, error)) throw ApiError(errc::InvalidValue, error);
            reset = true;
        } else {
            const json& k = p["kit"];
            DrumKit current;
            if (!session_.drumKit(t.id, slot, current)) current = DrumKit::empty(1);
            kit = current;
            if (k.contains("name")) kit.name = k["name"].get<std::string>();
            if (k.contains("volume")) kit.volume = k["volume"].get<float>();
            if (k.contains("banks")) kit.banks = k["banks"].get<int>();
            if (k.contains("pads")) {
                kit.pads.clear();
                kit.banks = std::max(kit.banks, static_cast<int>((k["pads"].size() + 15) / 16));
                for (const auto& pj : k["pads"]) {
                    DrumPad pad;
                    pad.note = 36 + static_cast<int>(kit.pads.size());
                    if (pj.contains("source") && !pj.contains("model") && pj["source"] == "synth")
                        throw ApiError(errc::InvalidValue, "Synth pads need a model (see drums.catalog)");
                    change(pad, pj, ctx, *this);
                    kit.pads.push_back(pad);
                }
            }
            kit.fit();
        }
        if (!session_.setDrumKit(t.id, slot, kit, reset, error)) throw ApiError(errc::InvalidValue, error);
        return kitJson(t.id, slot);
    });

    api_.on("drums.setPad", [this, slotOf, padJson, change](const json& p, CallContext& ctx) {
        const auto [track, slot] = slotOf(p);
        const int index = p["pad"].get<int>();
        DrumKit kit;
        session_.drumKit(track, slot, kit);
        if (index < 0 || index >= static_cast<int>(kit.pads.size()))
            throw ApiError(errc::NotFound, "The drum rack on '" + track + "' has no pad " + std::to_string(index) + " (it has " +
                                               std::to_string(kit.pads.size()) + ")");
        DrumPad pad = kit.pads[static_cast<size_t>(index)];
        const json& c = p["change"];
        std::string error;
        if (change(pad, c, ctx, *this)) {
            if (!session_.setDrumPad(track, slot, index, pad, error)) throw ApiError(errc::InvalidValue, error);
        } else {
            for (const auto& n : DrumKit::padParams())
                if (c.contains(n) &&
                    !session_.setParameter(track, slot, "p" + std::to_string(index + 1) + "." + n, DrumKit::padValue(pad, n), error))
                    throw ApiError(errc::InvalidValue, error);
        }
        return padJson(track, slot, index);
    });

    api_.on("drums.hit", [this, slotOf](const json& p, CallContext&) {
        const auto [track, slot] = slotOf(p);
        DrumKit kit;
        session_.drumKit(track, slot, kit);
        int pad = p.value("pad", -1);
        if (p.contains("note")) {
            pad = kit.padForNote(p["note"].get<int>());
            if (pad < 0) throw ApiError(errc::NotFound, "No pad plays note " + std::to_string(p["note"].get<int>()));
        }
        if (pad < 0) throw ApiError(errc::InvalidValue, "Say which pad: pad or note");
        if (!session_.hitPad(track, slot, pad, p.value("velocity", 0.8f)))
            throw ApiError(errc::NotFound, "The drum rack on '" + track + "' has no pad " + std::to_string(pad));
        return json{{"pad", pad}};
    });

    api_.on("drums.lights", [this, slotOf](const json& p, CallContext&) {
        const auto [track, slot] = slotOf(p);
        json pads = json::array();
        for (const auto& info : session_.pads(track, slot)) pads.push_back(lightJson(info));
        return json{{"track", track}, {"slot", slot}, {"pads", pads}};
    });

    api_.on("drums.catalog", [](const json&, CallContext&) {
        json voices = json::array();
        for (const auto& m : drumModels()) voices.push_back({{"id", m.id}, {"name", m.name}, {"note", m.note}, {"colour", m.colour}});
        json kits = json::array();
        for (const auto& k : DrumKit::presets()) kits.push_back({{"id", k.id}, {"name", k.name}, {"description", k.description}});
        return json{{"voices", voices}, {"characters", drumCharacters()}, {"kits", kits}};
    });
}

void SessionApi::publishDrumLights(Server& server) {
    if (!server.hasSubscribers("drums.pads")) {
        lastLights_.clear();
        return;
    }
    const SessionState s = session_.state();
    std::map<std::string, json> now;
    for (const auto& t : s.tracks) {
        const int slot = session_.drumSlot(t.id);
        if (slot < 0) continue;
        const std::string key = t.id + "#" + std::to_string(slot);
        json lights = json::array();
        for (const auto& info : session_.pads(t.id, slot)) lights.push_back(lightJson(info));
        const auto it = lastLights_.find(key);
        json changed = json::array();
        for (size_t i = 0; i < lights.size(); ++i)
            if (it == lastLights_.end() || i >= it->second.size() || it->second[i] != lights[i]) changed.push_back(lights[i]);
        if (it != lastLights_.end() && !changed.empty())
            server.publish("drums.pads", {{"track", t.id}, {"slot", slot}, {"pads", changed}});
        now[key] = std::move(lights);
    }
    lastLights_ = std::move(now);
}

}  // namespace signalbox::api
