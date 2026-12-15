// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The markers.* methods: named places on the timeline.
#include <algorithm>
#include <cmath>

#include "signalbox/api/Api.h"
#include "signalbox/Scales.h"
#include "signalbox/api/SessionApi.h"

namespace signalbox::api {

namespace {
json markerJson(const MarkerInfo& m) {
    return {{"id", m.id},
            {"name", m.name},
            {"seconds", m.seconds},
            {"colour", m.colour < 0 ? json(nullptr) : json(m.colour)},
            {"end", m.end > m.seconds ? json(m.end) : json(nullptr)}};
}
}  // namespace

json SessionApi::markersJson() const {
    json out = json::array();
    for (const auto& m : session_.markers()) out.push_back(markerJson(m));
    return out;
}

void SessionApi::bindMarkers() {
    auto find = [this](const std::string& id) -> MarkerInfo {
        for (const auto& m : session_.markers())
            if (m.id == id) return m;
        throw ApiError(errc::NotFound, "No marker " + id);
    };
    api_.on("markers.list", [this](const json&, CallContext&) { return json{{"markers", markersJson()}}; });
    api_.on("markers.add", [this, find](const json& p, CallContext&) {
        const int colour = p.contains("colour") && p["colour"].is_number_integer() ? p["colour"].get<int>() : -1;
        const auto id = session_.addMarker(p["seconds"].get<double>(), p.value("name", std::string()), colour);
        if (p.contains("end") && p["end"].is_number()) {
            MarkerInfo m = find(id);
            m.end = p["end"].get<double>();
            std::string error;
            if (!session_.updateMarker(m, error, true)) {
                session_.removeMarker(id);
                throw ApiError(errc::InvalidValue, error);
            }
        }
        return markerJson(find(id));
    });
    api_.on("markers.writeForm", [this, find](const json& p, CallContext&) {
        const SessionState state = session_.state();
        if (state.clocks.empty()) throw ApiError(errc::InvalidValue, "The project has no clock");
        const std::string clockId = p.contains("clock") ? clock(state, p["clock"]).id : state.clocks.front().id;
        std::string error;
        const auto ids = session_.writeSongForm(clockId, p["text"].get<std::string>(), p.value("at", 0.0), error, p.value("replace", false));
        if (ids.empty()) throw ApiError(errc::InvalidValue, error);
        json made = json::array();
        for (const auto& id : ids) made.push_back(markerJson(find(id)));
        return json{{"clock", clockId}, {"markers", made}};
    });
    api_.on("markers.form", [this](const json& p, CallContext&) {
        const SessionState state = session_.state();
        if (state.clocks.empty()) throw ApiError(errc::InvalidValue, "The project has no clock");
        const std::string clockId = p.contains("clock") ? clock(state, p["clock"]).id : state.clocks.front().id;
        double at = 0.0;
        const std::string text = session_.songForm(clockId, at);
        return json{{"clock", clockId}, {"text", text}, {"at", at}};
    });
    // The song's sections on a clock as JSON and as text, one line a section.
    auto outline = [this](const SessionState& state, const std::string& clockId, std::string& text) {
        json sections = json::array();
        for (const auto& section : session_.songOutline(clockId)) {
            json tracks = json::array();
            std::string names;
            for (const auto& id : section.tracks) {
                tracks.push_back(id);
                for (const auto& t : state.tracks)
                    if (t.id == id) names += (names.empty() ? "" : ", ") + t.name;
            }
            sections.push_back({{"marker", section.marker.empty() ? json(nullptr) : json(section.marker)},
                                {"name", section.name},
                                {"from", section.from},
                                {"to", section.to},
                                {"bar", section.bar},
                                {"bars", section.bars},
                                {"chords", section.chords},
                                {"tracks", tracks}});
            // One line a section: "Verse: bars 5 to 12. Am F | C G. Drums, Bass, Keys."
            text += (text.empty() ? "" : "\n") + (section.name.empty() ? std::string("(no name)") : section.name) + ": " +
                    (section.bars == 1 ? "bar " + std::to_string(section.bar)
                                       : "bars " + std::to_string(section.bar) + " to " + std::to_string(section.bar + section.bars - 1)) +
                    "." + (section.chords.empty() ? "" : " " + section.chords + ".") + (names.empty() ? " Nothing plays." : " " + names + ".");
        }
        return sections;
    };
    api_.on("markers.outline", [this, outline](const json& p, CallContext&) {
        const SessionState state = session_.state();
        if (state.clocks.empty()) throw ApiError(errc::InvalidValue, "The project has no clock");
        const std::string clockId = p.contains("clock") ? clock(state, p["clock"]).id : state.clocks.front().id;
        std::string text;
        const json sections = outline(state, clockId, text);
        return json{{"clock", clockId}, {"sections", sections}, {"text", text}};
    });
    // The whole project in a few lines, for a script or an agent that has just connected.
    api_.on("project.describe", [this, outline](const json&, CallContext&) {
        const SessionState state = session_.state();
        auto number = [](double v) {
            std::string s = std::to_string(std::round(v * 100.0) / 100.0);
            s.erase(s.find_last_not_of('0') + 1);
            if (!s.empty() && s.back() == '.') s.pop_back();
            return s;
        };
        std::string text;
        for (const auto& c : state.clocks) {
            const auto key = c.keyAt(0.0);
            const ScaleDef* scale = findScale(key.second);
            text += "Clock " + c.id + ": " + number(c.bpm) + " BPM, " + std::to_string(c.numerator) + "/" + std::to_string(c.denominator) +
                    (scale ? std::string(", ") + kNoteNames[static_cast<size_t>(((key.first % 12) + 12) % 12)] + " " + scale->name : ", no key") +
                    (c.chords.empty() ? "" : ", " + std::to_string(c.chords.size()) + (c.chords.size() == 1 ? " chord" : " chords")) + ".\n";
        }
        int clips = 0;
        text += state.tracks.empty() ? "No tracks.\n" : "Tracks:\n";
        for (const auto& t : state.tracks) {
            auto named = [](const SlotSpec& spec, const std::string& loaded) {
                if (!loaded.empty()) return loaded;
                if (!spec.name.empty()) return spec.name;
                if (!spec.path.empty()) {
                    const auto slash = spec.path.find_last_of("/\\");
                    const std::string file = slash == std::string::npos ? spec.path : spec.path.substr(slash + 1);
                    return file.substr(0, file.find_last_of('.'));
                }
                return spec.kind;
            };
            std::string sound, effects;
            for (const auto& slot : t.slots) {
                if (slot.spec.empty()) continue;
                if (slot.index == 0) sound = named(slot.spec, slot.loadedName);
                else effects += (effects.empty() ? "" : ", ") + named(slot.spec, slot.loadedName);
            }
            const int n = static_cast<int>(t.clips.size());
            clips += n;
            text += "- " + t.name + " (" + t.id + ", " + t.kind + ", clock " + t.clock + ")" + (sound.empty() ? "" : ": " + sound) +
                    (effects.empty() ? "" : " into " + effects) + "; " + std::to_string(n) + (n == 1 ? " clip" : " clips") +
                    (t.muted ? "; muted" : "") + (t.frozen ? "; frozen" : "") + ".\n";
        }
        json sections = json::array();
        double seconds = 0.0;
        int bars = 0;
        if (!state.clocks.empty()) {
            std::string lines;
            sections = outline(state, state.clocks.front().id, lines);
            for (const auto& s : sections) {
                seconds = std::max(seconds, s["to"].get<double>());
                bars = std::max(bars, s["bar"].get<int>() + s["bars"].get<int>() - 1);
            }
            if (clips > 0 || !session_.markers().empty()) text += "Sections on clock " + state.clocks.front().id + ":\n" + lines + "\n";
        }
        if (clips == 0) {
            seconds = 0.0;
            bars = 0;
        }
        text += clips == 0 ? "Nothing is on the timeline yet." : "The song is " + std::to_string(bars) + (bars == 1 ? " bar" : " bars") + " long (" + number(seconds) + " seconds).";
        return json{{"text", text},
                    {"clocks", state.clocks.size()},
                    {"tracks", state.tracks.size()},
                    {"clips", clips},
                    {"sections", sections.size()},
                    {"bars", bars},
                    {"seconds", seconds}};
    });
    api_.on("markers.update", [this, find](const json& p, CallContext&) {
        MarkerInfo m = find(p["id"].get<std::string>());
        if (p.contains("name")) m.name = p["name"].get<std::string>();
        if (p.contains("seconds")) m.seconds = p["seconds"].get<double>();
        if (p.contains("colour")) m.colour = p["colour"].is_number_integer() ? p["colour"].get<int>() : -1;
        const bool endGiven = p.contains("end");
        if (endGiven) m.end = p["end"].is_number() ? p["end"].get<double>() : -1.0;
        std::string error;
        if (!session_.updateMarker(m, error, endGiven)) throw ApiError(errc::InvalidValue, error);
        return markerJson(find(m.id));
    });
    api_.on("markers.duplicateSection", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        double from = 0.0, to = 0.0;
        std::string error;
        session_.sectionRange(id, from, to);
        const std::string made = session_.duplicateSection(id, error);
        if (made.empty()) throw ApiError(errc::InvalidValue, error);
        return json{{"marker", markerJson(find(made))}, {"from", from}, {"length", to - from}};
    });
    api_.on("markers.fillSections", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        std::string error;
        const int filled = session_.fillSameSections(id, error);
        if (filled < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"sections", filled}, {"marker", markerJson(find(id))}};
    });
    api_.on("markers.transposeSection", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        std::string error;
        const int clips = session_.transposeSection(id, p["semitones"].get<int>(), error, p.value("key", false));
        if (clips < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"clips", clips}, {"marker", markerJson(find(id))}};
    });
    api_.on("markers.fadeSection", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        std::string error;
        const int strips = session_.fadeSection(id, p.value("direction", std::string("out")) != "in", error);
        if (strips < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"strips", strips}, {"marker", markerJson(find(id))}};
    });
    api_.on("markers.muteTrack", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        track(session_.state(), p["track"]);
        std::string error;
        const int clips = session_.muteSectionTrack(id, p["track"].get<std::string>(), p.value("muted", true), error);
        if (clips < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"clips", clips}, {"marker", markerJson(find(id))}};
    });
    api_.on("markers.removeSection", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        double from = 0.0, to = 0.0;
        std::string error;
        session_.sectionRange(id, from, to);
        if (!session_.deleteSection(id, error)) throw ApiError(errc::InvalidValue, error);
        return json{{"removed", id}, {"from", from}, {"length", to - from}};
    });
    api_.on("markers.moveSection", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        std::string error;
        if (!session_.moveSection(id, p.value("direction", std::string("later")) != "earlier", error))
            throw ApiError(errc::InvalidValue, error);
        return json{{"marker", markerJson(find(id))}};
    });
    api_.on("markers.sketchSong", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        std::string error;
        const std::vector<std::string> made = session_.sketchSong(id, error, p.value("form", std::string("song")));
        if (made.empty()) throw ApiError(errc::InvalidValue, error);
        json markers = json::array();
        for (const auto& m : made) markers.push_back(markerJson(find(m)));
        return json{{"markers", markers}};
    });
    api_.on("markers.insertSection", [this, find](const json& p, CallContext&) {
        const std::string before = p["before"].get<std::string>();
        find(before);
        std::string error;
        const std::string made = session_.insertSection(before, p.value("bars", 4), p.value("name", std::string()), error);
        if (made.empty()) throw ApiError(errc::InvalidValue, error);
        double from = 0.0, to = 0.0;
        session_.sectionRange(made, from, to);
        return json{{"marker", markerJson(find(made))}, {"from", from}, {"length", to - from}};
    });
    api_.on("markers.breakBefore", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        const std::string length = p.value("length", std::string("bar")), tracks = p.value("tracks", std::string("all"));
        std::string error;
        const int removed = session_.breakBeforeSection(id, length != "beat", tracks == "drums" ? 1 : tracks == "others" ? 2 : 0, error);
        if (removed < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"removed", removed}, {"marker", markerJson(find(id))}};
    });
    api_.on("markers.buildInto", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        std::string error;
        const int notes = session_.buildIntoSection(id, p.value("bars", 1), error);
        if (notes < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"notes", notes}, {"marker", markerJson(find(id))}};
    });
    api_.on("markers.scaleVelocities", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        std::string error;
        const int notes = session_.sectionDynamics(id, p["factor"].get<double>(), error);
        if (notes < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"notes", notes}, {"marker", markerJson(find(id))}};
    });
    api_.on("markers.resizeSection", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        const std::string length = p.value("length", std::string("double"));
        if (length != "double" && length != "half") throw ApiError(errc::InvalidParams, "length is \"double\" or \"half\"");
        std::string error;
        if (!session_.resizeSection(id, length == "double", error)) throw ApiError(errc::InvalidValue, error);
        double from = 0.0, to = 0.0;
        session_.sectionRange(id, from, to);
        return json{{"marker", markerJson(find(id))}, {"from", from}, {"length", to - from}};
    });
    api_.on("markers.remove", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        session_.removeMarker(id);
        return json{{"removed", id}};
    });
}

}  // namespace signalbox::api
