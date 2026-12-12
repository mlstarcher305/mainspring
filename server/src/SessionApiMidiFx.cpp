// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The midifx.* methods: a track's MIDI-effect chain, in front of its
// instrument (built-in arpeggiator, chord, scale and note length; Wasm
// modules that say "midiEffect": true; AU MIDI FX and VST3 note effects).
#include <algorithm>
#include <cmath>

#include "signalbox/api/Api.h"
#include "signalbox/api/SessionApi.h"

namespace signalbox::api {

namespace {
double round6(double v) { return std::round(v * 1e6) / 1e6; }
}  // namespace

json SessionApi::midiEffectJson(const MidiEffectInfo& fx) {
    json params = json::array();
    for (const auto& p : fx.params) {
        json pj = {{"id", p.info.id},
                   {"name", p.info.name},
                   {"min", round6(p.info.min)},
                   {"max", round6(p.info.max)},
                   {"default", round6(p.info.defaultValue)},
                   {"value", round6(p.value)}};
        if (!p.info.choices.empty()) pj["choices"] = p.info.choices;
        if (!p.info.unit.empty()) pj["unit"] = p.info.unit;
        if (p.info.skewed()) pj["mid"] = round6(p.info.mid);
        params.push_back(pj);
    }
    json j = {{"index", fx.index},     {"kind", fx.spec.kind}, {"name", fx.spec.name}, {"loaded", fx.loadedName},
              {"loading", fx.loading}, {"error", fx.error},    {"bypass", fx.bypass},  {"params", params}};
    if (fx.spec.sandbox) j["sandbox"] = true;
    return j;
}

void SessionApi::bindMidiFx() {
    auto list = [this](const std::string& track) {
        json out = json::array();
        for (const auto& fx : session_.midiEffects(track)) out.push_back(midiEffectJson(fx));
        return out;
    };
    // The track must exist and offer a chain.
    auto chainOf = [this](const json& p) {
        const SessionState s = session_.state();
        const TrackInfo& t = track(s, p["track"]);
        if (!t.midiEffectChain)
            throw ApiError(errc::InvalidValue, "Track '" + t.id + "' is a " + t.kindName +
                                                   " track, which has no MIDI effects (its kind says \"midiEffects\": false)");
        return t.id;
    };
    auto at = [this](const std::string& track, int index) {
        const auto all = session_.midiEffects(track);
        if (index < 0 || index >= static_cast<int>(all.size()))
            throw ApiError(errc::NotFound, "Track '" + track + "' has no MIDI effect " + std::to_string(index));
        return midiEffectJson(all[static_cast<size_t>(index)]);
    };
    auto check = [](bool ok, const std::string& error) {
        if (!ok) throw ApiError(errc::InvalidValue, error);
    };

    api_.on("midifx.list", [list, chainOf](const json& p, CallContext&) {
        return json{{"effects", list(chainOf(p))}};
    });
    api_.on("midifx.add", [this, chainOf, at, check](const json& p, CallContext& ctx) {
        const std::string id = chainOf(p);
        const SlotSpec spec = slotSpecFrom(p, ctx);
        if (spec.empty()) throw ApiError(errc::InvalidValue, "Say what to add: kind builtin, wasm or plugin");
        const int count = static_cast<int>(session_.midiEffects(id).size());
        int index = p.value("index", -1);
        if (index < 0 || index > count) index = count;
        std::string error;
        check(session_.addMidiEffect(id, index, spec, error), error);
        return at(id, index);
    });
    api_.on("midifx.set", [this, chainOf, at, check](const json& p, CallContext& ctx) {
        const std::string id = chainOf(p);
        const int index = p["index"].get<int>();
        at(id, index);
        const SlotSpec spec = slotSpecFrom(p, ctx);
        if (spec.empty()) throw ApiError(errc::InvalidValue, "Use midiFx.remove to take an effect out");
        std::string error;
        check(session_.setMidiEffect(id, index, spec, error), error);
        return at(id, index);
    });
    api_.on("midifx.remove", [this, list, chainOf, at, check](const json& p, CallContext&) {
        const std::string id = chainOf(p);
        const int index = p["index"].get<int>();
        at(id, index);
        std::string error;
        check(session_.removeMidiEffect(id, index, error), error);
        return json{{"effects", list(id)}};
    });
    api_.on("midifx.move", [this, list, chainOf, at, check](const json& p, CallContext&) {
        const std::string id = chainOf(p);
        const int from = p["from"].get<int>(), to = p["to"].get<int>();
        at(id, from);
        at(id, to);
        std::string error;
        check(session_.moveMidiEffect(id, from, to, error), error);
        return json{{"effects", list(id)}};
    });
    api_.on("midifx.setBypass", [this, chainOf, at, check](const json& p, CallContext&) {
        const std::string id = chainOf(p);
        const int index = p["index"].get<int>();
        at(id, index);
        std::string error;
        check(session_.setMidiEffectBypass(id, index, p["bypass"].get<bool>(), error), error);
        return at(id, index);
    });
    api_.on("midifx.setParameter", [this, chainOf, at](const json& p, CallContext&) {
        const std::string id = chainOf(p);
        const int index = p["index"].get<int>();
        at(id, index);
        std::string error;
        if (!session_.setMidiEffectParameter(id, index, p["id"].get<std::string>(), p["value"].get<float>(), error))
            throw ApiError(errc::NotFound, error);
        return at(id, index);
    });
}

}  // namespace signalbox::api
