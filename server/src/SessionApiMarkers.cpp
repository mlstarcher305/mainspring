// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The markers.* methods: named places on the timeline.
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <utility>

#include "signalbox/api/Api.h"
#include "signalbox/Scales.h"
#include "signalbox/StarterBeats.h"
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
    api_.on("markers.fromClips", [this, find](const json& p, CallContext&) {
        const SessionState state = session_.state();
        if (state.clocks.empty()) throw ApiError(errc::InvalidValue, "The project has no clock");
        const std::string clockId = p.contains("clock") ? clock(state, p["clock"]).id : state.clocks.front().id;
        std::string error;
        const auto ids = session_.markSectionsFromClips(clockId, error);
        if (ids.empty()) throw ApiError(errc::InvalidValue, error);
        json made = json::array();
        for (const auto& id : ids) made.push_back(markerJson(find(id)));
        return json{{"clock", clockId}, {"markers", made}};
    });
    api_.on("markers.nameByParts", [this, find](const json& p, CallContext&) {
        const SessionState state = session_.state();
        if (state.clocks.empty()) throw ApiError(errc::InvalidValue, "The project has no clock");
        const std::string clockId = p.contains("clock") ? clock(state, p["clock"]).id : state.clocks.front().id;
        std::string error;
        const auto ids = session_.nameSectionsByParts(clockId, error);
        if (ids.empty()) throw ApiError(errc::InvalidValue, error);
        json renamed = json::array();
        for (const auto& id : ids) renamed.push_back(markerJson(find(id)));
        return json{{"clock", clockId}, {"markers", renamed}};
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
            if (section.level >= 0.0) sections.back()["level"] = std::round(section.level * 1000.0) / 1000.0;
            // One line a section: "Verse: bars 5 to 12. Am F | C G. Drums, Bass, Keys."
            text += (text.empty() ? "" : "\n") + (section.name.empty() ? std::string("(no name)") : section.name) + ": " +
                    (section.bars == 1 ? "bar " + std::to_string(section.bar)
                                       : "bars " + std::to_string(section.bar) + " to " + std::to_string(section.bar + section.bars - 1)) +
                    "." + (section.chords.empty() ? "" : " " + section.chords + ".") + (names.empty() ? " Nothing plays." : " " + names + ".");
        }
        return sections;
    };
    api_.on("clocks.chordChart", [this](const json& p, CallContext&) {
        const SessionState state = session_.state();
        const std::string clockId = clock(state, p["clock"]).id;
        const std::string text = session_.chordChart(clockId, p.value("numerals", false));
        if (text.empty()) throw ApiError(errc::InvalidValue, "The clock has no chords to chart");
        return json{{"clock", clockId}, {"text", text}};
    });
    api_.on("clocks.writeChart", [this, find](const json& p, CallContext&) {
        const std::string clockId = clock(session_.state(), p["clock"]).id;
        std::string error;
        std::vector<std::string> ids;
        double end = 0.0;
        if (!session_.writeChordChart(clockId, p["text"].get<std::string>(), p.value("at", 0.0), ids, end, error))
            throw ApiError(errc::InvalidValue, error, json{{"clock", clockId}});
        json made = json::array();
        for (const auto& id : ids) made.push_back(markerJson(find(id)));
        return json{{"clock", clockJson(clock(session_.state(), p["clock"]))}, {"markers", made}, {"end", end}};
    });
    api_.on("markers.outline", [this, outline](const json& p, CallContext&) {
        const SessionState state = session_.state();
        if (state.clocks.empty()) throw ApiError(errc::InvalidValue, "The project has no clock");
        const std::string clockId = p.contains("clock") ? clock(state, p["clock"]).id : state.clocks.front().id;
        std::string text;
        const json sections = outline(state, clockId, text);
        json out{{"clock", clockId}, {"sections", sections}, {"text", text}};
        // The feel the drums play, when they play a stock beat a style uses.
        const std::string style = session_.songStyleInUse(clockId);
        if (!style.empty()) out["style"] = style;
        return out;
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
                    (scale ? ", " + keyName(key.first, scale->id) : std::string(", no key")) +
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
    // What a second pair of ears would point out, for a script or an agent between edits.
    const auto review = [this]() -> json {
        const SessionState state = session_.state();
        json findings = json::array();
        std::string text;
        auto add = [&](const char* kind, const std::string& line, json where, const char* method) {
            where["kind"] = kind;
            where["text"] = line;
            where["method"] = method ? json(method) : json(nullptr);
            findings.push_back(std::move(where));
            text += (text.empty() ? "" : "\n") + ("- " + line);
        };
        auto list = [](const std::vector<std::string>& names) {
            std::string out;
            for (size_t i = 0; i < names.size(); ++i) out += (i == 0 ? "" : i + 1 == names.size() ? " and " : ", ") + names[i];
            return out;
        };
        int withClips = 0;
        std::vector<std::string> emptyNames;
        json emptyIds = json::array();
        // Parts that still play the instrument every new track starts with.
        const SlotSpec usual = session_.defaultInstrument();
        std::vector<std::string> sameNames;
        json sameIds = json::array();
        for (const auto& t : state.tracks) {
            if (t.holdsSignal) continue;
            if (t.clips.empty()) {
                emptyNames.push_back(t.name);
                emptyIds.push_back(t.id);
                continue;
            }
            ++withClips;
            bool notes = false;
            for (const auto& c : t.clips) notes = notes || (c.type == Clip::Type::Midi && !c.muted && !c.notes.empty());
            bool sound = false;
            for (const auto& slot : t.slots) sound = sound || (slot.index == 0 && !slot.spec.empty());
            if (notes && !t.slots.empty() && !usual.empty() && t.slots.front().spec.kind == usual.kind && t.slots.front().spec.name == usual.name &&
                t.slots.front().spec.path == usual.path) {
                sameNames.push_back(t.name);
                sameIds.push_back(t.id);
            }
            if (notes && !sound)
                add("noInstrument", t.name + " has notes but no instrument, so it makes no sound.", json{{"track", t.id}}, "slots.set");
            if (t.muted) add("mutedTrack", t.name + " has clips but is muted.", json{{"track", t.id}}, "tracks.update");
            // A part whose notes are all hit equally hard sounds programmed: sixteen notes or more, one velocity.
            int played = 0;
            float softest = 1.0f, hardest = 0.0f;
            for (const auto& c : t.clips) {
                if (c.type != Clip::Type::Midi || c.muted || !c.pattern.empty()) continue;
                for (const auto& n : c.notes) {
                    ++played;
                    softest = std::min(softest, n.velocity);
                    hardest = std::max(hardest, n.velocity);
                }
            }
            if (played >= 16 && hardest - softest < 0.02f)
                add("flatDynamics", "Every note of " + t.name + " is played equally hard.", json{{"track", t.id}}, "clips.humanize");
        }
        if (withClips > 0 && !emptyNames.empty())
            add("emptyTracks", list(emptyNames) + (emptyNames.size() == 1 ? " has no clips." : " have no clips."), json{{"tracks", emptyIds}},
                "tracks.removeEmpty");
        if (sameNames.size() >= 3)
            add("sameSound", list(sameNames) + " all play the instrument a new track starts with, so the parts sound alike.", json{{"tracks", sameIds}},
                "tracks.instrumentsByName");
        for (const auto& c : state.clocks) {
            // What the pitched parts on this clock play: seconds by note name, and by track.
            double total = 0.0;
            std::vector<std::pair<const TrackInfo*, std::array<double, 12>>> parts;
            std::vector<std::pair<const TrackInfo*, double>> registers;  // each part's mean pitch
            bool tune = false;  // a part above the bass that moves one note at a time
            for (const auto& t : state.tracks) {
                if (t.clock != c.id || !session_.transposesWithSong(t.id)) continue;
                std::array<double, 12> held{};
                double sum = 0.0;
                double pitches = 0.0;
                int count = 0;
                int together = 0;  // notes that start with the note before them: chords
                for (const auto& clip : t.clips) {
                    if (clip.type != Clip::Type::Midi || clip.muted) continue;
                    double before = -1.0e9;
                    for (const auto& n : clip.notes) {
                        if (n.start < clip.offset - 1e-6 || n.start >= clip.offset + clip.length - 1e-6) continue;
                        if (std::abs(n.start - before) < 0.05) ++together;
                        before = n.start;
                        held[static_cast<size_t>(((n.pitch % 12) + 12) % 12)] += n.length;
                        sum += n.length;
                        pitches += n.pitch;
                        ++count;
                    }
                }
                if (sum > 0.0) parts.emplace_back(&t, held);
                if (sum > 0.0) registers.emplace_back(&t, pitches / count);
                if (count >= 4 && pitches / count >= 55.0 && together * 4 < count && sum / count <= 1.5) tune = true;
                total += sum;
            }
            if (parts.empty()) continue;
            // The low end, once there are parts enough to call it an arrangement: none below C3, or several.
            if (registers.size() >= 3) {
                std::vector<std::string> lowNames;
                json lowIds = json::array();
                for (const auto& [t, mean] : registers)
                    if (mean < 48.0) {
                        lowNames.push_back(t->name);
                        lowIds.push_back(t->id);
                    }
                if (lowNames.empty())
                    add("noBass", "No part on clock " + c.id + " plays below C3, so the song has no bass.", json{{"clock", c.id}}, "clips.fromChords");
                else if (lowNames.size() >= 2)
                    add("lowClash", list(lowNames) + (lowNames.size() == 2 ? " both" : " all") + " play mostly below C3, where parts crowd each other.",
                        json{{"tracks", lowIds}, {"clock", c.id}}, "clips.foldNotes");
            }
            // Chords and a bass but nothing to sing: no part above the bass moves a note at a time. Audio cannot be read, so a recorded track counts as the tune.
            if (registers.size() >= 3 && !tune && !c.chords.empty()) {
                bool recorded = false;
                for (const auto& t : state.tracks)
                    if (t.clock == c.id)
                        for (const auto& clip : t.clips) recorded = recorded || (clip.type == Clip::Type::Audio && !clip.muted);
                if (!recorded)
                    add("noTune", "No part on clock " + c.id + " carries a tune: the parts above the bass play chords or long notes.", json{{"clock", c.id}},
                        "clips.fromChords");
            }
            const auto key = c.keyAt(0.0);
            const ScaleDef* scale = findScale(key.second);
            if (!scale)
                add("noKey", "Clock " + c.id + " has no key, so the tools that follow the key have nothing to go by.", json{{"clock", c.id}},
                    "clocks.keyFromParts");
            if (c.chords.empty())
                add("noChords", "Clock " + c.id + " has no chords written, though its parts play notes.", json{{"clock", c.id}},
                    "clocks.chordsFromParts");
            if (scale && c.keyChanges.empty()) {
                const std::string keyName = signalbox::keyName(key.first, scale->id);
                for (const auto& [t, held] : parts) {
                    double in = 0.0, all = 0.0;
                    for (int pc = 0; pc < 12; ++pc) {
                        all += held[static_cast<size_t>(pc)];
                        if (scale->mask & (1u << (((pc - key.first) % 12 + 12) % 12))) in += held[static_cast<size_t>(pc)];
                    }
                    const int percent = static_cast<int>(std::lround(100.0 * (all - in) / all));
                    if (percent >= 20)
                        add("outOfKey", t->name + " spends " + std::to_string(percent) + " percent of its notes outside " + keyName + ".",
                            json{{"track", t->id}, {"clock", c.id}, {"percent", percent}}, "clips.transpose");
                }
            }
        }
        if (withClips > 0 && !state.clocks.empty()) {
            const auto sections = session_.songOutline(state.clocks.front().id);
            int bars = 0;
            for (const auto& s : sections) bars = std::max(bars, s.bar + s.bars - 1);
            // A song that just stops: two or more tracks play right up to the last moment, and nothing
            // (an Ending clip, a fade to silence, a tempo that slows) brings it to a close.
            if (bars >= 8) {
                double songEnd = 0.0;
                for (const auto& t : state.tracks)
                    for (const auto& c : t.clips)
                        if (!c.muted) songEnd = std::max(songEnd, session_.secondsAt(t.clock, c.start + c.length));
                int toTheEnd = 0;
                bool closes = false;
                for (const auto& t : state.tracks) {
                    bool last = false;
                    for (const auto& c : t.clips) {
                        if (c.muted) continue;
                        last = last || session_.secondsAt(t.clock, c.start + c.length) > songEnd - 1e-3;
                        closes = closes || c.name == "Ending";
                    }
                    if (last) ++toTheEnd;
                }
                std::vector<std::string> strips;
                for (const auto& bus : session_.buses()) strips.push_back(bus.id);
                for (const auto& t : state.tracks) strips.push_back(t.id);
                for (const auto& id : strips) {
                    StripInfo info;
                    if (!session_.stripInfo(id, info)) continue;
                    for (const auto& lane : info.automation)
                        if (lane.target == "gain")
                            for (const auto& point : lane.points) closes = closes || point.value < 1e-4;
                }
                for (const auto& c : state.clocks) closes = closes || c.tempos.size() > 1;
                if (toTheEnd >= 2 && !closes)
                    add("abruptEnd", "The song stops with " + std::to_string(toTheEnd) + " tracks still playing: nothing brings it to a close.", json::object(),
                        "clips.addEnding");
            }
            // A song that starts with everything at once: the first of its sections already has every
            // part the song ever uses, three or more, and is not called an intro.
            if (bars >= 16 && sections.size() >= 2) {
                size_t most = 0;
                for (const auto& s : sections) most = std::max(most, s.tracks.size());
                std::string lower;
                for (char ch : sections.front().name) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                if (most >= 3 && sections.front().tracks.size() == most && lower.rfind("intro", 0) != 0)
                    add("abruptStart", "The song starts with all " + std::to_string(most) + " parts at once: nothing leads into it.", json::object(),
                        "markers.addIntro");
            }
            // A chorus over the very chords the verse has: the first of each by name, bar for bar.
            {
                const auto firstNamed = [&](std::initializer_list<const char*> words) -> const Session::SectionOutline* {
                    for (const auto& s : sections) {
                        std::string lower;
                        for (char ch : s.name) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                        for (const char* w : words)
                            if (lower.rfind(w, 0) == 0 && !s.chords.empty()) return &s;
                    }
                    return nullptr;
                };
                const auto barsOf = [](const std::string& chords) {
                    std::vector<std::string> out;
                    for (size_t from = 0; from <= chords.size();) {
                        size_t to = chords.find(" | ", from);
                        if (to == std::string::npos) to = chords.size();
                        out.push_back(chords.substr(from, to - from));
                        from = to + 3;
                    }
                    return out;
                };
                const auto* verse = firstNamed({"verse"});
                const auto* chorus = firstNamed({"chorus", "refrain", "hook"});
                if (verse && chorus && !chorus->marker.empty()) {
                    const auto a = barsOf(verse->chords), b = barsOf(chorus->chords);
                    const size_t n = std::min(a.size(), b.size());
                    bool same = n >= 2, moves = false;
                    for (size_t i = 0; i < n; ++i) {
                        same = same && a[i] == b[i];
                        moves = moves || a[i] != a[0];
                    }
                    if (same && moves)
                        add("sameChords", chorus->name + " has the same chords as " + verse->name + ", bar for bar.", json{{"marker", chorus->marker}},
                            "markers.setChords");
                }
            }
            // Verses and choruses and nothing else in between: two or more of each with clips, in a key (a
            // bridge is written from the key), and no section that is called a bridge, a break, a solo...
            {
                int verses = 0, choruses = 0;
                bool other = false;
                std::string lastChorus;
                for (const auto& s : sections) {
                    if (s.marker.empty() || s.tracks.empty()) continue;
                    std::string lower;
                    for (char ch : s.name) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                    const auto starts = [&](std::initializer_list<const char*> words) {
                        for (const char* w : words)
                            if (lower.rfind(w, 0) == 0) return true;
                        return false;
                    };
                    if (starts({"verse"})) ++verses;
                    else if (starts({"chorus", "refrain", "hook"})) ++choruses, lastChorus = s.marker;
                    else if (starts({"bridge", "middle", "break", "solo", "interlude", "instrumental"})) other = true;
                }
                if (verses >= 2 && choruses >= 2 && !other && !state.clocks.empty() && !state.clocks.front().keyAt(0.0).second.empty())
                    add("noBridge", "The song has " + std::to_string(verses) + " verses and " + std::to_string(choruses) +
                                        " choruses and no bridge, break or solo between them.",
                        json{{"marker", lastChorus}}, "markers.addBridge");
            }
            // A verse that comes round again exactly as it was the first time.
            {
                std::vector<Session::SectionVariation> would;
                std::string ignored;
                if (session_.varySectionsByName(would, ignored, false) > 0)
                    for (const auto& w : would)
                        if (w.change == "turnedChords") {
                            add("sameVerses", w.name + " plays note for note what the first verse plays.", json{{"marker", w.marker}}, "markers.varyByName");
                            break;
                        }
            }
            if (session_.markers().empty()) {
                if (bars >= 8)
                    add("noSections", "The song is " + std::to_string(bars) + " bars long and has no markers to name its sections.", json::object(),
                        "markers.fromClips");
            } else {
                bool same = sections.size() >= 3;
                for (size_t i = 0; i < sections.size(); ++i) {
                    const auto& s = sections[i];
                    if (s.tracks.empty() && s.bars > 0 && i + 1 < sections.size())
                        add("emptySection", "Nothing plays in " + (s.name.empty() ? std::string("the section at bar ") + std::to_string(s.bar) : s.name) + ".",
                            json{{"marker", s.marker.empty() ? json(nullptr) : json(s.marker)}}, "markers.fillSections");
                    same = same && s.tracks == sections.front().tracks && !s.tracks.empty();
                }
                if (same && sections.front().tracks.size() >= 2) {
                    // Names such as Intro and Verse say which parts could sit out; without them it is a choice per section.
                    bool named = false;
                    for (const auto& s : sections) named = named || Session::sectionNameSitsOut(s.name);
                    add("sameThroughout", "The same tracks play in every section, so nothing sets the sections apart.", json::object(),
                        named ? "markers.arrangeByName" : "markers.breakDown");
                }
                // Drums that run straight into every section: no clip of a bar or less (a fill) ends on a marker, and no
                // beat has a fill written into it. Two or more section changes with drums before them.
                for (const auto& t : state.tracks) {
                    if (t.kind != "trigger" && (t.kind != "midi" || session_.transposesWithSong(t.id))) continue;
                    double bar = 4.0;
                    for (const auto& c : state.clocks)
                        if (c.id == t.clock) bar = Meter{c.numerator, c.denominator}.quartersPerBar();
                    int changes = 0;
                    bool fills = false;
                    for (const auto& m : session_.markers()) {
                        if (m.seconds < 1e-3) continue;
                        const double at = session_.quarterAt(t.clock, m.seconds);
                        bool before = false;
                        for (const auto& c : t.clips) {
                            if (c.muted || c.type != Clip::Type::Midi) continue;
                            const double end = c.start + c.length;
                            if (c.start < at - 1e-3 && end > at - bar + 1e-3) before = true;
                            fills = fills || (std::abs(end - at) < 1e-3 && c.length <= bar + 1e-3) || c.pattern.rfind("<", 0) == 0;
                        }
                        if (before) ++changes;
                    }
                    if (changes >= 2 && !fills) {
                        add("noFills", t.name + " plays straight into every section, so nothing announces a change.", json{{"track", t.id}},
                            "markers.fillBefore");
                        break;
                    }
                }
            }
        }
        {
            // Sections that all play equally hard although their names tell a verse from a chorus.
            std::vector<Session::SectionLevel> levels;
            std::string ignored;
            if (session_.dynamicsBySectionNames(levels, ignored, false) > 0 && levels.size() >= 3) {
                double low = 1.0, high = 0.0;
                for (const auto& l : levels) low = std::min(low, l.mean), high = std::max(high, l.mean);
                if (high - low < 0.03)
                    add("evenSections", "Every section is played equally hard, the verses as loud as the choruses.", json::object(),
                        "markers.dynamicsByName");
            }
        }
        {
            // A mix nobody has started: four or more tracks with clips, every fader at one level or every pan in
            // the middle, and the first-balance tools would move something.
            int playing = 0;
            bool oneLevel = true, centred = true;
            float level = -1.0f;
            for (const auto& t : state.tracks) {
                if (t.holdsSignal || t.clips.empty()) continue;
                ++playing;
                if (level < 0.0f) level = t.gain;
                oneLevel = oneLevel && std::abs(t.gain - level) < 1e-3f;
                centred = centred && std::abs(t.pan) < 1e-3f;
            }
            std::string ignored;
            if (playing >= 4 && oneLevel && !session_.roughLevels({}, ignored, false).empty())
                add("evenFaders", "Every track's fader is at the same level, the pad as loud as the drums.", json::object(), "tracks.roughLevels");
            ignored.clear();
            if (playing >= 4 && centred && !session_.spreadPans({}, 0.6, ignored, false).empty())
                add("allCentre", "Every track is panned to the middle.", json::object(), "tracks.spreadPans");
        }
        // A stock beat under a bar it was not written for: one in four squeezed into 6/8, a waltz in a bar of four.
        // The first such clip of the first such track is named.
        for (const auto& t : state.tracks) {
            if (t.kind != "trigger" && (t.kind != "midi" || session_.transposesWithSong(t.id))) continue;
            const ClockInfo* clock = nullptr;
            for (const auto& c : state.clocks)
                if (c.id == t.clock) clock = &c;
            if (!clock) continue;
            bool said = false;
            for (const auto& c : t.clips) {
                if (said || c.muted || c.type != Clip::Type::Midi || c.pattern.empty()) continue;
                const Meter meter = clock->map ? clock->map->meterAt(c.start) : Meter{clock->numerator, clock->denominator};
                const std::string plain = beatWithoutFill(c.pattern);
                for (const auto& beat : kStarterBeats) {
                    if (beat.fill || plain != beat.pattern || beatFitsMeter(beat, meter.numerator, meter.denominator)) continue;
                    const std::string counted = beat.beats == 3 ? "three" : beat.beats == 5 ? "five" : beat.beats == 6 ? "six eighths" : beat.beats == 7 ? "seven eighths" : beat.beats == 12 ? "twelve eighths" : "four";
                    add("beatOffMeter",
                        t.name + " plays " + beat.name + ", a beat counted in " + counted + ", in a bar of " + std::to_string(meter.numerator) + "/" +
                            std::to_string(meter.denominator) + ".",
                        json{{"track", t.id}, {"clip", c.id}}, "clips.setPattern");
                    said = true;
                    break;
                }
            }
            if (said) break;
        }
        // What the meter saw the last time the song played: a mix over full scale clips in an export.
        if (LoudnessInfo loud; withClips > 0 && session_.loudness("mix", loud) && loud.maxTruePeak > 0.05f) {
            const double peak = std::round(static_cast<double>(loud.maxTruePeak) * 10.0) / 10.0;
            std::ostringstream over;
            over << std::fixed << std::setprecision(1) << peak;
            add("mixOver", "The mix went over full scale when it last played (+" + over.str() + " dBTP).", json{{"peak", peak}},
                "tracks.levelByListening");
        }
        if (findings.empty()) text = withClips == 0 ? "Nothing is on the timeline yet." : "Nothing stands out.";
        return json{{"findings", findings}, {"text", text}};
    };
    api_.on("project.review", [review](const json&, CallContext&) { return review(); });
    // The finishing touches a sketch still lacks, in one undo step: only what the review and the tools' own
    // looks say is still to do, so a second call changes nothing.
    const auto finish = [this, review](bool listen, CallContext& ctx) -> json {
        const json before = review();
        const auto found = [&](const char* kind) {
            for (const auto& f : before["findings"])
                if (f["kind"] == kind) return true;
            return false;
        };
        std::string error;
        std::vector<Session::SectionVariation> apart;
        std::vector<Session::SectionLevel> levels;
        const bool vary = session_.varySectionsByName(apart, error, false) > 0;
        const bool dynamics = session_.dynamicsBySectionNames(levels, error, false) > 0;
        const bool fills = found("noFills"), ending = found("abruptEnd"), pans = found("allCentre"), faders = found("evenFaders");
        json steps = json::array();
        const auto did = [&](const char* step, const char* method, int count) {
            if (count > 0) steps.push_back({{"step", step}, {"method", method}, {"count", count}});
        };
        // The balance by ear instead of by name, when asked for and nothing else is rendering: it starts once
        // the other steps are in, and its faders come as an undo step of their own when it ends.
        const bool byEar = listen && faders && !session_.exportStatus().running && !session_.listenStatus().running;
        const int toLevel = byEar ? static_cast<int>(session_.roughLevels({}, error, false).size()) : 0;
        // Sounds for parts that all still play the default instrument, and a first effect chain where no
        // track has an effect yet, each by the tracks' names (the methods belong to the host, which may be absent).
        const auto byName = [&](const char* method, bool apply) {
            try {
                return static_cast<int>(api_.call(method, json{{"apply", apply}}, ctx).value("tracks", json::array()).size());
            } catch (const std::exception&) {
                return 0;
            }
        };
        bool anyEffect = false;
        int playing = 0;
        for (const auto& t : session_.state().tracks) {
            if (!t.holdsSignal && !t.clips.empty()) ++playing;
            for (size_t i = t.holdsType("midi") ? 1 : 0; i < t.slots.size(); ++i) anyEffect = anyEffect || !t.slots[i].spec.empty();
        }
        const bool sounds = found("sameSound") && byName("tracks.instrumentsByName", false) > 0;
        const bool effects = !anyEffect && playing >= 3 && byName("tracks.effectsByName", false) > 0;
        if (vary || dynamics || fills || ending || pans || sounds || effects || (faders && !byEar)) {
            session_.beginEdit("Finishing touches");
            if (sounds) did("sounds", "tracks.instrumentsByName", byName("tracks.instrumentsByName", true));
            if (effects) did("effects", "tracks.effectsByName", byName("tracks.effectsByName", true));
            if (vary) did("setApart", "markers.varyByName", session_.varySectionsByName(apart, error));
            if (fills) {
                std::vector<Session::ClipRef> written;
                did("fills", "markers.fillBefore", session_.fillBeforeSections({}, {}, -1, written, error));
                written.clear();
                did("crashes", "markers.crash", session_.crashOnSections({}, {}, written, error));
            }
            if (ending && !session_.state().clocks.empty())
                did("ending", "clips.addEnding", static_cast<int>(session_.addEnding(session_.state().clocks.front().id, 2, error).size()));
            did("dynamics", "markers.dynamicsByName", session_.dynamicsBySectionNames(levels, error));
            if (pans) did("pans", "tracks.spreadPans", static_cast<int>(session_.spreadPans({}, 0.6, error).size()));
            if (faders && !byEar) did("levels", "tracks.roughLevels", static_cast<int>(session_.roughLevels({}, error).size()));
            session_.endEdit();
        }
        const bool listening = byEar && session_.levelByListening({}, error);
        if (listening) did("levels", "tracks.levelByListening", std::max(1, toLevel));
        json after = review();
        after["steps"] = steps;
        after["listening"] = listening;
        return after;
    };
    api_.on("project.finish", [finish](const json& p, CallContext& ctx) { return finish(p.value("listen", false), ctx); });
    // From a chord chart to a whole song on the tracks that are there, in one undo step: the chart and its
    // sections, a part on every track, the parts sitting out by section name, and the finishing touches.
    api_.on("project.fromChart", [this, find, finish](const json& p, CallContext& ctx) {
        const SessionState state = session_.state();
        if (state.clocks.empty()) throw ApiError(errc::InvalidValue, "The project has no clock");
        const std::string clockId = p.contains("clock") ? clock(state, p["clock"]).id : state.clocks.front().id;
        bool canPlay = false;
        int players = 0;
        for (const auto& t : state.tracks) {
            if (t.clock != clockId) continue;
            if (!t.clips.empty())
                throw ApiError(errc::InvalidValue, t.name + " already has clips: a song is sketched on empty tracks (clocks.writeChart writes a chart alone)",
                               json{{"track", t.id}});
            canPlay = canPlay || t.holdsType("midi");
            if (t.holdsType("midi")) ++players;
        }
        // With `band`, a project with fewer than three such tracks gets the players it lacks.
        const bool band = p.value("band", false) && players < 3;
        if (!canPlay && !band) throw ApiError(errc::InvalidValue, "No track on clock " + clockId + " holds MIDI clips: add tracks, or start from a template", json{{"clock", clockId}});
        const std::string text = p["text"].get<std::string>();
        // No style named: the one the chart's meter asks for (a chart in 3/4 is a waltz), else rock.
        std::string style = p.value("style", std::string());
        if (style.empty()) {
            int root = -1, numerator = 0, denominator = 0;
            std::string scale;
            double bpm = 0.0;
            Session::chartHeader(text, root, scale, bpm, numerator, denominator);
            style = Session::songStyleForMeter(numerator, denominator);
        }
        std::string error;
        std::vector<std::string> ids;
        double end = 0.0;
        if (!session_.writeChordChart(clockId, text, 0.0, ids, end, error, false, true)) throw ApiError(errc::InvalidValue, error, json{{"clock", clockId}});
        session_.beginEdit("Song from a chart");
        json added = json::array();
        json effects = json::array();
        if (band) {
            // A track is there already when a word of its name says so ("Bass 2" is a bass).
            const auto named = [&](const std::string& word) {
                for (const auto& t : state.tracks) {
                    if (t.clock != clockId || !t.holdsType("midi")) continue;
                    std::string name = " ";
                    for (unsigned char c : t.name) name += std::isalnum(c) ? static_cast<char>(std::tolower(c)) : ' ';
                    if ((name + " ").find(" " + word + " ") != std::string::npos) return true;
                }
                return false;
            };
            for (const char* name : {"Drums", "Bass", "Piano", "Strings", "Lead"}) {
                std::string word = name;
                word[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(word[0])));
                if (named(word)) continue;
                const std::string id = session_.addTrack(TrackKind::Midi, name, clockId);
                if (!id.empty()) added.push_back(id);
            }
            // Their sounds, where this Signalbox can choose them (the method belongs to the host).
            if (!added.empty()) {
                try {
                    api_.call("tracks.instrumentsByName", json{{"tracks", added}}, ctx);
                } catch (const std::exception&) {
                }
                // And a first effect chain where a name asks for one: space on the lead, width on the strings.
                try {
                    effects = api_.call("tracks.effectsByName", json{{"tracks", added}}, ctx).value("tracks", json::array());
                } catch (const std::exception&) {
                }
            }
        }
        // A waltz is in three: a chart whose first line names no meter gets 3/4 before its bars are counted.
        if (const int beats = Session::songStyleBeats(style); beats != 4) {
            int root = -1, numerator = 0, denominator = 0;
            std::string scale;
            double bpm = 0.0;
            Session::chartHeader(text, root, scale, bpm, numerator, denominator);
            if (numerator == 0) session_.setMeter(clockId, beats, beats >= 6 ? 8 : 4);
        }
        const bool written = session_.writeChordChart(clockId, text, 0.0, ids, end, error, true, true);
        json parts = json::array();
        json done;
        if (written) {
            std::string ignored;
            // A chart that names no key gets the one its chords point to, so the tune has a scale to walk.
            for (const auto& c : session_.state().clocks)
                if (c.id == clockId && c.keyScale.empty()) session_.keyFromChords(clockId, ignored);
            std::vector<std::string> swung;
            for (const auto& w : session_.partsFromChords(clockId, -1.0, -1.0, ignored, {}, style)) {
                parts.push_back({{"track", w.track}, {"part", w.part}});
                if (w.part != "beat") swung.push_back(w.track);
            }
            // A swing tune: the pitched parts play their eighths as the ride does (the beat is written swung).
            if (Session::songStyleSwings(style) && !swung.empty()) session_.swingSong(1.0 / 3.0, 0.5, swung, ignored);
            // A section the chart calls Solo: the track with the tune plays another one there.
            std::string tuneTrack;
            for (const auto& part : parts)
                if (part["part"] == "melody") tuneTrack = part["track"].get<std::string>();
            if (!tuneTrack.empty())
                for (const auto& m : session_.markers()) {
                    std::string lower, on;
                    for (unsigned char c : m.name) lower += static_cast<char>(std::tolower(c));
                    if (lower.rfind("solo", 0) == 0) session_.soloInSection(m.id, tuneTrack, on, ignored);
                }
            std::vector<Session::SectionSitOut> rows;
            session_.arrangeBySectionNames(rows, ignored);
            done = finish(p.value("listen", false), ctx);
        }
        session_.endEdit();
        if (!written) throw ApiError(errc::InvalidValue, error, json{{"clock", clockId}});
        json made = json::array();
        for (const auto& id : ids) made.push_back(markerJson(find(id)));
        done["clock"] = clockId;
        done["markers"] = made;
        done["parts"] = parts;
        done["style"] = style;
        done["end"] = end;
        done["added"] = added;
        done["effects"] = effects;
        return done;
    });
    api_.on("project.stockChart", [](const json& p, CallContext&) {
        const std::string style = p.value("style", std::string("rock"));
        std::string error;
        const int variation = p.value("variation", 0);
        const std::string text = Session::stockChart(style, p.value("root", -1), error, variation, p.value("bridge", false));
        if (text.empty()) throw ApiError(errc::InvalidValue, error);
        const int count = std::max(1, Session::stockChartCount(style));
        return json{{"style", style}, {"text", text}, {"variation", variation % count}, {"variations", count}};
    });
    api_.on("project.styles", [](const json&, CallContext&) {
        json styles = json::array();
        for (const auto& s : Session::songStyleList())
            styles.push_back({{"id", s.id}, {"beat", s.beat}, {"chords", s.chords}, {"bass", s.bass}, {"swung", s.swung},
                              {"beats", s.beats}, {"bpm", s.bpm}, {"meter", s.meter}, {"minor", s.minor},
                              {"charts", Session::stockChartCount(s.id)}});
        return json{{"styles", styles}};
    });
    api_.on("project.restyle", [this](const json& p, CallContext&) {
        const SessionState state = session_.state();
        if (state.clocks.empty()) throw ApiError(errc::InvalidValue, "The project has no clock");
        const std::string clockId = p.contains("clock") ? clock(state, p["clock"]).id : state.clocks.front().id;
        const std::string was = session_.songStyleInUse(clockId);
        std::vector<Session::ChordPartClip> changed;
        std::string error;
        if (session_.restyleSong(clockId, p["style"].get<std::string>(), changed, error, p.value("tempo", false)) < 0)
            throw ApiError(errc::InvalidValue, error, json{{"clock", clockId}});
        json clips = json::array();
        for (const auto& w : changed) clips.push_back({{"track", w.track}, {"part", w.part}, {"clip", w.clip}});
        json out{{"clock", clockId}, {"style", session_.songStyleInUse(clockId)}, {"clips", clips}};
        out["was"] = was.empty() ? json(nullptr) : json(was);
        if (p.value("tempo", false))
            for (const auto& c : session_.state().clocks)
                if (c.id == clockId) out["bpm"] = std::round(c.bpm * 1e6) / 1e6;
        return out;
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
        std::vector<std::string> only;
        if (p.contains("tracks"))
            for (const auto& t : p["tracks"]) only.push_back(track(session_.state(), t).id);
        const int clips = session_.transposeSection(id, p["semitones"].get<int>(), error, p.value("key", false), p.value("toEnd", false), only);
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
    api_.on("markers.fadeOutEnding", [this, find](const json&, CallContext&) {
        std::string made, error;
        const int strips = session_.endOnFadingRepeat(made, error);
        if (strips < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"strips", strips}, {"marker", markerJson(find(made))}};
    });
    api_.on("markers.repeatLifted", [this, find](const json& p, CallContext&) {
        const std::string id = p.value("id", std::string());
        if (!id.empty()) find(id);
        std::string made, error;
        const int clips = session_.repeatSectionLifted(id, p.value("semitones", 2), made, error);
        if (clips < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"clips", clips}, {"marker", markerJson(find(made))}};
    });
    api_.on("markers.addIntro", [this, find](const json& p, CallContext&) {
        std::vector<std::string> resting;
        std::string error;
        const std::string made = session_.addIntro(p.value("bars", 4), resting, error);
        if (made.empty()) throw ApiError(errc::InvalidValue, error);
        return json{{"marker", markerJson(find(made))}, {"out", resting}};
    });
    api_.on("markers.addBridge", [this, find](const json& p, CallContext&) {
        const std::string before = p.value("before", std::string());
        if (!before.empty()) find(before);
        std::vector<Session::ChordPartClip> written;
        std::string chords, error;
        const std::string made = session_.addBridge(before, p.value("bars", 8), written, chords, error, p.value("style", std::string()));
        if (made.empty()) throw ApiError(errc::InvalidValue, error);
        json clips = json::array();
        for (const auto& w : written) clips.push_back({{"track", w.track}, {"part", w.part}, {"clip", clipById(w.track, w.clip)}});
        return json{{"marker", markerJson(find(made))}, {"chords", chords}, {"clips", clips}};
    });
    api_.on("markers.addSolo", [this, find](const json& p, CallContext&) {
        const std::string before = p.value("before", std::string());
        if (!before.empty()) find(before);
        std::vector<Session::ChordPartClip> written;
        std::string chords, error;
        const std::string made = session_.addSolo(before, written, chords, error, p.value("style", std::string()));
        if (made.empty()) throw ApiError(errc::InvalidValue, error);
        json clips = json::array();
        for (const auto& w : written) clips.push_back({{"track", w.track}, {"part", w.part}, {"clip", clipById(w.track, w.clip)}});
        return json{{"marker", markerJson(find(made))}, {"chords", chords}, {"clips", clips}};
    });
    api_.on("markers.solo", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        const std::string asked = p.contains("track") ? track(session_.state(), p["track"]).id : std::string();
        std::string on, error;
        std::vector<std::string> rested;
        const std::string clip = session_.soloInSection(id, asked, on, error, p.value("variation", 5), &rested);
        if (clip.empty()) throw ApiError(errc::InvalidValue, error);
        return json{{"track", on}, {"clip", clipById(on, clip)}, {"rests", rested}, {"marker", markerJson(find(id))}};
    });
    api_.on("markers.addPreChorus", [this, find](const json& p, CallContext&) {
        std::vector<Session::ChordPartClip> written;
        std::string chords, error;
        const auto made = session_.addPreChoruses(p.value("bars", 4), written, chords, error, p.value("style", std::string()));
        if (made.empty()) throw ApiError(errc::InvalidValue, error);
        json markers = json::array(), clips = json::array();
        for (const auto& id : made) markers.push_back(markerJson(find(id)));
        for (const auto& w : written) clips.push_back({{"track", w.track}, {"part", w.part}, {"clip", clipById(w.track, w.clip)}});
        return json{{"markers", markers}, {"chords", chords}, {"clips", clips}};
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
    api_.on("markers.breakDown", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        std::string error;
        const int clips = session_.breakDownSection(id, p["keep"].get<std::string>(), error);
        if (clips < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"clips", clips}, {"marker", markerJson(find(id))}};
    });
    api_.on("markers.stagger", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        std::string error;
        const int clips = session_.staggerSection(id, p.value("direction", std::string("in")) == "out", error);
        if (clips < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"clips", clips}, {"marker", markerJson(find(id))}};
    });
    api_.on("markers.drumFeel", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        std::string error;
        const std::string feel = p.value("feel", std::string("half"));
        const int clips = feel == "simple" || feel == "ride" ? session_.simplerSectionDrums(id, error, true, feel == "ride")
                                                             : session_.sectionDrumFeel(id, feel != "double", error);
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
        std::vector<std::string> names;
        if (p.contains("sections")) names = p["sections"].get<std::vector<std::string>>();
        const std::vector<std::string> made = session_.sketchSong(id, error, p.value("form", std::string("song")), names);
        if (made.empty()) throw ApiError(errc::InvalidValue, error);
        json markers = json::array();
        for (const auto& m : made) markers.push_back(markerJson(find(m)));
        return json{{"markers", markers}};
    });
    api_.on("markers.arrangeByName", [this](const json&, CallContext&) {
        std::vector<Session::SectionSitOut> rows;
        std::string error;
        const int clips = session_.arrangeBySectionNames(rows, error);
        if (clips < 0) throw ApiError(errc::InvalidValue, error);
        json sections = json::array();
        for (const auto& r : rows) sections.push_back(json{{"marker", r.marker}, {"name", r.name}, {"out", r.tracks}});
        return json{{"clips", clips}, {"sections", sections}};
    });
    api_.on("markers.varyByName", [this](const json&, CallContext&) {
        std::vector<Session::SectionVariation> rows;
        std::string error;
        if (session_.varySectionsByName(rows, error) < 0) throw ApiError(errc::InvalidValue, error);
        json sections = json::array();
        for (const auto& r : rows) sections.push_back(json{{"marker", r.marker}, {"name", r.name}, {"change", r.change}});
        return json{{"sections", sections}};
    });
    api_.on("markers.dynamicsByName", [this](const json&, CallContext&) {
        std::vector<Session::SectionLevel> rows;
        std::string error;
        const int notes = session_.dynamicsBySectionNames(rows, error);
        if (notes < 0) throw ApiError(errc::InvalidValue, error);
        json sections = json::array();
        for (const auto& r : rows) sections.push_back(json{{"marker", r.marker}, {"name", r.name}, {"gain", r.gain}});
        return json{{"notes", notes}, {"sections", sections}};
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
        const int removed = session_.breakBeforeSection(id, length != "beat", tracks == "drums" ? 1 : tracks == "others" ? 2 : 0, error, length == "stop");
        if (removed < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"removed", removed}, {"marker", markerJson(find(id))}};
    });
    api_.on("markers.fillBefore", [this, find](const json& p, CallContext&) {
        const std::string id = p.value("id", std::string());
        if (!id.empty()) find(id);
        const std::string trackId = p.contains("track") ? track(session_.state(), p["track"]).id : std::string();
        static const char* const kFills[] = {"snareRoll", "tomRun", "buildUp", "lastBeat"};
        int fill = -1;
        if (p.contains("fill"))
            for (int i = 0; i < 4; ++i)
                if (p["fill"].get<std::string>() == kFills[i]) fill = i;
        std::vector<Session::ClipRef> written;
        std::string error;
        if (session_.fillBeforeSections(id, trackId, fill, written, error) < 0) throw ApiError(errc::InvalidValue, error);
        json clips = json::array();
        for (const auto& w : written) clips.push_back(clipById(w.track, w.clip));
        return json{{"track", written.empty() ? json(nullptr) : json(written.front().track)}, {"clips", clips}};
    });
    api_.on("markers.crash", [this, find](const json& p, CallContext&) {
        const std::string id = p.value("id", std::string());
        if (!id.empty()) find(id);
        const std::string trackId = p.contains("track") ? track(session_.state(), p["track"]).id : std::string();
        std::vector<Session::ClipRef> written;
        std::string error;
        if (session_.crashOnSections(id, trackId, written, error) < 0) throw ApiError(errc::InvalidValue, error);
        json clips = json::array();
        for (const auto& w : written) clips.push_back(clipById(w.track, w.clip));
        return json{{"track", written.empty() ? json(nullptr) : json(written.front().track)}, {"clips", clips}};
    });
    api_.on("markers.turnaround", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        std::string error;
        ChordPoint chord;
        const int notes = session_.turnaroundBeforeSection(id, p.value("fit", true), chord, error);
        if (notes < 0) throw ApiError(errc::InvalidValue, error);
        const SessionState now = session_.state();
        const bool flats = !now.clocks.empty() && now.clocks.front().flatsAt(chord.quarter);
        return json{{"chord", chordName(chord.root, chord.type, -1, flats)}, {"at", chord.quarter}, {"notes", notes}, {"marker", markerJson(find(id))}};
    });
    api_.on("markers.setChords", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        std::string error, written;
        const int notes = session_.setSectionChords(id, p["chords"].get<std::string>(), p.value("fit", true), written, error);
        if (notes < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"chords", written}, {"notes", notes}, {"marker", markerJson(find(id))}};
    });
    api_.on("markers.pickup", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        track(session_.state(), p["track"]);
        const std::string t = p["track"].get<std::string>();
        std::string error, clip;
        const int notes = session_.pickupIntoSection(id, t, clip, error);
        if (notes < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"track", t}, {"clip", clipById(t, clip)}, {"marker", markerJson(find(id))}};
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
    api_.on("markers.swapParts", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        const std::string a = track(session_.state(), p["track"]).id, b = track(session_.state(), p["with"]).id;
        std::string error;
        const int clips = session_.swapSectionParts(id, a, b, error);
        if (clips < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"clips", clips}, {"marker", markerJson(find(id))}};
    });
    api_.on("markers.doubleOctave", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        std::vector<std::string> only;
        if (p.contains("tracks"))
            for (const auto& t : p["tracks"]) only.push_back(track(session_.state(), t).id);
        std::string error;
        const int notes = session_.doubleSectionOctave(id, only, error);
        if (notes < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"notes", notes}, {"marker", markerJson(find(id))}};
    });
    api_.on("markers.turnChords", [this, find](const json& p, CallContext&) {
        const std::string id = p["id"].get<std::string>();
        find(id);
        std::vector<std::string> only;
        if (p.contains("tracks"))
            for (const auto& t : p["tracks"]) only.push_back(track(session_.state(), t).id);
        const std::string direction = p.value("direction", std::string("up"));
        const ChordTurn turn = direction == "down"     ? ChordTurn::Down
                               : direction == "smooth" ? ChordTurn::Smooth
                               : direction == "open"   ? ChordTurn::Open
                               : direction == "close"  ? ChordTurn::Close
                                                       : ChordTurn::Up;
        std::string error;
        const int notes = session_.turnSectionChords(id, turn, only, error);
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
