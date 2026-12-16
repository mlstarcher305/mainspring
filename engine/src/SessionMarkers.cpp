// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Markers: named places on the timeline, saved with the project and undoable
// like any other edit (they ride along in the project JSON snapshots).
#include <algorithm>
#include <cmath>

#include "signalbox/SongForm.h"
#include "signalbox/Session.h"
#include "SessionInternal.h"

namespace signalbox {

using json = nlohmann::json;

namespace {

void sortMarkers(std::vector<MarkerInfo>& list) {
    std::stable_sort(list.begin(), list.end(), [](const MarkerInfo& a, const MarkerInfo& b) { return a.seconds < b.seconds; });
}

// "A", "B", ... "Z", "AA", "AB": the first one no marker is called yet.
std::string freeLetterName(const std::vector<MarkerInfo>& list) {
    for (int n = 0;; ++n) {
        std::string name;
        int k = n;
        do {
            name.insert(name.begin(), static_cast<char>('A' + k % 26));
            k = k / 26 - 1;
        } while (k >= 0);
        if (std::none_of(list.begin(), list.end(), [&](const MarkerInfo& m) { return m.name == name; })) return name;
    }
}

}  // namespace

void Session::markersFromJson(const json& project) {
    std::vector<MarkerInfo> list;
    int counter = 0;
    if (project.contains("markers") && project["markers"].is_array())
        for (const auto& m : project["markers"]) {
            if (!m.is_object()) continue;
            MarkerInfo info;
            info.id = m.value("id", std::string());
            info.name = m.value("name", std::string());
            info.seconds = std::max(0.0, m.value("seconds", 0.0));
            info.colour = m.value("colour", -1);
            info.end = m.contains("end") && m["end"].is_number() ? m["end"].get<double>() : -1.0;
            if (!(info.end > info.seconds)) info.end = -1.0;
            if (info.id.empty()) info.id = "m" + std::to_string(counter + 1);
            if (info.id.size() > 1 && info.id[0] == 'm')
                counter = std::max(counter, std::atoi(info.id.c_str() + 1));
            list.push_back(info);
        }
    sortMarkers(list);
    const bool same = list.size() == markers_.size() &&
                      std::equal(list.begin(), list.end(), markers_.begin(), [](const MarkerInfo& a, const MarkerInfo& b) {
                          return a.id == b.id && a.name == b.name && a.seconds == b.seconds && a.colour == b.colour &&
                                 a.end == b.end;
                      });
    markerCounter_ = std::max(counter, static_cast<int>(list.size()));
    if (same) return;
    markers_ = std::move(list);
    ++markersGen_;
}

json Session::markersToJson() const {
    json out = json::array();
    for (const auto& m : markers_) {
        json j = {{"id", m.id}, {"name", m.name}, {"seconds", m.seconds}};
        if (m.colour >= 0) j["colour"] = m.colour;
        if (m.end > m.seconds) j["end"] = m.end;
        out.push_back(j);
    }
    return out;
}

std::string Session::addMarker(double seconds, const std::string& name, int colour) {
    EditScope editScope(*this, "Add marker");
    MarkerInfo m;
    m.id = "m" + std::to_string(++markerCounter_);
    m.name = name.empty() ? freeLetterName(markers_) : name;
    m.seconds = std::isfinite(seconds) ? std::max(0.0, seconds) : 0.0;
    m.colour = colour;
    markers_.push_back(m);
    sortMarkers(markers_);
    ++markersGen_;
    ensureMarkerCues();  // a marker is a cue: it joins the cue list in time order
    markDirty();
    return m.id;
}

std::vector<std::string> Session::writeSongForm(const std::string& clock, const std::string& text, double atSeconds,
                                                std::string& error, bool replaceLater) {
    const ClockModel* c = findClockModel(clock);
    if (!c) {
        error = "no clock '" + clock + "'";
        return {};
    }
    if (!std::isfinite(atSeconds) || atSeconds < 0.0) {
        error = "the form starts at 0 seconds or later";
        return {};
    }
    std::vector<FormSection> sections;
    if (!parseSongForm(text, sections, error)) return {};
    // Bar lines of the clock, through its meter changes.
    std::shared_ptr<const TimeMap> map;
    double bar = 4.0;
    for (const auto& info : state().clocks)
        if (info.id == c->id) {
            map = info.map;
            bar = Meter{info.numerator, info.denominator}.quartersPerBar();
        }
    const double startQ = quarterAt(c->id, atSeconds);
    const int firstBar = map ? map->barAt(map->nextBarAtOrAfter(startQ - 1e-6)) : static_cast<int>(std::ceil(startQ / bar - 1e-9));
    auto barSeconds = [&](int b) { return secondsAt(c->id, map ? map->barQuarter(b) : b * bar); };
    int total = 0;
    for (const auto& section : sections) total += section.bars;
    const double from = barSeconds(firstBar), to = barSeconds(firstBar + total);

    EditScope editScope(*this, "Song form");
    std::vector<std::string> gone;
    for (const auto& m : markers_)
        if (m.seconds >= from - 1e-6 && (replaceLater || m.seconds <= to + 1e-6)) gone.push_back(m.id);
    for (const auto& id : gone) removeMarker(id);
    std::vector<std::string> ids, names;
    int at = firstBar;
    for (const auto& section : sections) {
        // The same name, the same colour: every chorus looks alike.
        auto known = std::find(names.begin(), names.end(), section.name);
        if (known == names.end()) known = names.insert(names.end(), section.name);
        ids.push_back(addMarker(barSeconds(at), section.name, static_cast<int>(known - names.begin()) % 6));
        at += section.bars;
    }
    ids.push_back(addMarker(to, "End", -1));
    return ids;
}

std::vector<std::string> Session::nameSectionsByParts(const std::string& clock, std::string& error) {
    if (!findClockModel(clock)) {
        error = "no clock '" + clock + "'";
        return {};
    }
    // A letter, or the word a tool gave it: a name nobody chose.
    const auto plain = [](const std::string& name) {
        if (name.size() <= 1) return true;
        std::string lower;
        for (char ch : name) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        for (const char* word : {"section", "marker"}) {
            const std::string w = word;
            if (lower.rfind(w, 0) != 0) continue;
            const std::string rest = lower.substr(w.size());
            if (rest.find_first_not_of(" 0123456789") == std::string::npos) return true;
        }
        return false;
    };
    std::vector<SectionOutline> sections;
    for (const auto& s : songOutline(clock))
        if (!s.marker.empty() && s.to - s.from > 1e-6) sections.push_back(s);
    if (sections.size() < 2) {
        error = "the song needs two sections or more to name: add markers where the sections start";
        return {};
    }
    size_t full = 0, least = sections.front().tracks.size();
    bool anyPlain = false;
    for (const auto& s : sections) {
        full = std::max(full, s.tracks.size());
        least = std::min(least, s.tracks.size());
        anyPlain = anyPlain || plain(s.name);
    }
    if (!anyPlain) {
        error = "the sections have names already";
        return {};
    }
    if (full == least) {
        error = "as many tracks play in every section, so nothing tells a verse from a chorus";
        return {};
    }
    static const char* const kNames[] = {"Intro", "Verse", "Chorus", "Breakdown", "Outro"};
    EditScope editScope(*this, "Name sections");
    std::vector<std::string> ids;
    bool chorusBefore = false;
    for (size_t i = 0; i < sections.size(); ++i) {
        const size_t count = sections[i].tracks.size();
        int name = count == full ? 2 : 1;
        if (count < full) {
            if (i == 0) name = 0;
            else if (i + 1 == sections.size()) name = 4;
            else if (chorusBefore && count * 2 <= full) name = 3;
        }
        chorusBefore = chorusBefore || name == 2;
        if (!plain(sections[i].name)) continue;
        for (const auto& m : std::vector<MarkerInfo>(markers_))
            if (m.id == sections[i].marker) {
                MarkerInfo renamed = m;
                renamed.name = kNames[name];
                renamed.colour = name;
                std::string ignored;
                if (updateMarker(renamed, ignored)) ids.push_back(m.id);
            }
    }
    return ids;
}

std::vector<std::string> Session::markSectionsFromClips(const std::string& clock, std::string& error) {
    const ClockModel* c = findClockModel(clock);
    if (!c) {
        error = "no clock '" + clock + "'";
        return {};
    }
    if (!markers_.empty()) {
        error = "the song has markers already: edit them, or remove them first";
        return {};
    }
    std::shared_ptr<const TimeMap> map;
    double bar = 4.0;
    for (const auto& info : state().clocks)
        if (info.id == c->id) {
            map = info.map;
            bar = Meter{info.numerator, info.denominator}.quartersPerBar();
        }
    const auto barQuarter = [&](int b) { return map ? map->barQuarter(b) : b * bar; };
    const auto barAt = [&](double q) { return map ? map->barAt(q) : static_cast<int>(std::floor(q / bar + 1e-9)); };
    // Each sounding clip as a stretch of seconds, by track.
    struct Stretch {
        size_t track;
        double from, to;
    };
    std::vector<Stretch> stretches;
    double songEnd = 0.0;
    for (size_t i = 0; i < tracks_.size(); ++i)
        for (const auto& clip : tracks_[i].clips) {
            if (clip.muted) continue;
            const double from = secondsAt(tracks_[i].clock, clip.start), to = secondsAt(tracks_[i].clock, clipEndQuarter(tracks_[i], clip));
            stretches.push_back({i, from, to});
            songEnd = std::max(songEnd, to);
        }
    if (stretches.empty()) {
        error = "nothing plays yet: there are no clips to tell sections from";
        return {};
    }
    const int bars = std::min(barAt(quarterAt(c->id, songEnd) - 1e-6) + 1, 4000);
    // Which tracks sound in each bar; a clip counts where it covers a sixteenth of the bar or more.
    std::vector<std::vector<bool>> sounding(static_cast<size_t>(bars), std::vector<bool>(tracks_.size(), false));
    for (int b = 0; b < bars; ++b) {
        const double from = secondsAt(c->id, barQuarter(b)), to = secondsAt(c->id, barQuarter(b + 1));
        for (const auto& s : stretches)
            if (std::min(s.to, to) - std::max(s.from, from) > (to - from) / 16.0) sounding[static_cast<size_t>(b)][s.track] = true;
    }
    struct Section {
        int bar;
        std::vector<bool> tracks;
    };
    std::vector<Section> sections;
    const std::vector<bool> silent(tracks_.size(), false);
    for (int b = 0; b < bars; ++b) {
        const auto& now = sounding[static_cast<size_t>(b)];
        if (b > 0 && now == sounding[static_cast<size_t>(b - 1)]) continue;
        if (now != silent) sections.push_back({b, now});
    }
    if (sections.size() < 2) {
        error = "the same tracks play from start to end, so nothing tells one section from the next";
        return {};
    }
    EditScope editScope(*this, "Mark sections");
    std::vector<std::vector<bool>> known;
    std::vector<std::string> ids;
    for (const auto& section : sections) {
        auto found = std::find(known.begin(), known.end(), section.tracks);
        if (found == known.end()) found = known.insert(known.end(), section.tracks);
        const int letter = static_cast<int>(found - known.begin());
        const std::string name = letter < 26 ? std::string(1, static_cast<char>('A' + letter)) : "Section " + std::to_string(letter + 1);
        ids.push_back(addMarker(secondsAt(c->id, barQuarter(section.bar)), name, letter % 6));
    }
    return ids;
}

std::string Session::songForm(const std::string& clock, double& atSeconds) const {
    const ClockModel* c = findClockModel(clock);
    if (!c || markers_.empty()) return {};
    std::shared_ptr<const TimeMap> map;
    double bar = 4.0;
    for (const auto& info : state().clocks)
        if (info.id == c->id) {
            map = info.map;
            bar = Meter{info.numerator, info.denominator}.quartersPerBar();
        }
    // Bars, with fractions, from the start of the clock to a moment.
    auto barsAt = [&](double seconds) {
        const double q = quarterAt(c->id, seconds);
        if (!map) return q / bar;
        const int b = map->barAt(q);
        const double start = map->barQuarter(b), length = map->barQuarter(b + 1) - start;
        return b + (length > 0.0 ? (q - start) / length : 0.0);
    };
    auto sorted = markers_;
    std::stable_sort(sorted.begin(), sorted.end(), [](const MarkerInfo& x, const MarkerInfo& y) { return x.seconds < y.seconds; });
    atSeconds = sorted.front().seconds;
    std::string text;
    for (size_t i = 0; i < sorted.size(); ++i) {
        const bool last = i + 1 == sorted.size();
        if (last && i > 0 && sorted[i].name == "End") break;
        double end = last ? 0.0 : sorted[i + 1].seconds, from = 0.0;
        if (last && !sectionRange(sorted[i].id, from, end)) end = 0.0;
        if (!text.empty()) text += " | ";
        text += sorted[i].name.empty() ? std::string("Section") : sorted[i].name;
        if (end > sorted[i].seconds)
            text += " " + std::to_string(std::max(1, static_cast<int>(std::lround(barsAt(end) - barsAt(sorted[i].seconds)))));
    }
    return text;
}

std::vector<Session::SectionOutline> Session::songOutline(const std::string& clock) const {
    std::vector<SectionOutline> out;
    const ClockModel* c = findClockModel(clock);
    if (!c) return out;
    std::shared_ptr<const TimeMap> map;
    double bar = 4.0;
    for (const auto& info : state().clocks)
        if (info.id == c->id) {
            map = info.map;
            bar = Meter{info.numerator, info.denominator}.quartersPerBar();
        }
    const auto barAt = [&](double q) { return map ? map->barAt(q) : static_cast<int>(std::floor(q / bar + 1e-9)); };
    const auto barQuarter = [&](int b) { return map ? map->barQuarter(b) : b * bar; };
    double songEnd = 0.0;
    for (const auto& t : tracks_)
        for (const auto& clip : t.clips) songEnd = std::max(songEnd, secondsAt(t.clock, clipEndQuarter(t, clip)));
    // The stretches: before the first marker, then each marker's section.
    auto sorted = markers_;
    std::stable_sort(sorted.begin(), sorted.end(), [](const MarkerInfo& x, const MarkerInfo& y) { return x.seconds < y.seconds; });
    const double firstMarker = sorted.empty() ? songEnd : sorted.front().seconds;
    bool before = false;  // a clip before the first marker
    for (const auto& t : tracks_) before = before || !clipsBetween({t.id}, 0.0, firstMarker).empty();
    if (firstMarker > 1e-6 && before) {
        SectionOutline lead;
        lead.to = firstMarker;
        out.push_back(lead);
    }
    for (const auto& m : sorted) {
        SectionOutline section;
        section.marker = m.id;
        section.name = m.name;
        if (!sectionRange(m.id, section.from, section.to)) continue;
        out.push_back(section);
    }
    for (auto& section : out) {
        const double qFrom = quarterAt(c->id, section.from), qTo = quarterAt(c->id, section.to);
        const int first = barAt(qFrom + 1e-6);
        int last = barAt(qTo - 1e-6);
        if (last < first) last = first;
        section.bar = first + 1;
        section.bars = last - first + 1;
        // The chords bar by bar: those that start in the bar, or the one still sounding.
        if (!c->chords.empty()) {
            const int shown = std::min(section.bars, 64);
            std::string held;
            for (const auto& chord : c->chords)
                if (chord.quarter <= barQuarter(first) + 1e-6) held = chordName(chord.root, chord.type, chord.bass, c->flatsAt(chord.quarter));
            for (int b = first; b < first + shown; ++b) {
                const double a = barQuarter(b), z = barQuarter(b + 1);
                std::string text;
                for (const auto& chord : c->chords) {
                    if (chord.quarter < a - 1e-6 || chord.quarter >= z - 1e-6) continue;
                    // A chord that starts after the bar line follows the one held into the bar.
                    if (text.empty() && chord.quarter > a + 1e-6 && !held.empty()) text = held;
                    held = chordName(chord.root, chord.type, chord.bass, c->flatsAt(chord.quarter));
                    text += (text.empty() ? "" : " ") + held;
                }
                if (text.empty()) text = held;
                if (text.empty()) continue;
                section.chords += (section.chords.empty() ? "" : " | ") + text;
            }
        }
        for (const auto& t : tracks_) {
            bool sounds = false;
            for (const auto& ref : clipsBetween({t.id}, section.from, section.to))
                for (const auto& clip : t.clips) sounds = sounds || (clip.id == ref.clip && !clip.muted);
            if (sounds) section.tracks.push_back(t.id);
        }
        // How hard it is played: the mean velocity of the notes that start in it.
        double sum = 0.0;
        int count = 0;
        for (const auto& t : tracks_) {
            const double qa = quarterAt(t.clock, section.from), qb = quarterAt(t.clock, section.to);
            for (const auto& clip : t.clips) {
                if (clip.type != Clip::Type::Midi || clip.muted || clip.start >= qb || clip.start + clip.length <= qa) continue;
                std::vector<ClipNote> notes;
                std::vector<ClipControl> controls;
                heardContent(clip, notes, controls);
                for (const auto& n : notes) {
                    const double on = clip.start + n.start;
                    if (on >= qa - 1e-6 && on < qb - 1e-6) sum += n.velocity, ++count;
                }
            }
        }
        if (count > 0) section.level = sum / count;
    }
    return out;
}

std::string Session::chordChart(const std::string& clock, bool numerals) const {
    const ClockModel* c = findClockModel(clock);
    if (!c || c->chords.empty()) return {};
    ClockInfo info;
    for (const auto& i : state().clocks)
        if (i.id == c->id) info = i;
    const double bar = Meter{info.numerator, info.denominator}.quartersPerBar();
    const auto barAt = [&](double q) { return info.map ? info.map->barAt(q) : static_cast<int>(std::floor(q / bar + 1e-9)); };
    const auto barQuarter = [&](int b) { return info.map ? info.map->barQuarter(b) : b * bar; };
    const auto written = [&](const ChordPoint& chord) {
        std::string name;
        if (numerals) {
            const auto key = info.keyAt(chord.quarter);
            if (const ScaleDef* scale = key.second.empty() ? nullptr : findScale(key.second)) name = chordNumeral(chord, key.first, scale->mask);
        }
        return name.empty() ? chordName(chord.root, chord.type, chord.bass, info.flatsAt(chord.quarter)) : name;
    };
    // First bar and bar count of each section; the whole chord lane when the song has none.
    struct Part {
        std::string name;
        int first = 0, bars = 0;
    };
    std::vector<Part> parts;
    for (const auto& section : songOutline(clock))
        parts.push_back({section.marker.empty() ? std::string("Start") : section.name.empty() ? std::string("Section") : section.name,
                         section.bar - 1, section.bars});
    if (parts.empty()) parts.push_back({"", 0, barAt(c->chords.back().quarter + 1e-6) + 1});
    std::string text;
    {
        const auto key = info.keyAt(0.0);
        const ScaleDef* scale = key.second.empty() ? nullptr : findScale(key.second);
        std::string bpm = std::to_string(std::round(info.bpm * 100.0) / 100.0);
        bpm.erase(bpm.find_last_not_of('0') + 1);
        if (!bpm.empty() && bpm.back() == '.') bpm.pop_back();
        if (scale) text += keyName(key.first, scale->id) + ", ";
        text += bpm + " BPM, " + std::to_string(info.numerator) + "/" + std::to_string(info.denominator) + "\n";
    }
    for (const auto& part : parts) {
        text += "\n";
        if (!part.name.empty()) text += part.name + " (" + std::to_string(part.bars) + (part.bars == 1 ? " bar)" : " bars)") + "\n";
        const ChordPoint* held = nullptr;
        for (const auto& chord : c->chords)
            if (chord.quarter <= barQuarter(part.first) + 1e-6) held = &chord;
        std::string before;  // the bar before, when it held one chord
        const int shown = std::min(part.bars, 400);
        for (int b = 0; b < shown; ++b) {
            const double a = barQuarter(part.first + b), z = barQuarter(part.first + b + 1);
            std::string cell;
            int count = 0;
            for (const auto& chord : c->chords) {
                if (chord.quarter < a - 1e-6 || chord.quarter >= z - 1e-6) continue;
                // A chord that starts after the bar line follows the one held into the bar.
                if (cell.empty() && chord.quarter > a + 1e-6 && held) cell = written(*held), ++count;
                held = &chord;
                cell += (cell.empty() ? "" : " ") + written(chord);
                ++count;
            }
            if (cell.empty() && held) cell = written(*held), count = 1;
            if (cell.empty()) cell = "N.C.";
            const bool same = count == 1 && cell == before;
            before = count == 1 ? cell : std::string();
            if (b % 4 == 0) text += "|";
            text += " " + (same ? std::string("%") : cell) + " |";
            if (b % 4 == 3 || b == shown - 1) text += "\n";
        }
    }
    return text;
}

bool Session::chartHeader(const std::string& text, int& root, std::string& scale, double& bpm, int& numerator, int& denominator) {
    root = -1;
    scale.clear();
    bpm = 0.0;
    numerator = denominator = 0;
    auto trim = [](std::string word) {
        while (!word.empty() && std::isspace(static_cast<unsigned char>(word.back()))) word.pop_back();
        size_t lead = 0;
        while (lead < word.size() && std::isspace(static_cast<unsigned char>(word[lead]))) ++lead;
        return word.substr(lead);
    };
    auto lower = [](std::string word) {
        for (auto& ch : word) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return word;
    };
    // The first line with anything on it.
    std::string first;
    for (size_t from = 0; from <= text.size() && first.empty();) {
        size_t to = text.find_first_of("\r\n", from);
        if (to == std::string::npos) to = text.size();
        first = trim(text.substr(from, to - from));
        from = to + 1;
    }
    if (first.find("BPM") == std::string::npos || first.find('|') != std::string::npos) return false;
    std::string part;
    for (const char ch : first + ",") {
        if (ch != ',') {
            part += ch;
            continue;
        }
        part = trim(part);
        if (const auto at = part.find("BPM"); at != std::string::npos) {
            try {
                const double value = std::stod(part.substr(0, at));
                if (std::isfinite(value) && value >= 20.0 && value <= 400.0) bpm = value;
            } catch (...) {
            }
        } else if (const auto slash = part.find('/'); slash != std::string::npos && !part.empty() && std::isdigit(static_cast<unsigned char>(part[0]))) {
            try {
                const int n = std::stoi(part.substr(0, slash)), d = std::stoi(part.substr(slash + 1));
                if (n >= 1 && n <= 32 && (d == 1 || d == 2 || d == 4 || d == 8 || d == 16)) numerator = n, denominator = d;
            } catch (...) {
            }
        } else if (const auto space = part.find(' '); space != std::string::npos) {
            int note = -1;
            std::string type;
            const std::string named = lower(trim(part.substr(space + 1)));
            if (parseChordName(part.substr(0, space), note, type) && type == "maj")
                for (const auto& s : kScales)
                    if (named == lower(s.name) || named == lower(s.id)) root = note, scale = s.id;
        }
        part.clear();
    }
    return true;
}

bool Session::writeChordChart(const std::string& clock, const std::string& text, double at, std::vector<std::string>& markers,
                              double& end, std::string& error, bool apply, bool header) {
    markers.clear();
    const ClockModel* c = findClockModel(clock);
    if (!c) {
        error = "no clock '" + clock + "'";
        return false;
    }
    if (!std::isfinite(at) || at < 0.0) {
        error = "a chart starts at a quarter of 0 or more";
        return false;
    }
    double bar = 4.0;
    int keyRoot = -1;
    uint16_t keyMask = 0;
    for (const auto& info : state().clocks)
        if (info.id == c->id) {
            bar = (info.map ? info.map->meterAt(at) : Meter{info.numerator, info.denominator}).quartersPerBar();
            const auto key = info.keyAt(at);
            if (const ScaleDef* scale = key.second.empty() ? nullptr : findScale(key.second)) keyRoot = key.first, keyMask = scale->mask;
        }
    // A whole song's chart may say its own key, tempo and meter on the first line.
    int saidRoot = -1, saidNumerator = 0, saidDenominator = 0;
    std::string saidScale;
    double saidBpm = 0.0;
    if (header && chartHeader(text, saidRoot, saidScale, saidBpm, saidNumerator, saidDenominator)) {
        if (saidNumerator > 0) bar = Meter{saidNumerator, saidDenominator}.quartersPerBar();
        if (const ScaleDef* scale = saidRoot >= 0 ? findScale(saidScale) : nullptr) keyRoot = saidRoot, keyMask = scale->mask;
    }
    auto trim = [](std::string line) {
        while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back()))) line.pop_back();
        size_t lead = 0;
        while (lead < line.size() && std::isspace(static_cast<unsigned char>(line[lead]))) ++lead;
        return line.substr(lead);
    };
    struct Named {
        std::string name;
        double quarter = 0.0;
    };
    std::vector<Named> sections;
    std::string combined, pending;
    bool named = false;
    double pos = at;
    std::string line;
    auto take = [&](std::string row) -> bool {
        row = trim(std::move(row));
        if (row.empty()) return true;
        const bool barred = row.find('|') != std::string::npos;
        if (!barred && row.find("BPM") != std::string::npos && combined.empty() && !named) return true;  // the chart's first line
        // A section's name, said outright?
        bool title = false;
        std::string name = row;
        if (!barred) {
            if (name.back() == ')')
                if (const auto open = name.rfind('('); open != std::string::npos && open > 0) name = trim(name.substr(0, open)), title = true;
            if (!name.empty() && name.back() == ':') name = trim(name.substr(0, name.size() - 1)), title = true;
            if (name.size() >= 2 && name.front() == '[' && name.back() == ']') name = trim(name.substr(1, name.size() - 2)), title = true;
        }
        std::vector<ChordPoint> chords;
        double rowEnd = pos;
        std::string why;
        // Without bar lines each chord gets a bar; written with them so rows join into one text.
        std::string asBars = row;
        if (!barred) {
            asBars.clear();
            std::string word;
            for (const char ch : row + " ") {
                if (std::isspace(static_cast<unsigned char>(ch)) || ch == ',') {
                    if (!word.empty()) asBars += (asBars.empty() ? "" : " | ") + word;
                    word.clear();
                } else {
                    word += ch;
                }
            }
        }
        const bool isChords = !title && parseChordText(asBars, pos, bar, chords, rowEnd, why, keyRoot, keyMask);
        if (!isChords) {
            if (barred) {
                error = why;
                return false;
            }
            if (name.empty()) return true;
            pending = name.substr(0, 80);
            named = true;
            return true;
        }
        if (named) {
            sections.push_back({pending, pos});
            named = false;
        }
        combined += (combined.empty() ? "" : " | ") + asBars;
        pos = rowEnd;
        return true;
    };
    for (const char ch : text) {
        if (ch == '\n' || ch == '\r') {
            if (!take(line)) return false;
            line.clear();
        } else {
            line += ch;
        }
    }
    if (!take(line)) return false;
    if (combined.empty()) {
        error = named || !sections.empty() ? "the chart names sections but has no chords" : "no chords in the chart";
        return false;
    }
    if (!apply) return true;
    EditScope editScope(*this, "Chord chart");
    if (saidBpm > 0.0 && std::abs(saidBpm - c->bpm) > 1e-9) setTempo(clock, saidBpm);
    if (saidNumerator > 0 && (c->meter.numerator != saidNumerator || c->meter.denominator != saidDenominator))
        setMeter(clock, saidNumerator, saidDenominator);
    if (saidRoot >= 0 && !setClockKey(clock, saidRoot, saidScale, error)) return false;
    if (!writeChords(clock, combined, at, end, error)) return false;
    if (sections.empty()) return true;
    const double from = secondsAt(c->id, at), to = secondsAt(c->id, end);
    std::vector<std::string> gone;
    for (const auto& m : markers_)
        if (m.seconds >= from - 1e-6 && m.seconds < to - 1e-6) gone.push_back(m.id);
    for (const auto& id : gone) removeMarker(id);
    std::vector<std::string> names;
    for (const auto& section : sections) {
        auto known = std::find(names.begin(), names.end(), section.name);
        if (known == names.end()) known = names.insert(names.end(), section.name);
        markers.push_back(addMarker(secondsAt(c->id, section.quarter), section.name, static_cast<int>(known - names.begin()) % 6));
    }
    return true;
}

bool Session::updateMarker(const MarkerInfo& marker, std::string& error, bool endAsGiven) {
    auto it = std::find_if(markers_.begin(), markers_.end(), [&](const MarkerInfo& m) { return m.id == marker.id; });
    if (it == markers_.end()) {
        error = "no marker " + marker.id;
        return false;
    }
    if (marker.name.empty()) {
        error = "a marker needs a name";
        return false;
    }
    if (!std::isfinite(marker.seconds)) {
        error = "a marker needs a time";
        return false;
    }
    const double seconds = std::max(0.0, marker.seconds);
    double end = marker.end;
    // The pair moves together when only the start was moved.
    if (!endAsGiven && end > 0.0 && end == it->end && seconds != it->seconds) end += seconds - it->seconds;
    if (!std::isfinite(end) || end < 0.0) end = -1.0;
    if (end >= 0.0 && end <= seconds + 1e-6) {
        error = "a marker's end must come after it";
        return false;
    }
    EditScope editScope(*this, "Change marker");
    it->name = marker.name;
    it->seconds = seconds;
    it->colour = marker.colour;
    it->end = end;
    sortMarkers(markers_);
    ++markersGen_;
    markDirty();
    return true;
}

bool Session::removeMarker(const std::string& id) {
    auto it = std::find_if(markers_.begin(), markers_.end(), [&](const MarkerInfo& m) { return m.id == id; });
    if (it == markers_.end()) return false;
    EditScope editScope(*this, "Remove marker");
    markers_.erase(std::find_if(markers_.begin(), markers_.end(), [&](const MarkerInfo& m) { return m.id == id; }));
    // Cues that start at it go with it; cues that end at it end at the next marker instead.
    const size_t before = cues_.size();
    std::erase_if(cues_, [&](const CueInfo& q) { return q.marker == id; });
    bool cuesChanged = cues_.size() != before;
    for (auto& q : cues_)
        if (q.endMarker == id) {
            q.endMarker.clear();
            cuesChanged = true;
        }
    if (cuesChanged) ++cuesGen_;
    ++markersGen_;
    markDirty();
    return true;
}

}  // namespace signalbox
