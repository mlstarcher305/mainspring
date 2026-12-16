// Insert, delete and duplicate time: edits that move everything after a moment
// on the timeline, on every track at once.
#include "SessionInternal.h"
#include "signalbox/StarterBeats.h"

#include <tuple>
#include <algorithm>
#include <cmath>
#include <optional>

namespace signalbox {

namespace {

constexpr double kSecondsEps = 1e-6;
constexpr double kLaneEdge = 1e-4;  // quarters between a boundary point and its neighbour

enum class TimeEdit { Insert, Delete, Duplicate };

// One clock's view of the edit: where a quarter sits against the range, and
// where it goes.
struct TimeEditMap {
    TimeEdit kind;
    double a, b;  // seconds: the range [a, b); for Insert, the gap opens at a and is b - a long
    std::function<double(double)> secondsOf;
    std::function<double(double)> quarterOf;

    double length() const { return b - a; }
    bool before(double q) const { return secondsOf(q) < a - kSecondsEps; }
    bool inside(double q) const {
        const double s = secondsOf(q);
        return s >= a - kSecondsEps && s < b - kSecondsEps;
    }
    // Where something that the edit pushes along ends up.
    double later(double q) const { return std::max(0.0, quarterOf(secondsOf(q) + length())); }
    double earlier(double q) const { return std::max(0.0, quarterOf(secondsOf(q) - length())); }
    double qa() const { return std::max(0.0, quarterOf(a)); }
    double qb() const { return std::max(0.0, quarterOf(b)); }
};

// Points that only mark places (signal curve points, cues): moved, dropped or
// copied with the stretch they sit in.
template <typename T>
bool editPlaces(std::vector<T>& list, const TimeEditMap& m) {
    std::vector<T> out;
    bool changed = false;
    for (const auto& p : list) {
        if (m.before(p.quarter)) {
            out.push_back(p);
            continue;
        }
        changed = true;
        T moved = p;
        if (m.kind == TimeEdit::Insert) {
            moved.quarter = m.later(p.quarter);
            out.push_back(moved);
        } else if (m.kind == TimeEdit::Delete) {
            if (m.inside(p.quarter)) continue;
            moved.quarter = m.earlier(p.quarter);
            out.push_back(moved);
        } else {
            if (m.inside(p.quarter)) out.push_back(p);
            moved.quarter = m.later(p.quarter);
            out.push_back(moved);
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const T& x, const T& y) { return x.quarter < y.quarter; });
    if (changed) list = std::move(out);
    return changed;
}

// Points whose value holds until the next one (chords, key changes). On top
// of what editPlaces does: what held at the end of a deleted stretch still
// holds after the cut, and a copy starts with what held at the start of the
// stretch it was copied from. `atStart` is what holds before the first point.
template <typename T>
bool editHeld(std::vector<T>& list, const TimeEditMap& m, const std::optional<T>& atStart) {
    const std::vector<T> was = list;
    auto heldAt = [&](double quarter) -> std::optional<T> {
        std::optional<T> held = atStart;
        for (const auto& p : was)
            if (p.quarter <= quarter + 1e-9) held = p;
        return held;
    };
    auto hasNear = [&](double quarter) {
        return std::any_of(was.begin(), was.end(), [&](const T& p) { return std::abs(p.quarter - quarter) < 1e-6; });
    };
    bool changed = editPlaces(list, m);
    std::optional<T> extra;
    if (m.kind == TimeEdit::Delete) {
        // The last point inside the cut, unless another starts right at its end.
        std::optional<T> last;
        for (const auto& p : was)
            if (m.inside(p.quarter)) last = p;
        if (last && !hasNear(m.qb())) {
            extra = last;
            extra->quarter = m.qa();
        }
    } else if (m.kind == TimeEdit::Duplicate && !was.empty() && !hasNear(m.qa())) {
        if (auto held = heldAt(m.qa())) {
            extra = held;
            extra->quarter = m.qb();
        }
    }
    if (extra) {
        std::erase_if(list, [&](const T& p) { return std::abs(p.quarter - extra->quarter) < 1e-6; });
        list.push_back(*extra);
        std::stable_sort(list.begin(), list.end(), [](const T& x, const T& y) { return x.quarter < y.quarter; });
        changed = true;
    }
    return changed;
}

// An automation lane: a line, so the cut ends get points that keep the line
// outside the edit as it was.
bool editLane(std::vector<AutomationPoint>& pts, const TimeEditMap& m) {
    if (pts.empty()) return false;
    const double qa = m.qa(), qb = m.qb();
    const double from = m.kind == TimeEdit::Duplicate ? qb : qa;  // points from here on move
    if (!std::any_of(pts.begin(), pts.end(), [&](const auto& p) { return p.quarter >= from - kLaneEdge; }) &&
        m.kind != TimeEdit::Duplicate)
        return false;
    auto at = [&](double q) { return automationValueAt(pts, q); };
    auto plain = [](double q, float v) { return AutomationPoint{q, v, false, 0.0f}; };
    std::vector<AutomationPoint> out;
    if (m.kind == TimeEdit::Insert) {
        const double to = m.later(qa);
        for (const auto& p : pts)
            if (p.quarter < qa) out.push_back(p);
        out.push_back(plain(qa, at(qa)));
        if (to - kLaneEdge > qa) out.push_back(plain(to - kLaneEdge, at(qa)));
        for (auto p : pts)
            if (p.quarter >= qa) {
                p.quarter = m.later(p.quarter);
                out.push_back(p);
            }
    } else if (m.kind == TimeEdit::Delete) {
        for (const auto& p : pts)
            if (p.quarter < qa - kLaneEdge) out.push_back(p);
        if (qa - kLaneEdge >= 0) out.push_back(plain(qa - kLaneEdge, at(qa - kLaneEdge)));
        out.push_back(plain(qa, at(qb)));
        for (auto p : pts)
            if (p.quarter > qb) {
                p.quarter = m.earlier(p.quarter);
                out.push_back(p);
            }
    } else {
        const double to = m.later(qb);
        for (const auto& p : pts)
            if (p.quarter < qb - kLaneEdge) out.push_back(p);
        if (qb - kLaneEdge >= 0) out.push_back(plain(qb - kLaneEdge, at(qb - kLaneEdge)));
        out.push_back(plain(qb, at(qa)));
        for (auto p : pts)
            if (p.quarter > qa && p.quarter < qb - kLaneEdge) {
                p.quarter = m.later(p.quarter);
                if (p.quarter > qb && p.quarter < to - kLaneEdge) out.push_back(p);
            }
        if (to - kLaneEdge > qb) out.push_back(plain(to - kLaneEdge, at(qb - kLaneEdge)));
        out.push_back(plain(to, at(qb)));
        for (auto p : pts)
            if (p.quarter > qb) {
                p.quarter = m.later(p.quarter);
                out.push_back(p);
            }
    }
    std::stable_sort(out.begin(), out.end(), [](const auto& x, const auto& y) { return x.quarter < y.quarter; });
    pts = std::move(out);
    return true;
}

}  // namespace

bool Session::insertTime(double atSeconds, double lengthSeconds, std::string& error) {
    if (!std::isfinite(atSeconds) || !std::isfinite(lengthSeconds) || atSeconds < 0 || !(lengthSeconds > kSecondsEps * 10) ||
        atSeconds + lengthSeconds > 1e6) {
        error = "insert time takes a place (seconds, 0 or more) and a length above 0";
        return false;
    }
    editTime(0, atSeconds, atSeconds + lengthSeconds, "Insert time");
    return true;
}

bool Session::deleteTime(double fromSeconds, double toSeconds, std::string& error) {
    if (!std::isfinite(fromSeconds) || !std::isfinite(toSeconds) || fromSeconds < 0 ||
        !(toSeconds > fromSeconds + kSecondsEps) || toSeconds > 1e6) {
        error = "delete time takes a range in seconds whose end is after its start";
        return false;
    }
    editTime(1, fromSeconds, toSeconds, "Delete time");
    return true;
}

bool Session::duplicateTime(double fromSeconds, double toSeconds, std::string& error) {
    if (!std::isfinite(fromSeconds) || !std::isfinite(toSeconds) || fromSeconds < 0 ||
        !(toSeconds > fromSeconds + kSecondsEps) || toSeconds > 1e6) {
        error = "duplicate time takes a range in seconds whose end is after its start";
        return false;
    }
    editTime(2, fromSeconds, toSeconds, "Duplicate time");
    return true;
}

bool Session::sectionRange(const std::string& markerId, double& fromSeconds, double& toSeconds) const {
    const MarkerInfo* marker = nullptr;
    for (const auto& m : markers_)
        if (m.id == markerId) marker = &m;
    if (!marker) return false;
    fromSeconds = marker->seconds;
    if (marker->end > fromSeconds) {  // its end marker closes it
        toSeconds = marker->end;
        return true;
    }
    // The next marker in time, or where the last clip ends.
    double next = -1.0;
    for (const auto& m : markers_)
        if (m.seconds > fromSeconds + kSecondsEps && (next < 0.0 || m.seconds < next)) next = m.seconds;
    if (next < 0.0) {
        next = 0.0;
        for (const auto& t : tracks_)
            for (const auto& c : t.clips) next = std::max(next, secondsAt(t.clock, clipEndQuarter(t, c)));
    }
    toSeconds = next;
    return toSeconds > fromSeconds + kSecondsEps;
}

std::string Session::duplicateSection(const std::string& markerId, std::string& error) {
    double from = 0.0, to = 0.0;
    if (!sectionRange(markerId, from, to)) {
        error = "No section starts at marker '" + markerId + "': it is unknown or nothing comes after it";
        return {};
    }
    MarkerInfo marker;
    for (const auto& m : markers_)
        if (m.id == markerId) marker = m;
    EditScope editScope(*this, "Duplicate section");
    if (!duplicateTime(from, to, error)) return {};
    const std::string made = addMarker(to, marker.name, marker.colour);
    if (marker.end > marker.seconds)  // the copy has an end where the original's falls
        for (auto m : markers_)
            if (m.id == made) {
                m.end = to + (to - from);
                updateMarker(m, error, true);
            }
    return made;
}

int Session::endOnFadingRepeat(std::string& marker, std::string& error) {
    marker.clear();
    std::vector<std::string> all;
    for (const auto& t : tracks_) all.push_back(t.id);
    auto sorted = markers_;
    std::stable_sort(sorted.begin(), sorted.end(), [](const MarkerInfo& x, const MarkerInfo& y) { return x.seconds < y.seconds; });
    std::string last;
    for (const auto& m : sorted) {
        double a = 0.0, b = 0.0;
        if (sectionRange(m.id, a, b) && !clipsBetween(all, a, b).empty()) last = m.id;
    }
    if (last.empty()) {
        error = markers_.empty() ? "The song needs markers to tell its last section: add one where it starts" : "No section holds clips to repeat";
        return -1;
    }
    EditScope editScope(*this, "Fade-out ending");
    marker = duplicateSection(last, error);
    if (marker.empty()) return -1;
    return fadeSection(marker, true, error);
}

int Session::repeatSectionLifted(const std::string& markerId, int semitones, std::string& marker, std::string& error) {
    marker.clear();
    if (semitones < 1 || semitones > 4) {
        error = "A lift is 1 to 4 semitones up";
        return -1;
    }
    std::vector<std::string> all;
    for (const auto& t : tracks_) all.push_back(t.id);
    std::string source = markerId;
    if (source.empty()) {
        // The last chorus: the last section named for one that has clips.
        auto sorted = markers_;
        std::stable_sort(sorted.begin(), sorted.end(), [](const MarkerInfo& x, const MarkerInfo& y) { return x.seconds < y.seconds; });
        for (const auto& m : sorted) {
            std::string lower;
            for (char ch : m.name) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            bool chorus = false;
            for (const char* word : {"chorus", "refrain", "hook"}) chorus = chorus || lower.rfind(word, 0) == 0;
            double a = 0.0, b = 0.0;
            if (chorus && sectionRange(m.id, a, b) && !clipsBetween(all, a, b).empty()) source = m.id;
        }
        if (source.empty()) {
            error = "No section is called Chorus: name one, or say which section to repeat";
            return -1;
        }
    } else {
        double a = 0.0, b = 0.0;
        if (!sectionRange(source, a, b)) {
            error = "No section starts at marker '" + source + "'";
            return -1;
        }
        if (clipsBetween(all, a, b).empty()) {
            error = "This section holds no clips to repeat";
            return -1;
        }
    }
    EditScope editScope(*this, "Lifted repeat");
    marker = duplicateSection(source, error);
    if (marker.empty()) return -1;
    return transposeSection(marker, semitones, error, true, true);
}

int Session::setSectionChords(const std::string& markerId, const std::string& progression, bool fitParts, std::string& written,
                              std::string& error) {
    written.clear();
    double a = 0.0, b = 0.0;
    if (!sectionRange(markerId, a, b)) {
        error = "No section starts at marker '" + markerId + "'";
        return -1;
    }
    const auto clocks = state().clocks;
    if (clocks.empty()) {
        error = "The project has no clock";
        return -1;
    }
    const ClockInfo& info = clocks.front();
    // A marker on a bar line: seconds and back leaves a hair of error.
    const auto snapped = [&](double seconds) {
        double q = quarterAt(info.id, seconds);
        if (info.map) {
            const double line = info.map->nextBarAtOrAfter(q - 1e-6);
            if (std::abs(line - q) < 1e-6) q = line;
        }
        return q;
    };
    const double from = snapped(a), to = snapped(b);
    const double bar = (info.map ? info.map->meterAt(from) : Meter{info.numerator, info.denominator}).quartersPerBar();
    const int bars = static_cast<int>(std::ceil((to - from) / bar - 1e-6));
    if (bars < 1) {
        error = "The section is shorter than a bar";
        return -1;
    }
    std::vector<std::string> cells;
    std::string cell;
    for (const char ch : progression + "|") {
        if (ch != '|') {
            cell += ch;
            continue;
        }
        while (!cell.empty() && std::isspace(static_cast<unsigned char>(cell.back()))) cell.pop_back();
        size_t lead = 0;
        while (lead < cell.size() && std::isspace(static_cast<unsigned char>(cell[lead]))) ++lead;
        if (lead < cell.size()) cells.push_back(cell.substr(lead));
        cell.clear();
    }
    if (cells.empty()) {
        error = "No chords in the text: write them bar by bar, like C G | Am | F or I | V | vi | IV";
        return -1;
    }
    for (int i = 0; i < bars; ++i) written += (i ? " | " : "") + cells[static_cast<size_t>(i) % cells.size()];
    EditScope editScope(*this, "Section chords");
    double end = from;
    if (!writeChords(info.id, written, from, end, error)) {
        written.clear();
        return -1;
    }
    int clips = 0, notes = 0;
    std::string ignored;  // a section with no pitched part still gets its chords
    if (fitParts) fitPartsToChords(info.id, from, std::min(to, end), clips, notes, ignored);
    return notes;
}

std::string Session::addBridge(const std::string& beforeMarkerId, int bars, std::vector<ChordPartClip>& parts, std::string& chords,
                               std::string& error, const std::string& style) {
    parts.clear();
    chords.clear();
    if (!style.empty()) {
        const auto styles = songStyles();
        std::string lower;
        for (char ch : style) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (std::find(styles.begin(), styles.end(), lower) == styles.end()) {
            std::string names;
            for (const auto& s : styles) names += (names.empty() ? "" : ", ") + s;
            error = "No style '" + style + "': the styles are " + names;
            return {};
        }
    }
    if (bars != 4 && bars != 8 && bars != 16) {
        error = "A bridge is 4, 8 or 16 bars";
        return {};
    }
    const MarkerInfo* target = nullptr;
    auto sorted = markers_;
    std::stable_sort(sorted.begin(), sorted.end(), [](const MarkerInfo& x, const MarkerInfo& y) { return x.seconds < y.seconds; });
    for (const auto& m : sorted) {
        if (!beforeMarkerId.empty()) {
            if (m.id == beforeMarkerId) target = &m;
            continue;
        }
        std::string lower;
        for (char ch : m.name) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        for (const char* word : {"chorus", "refrain", "hook"})
            if (lower.rfind(word, 0) == 0) target = &m;  // the last one wins
    }
    if (!target) {
        error = beforeMarkerId.empty() ? "No section is called Chorus: name one, or say which section the bridge leads into"
                                       : "No marker '" + beforeMarkerId + "'";
        return {};
    }
    const auto clocks = state().clocks;
    if (clocks.empty()) {
        error = "The project has no clock";
        return {};
    }
    const ClockInfo& info = clocks.front();
    double at = quarterAt(info.id, target->seconds);
    // A marker on a bar line: seconds and back leaves a hair of error, which would show in the clips' starts.
    if (info.map) {
        const double line = info.map->nextBarAtOrAfter(at - 1e-6);
        if (std::abs(line - at) < 1e-6) at = line;
    }
    const auto key = info.keyAt(at);
    const ScaleDef* scale = findScale(key.second);
    if (key.second.empty() || !scale) {
        error = "The bridge's chords are written in the song's key: set one first";
        return {};
    }
    // Somewhere else for eight bars, ending on the chord that leads home.
    const bool minor = (scale->mask & (1u << 3)) != 0 && (scale->mask & (1u << 4)) == 0;
    const std::vector<std::string> steps = minor ? std::vector<std::string>{"VI", "VII", "iv", "V"} : std::vector<std::string>{"vi", "IV", "ii", "V"};
    for (const auto& step : steps) {
        int root = 0;
        std::string type;
        if (!parseChordNumeral(step, key.first, scale->mask, root, type)) {
            error = std::string("The key's scale (") + scale->name + ") has no chord on " + step + " for a bridge";
            return {};
        }
    }
    for (const auto& step : steps)
        for (int b = 0; b < bars / 4; ++b) chords += (chords.empty() ? "" : " | ") + step;
    const std::string before = target->id;
    // The bridge is played the way the rest of the song is, unless a style is asked for.
    const std::string how = style.empty() ? songStyleInUse(info.id) : style;
    EditScope editScope(*this, "Add a bridge");
    const std::string marker = insertSection(before, bars, "Bridge", error);
    if (marker.empty()) return {};
    double end = at;
    if (!writeChords(info.id, chords, at, end, error)) return marker;
    std::string ignored;  // a song with no free track there still gets the section and its chords
    parts = partsFromChords(info.id, at, end, ignored, {}, how);
    return marker;
}

std::vector<std::string> Session::addPreChoruses(int bars, std::vector<ChordPartClip>& parts, std::string& chords, std::string& error,
                                                 const std::string& style) {
    parts.clear();
    chords.clear();
    if (!style.empty()) {
        const auto styles = songStyles();
        std::string lower;
        for (char ch : style) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (std::find(styles.begin(), styles.end(), lower) == styles.end()) {
            std::string names;
            for (const auto& s : styles) names += (names.empty() ? "" : ", ") + s;
            error = "No style '" + style + "': the styles are " + names;
            return {};
        }
    }
    if (bars != 2 && bars != 4) {
        error = "A pre-chorus is 2 or 4 bars";
        return {};
    }
    const auto clocks = state().clocks;
    if (clocks.empty()) {
        error = "The project has no clock";
        return {};
    }
    const ClockInfo& info = clocks.front();
    auto sorted = markers_;
    std::stable_sort(sorted.begin(), sorted.end(), [](const MarkerInfo& x, const MarkerInfo& y) { return x.seconds < y.seconds; });
    const auto startsWith = [](const std::string& name, std::initializer_list<const char*> words) {
        std::string lower;
        for (char ch : name) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        for (const char* word : words)
            if (lower.rfind(word, 0) == 0) return true;
        return false;
    };
    // The choruses that something other than a chorus or a pre-chorus leads into.
    struct Place {
        std::string marker;
        double at;
        std::string chords;
    };
    std::vector<Place> places;
    int choruses = 0;
    for (size_t i = 0; i < sorted.size(); ++i) {
        if (!startsWith(sorted[i].name, {"chorus", "refrain", "hook"})) continue;
        ++choruses;
        if (sorted[i].seconds < 1e-3) continue;
        if (i > 0 && startsWith(sorted[i - 1].name, {"chorus", "refrain", "hook", "pre"})) continue;
        double at = quarterAt(info.id, sorted[i].seconds);
        if (info.map) {
            const double line = info.map->nextBarAtOrAfter(at - 1e-6);
            if (std::abs(line - at) < 1e-6) at = line;
        }
        const auto key = info.keyAt(at);
        const ScaleDef* scale = findScale(key.second);
        if (key.second.empty() || !scale) {
            error = "A pre-chorus's chords are written in the song's key: set one first";
            return {};
        }
        // Up the key to the chord that leads into the chorus.
        const bool minor = (scale->mask & (1u << 3)) != 0 && (scale->mask & (1u << 4)) == 0;
        const std::vector<std::string> steps = bars == 2 ? (minor ? std::vector<std::string>{"VI", "V"} : std::vector<std::string>{"IV", "V"})
                                                         : (minor ? std::vector<std::string>{"iv", "VI", "VII", "V"} : std::vector<std::string>{"ii", "IV", "V", "V"});
        std::string text;
        for (const auto& step : steps) {
            int root = 0;
            std::string type;
            if (!parseChordNumeral(step, key.first, scale->mask, root, type)) {
                error = std::string("The key's scale (") + scale->name + ") has no chord on " + step + " for a pre-chorus";
                return {};
            }
            text += (text.empty() ? "" : " | ") + step;
        }
        places.push_back({sorted[i].id, at, text});
    }
    if (places.empty()) {
        error = choruses == 0 ? "No section is called Chorus: name the sections first" : "Every chorus already has a pre-chorus, or nothing before it";
        return {};
    }
    chords = places.front().chords;
    const std::string how = style.empty() ? songStyleInUse(info.id) : style;
    EditScope editScope(*this, places.size() == 1 ? "Add a pre-chorus" : "Add pre-choruses");
    std::vector<std::string> made;
    std::vector<std::vector<ChordPartClip>> written;
    // From the last chorus back, so the bars opened for one do not move the places of the others.
    for (size_t i = places.size(); i-- > 0;) {
        const std::string marker = insertSection(places[i].marker, bars, "Pre-chorus", error);
        if (marker.empty()) break;
        made.insert(made.begin(), marker);
        double end = places[i].at;
        std::string ignored;  // a song with no free track there still gets the section and its chords
        written.emplace(written.begin());
        if (writeChords(info.id, places[i].chords, places[i].at, end, ignored)) written.front() = partsFromChords(info.id, places[i].at, end, ignored, {}, how);
    }
    for (const auto& group : written) parts.insert(parts.end(), group.begin(), group.end());
    return made;
}

std::string Session::addSolo(const std::string& beforeMarkerId, std::vector<ChordPartClip>& parts, std::string& chords, std::string& error,
                             const std::string& style) {
    parts.clear();
    chords.clear();
    if (!style.empty()) {
        const auto styles = songStyles();
        std::string lower;
        for (char ch : style) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        if (std::find(styles.begin(), styles.end(), lower) == styles.end()) {
            std::string names;
            for (const auto& s : styles) names += (names.empty() ? "" : ", ") + s;
            error = "No style '" + style + "': the styles are " + names;
            return {};
        }
    }
    auto sorted = markers_;
    std::stable_sort(sorted.begin(), sorted.end(), [](const MarkerInfo& x, const MarkerInfo& y) { return x.seconds < y.seconds; });
    const auto startsWith = [](const std::string& name, std::initializer_list<const char*> words) {
        std::string lower;
        for (char ch : name) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        for (const char* word : words)
            if (lower.rfind(word, 0) == 0) return true;
        return false;
    };
    const MarkerInfo* target = nullptr;
    const MarkerInfo* verse = nullptr;
    for (const auto& m : sorted) {
        if (!verse && startsWith(m.name, {"verse"})) verse = &m;
        if (!beforeMarkerId.empty()) {
            if (m.id == beforeMarkerId) target = &m;
        } else if (startsWith(m.name, {"chorus", "refrain", "hook"})) {
            target = &m;  // the last one wins
        }
    }
    if (!target) {
        error = beforeMarkerId.empty() ? "No section is called Chorus: name one, or say which section the solo leads into" : "No marker '" + beforeMarkerId + "'";
        return {};
    }
    double verseFrom = 0.0, verseTo = 0.0;
    if (!verse || !sectionRange(verse->id, verseFrom, verseTo) || verseTo - verseFrom < 1e-6) {
        error = "No section is called Verse: a solo is played over the first verse's chords";
        return {};
    }
    const auto clocks = state().clocks;
    if (clocks.empty() || !clocks.front().map) {
        error = "The project has no clock";
        return {};
    }
    const ClockInfo& info = clocks.front();
    const auto onLine = [&](double seconds) {
        const double q = quarterAt(info.id, seconds);
        const double line = info.map->nextBarAtOrAfter(q - 1e-6);
        return std::abs(line - q) < 1e-6 ? line : q;
    };
    const double at = onLine(target->seconds);
    const double qa = onLine(verseFrom), qb = onLine(verseTo);
    // The verse's chords bar for bar, by name: the one sounding on the bar line, then those that start inside the bar.
    int bars = 0;
    for (double b0 = info.map->nextBarAtOrAfter(qa - 1e-6); b0 < qb - 1e-6 && bars < 64;) {
        const double b1 = info.map->nextBarAtOrAfter(b0 + 1e-6);
        std::string bar;
        const ChordPoint* sounding = nullptr;
        for (const auto& c : info.chords)
            if (c.quarter <= b0 + 1e-6) sounding = &c;
        if (sounding) bar = chordName(sounding->root, sounding->type, sounding->bass, info.flatsAt(b0));
        for (const auto& c : info.chords)
            if (c.quarter > b0 + 1e-6 && c.quarter < b1 - 1e-6) bar += (bar.empty() ? "" : " ") + chordName(c.root, c.type, c.bass, info.flatsAt(b0));
        if (bar.empty()) {
            error = "The first verse has no chords to play a solo over: write some on the chord lane first";
            return {};
        }
        chords += (chords.empty() ? "" : " | ") + bar;
        ++bars;
        b0 = b1;
    }
    if (bars < 1) {
        error = "The first verse is shorter than a bar";
        return {};
    }
    const std::string before = target->id;
    const std::string how = style.empty() ? songStyleInUse(info.id) : style;
    EditScope editScope(*this, "Add a solo");
    const std::string marker = insertSection(before, bars, "Solo", error);
    if (marker.empty()) return {};
    double end = at;
    if (!writeChords(info.id, chords, at, end, error)) return marker;
    std::string ignored;  // a song with no free track there still gets the section and its chords
    parts = partsFromChords(info.id, at, end, ignored, {}, how);
    // The verse's tune again would be no solo: the same track plays another one.
    for (auto& part : parts) {
        if (part.part != "melody") continue;
        removeClip(part.track, part.clip);
        part.clip = clipFromChords(part.track, ChordPart::Melody, at, end, ignored, 8 + 5);
        if (!part.clip.empty()) renameClip(part.track, part.clip, "Solo");
    }
    parts.erase(std::remove_if(parts.begin(), parts.end(), [](const ChordPartClip& p) { return p.clip.empty(); }), parts.end());
    return marker;
}

std::string Session::soloInSection(const std::string& markerId, const std::string& trackId, std::string& track, std::string& error, int variation,
                                   std::vector<std::string>* rested) {
    track.clear();
    if (rested) rested->clear();
    double from = 0.0, to = 0.0;
    if (!sectionRange(markerId, from, to)) {
        error = "No section starts at marker '" + markerId + "'";
        return {};
    }
    const auto tracks = state().tracks;
    std::string pick = trackId;
    if (pick.empty()) {
        // The track whose name says it carries the tune, else the one that sits highest in the section.
        double highest = -1.0;
        std::string byPitch;
        for (const auto& t : tracks) {
            if (!t.holdsType("midi") || !transposesWithSong(t.id)) continue;
            std::string name;
            for (unsigned char ch : t.name) name += static_cast<char>(std::tolower(ch));
            for (const char* word : {"lead", "melody", "solo", "flute", "vocal", "voice"})
                if (pick.empty() && name.find(word) != std::string::npos) pick = t.id;
            double sum = 0.0;
            int count = 0;
            for (const auto& c : t.clips) {
                if (c.type != Clip::Type::Midi || c.muted) continue;
                for (const auto& n : c.notes) {
                    const double at = secondsAt(t.clock, c.start - c.offset + n.start);
                    if (at >= from - 1e-6 && at < to - 1e-6) sum += n.pitch, ++count;
                }
            }
            if (count > 0 && sum / count > highest) highest = sum / count, byPitch = t.id;
        }
        if (pick.empty()) pick = byPitch;
        if (pick.empty()) {
            error = "No track plays notes in this section: add a MIDI track for the solo";
            return {};
        }
    }
    const TrackInfo* info = nullptr;
    for (const auto& t : tracks)
        if (t.id == pick) info = &t;
    if (!info) {
        error = "no track '" + pick + "'";
        return {};
    }
    if (!info->holdsType("midi") || !transposesWithSong(pick)) {
        error = "A solo needs a track that plays notes: '" + info->name + "' holds no MIDI or is a drum track";
        return {};
    }
    const std::vector<ClipRef> here = clipsBetween({pick}, from, to);
    for (const auto& r : here)
        for (const auto& c : info->clips)
            if (c.id == r.clip && c.type != Clip::Type::Midi) {
                error = "'" + info->name + "' has a clip in this section that is not MIDI";
                return {};
            }
    const auto grid = [&](double seconds) { return std::round(quarterAt(info->clock, seconds) * 4096.0) / 4096.0; };
    const double qa = grid(from), qb = grid(to);
    bool sounding = false;
    for (const auto& c : state().clocks)
        if (c.id == info->clock)
            for (const auto& chord : c.chords)
                if (chord.quarter < qb - 1e-6) sounding = true;
    if (!sounding) {
        error = "No chord sounds in this section: write some on the chord lane first";
        return {};
    }
    // Where the track usually plays, to keep a bass's solo out of the flute's octave.
    double home = 0.0;
    {
        double sum = 0.0;
        int count = 0;
        for (const auto& c : info->clips)
            if (c.type == Clip::Type::Midi)
                for (const auto& n : c.notes) sum += n.pitch, ++count;
        if (count > 0) home = sum / count;
    }
    EditScope editScope(*this, "A solo in this section");
    if (!here.empty()) splitClipsAt(here, {from, to});
    std::vector<std::string> inside;
    if (const TrackModel* m = findModel(pick))
        for (const auto& c : m->clips)
            if (secondsAt(m->clock, c.start) >= from - 1e-4 && secondsAt(m->clock, clipEndQuarter(*m, c)) <= to + 1e-4) inside.push_back(c.id);
    for (const auto& id : inside) removeClip(pick, id);
    // The tunes from 8 on are the solos: the same turns as the melody sketch's eight, in eighth notes.
    const std::string clip = clipFromChords(pick, ChordPart::Melody, qa, qb, error, 8 + std::clamp(variation, 0, 7));
    if (clip.empty()) return {};
    renameClip(pick, clip, "Solo");
    // One tune at a time: a track that was carrying one here rests while this one plays.
    for (const auto& t : tracks) {
        if (t.id == pick || t.clock != info->clock) continue;
        bool tune = false;
        for (const auto& c : t.clips)
            if (c.type == Clip::Type::Midi && !c.muted && (c.name == "Melody" || c.name == "Solo") &&
                secondsAt(t.clock, c.start) < to - 1e-4 && secondsAt(t.clock, c.start + c.length) > from + 1e-4)
                tune = true;
        std::string ignored;
        if (tune && muteSectionTrack(markerId, t.id, true, ignored) > 0 && rested) rested->push_back(t.id);
    }
    // The tune is written where a lead sings. A part that lives much lower takes it down by octaves, to within
    // an octave and a half above its usual notes.
    if (home > 0.0)
        if (const TrackModel* m = findModel(pick))
            for (const auto& c : m->clips) {
                if (c.id != clip || c.notes.empty()) continue;
                std::vector<ClipNote> notes = c.notes;
                double sum = 0.0;
                for (const auto& n : notes) sum += n.pitch;
                double mean = sum / static_cast<double>(notes.size());
                int down = 0;
                while (mean - 12.0 * down - home > 18.0) ++down;
                if (down > 0) {
                    for (auto& n : notes) n.pitch = std::max(0, n.pitch - 12 * down);
                    setClipNotes(pick, clip, notes);
                }
                break;
            }
    track = pick;
    return clip;
}

namespace {
// Which parts a section's name sends out, by the word the name starts with.
struct SitOutRule {
    const char* word;
    bool noDrums, noBass, noLead;
};
constexpr SitOutRule kSitOutRules[] = {{"intro", true, true, false},  {"verse", false, false, true}, {"breakdown", true, false, true},
                                       {"bridge", true, false, true}, {"break", true, false, true},  {"build", false, true, false},
                                       {"pre", false, true, false},   {"outro", true, false, false}, {"ending", true, false, false}};
const SitOutRule* sitOutRule(const std::string& name) {
    std::string lower;
    for (char ch : name) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    for (const auto& r : kSitOutRules)
        if (lower.rfind(r.word, 0) == 0) return &r;
    return nullptr;
}
}  // namespace

std::string Session::addIntro(int bars, std::vector<std::string>& out, std::string& error) {
    out.clear();
    const auto clocks = state().clocks;
    if (bars < 1 || bars > 16) {
        error = "An intro is 1 to 16 bars";
        return {};
    }
    if (clocks.empty()) {
        error = "There is no clock to count the bars on";
        return {};
    }
    const auto& info = clocks.front();
    const Meter meter = info.map ? info.map->meterAt(0.0) : Meter{info.numerator, info.denominator};
    const double length = secondsAt(info.id, bars * meter.quartersPerBar());
    MarkerInfo first;
    for (const auto& m : markers_)
        if (m.seconds < 1e-3) first = m;
    if (const SitOutRule* rule = first.id.empty() ? nullptr : sitOutRule(first.name); rule && std::string(rule->word) == "intro") {
        error = "The song already starts with an intro";
        return {};
    }
    // The parts the opening bars hold: the drums and the lowest pitched part will rest.
    std::vector<std::string> playing, resting;
    std::string bass;
    double bassPitch = 48.0;
    for (const auto& t : tracks_) {
        const auto refs = clipsBetween({t.id}, 0.0, length);
        if (refs.empty()) continue;
        playing.push_back(t.id);
        if (t.kind == "trigger" || (t.kind == "midi" && !transposesWithSong(t.id))) {
            resting.push_back(t.id);
            continue;
        }
        if (t.kind != "midi") continue;
        double sum = 0.0;
        int count = 0;
        for (const auto& r : refs)
            for (const auto& c : t.clips)
                if (c.id == r.clip)
                    for (const auto& n : c.notes) sum += n.pitch, ++count;
        if (count > 0 && sum / count < bassPitch) bassPitch = sum / count, bass = t.id;
    }
    if (playing.empty()) {
        error = "Nothing plays in the song's first bars to make an intro of";
        return {};
    }
    if (!bass.empty()) resting.push_back(bass);
    EditScope editScope(*this, "Add an intro");
    if (!duplicateTime(0.0, length, error)) return {};
    // The section the song used to start with now starts after the intro.
    if (!first.id.empty()) {
        for (auto m : markers_)
            if (m.id == first.id) {
                if (m.end > m.seconds) m.end += length;
                m.seconds = length;
                updateMarker(m, error, true);
            }
    } else {
        addMarker(length, "Section");
    }
    const std::string intro = addMarker(0.0, "Intro", 0);
    // Never a silent intro: something has to be left playing.
    if (resting.size() < playing.size())
        for (const auto& track : resting) {
            std::string ignored;
            if (muteSectionTrack(intro, track, true, ignored) > 0) out.push_back(track);
        }
    error.clear();
    return intro;
}

std::vector<std::string> Session::sketchSong(const std::string& markerId, std::string& error, const std::string& form,
                                             const std::vector<std::string>& names) {
    double a = 0.0, b = 0.0;
    if (!sectionRange(markerId, a, b) || b - a < 1e-6) {
        error = "No section starts at marker '" + markerId + "': it is unknown or nothing comes after it";
        return {};
    }
    // The parts, told by what the tracks hold in the section: drums, the
    // lowest pitched part as the bass and the highest as the lead.
    std::vector<std::string> playing, drums;
    std::string bass, lead;
    double bassPitch = 48.0, leadPitch = -1.0;
    int pitched = 0;
    for (const auto& t : tracks_) {
        const auto refs = clipsBetween({t.id}, a, b);
        if (refs.empty()) continue;
        playing.push_back(t.id);
        if (t.kind == "trigger" || (t.kind == "midi" && !transposesWithSong(t.id))) {
            drums.push_back(t.id);
            continue;
        }
        if (t.kind != "midi") continue;
        double sum = 0.0;
        int count = 0;
        for (const auto& r : refs)
            for (const auto& c : t.clips)
                if (c.id == r.clip)
                    for (const auto& n : c.notes) sum += n.pitch, ++count;
        if (count == 0) continue;
        ++pitched;
        const double mean = sum / count;
        if (mean < bassPitch) bassPitch = mean, bass = t.id;
        if (mean > leadPitch) leadPitch = mean, lead = t.id;
    }
    if (playing.size() < 2) {
        error = "The section needs clips on two tracks or more to make a song of";
        return {};
    }
    // A lead only when something else pitched is left to carry the verse.
    if (lead == bass || pitched < (bass.empty() ? 2 : 3)) lead.clear();

    struct Part {
        std::string name;
        int colour;
        bool noDrums, noBass, noLead;
    };
    static const std::vector<Part> kSong = {{"Intro", 0, true, true, false},     {"Verse", 1, false, false, true}, {"Chorus", 2, false, false, false},
                                            {"Breakdown", 3, true, false, true}, {"Chorus", 2, false, false, false}, {"Outro", 0, true, false, false}};
    static const std::vector<Part> kLong = {{"Intro", 0, true, true, false},   {"Verse", 1, false, false, true},  {"Chorus", 2, false, false, false},
                                            {"Verse", 1, false, false, true},  {"Chorus", 2, false, false, false}, {"Bridge", 3, true, false, true},
                                            {"Chorus", 2, false, false, false}, {"Outro", 0, true, false, false}};
    static const std::vector<Part> kDance = {{"Intro", 0, false, true, true}, {"Build", 4, false, true, false}, {"Drop", 2, false, false, false},
                                             {"Break", 3, true, true, false}, {"Build", 4, false, true, false}, {"Drop", 2, false, false, false},
                                             {"Outro", 0, false, true, true}};
    if (form != "song" && form != "long" && form != "dance") {
        error = "The form is song, long or dance";
        return {};
    }
    // The caller's own layout: a section per name, thinned by what each name says.
    std::vector<Part> own;
    if (!names.empty()) {
        if (names.size() < 2 || names.size() > 24) {
            error = "A song takes 2 to 24 sections";
            return {};
        }
        std::vector<std::string> seen;
        for (const auto& name : names) {
            if (name.empty() || name.size() > 60) {
                error = "Every section needs a name of 60 letters or fewer";
                return {};
            }
            auto found = std::find(seen.begin(), seen.end(), name);
            if (found == seen.end()) found = seen.insert(seen.end(), name);
            const SitOutRule* rule = sitOutRule(name);
            own.push_back({name, static_cast<int>(found - seen.begin()) % 6, rule && rule->noDrums, rule && rule->noBass, rule && rule->noLead});
        }
    }
    const std::vector<Part>& parts = !own.empty() ? own : form == "long" ? kLong : form == "dance" ? kDance : kSong;
    const size_t count = parts.size();

    EditScope editScope(*this, "Sketch a song");
    // Whole copies first, each straight after the section; then the names and what sits out.
    std::vector<std::string> ids = {markerId};
    for (size_t i = 1; i < count; ++i) {
        const std::string made = duplicateSection(markerId, error);
        if (made.empty()) return {};
        ids.insert(ids.begin() + 1, made);
    }
    for (size_t i = 0; i < count; ++i) {
        MarkerInfo m;
        for (const auto& x : markers_)
            if (x.id == ids[i]) m = x;
        m.name = parts[i].name;
        m.colour = parts[i].colour;
        updateMarker(m, error);
        std::vector<std::string> out;
        if (parts[i].noDrums) out.insert(out.end(), drums.begin(), drums.end());
        if (parts[i].noBass && !bass.empty()) out.push_back(bass);
        if (parts[i].noLead && !lead.empty()) out.push_back(lead);
        // Never a silent section: something has to be left playing.
        if (out.size() >= playing.size()) continue;
        for (const auto& track : out) muteSectionTrack(ids[i], track, true, error);
    }
    // With a key and chords under the loop, three names bring more than a copy: a pre-chorus climbs to the
    // dominant, a bridge goes somewhere else, and in a solo the lead plays a tune of its own over the chords.
    const auto clocks = state().clocks;
    if (!clocks.empty() && !clocks.front().keyScale.empty()) {
        const ClockInfo& info = clocks.front();
        bool chorded = false;
        for (const auto& c : info.chords)
            if (secondsAt(info.id, c.quarter) < b - 1e-6) chorded = true;
        const ScaleDef* scale = findScale(info.keyScale);
        const bool minor = scale && (scale->mask & (1u << 3)) != 0 && (scale->mask & (1u << 4)) == 0;
        for (size_t i = 0; chorded && i < count; ++i) {
            std::string lower;
            for (unsigned char ch : parts[i].name) lower += static_cast<char>(std::tolower(ch));
            const bool pre = lower.rfind("pre", 0) == 0, bridge = lower.rfind("bridge", 0) == 0 || lower.rfind("middle", 0) == 0;
            std::string ignored, on;
            if (lower.rfind("solo", 0) == 0) {
                if (!lead.empty()) soloInSection(ids[i], lead, on, ignored);
                continue;
            }
            if (!pre && !bridge) continue;
            double from = 0.0, to = 0.0;
            if (!sectionRange(ids[i], from, to)) continue;
            const double q0 = quarterAt(info.id, from), q1 = quarterAt(info.id, to);
            const double bar = (info.map ? info.map->meterAt(q0 + 1e-6) : Meter{info.numerator, info.denominator}).quartersPerBar();
            const int bars = std::max(1, static_cast<int>(std::lround((q1 - q0) / bar)));
            const std::vector<std::string> steps = pre ? (minor ? std::vector<std::string>{"iv", "VI", "VII", "V"} : std::vector<std::string>{"ii", "IV", "V", "V"})
                                                       : (minor ? std::vector<std::string>{"VI", "VII", "iv", "V"} : std::vector<std::string>{"vi", "IV", "ii", "V"});
            std::string progression;
            for (int k = 0; k < bars; ++k) progression += (k ? " | " : "") + steps[bars == 1 ? 3 : static_cast<size_t>(std::min(3, k * 4 / bars))];
            setSectionChords(ids[i], progression, true, on, ignored);
        }
    }
    error.clear();
    return ids;
}

bool Session::sectionNameSitsOut(const std::string& name) { return sitOutRule(name) != nullptr; }

int Session::varySectionsByName(std::vector<SectionVariation>& out, std::string& error, bool apply) {
    out.clear();
    auto sorted = markers_;
    std::stable_sort(sorted.begin(), sorted.end(), [](const MarkerInfo& x, const MarkerInfo& y) { return x.seconds < y.seconds; });
    const auto startsWith = [](const std::string& name, std::initializer_list<const char*> words) {
        std::string lower;
        for (char ch : name) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        for (const char* word : words)
            if (lower.rfind(word, 0) == 0) return true;
        return false;
    };
    // What the pitched parts play in a section, each note by its track, its place from the section's
    // start and its pitch: two sections with the same list are note for note alike.
    const auto played = [&](double a, double b) {
        std::vector<std::tuple<std::string, long, int>> notes;
        for (const auto& t : tracks_) {
            if (t.kind != "midi" || !transposesWithSong(t.id)) continue;
            const double qa = quarterAt(t.clock, a), qb = quarterAt(t.clock, b);
            for (const auto& r : clipsBetween({t.id}, a, b))
                for (const auto& c : t.clips) {
                    if (c.id != r.clip || c.muted || c.type != Clip::Type::Midi) continue;
                    std::vector<ClipNote> heard;
                    std::vector<ClipControl> controls;
                    heardContent(c, heard, controls);
                    for (const auto& n : heard) {
                        const double at = c.start + n.start;
                        if (at >= qa - 1e-6 && at < qb - 1e-6) notes.emplace_back(t.id, std::lround((at - qa) * 96.0), n.pitch);
                    }
                }
        }
        std::sort(notes.begin(), notes.end());
        return notes;
    };
    std::vector<MarkerInfo> verses, choruses;
    for (const auto& m : sorted) {
        double a = 0.0, b = 0.0;
        if (!sectionRange(m.id, a, b) || b - a < 1e-6) continue;
        if (startsWith(m.name, {"verse"})) verses.push_back(m);
        if (startsWith(m.name, {"chorus", "refrain", "hook"})) choruses.push_back(m);
    }
    if (verses.empty() && choruses.empty()) {
        error = "No section is named for a verse or a chorus: name the markers Verse and Chorus";
        return -1;
    }
    // Look first, so a song already set apart takes no undo step.
    std::vector<SectionVariation> plan;
    std::string ignored;
    std::vector<std::tuple<std::string, long, int>> first;
    for (size_t i = 0; i < verses.size(); ++i) {
        const auto& m = verses[i];
        if (simplerSectionDrums(m.id, ignored, false) > 0) plan.push_back({m.id, m.name, "simpleDrums"});
        double a = 0.0, b = 0.0;
        sectionRange(m.id, a, b);
        const auto notes = played(a, b);
        if (i == 0) first = notes;
        else if (!notes.empty() && notes == first && turnSectionChords(m.id, ChordTurn::Up, {}, ignored, false) > 0)
            plan.push_back({m.id, m.name, "turnedChords"});
    }
    for (const auto& m : choruses)
        if (simplerSectionDrums(m.id, ignored, false, true) > 0) plan.push_back({m.id, m.name, "rideCymbal"});
    if (choruses.size() >= 2) {
        const auto& m = choruses.back();
        if (breakBeforeSection(m.id, true, 0, ignored, true, false) > 0) plan.push_back({m.id, m.name, "stop"});
        if (doubleSectionOctave(m.id, {}, ignored, false) > 0) plan.push_back({m.id, m.name, "doubled"});
    }
    if (plan.empty()) return 0;
    if (!apply) {
        out = plan;
        return static_cast<int>(plan.size());
    }
    EditScope editScope(*this, "Set sections apart");
    for (const auto& p : plan) {
        int n = 0;
        if (p.change == "simpleDrums") n = simplerSectionDrums(p.marker, ignored);
        else if (p.change == "rideCymbal") n = simplerSectionDrums(p.marker, ignored, true, true);
        else if (p.change == "turnedChords") n = turnSectionChords(p.marker, ChordTurn::Up, {}, ignored);
        else if (p.change == "stop") n = breakBeforeSection(p.marker, true, 0, ignored, true);
        else n = doubleSectionOctave(p.marker, {}, ignored);
        if (n > 0) out.push_back(p);
    }
    return static_cast<int>(out.size());
}

int Session::arrangeBySectionNames(std::vector<SectionSitOut>& out, std::string& error) {
    out.clear();
    // The parts over the whole song.
    std::vector<std::string> playing, drums;
    std::string bass, lead;
    double bassPitch = 48.0, leadPitch = -1.0;
    int pitched = 0;
    for (const auto& t : tracks_) {
        bool sounding = false;
        double sum = 0.0;
        int count = 0;
        for (const auto& c : t.clips) {
            if (c.muted) continue;
            sounding = true;
            for (const auto& n : c.notes) sum += n.pitch, ++count;
        }
        if (!sounding) continue;
        playing.push_back(t.id);
        if (t.kind == "trigger" || (t.kind == "midi" && !transposesWithSong(t.id))) {
            drums.push_back(t.id);
            continue;
        }
        if (t.kind != "midi" || count == 0) continue;
        ++pitched;
        const double mean = sum / count;
        if (mean < bassPitch) bassPitch = mean, bass = t.id;
        if (mean > leadPitch) leadPitch = mean, lead = t.id;
    }
    if (playing.size() < 2) {
        error = "The song needs clips on two tracks or more to arrange";
        return -1;
    }
    if (lead == bass || pitched < (bass.empty() ? 2 : 3)) lead.clear();
    struct Planned {
        MarkerInfo marker;
        std::vector<std::string> tracks;
    };
    std::vector<Planned> plan;
    bool anyNamed = false;
    auto sorted = markers_;
    std::stable_sort(sorted.begin(), sorted.end(), [](const MarkerInfo& x, const MarkerInfo& y) { return x.seconds < y.seconds; });
    for (const auto& m : sorted) {
        double a = 0.0, b = 0.0;
        if (m.name.empty() || !sectionRange(m.id, a, b) || b - a < 1e-6) continue;
        anyNamed = true;
        const SitOutRule* rule = sitOutRule(m.name);
        if (!rule) continue;
        // What still sounds in the section, and which of it the name sends out.
        std::vector<std::string> here, leaving;
        for (const auto& t : tracks_) {
            bool sounds = false;
            for (const auto& ref : clipsBetween({t.id}, a, b))
                for (const auto& c : t.clips) sounds = sounds || (c.id == ref.clip && !c.muted);
            if (!sounds) continue;
            here.push_back(t.id);
            const bool isDrums = std::find(drums.begin(), drums.end(), t.id) != drums.end();
            if ((rule->noDrums && isDrums) || (rule->noBass && t.id == bass) || (rule->noLead && t.id == lead)) leaving.push_back(t.id);
        }
        // Never a silent section: something has to be left playing.
        if (leaving.empty() || leaving.size() >= here.size()) continue;
        plan.push_back({m, leaving});
    }
    if (!anyNamed) {
        error = "The song has no named sections: add markers and name them Intro, Verse, Chorus";
        return -1;
    }
    if (plan.empty()) return 0;  // already arranged: no undo step
    EditScope editScope(*this, "Arrange by section name");
    int clips = 0;
    for (const auto& p : plan) {
        SectionSitOut row{p.marker.id, p.marker.name, {}};
        for (const auto& track : p.tracks) {
            std::string ignored;
            const int n = muteSectionTrack(p.marker.id, track, true, ignored);
            if (n > 0) clips += n, row.tracks.push_back(track);
        }
        if (!row.tracks.empty()) out.push_back(std::move(row));
    }
    return clips;
}

namespace {
// How loud a section plays beside the chorus, by the word its name starts with. 1 is the measure.
struct LevelRule {
    const char* word;
    double level;
};
constexpr LevelRule kLevelRules[] = {{"intro", 0.75},  {"verse", 0.82}, {"pre", 0.9},    {"build", 0.9},   {"chorus", 1.0}, {"refrain", 1.0},
                                     {"hook", 1.0},    {"drop", 1.0},   {"bridge", 0.78}, {"breakdown", 0.72}, {"break", 0.72},
                                     {"outro", 0.75},  {"ending", 0.75}};
const LevelRule* levelRule(const std::string& name) {
    std::string lower;
    for (char ch : name) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    for (const auto& r : kLevelRules)
        if (lower.rfind(r.word, 0) == 0) return &r;
    return nullptr;
}
}  // namespace

int Session::dynamicsBySectionNames(std::vector<SectionLevel>& out, std::string& error, bool apply) {
    out.clear();
    struct Planned {
        MarkerInfo marker;
        double from, to, level, mean;
        int notes;
    };
    std::vector<Planned> sections;
    auto sorted = markers_;
    std::stable_sort(sorted.begin(), sorted.end(), [](const MarkerInfo& x, const MarkerInfo& y) { return x.seconds < y.seconds; });
    bool anyRule = false;
    for (const auto& m : sorted) {
        double a = 0.0, b = 0.0;
        if (!sectionRange(m.id, a, b) || b - a < 1e-6) continue;
        const LevelRule* rule = levelRule(m.name);
        Planned p{m, a, b, rule ? rule->level : 1.0, 0.0, 0};
        anyRule = anyRule || (rule && rule->level < 1.0);
        // The section's own loudness: the mean velocity of the plain notes that start in it.
        double sum = 0.0;
        for (const auto& t : tracks_) {
            const double qa = quarterAt(t.clock, a), qb = quarterAt(t.clock, b);
            for (const auto& c : t.clips) {
                if (c.type != Clip::Type::Midi || c.muted || !c.pattern.empty() || c.start >= qb || c.start + c.length <= qa) continue;
                std::vector<ClipNote> notes;
                std::vector<ClipControl> controls;
                heardContent(c, notes, controls);
                for (const auto& n : notes) {
                    const double on = c.start + n.start;
                    if (on < qa - 1e-6 || on >= qb - 1e-6) continue;
                    sum += n.velocity;
                    ++p.notes;
                }
            }
        }
        if (p.notes > 0) p.mean = sum / p.notes;
        sections.push_back(p);
    }
    if (!anyRule) {
        error = "No section is called Intro, Verse, Bridge or Outro to go by";
        return -1;
    }
    // The measure: how hard the sections at full level play (the choruses, and any section without a rule).
    double sum = 0.0;
    int count = 0;
    for (const auto& p : sections)
        if (p.level >= 1.0 && p.notes > 0) sum += p.mean * p.notes, count += p.notes;
    if (count == 0) {
        error = "The song needs a Chorus with notes in it to measure the other sections against";
        return -1;
    }
    const double full = sum / count;
    struct Change {
        Planned section;
        double gain;
    };
    std::vector<Change> changes;
    for (const auto& p : sections) {
        if (p.level >= 1.0 || p.notes == 0 || !(p.mean > 1e-6)) continue;
        const double gain = std::clamp(full * p.level / p.mean, 0.25, 2.0);
        if (std::abs(gain - 1.0) < 0.04) continue;
        changes.push_back({p, gain});
    }
    if (!apply) {
        // A look without a change: every section with notes, how hard it plays and what it would be scaled by.
        for (const auto& p : sections) {
            if (p.notes == 0) continue;
            double gain = 1.0;
            for (const auto& c : changes)
                if (c.section.marker.id == p.marker.id) gain = c.gain;
            out.push_back({p.marker.id, p.marker.name, gain, p.mean});
        }
        return static_cast<int>(changes.size());
    }
    if (changes.empty()) return 0;  // already shaped: no undo step
    EditScope editScope(*this, "Dynamics by section name");
    int notes = 0;
    for (const auto& c : changes) {
        const int n = shapeSectionVelocities(c.section.from, c.section.to, c.gain, c.gain, "Dynamics by section name");
        if (n <= 0) continue;
        notes += n;
        out.push_back({c.section.marker.id, c.section.marker.name, c.gain, c.section.mean});
    }
    return notes;
}

std::string Session::insertSection(const std::string& beforeMarkerId, int bars, const std::string& name, std::string& error) {
    const MarkerInfo* before = nullptr;
    for (const auto& m : markers_)
        if (m.id == beforeMarkerId) before = &m;
    if (!before) {
        error = "No marker '" + beforeMarkerId + "'";
        return {};
    }
    if (bars < 1 || bars > 64) {
        error = "A new section is 1 to 64 bars long";
        return {};
    }
    const double at = before->seconds;
    // Bars of the first clock, counted from the marker.
    double length = 0.0;
    const auto clocks = state().clocks;
    if (!clocks.empty()) {
        const auto& info = clocks.front();
        const double q = quarterAt(info.id, at);
        double end = q + bars * Meter{info.numerator, info.denominator}.quartersPerBar();
        if (info.map) {
            const int b = info.map->barAt(info.map->nextBarAtOrAfter(q - 1e-6));
            end = q + (info.map->barQuarter(b + bars) - info.map->barQuarter(b));
        }
        length = secondsAt(info.id, end) - at;
    }
    if (!(length > 0.0)) {
        error = "There is no clock to count the bars on";
        return {};
    }
    EditScope editScope(*this, "Insert section");
    if (!insertTime(at, length, error)) return {};
    return addMarker(at, name.empty() ? "Section" : name);
}

int Session::turnaroundBeforeSection(const std::string& markerId, bool fitParts, ChordPoint& chord, std::string& error) {
    const MarkerInfo* marker = nullptr;
    for (const auto& m : markers_)
        if (m.id == markerId) marker = &m;
    if (!marker) {
        error = "No marker '" + markerId + "'";
        return -1;
    }
    const auto clocks = state().clocks;
    if (clocks.empty()) {
        error = "There is no clock";
        return -1;
    }
    const auto& info = clocks.front();
    const double q = quarterAt(info.id, marker->seconds);
    const Meter meter = info.map ? info.map->meterAt(std::max(0.0, q - 1e-6)) : Meter{info.numerator, info.denominator};
    const double from = q - meter.quartersPerBar();
    if (from < -1e-9) {
        error = "There is no bar before this marker for a turnaround";
        return -1;
    }
    // Where the section starts: the chord sounding at the marker, else the key's tonic.
    std::vector<ChordPoint> chords = info.chords;
    const ChordPoint* target = nullptr;
    for (const auto& c : chords)
        if (c.quarter <= q + 1e-6) target = &c;
    ChordPoint home{q, 0, "maj", -1};
    bool startsThere = false;
    if (target) {
        home = *target;
        startsThere = std::abs(target->quarter - q) < 1e-6;
        home.quarter = q;
    } else {
        int keyRoot = info.keyRoot;
        std::string scale = info.keyScale;
        for (const auto& k : info.keyChanges)
            if (k.quarter <= q + 1e-9) keyRoot = k.root, scale = k.scale;
        const ScaleDef* key = scale.empty() ? nullptr : findScale(scale);
        if (!key) {
            error = "The clock has no chords and no key to turn around to";
            return -1;
        }
        home.root = keyRoot;
        home.type = ((key->mask >> 3) & 1) && !((key->mask >> 4) & 1) ? "min" : "maj";
    }
    chord = ChordPoint{std::max(0.0, from), (home.root + 7) % 12, "7", -1};
    // A dominant of any colour (G13, G7b9) already there is left as it is.
    const ChordPoint* held = nullptr;
    bool others = false;
    for (const auto& c : chords) {
        if (c.quarter <= chord.quarter + 1e-6) held = &c;
        else if (c.quarter < q - 1e-6) others = true;
    }
    if (const ChordDef* def = held && !others ? findChord(held->type) : nullptr;
        def && held->root == chord.root && (def->mask & (1u << 4)) && (def->mask & (1u << 10))) {
        error = "The bar before this marker already holds " + chordName(held->root, held->type, -1, info.flatsAt(held->quarter));
        return -1;
    }
    std::vector<ChordPoint> next;
    for (const auto& c : chords)
        if (c.quarter < chord.quarter - 1e-6 || c.quarter >= q - 1e-6) next.push_back(c);
    next.push_back(chord);
    if (!startsThere) next.push_back(home);
    std::sort(next.begin(), next.end(), [](const ChordPoint& a, const ChordPoint& b) { return a.quarter < b.quarter; });
    if (next == chords) {
        error = "The bar before this marker already holds " + chordName(chord.root, chord.type, -1, info.flatsAt(chord.quarter));
        return -1;
    }
    EditScope editScope(*this, "Turnaround");
    if (!setChords(info.id, next, error)) return -1;
    int clips = 0, notes = 0;
    std::string ignored;
    if (fitParts) fitPartsToChords(info.id, chord.quarter, q, clips, notes, ignored);
    return notes;
}

int Session::pickupIntoSection(const std::string& markerId, const std::string& trackId, std::string& clip, std::string& error) {
    const MarkerInfo* marker = nullptr;
    for (const auto& m : markers_)
        if (m.id == markerId) marker = &m;
    if (!marker) {
        error = "No marker '" + markerId + "'";
        return -1;
    }
    const TrackModel* track = nullptr;
    for (const auto& t : tracks_)
        if (t.id == trackId) track = &t;
    if (!track) {
        error = "No track '" + trackId + "'";
        return -1;
    }
    if (track->kind != "midi" || !transposesWithSong(trackId)) {
        error = "A pickup needs a MIDI track that plays pitches";
        return -1;
    }
    ClockInfo info;
    bool found = false;
    for (const auto& c : state().clocks)
        if (c.id == track->clock) info = c, found = true;
    if (!found) {
        error = "The track has no clock";
        return -1;
    }
    const double at = marker->seconds;
    const double q = quarterAt(info.id, at);
    const double span = 1.5;
    if (q - span < -1e-9) {
        error = "There is no room for a pickup before this marker";
        return -1;
    }
    // The note the section starts on: the first the track plays in its first bar, the top one of a chord.
    const Meter meter = info.map ? info.map->meterAt(q + 1e-6) : Meter{info.numerator, info.denominator};
    const double barEnd = q + meter.quartersPerBar();
    // A chord's notes may be rolled a little: those within a 32nd of the first count as starting with it.
    std::vector<std::pair<double, ClipNote>> first;
    for (const auto& c : track->clips) {
        if (c.type != Clip::Type::Midi || c.muted || c.start >= barEnd || c.start + c.length <= q) continue;
        std::vector<ClipNote> notes;
        std::vector<ClipControl> controls;
        heardContent(c, notes, controls);
        for (const auto& n : notes) {
            const double on = c.start + n.start;
            if (on >= q - 1e-6 && on < barEnd - 1e-6) first.emplace_back(on, n);
        }
    }
    const bool any = !first.empty();
    ClipNote target;
    if (any) {
        double earliest = first.front().first;
        for (const auto& [on, n] : first) earliest = std::min(earliest, on);
        target.pitch = -1;
        for (const auto& [on, n] : first)
            if (on <= earliest + 0.125 && n.pitch > target.pitch) target = n;
    }
    if (!any) {
        error = "The track plays nothing in the first bar of this section";
        return -1;
    }
    // The scale to walk up: the key there, else the scale of the chord sounding at the marker.
    int root = info.keyRoot;
    std::string scale = info.keyScale;
    for (const auto& k : info.keyChanges)
        if (k.quarter <= q + 1e-9) root = k.root, scale = k.scale;
    unsigned mask = 0;
    if (const ScaleDef* key = scale.empty() ? nullptr : findScale(scale)) mask = key->mask;
    if (!mask) {
        const ChordPoint* sounding = nullptr;
        for (const auto& c : info.chords)
            if (c.quarter <= q + 1e-6) sounding = &c;
        const ChordDef* def = sounding ? findChord(sounding->type) : nullptr;
        if (!def) {
            error = "The clock has no key and no chords to take the pickup's notes from";
            return -1;
        }
        root = sounding->root;
        const bool minor = (def->mask & (1u << 3)) && !(def->mask & (1u << 4));
        if (const ScaleDef* made = findScale(minor ? "minor" : "major")) mask = made->mask;
        if (!mask) mask = minor ? 0x5AD : 0xAB5;
    }
    auto inScale = [&](int pitch) { return (mask >> (((pitch - root) % 12 + 12) % 12)) & 1u; };
    std::vector<int> pitches;
    for (int pitch = target.pitch - 1; pitch >= 0 && pitches.size() < 3; --pitch)
        if (inScale(pitch)) pitches.push_back(pitch);
    if (pitches.size() < 3) {
        error = "The section's first note is too low for a pickup";
        return -1;
    }
    std::reverse(pitches.begin(), pitches.end());
    std::vector<ClipNote> notes;
    for (size_t i = 0; i < pitches.size(); ++i) {
        ClipNote n;
        n.start = 0.5 * static_cast<double>(i);
        n.length = 0.5;
        n.pitch = pitches[i];
        n.velocity = std::clamp(target.velocity * (0.7f + 0.1f * static_cast<float>(i)), 0.05f, 1.0f);
        notes.push_back(n);
    }
    EditScope editScope(*this, "Pickup");
    clearTime({trackId}, secondsAt(info.id, q - span), at);
    clip = addMidiClip(trackId, q - span, span, notes);
    if (clip.empty()) {
        error = "The pickup could not be written";
        return -1;
    }
    renameClip(trackId, clip, "Pickup");
    return static_cast<int>(notes.size());
}

int Session::breakBeforeSection(const std::string& markerId, bool wholeBar, int who, std::string& error, bool afterOne, bool apply) {
    const MarkerInfo* marker = nullptr;
    for (const auto& m : markers_)
        if (m.id == markerId) marker = &m;
    if (!marker) {
        error = "No marker '" + markerId + "'";
        return -1;
    }
    const double at = marker->seconds;
    const auto clocks = state().clocks;
    double from = -1.0;
    if (!clocks.empty()) {
        const auto& info = clocks.front();
        const double q = quarterAt(info.id, at);
        const Meter meter = info.map ? info.map->meterAt(std::max(0.0, q - 1e-6)) : Meter{info.numerator, info.denominator};
        const double beat = 4.0 / std::max(1, meter.denominator);
        const double span = wholeBar || afterOne ? meter.quartersPerBar() : beat;
        // A stop keeps the bar's first beat: everyone lands on it and then leaves the rest empty.
        const double kept = afterOne && span > beat + 1e-9 ? beat : 0.0;
        if (q - span > -1e-9) from = secondsAt(info.id, std::max(0.0, q - span) + kept);
    }
    if (from < 0.0 || !(at > from + 1e-6)) {
        error = "There is no room for a break before this marker";
        return -1;
    }
    std::vector<std::string> ids;
    for (const auto& t : tracks_) {
        const bool drums = t.kind == "trigger" || (t.kind == "midi" && !transposesWithSong(t.id));
        if (who == 0 || (who == 1) == drums) ids.push_back(t.id);
    }
    if (ids.empty() || clipsBetween(ids, from, at).empty()) return 0;  // nothing there: no undo step
    if (!apply) return 1;
    EditScope editScope(*this, afterOne ? "Stop before a section" : "Break before a section");
    const int removed = clearTime(ids, from, at);
    if (removed < 0) error = "The break could not be made";
    return removed;
}

int Session::fillBeforeSections(const std::string& markerId, const std::string& trackId, int fill, std::vector<ClipRef>& out, std::string& error) {
    out.clear();
    std::vector<const char*> fills;
    for (const auto& beat : kStarterBeats)
        if (beat.fill) fills.push_back(beat.pattern);
    if (fill < -1 || fill >= static_cast<int>(fills.size())) {
        error = "There is no such fill";
        return -1;
    }
    std::vector<double> places;
    bool found = markerId.empty();
    for (const auto& m : markers_)
        if (markerId.empty() ? m.seconds > 1e-3 : m.id == markerId) {
            places.push_back(m.seconds);
            found = true;
        }
    if (!found) {
        error = "No marker '" + markerId + "'";
        return -1;
    }
    std::sort(places.begin(), places.end());
    const auto isDrums = [this](const TrackModel& t) { return t.kind == "trigger" || (t.kind == "midi" && !transposesWithSong(t.id)); };
    const TrackModel* track = nullptr;
    for (const auto& t : tracks_)
        if (!track && (trackId.empty() ? isDrums(t) : t.id == trackId)) track = &t;
    if (!track) {
        error = trackId.empty() ? "There is no drum track to play a fill" : "No track '" + trackId + "'";
        return -1;
    }
    if (!isDrums(*track)) {
        error = "A fill goes on a drum track: a trigger track or one with the Drum Machine";
        return -1;
    }
    const std::string drums = track->id, clock = track->clock;
    std::shared_ptr<const TimeMap> map;
    for (const auto& info : state().clocks)
        if (info.id == clock) map = info.map;
    // The bar that ends at each place, on the drum track's clock.
    struct Bar {
        double seconds, start, end, length;
    };
    std::vector<Bar> bars;
    int left = 0;
    for (const double seconds : places) {
        if (!map) break;
        double end = quarterAt(clock, seconds);
        // A marker on a bar line: seconds and back leaves a hair of error, which would show in the clip's length.
        const double line = map->nextBarAtOrAfter(end - 1e-6);
        if (std::abs(line - end) < 1e-6) end = line;
        const double start = std::max(0.0, map->barStartAtOrBefore(end - 1e-3));
        if (!(end > start + 1e-6)) continue;
        // Asked for every section, a break or a stop is left alone: the drums were playing and were
        // cut off before the marker, so the silence there is meant.
        if (markerId.empty()) {
            const double length = map->nextBarAtOrAfter(start + 1e-6) - start;
            bool atTheEnd = false, cutOff = false;
            for (const auto& c : track->clips) {
                const double clipEnd = clipEndQuarter(*track, c);
                if (c.start < end - 1e-6 && clipEnd > end - std::min(1.0, length) + 1e-6) atTheEnd = true;
                if (clipEnd > end - 2.0 * length + 1e-6 && clipEnd < end - 1e-6) cutOff = true;
            }
            if (!atTheEnd && cutOff) {
                ++left;
                continue;
            }
        }
        bars.push_back({seconds, start, end, map->nextBarAtOrAfter(start + 1e-6) - start});
    }
    if (bars.empty() && left > 0) return 0;  // only breaks: nothing to write and no undo step
    if (bars.empty()) {
        error = markerId.empty() ? "No marker has a bar before it for a fill" : "There is no room for a fill before this marker";
        return -1;
    }
    EditScope editScope(*this, bars.size() == 1 ? "Add a fill" : "Add fills");
    size_t turn = 0;
    for (const auto& bar : bars) {
        clearTime({drums}, secondsAt(clock, bar.start), bar.seconds);
        const std::string clip = addMidiClip(drums, bar.start, bar.end - bar.start);
        if (clip.empty()) continue;
        std::string ignored;
        // A bar in three, in 6/8 or in 12/8 gets the fill written for it.
        const Meter meter = map->meterAt(bar.start);
        const int which = fill >= 0 ? fill : static_cast<int>(turn % fills.size());
        setClipPattern(drums, clip, fillForMeter(which, meter.numerator, meter.denominator), bar.length, ignored);
        out.push_back({drums, clip});
        ++turn;
    }
    return static_cast<int>(out.size());
}

int Session::crashOnSections(const std::string& markerId, const std::string& trackId, std::vector<ClipRef>& out, std::string& error) {
    out.clear();
    std::vector<double> places;
    for (const auto& m : markers_)
        if (markerId.empty() || m.id == markerId) places.push_back(m.seconds);
    if (places.empty()) {
        error = markerId.empty() ? "There are no markers to go by" : "No marker '" + markerId + "'";
        return -1;
    }
    std::sort(places.begin(), places.end());
    const auto isDrums = [this](const TrackModel& t) { return t.kind == "trigger" || (t.kind == "midi" && !transposesWithSong(t.id)); };
    const TrackModel* track = nullptr;
    for (const auto& t : tracks_)
        if (!track && (trackId.empty() ? isDrums(t) : t.id == trackId)) track = &t;
    if (!track) {
        error = trackId.empty() ? "There is no drum track to play a crash" : "No track '" + trackId + "'";
        return -1;
    }
    if (!isDrums(*track)) {
        error = "A crash goes on a drum track: a trigger track or one with the Drum Machine";
        return -1;
    }
    const std::string drums = track->id, clock = track->clock;
    std::shared_ptr<const TimeMap> map;
    for (const auto& info : state().clocks)
        if (info.id == clock) map = info.map;
    // What the drums play in the first beat of each section stays, under the crash.
    struct Beat {
        double start;
        std::vector<ClipNote> notes;
    };
    std::vector<Beat> beats;
    const int kCrash = 49, kCrashTwo = 57;
    for (const double seconds : places) {
        double q = quarterAt(clock, seconds);
        if (map) {
            const double line = map->nextBarAtOrAfter(q - 1e-6);
            if (std::abs(line - q) < 1e-6) q = line;
        }
        Beat beat{q, {}};
        bool crashed = false;
        for (const auto& c : track->clips) {
            if (c.type != Clip::Type::Midi || c.muted || c.start >= q + 1.0 || c.start + c.length <= q) continue;
            std::vector<ClipNote> notes;
            std::vector<ClipControl> controls;
            heardContent(c, notes, controls);
            for (auto n : notes) {
                const double on = c.start + n.start;
                if (on < q - 1e-6 || on >= q + 1.0 - 1e-6) continue;
                if ((n.pitch == kCrash || n.pitch == kCrashTwo) && on < q + 0.05) crashed = true;
                n.start = std::max(0.0, on - q);
                n.length = std::min(n.length, 1.0 - n.start);
                beat.notes.push_back(n);
            }
        }
        // Every section at once: only where the drums come in on the first beat, and not twice.
        if (crashed || (markerId.empty() && beat.notes.empty())) continue;
        beats.push_back(std::move(beat));
    }
    if (beats.empty()) {
        if (!markerId.empty()) error = "This section already starts with a crash";
        return markerId.empty() ? 0 : -1;
    }
    EditScope editScope(*this, beats.size() == 1 ? "Add a crash" : "Add crashes");
    for (auto& beat : beats) {
        float loudest = 0.0f;
        for (const auto& n : beat.notes) loudest = std::max(loudest, n.velocity);
        ClipNote crash;
        crash.start = 0.0;
        crash.length = 1.0;
        crash.pitch = kCrash;
        crash.velocity = std::clamp(std::max(loudest, 0.8f), 0.05f, 1.0f);
        beat.notes.push_back(crash);
        clearTime({drums}, secondsAt(clock, beat.start), secondsAt(clock, beat.start + 1.0));
        const std::string clip = addMidiClip(drums, beat.start, 1.0, beat.notes);
        if (clip.empty()) continue;
        renameClip(drums, clip, "Crash");
        out.push_back({drums, clip});
    }
    return static_cast<int>(out.size());
}

int Session::buildIntoSection(const std::string& markerId, int bars, std::string& error) {
    const MarkerInfo* marker = nullptr;
    for (const auto& m : markers_)
        if (m.id == markerId) marker = &m;
    if (!marker) {
        error = "No marker '" + markerId + "'";
        return -1;
    }
    if (bars < 1 || bars > 4) {
        error = "A build takes 1 to 4 bars";
        return -1;
    }
    const double at = marker->seconds;
    const auto clocks = state().clocks;
    double from = -1.0;
    if (!clocks.empty()) {
        const auto& info = clocks.front();
        const double q = quarterAt(info.id, at);
        const Meter meter = info.map ? info.map->meterAt(std::max(0.0, q - 1e-6)) : Meter{info.numerator, info.denominator};
        const double span = meter.quartersPerBar() * bars;
        if (q - span > -1e-9) from = secondsAt(info.id, std::max(0.0, q - span));
    }
    if (from < 0.0 || !(at > from + 1e-6)) {
        error = "There is no room for a build before this marker";
        return -1;
    }
    return shapeSectionVelocities(from, at, 0.55, 1.10, "Build into a section");
}

int Session::sectionDynamics(const std::string& markerId, double factor, std::string& error) {
    double from = 0.0, to = 0.0;
    if (!sectionRange(markerId, from, to) || to - from < 1e-6) {
        error = "No section starts at marker '" + markerId + "': it is unknown or nothing comes after it";
        return -1;
    }
    if (!(factor >= 0.25 && factor <= 2.0) || std::abs(factor - 1.0) < 1e-6) {
        error = "The factor is 0.25 to 2, and not 1";
        return -1;
    }
    return shapeSectionVelocities(from, to, factor, factor, factor < 1.0 ? "Softer section" : "Louder section");
}

int Session::shapeSectionVelocities(double from, double at, double gainFrom, double gainTo, const char* label) {
    std::vector<std::string> ids;
    for (const auto& t : tracks_) ids.push_back(t.id);
    auto notesClip = [&](const ClipRef& r) -> const Clip* {
        const TrackModel* m = findModel(r.track);
        if (!m) return nullptr;
        for (const auto& c : m->clips)
            if (c.id == r.clip) return c.type == Clip::Type::Midi && c.pattern.empty() && !c.notes.empty() ? &c : nullptr;
        return nullptr;
    };
    std::vector<ClipRef> touched;
    for (const auto& r : clipsBetween(ids, from, at))
        if (notesClip(r)) touched.push_back(r);
    if (touched.empty()) return 0;  // nothing there: no undo step
    EditScope editScope(*this, label);
    splitClipsAt(touched, {from, at});
    int changed = 0;
    for (const auto& r : clipsBetween(ids, from, at)) {
        const Clip* c = notesClip(r);
        const TrackModel* m = findModel(r.track);
        if (!c || !m) continue;
        const double qa = quarterAt(m->clock, from), qb = quarterAt(m->clock, at);
        const double start = c->start, offset = c->offset, end = clipEndQuarter(*m, *c);
        if (start < qa - 1e-4 || end > qb + 1e-4 || !(qb > qa)) continue;
        if (!c->link.empty()) unlinkClips({r});
        const int n = editClipNotes(r.track, r.clip, label, [&](std::vector<ClipNote>& notes) {
            int count = 0;
            for (auto& note : notes) {
                // A cut clip keeps every note: only those its window shows are heard.
                if (note.start < offset - 1e-6 || note.start >= offset + (end - start) - 1e-6) continue;
                const double place = std::clamp((start + note.start - offset - qa) / (qb - qa), 0.0, 1.0);
                const float now = std::clamp(static_cast<float>(note.velocity * (gainFrom + (gainTo - gainFrom) * place)), 0.02f, 1.0f);
                if (std::abs(now - note.velocity) > 1e-6f) {
                    note.velocity = now;
                    ++count;
                }
            }
            return count;
        });
        if (n > 0) changed += n;
    }
    return changed;
}

int Session::doubleSectionOctave(const std::string& markerId, const std::vector<std::string>& trackIds, std::string& error, bool apply) {
    double from = 0.0, to = 0.0;
    if (!sectionRange(markerId, from, to) || to - from < 1e-6) {
        error = "No section starts at marker '" + markerId + "': it is unknown or nothing comes after it";
        return -1;
    }
    auto notesClip = [&](const ClipRef& r) -> const Clip* {
        const TrackModel* m = findModel(r.track);
        if (!m) return nullptr;
        for (const auto& c : m->clips)
            if (c.id == r.clip) return c.type == Clip::Type::Midi && c.pattern.empty() && !c.notes.empty() ? &c : nullptr;
        return nullptr;
    };
    // The parts to thicken: those asked for, or every pitched part that is not down in the bass.
    std::vector<std::string> ids;
    for (const auto& id : trackIds) {
        const TrackModel* m = findModel(id);
        if (!m || m->kind != "midi" || !transposesWithSong(id)) {
            error = "Track '" + id + "' has no pitched notes to double";
            return -1;
        }
        ids.push_back(id);
    }
    if (ids.empty())
        for (const auto& t : tracks_) {
            if (t.kind != "midi" || !transposesWithSong(t.id)) continue;
            double sum = 0.0;
            int count = 0;
            for (const auto& r : clipsBetween({t.id}, from, to))
                if (const Clip* c = notesClip(r)) {
                    std::vector<ClipNote> heard;
                    std::vector<ClipControl> controls;
                    heardContent(*c, heard, controls);
                    for (const auto& n : heard) sum += n.pitch, ++count;
                }
            if (count > 0 && sum / count >= 48.0) ids.push_back(t.id);
        }
    // A note is doubled when nothing sounds an octave above it at the same moment and it is not
    // itself the upper note of such a pair, so a second run adds nothing.
    const auto doubled = [](std::vector<ClipNote>& notes, double lo, double hi) {
        std::vector<ClipNote> added;
        const auto has = [&](const ClipNote& n, int pitch) {
            for (const auto& o : notes)
                if (o.pitch == pitch && std::abs(o.start - n.start) < 1e-6) return true;
            return false;
        };
        for (const auto& n : notes) {
            if (n.start < lo - 1e-6 || n.start >= hi - 1e-6 || n.pitch + 12 > 127) continue;
            if (has(n, n.pitch + 12) || has(n, n.pitch - 12)) continue;
            ClipNote up = n;
            up.pitch = n.pitch + 12;
            up.velocity = std::clamp(n.velocity * 0.8f, 0.02f, 1.0f);
            added.push_back(up);
        }
        notes.insert(notes.end(), added.begin(), added.end());
        return static_cast<int>(added.size());
    };
    std::vector<ClipRef> touched;
    for (const auto& r : clipsBetween(ids, from, to))
        if (const Clip* c = notesClip(r)) {
            std::vector<ClipNote> heard;
            std::vector<ClipControl> controls;
            heardContent(*c, heard, controls);
            if (doubled(heard, 0.0, c->length) > 0) touched.push_back(r);
        }
    if (touched.empty()) return 0;  // nothing to add: no undo step
    if (!apply) return static_cast<int>(touched.size());
    EditScope editScope(*this, "Octave doubling");
    splitClipsAt(touched, {from, to});
    int changed = 0;
    for (const auto& r : clipsBetween(ids, from, to)) {
        const Clip* c = notesClip(r);
        const TrackModel* m = findModel(r.track);
        if (!c || !m) continue;
        const double qa = quarterAt(m->clock, from), qb = quarterAt(m->clock, to);
        const double start = c->start, offset = c->offset, end = clipEndQuarter(*m, *c);
        if (start < qa - 1e-4 || end > qb + 1e-4 || !(qb > qa)) continue;
        if (c->loopLength > 0.0) continue;  // a looped clip's notes are not one to one with what is heard
        if (!c->link.empty()) unlinkClips({r});
        const int n = editClipNotes(r.track, r.clip, "Octave doubling",
                                    [&](std::vector<ClipNote>& notes) { return doubled(notes, offset, offset + (end - start)); });
        if (n > 0) changed += n;
    }
    return changed;
}

int Session::turnSectionChords(const std::string& markerId, ChordTurn turn, const std::vector<std::string>& trackIds, std::string& error,
                               bool apply) {
    double from = 0.0, to = 0.0;
    if (!sectionRange(markerId, from, to) || to - from < 1e-6) {
        error = "No section starts at marker '" + markerId + "': it is unknown or nothing comes after it";
        return -1;
    }
    auto notesClip = [&](const ClipRef& r) -> const Clip* {
        const TrackModel* m = findModel(r.track);
        if (!m) return nullptr;
        for (const auto& c : m->clips)
            if (c.id == r.clip) return c.type == Clip::Type::Midi && c.pattern.empty() && !c.notes.empty() ? &c : nullptr;
        return nullptr;
    };
    std::vector<std::string> ids;
    for (const auto& id : trackIds) {
        const TrackModel* m = findModel(id);
        if (!m || m->kind != "midi" || !transposesWithSong(id)) {
            error = "Track '" + id + "' has no chords to turn";
            return -1;
        }
        ids.push_back(id);
    }
    if (ids.empty())
        for (const auto& t : tracks_)
            if (t.kind == "midi" && transposesWithSong(t.id)) ids.push_back(t.id);
    // The notes a clip's window shows, by their place in its list.
    const auto shown = [](const std::vector<ClipNote>& notes, double lo, double hi) {
        std::vector<int> which;
        for (size_t i = 0; i < notes.size(); ++i)
            if (notes[i].start >= lo - 1e-6 && notes[i].start < hi - 1e-6) which.push_back(static_cast<int>(i));
        return which;
    };
    std::vector<ClipRef> touched;
    for (const auto& r : clipsBetween(ids, from, to))
        if (const Clip* c = notesClip(r)) {
            if (c->loopLength > 0.0) continue;  // a looped clip's notes are not one to one with what is heard
            std::vector<ClipNote> notes = c->notes;
            const auto which = shown(notes, c->offset, c->offset + c->length);
            if (!which.empty() && turnChords(notes, which, turn) > 0) touched.push_back(r);
        }
    if (touched.empty()) return 0;  // no chords there: no undo step
    if (!apply) return static_cast<int>(touched.size());
    EditScope editScope(*this, "Section voicings");
    splitClipsAt(touched, {from, to});
    int changed = 0;
    for (const auto& r : clipsBetween(ids, from, to)) {
        const Clip* c = notesClip(r);
        const TrackModel* m = findModel(r.track);
        if (!c || !m || c->loopLength > 0.0) continue;
        const double qa = quarterAt(m->clock, from), qb = quarterAt(m->clock, to);
        const double start = c->start, offset = c->offset, end = clipEndQuarter(*m, *c);
        if (start < qa - 1e-4 || end > qb + 1e-4 || !(qb > qa)) continue;
        if (shown(c->notes, offset, offset + (end - start)).empty()) continue;
        if (!c->link.empty()) unlinkClips({r});
        const int n = editClipNotes(r.track, r.clip, "Section voicings", [&](std::vector<ClipNote>& notes) {
            const auto which = shown(notes, offset, offset + (end - start));
            return which.empty() ? 0 : turnChords(notes, which, turn);
        });
        if (n > 0) changed += n;
    }
    return changed;
}

bool Session::resizeSection(const std::string& markerId, bool longer, std::string& error) {
    double from = 0.0, to = 0.0;
    if (!sectionRange(markerId, from, to) || to - from < 1e-6) {
        error = "No section starts at marker '" + markerId + "': it is unknown or nothing comes after it";
        return false;
    }
    if (longer) {
        // The section's marker stays where it is, so the copy belongs to the same section.
        EditScope editScope(*this, "Double section");
        return duplicateTime(from, to, error);
    }
    // The second half goes. The cut sits on the bar line of the first clock nearest the middle.
    double cut = from + (to - from) / 2.0;
    const auto clocks = state().clocks;
    if (!clocks.empty()) {
        const auto& info = clocks.front();
        const double bar = Meter{info.numerator, info.denominator}.quartersPerBar();
        const double q = quarterAt(info.id, cut);
        double best = cut, bestGap = 1e18;
        if (info.map) {
            const int b = info.map->barAt(info.map->nextBarAtOrAfter(q - 1e-6));
            for (const int candidate : {b - 1, b}) {
                if (candidate < 0) continue;
                const double at = secondsAt(info.id, info.map->barQuarter(candidate));
                if (at > from + 1e-6 && at < to - 1e-6 && std::abs(at - cut) < bestGap) best = at, bestGap = std::abs(at - cut);
            }
        } else if (bar > 0.0) {
            const double at = secondsAt(info.id, std::round(q / bar) * bar);
            if (at > from + 1e-6 && at < to - 1e-6) best = at;
        }
        cut = best;
    }
    EditScope editScope(*this, "Halve section");
    return deleteTime(cut, to, error);
}

int Session::fillSameSections(const std::string& markerId, std::string& error) {
    double a = 0.0, b = 0.0;
    if (!sectionRange(markerId, a, b)) {
        error = "No section starts at marker '" + markerId + "'";
        return -1;
    }
    std::string name;
    for (const auto& m : markers())
        if (m.id == markerId) name = m.name;
    struct Target {
        double from, to;
    };
    std::vector<Target> targets;
    for (const auto& m : markers()) {
        double c = 0.0, d = 0.0;
        if (m.id != markerId && !name.empty() && m.name == name && sectionRange(m.id, c, d)) targets.push_back({c, d});
    }
    if (targets.empty()) {
        error = name.empty() ? "The section's marker has no name to match" : "No other section is called '" + name + "'";
        return -1;
    }
    EditScope editScope(*this, "Fill sections");
    std::vector<std::string> all;
    for (const auto& t : tracks_) all.push_back(t.id);
    splitClipsAt(clipsBetween(all, a, b), {a, b});
    // What lies wholly inside the section is what gets copied.
    std::vector<ClipRef> source;
    for (const auto& r : clipsBetween(all, a, b)) {
        const TrackModel* m = findModel(r.track);
        if (!m) continue;
        for (const auto& c : m->clips)
            if (c.id == r.clip && secondsAt(m->clock, c.start) >= a - 1e-4 && secondsAt(m->clock, clipEndQuarter(*m, c)) <= b + 1e-4)
                source.push_back(r);
    }
    for (const auto& target : targets) {
        clearTime(all, target.from, target.to);
        for (const auto& r : source) {
            TrackModel* m = findModel(r.track);
            Clip copy;
            bool found = false;
            for (const auto& c : m->clips)
                if (c.id == r.clip) {
                    copy = c;
                    found = true;
                }
            if (!found) continue;
            const double into = secondsAt(m->clock, copy.start) - a;
            if (into > target.to - target.from - 1e-4) continue;  // it starts past the end of a shorter section
            const double from = copy.start, end = clipEndQuarter(*m, copy);
            const double at = quarterAt(m->clock, target.from + into), until = quarterAt(m->clock, target.to);
            copy.id = newClipId();
            copy.start = at;
            const std::string id = copy.id;
            m->clips.push_back(std::move(copy));
            // Cut to the section before anything else: nothing is in its way once it is cut.
            const bool cut = clipEnd(r.track, id) > until + 1e-9;
            if (cut && !trimClip(r.track, id, at, until)) {
                m = findModel(r.track);
                std::erase_if(m->clips, [&](const Clip& c) { return c.id == id; });
                continue;
            }
            if (automationFollowsClips()) shiftAutomation(r.track, from, cut ? from + (until - at) : end, at - from, true);
            clipsChanged(*findModel(r.track));
        }
    }
    return static_cast<int>(targets.size());
}

int Session::transposeSection(const std::string& markerId, int semitones, std::string& error, bool withKey, bool toEnd,
                              const std::vector<std::string>& onlyTracks) {
    double a = 0.0, b = 0.0;
    if (!sectionRange(markerId, a, b)) {
        error = "No section starts at marker '" + markerId + "'";
        return -1;
    }
    if (semitones == 0 || semitones < -24 || semitones > 24) {
        error = "A section moves by 1 to 24 semitones up or down";
        return -1;
    }
    // One part on its own: only those tracks' notes move, and the chords and keys stay where they are.
    for (const auto& id : onlyTracks) {
        if (!findModel(id)) {
            error = "No track '" + id + "'";
            return -1;
        }
        if (!transposesWithSong(id)) {
            error = "A drum track's notes are its drums: they do not move with a section";
            return -1;
        }
    }
    const bool part = !onlyTracks.empty();
    auto wrap12 = [](int note) { return ((note % 12) + 12) % 12; };
    if (toEnd) {  // to the end of the last clip, and past every chord and key change
        for (const auto& t : tracks_)
            for (const auto& c : t.clips) b = std::max(b, secondsAt(t.clock, clipEndQuarter(t, c)));
        b += 1.0;
    }
    const double kNoEnd = 1e15;
    EditScope editScope(*this, part ? "Transpose a part" : toEnd ? "Key change to the end" : "Transpose section");

    // The chords over the section, with one at each edge so those outside stay as they were.
    std::vector<std::string> clockIds;
    for (const auto& c : clocks_) clockIds.push_back(c.id);
    for (const auto& id : part ? std::vector<std::string>{} : clockIds) {
        const ClockModel* c = findClockModel(id);
        if (!c || c->chords.empty()) continue;
        auto chords = c->chords;
        std::sort(chords.begin(), chords.end(), [](const ChordPoint& x, const ChordPoint& y) { return x.quarter < y.quarter; });
        const double qa = quarterAt(id, a), qb = toEnd ? kNoEnd : quarterAt(id, b);
        auto heldAt = [&](double q) -> const ChordPoint* {
            const ChordPoint* held = nullptr;
            for (const auto& p : chords)
                if (p.quarter <= q + 1e-6) held = &p;
            return held;
        };
        auto startsAt = [&](double q) {
            return std::any_of(chords.begin(), chords.end(), [&](const ChordPoint& p) { return std::abs(p.quarter - q) <= 1e-6; });
        };
        std::vector<ChordPoint> edges;
        for (const double q : {qa, qb})
            if (const ChordPoint* held = heldAt(q); held && !startsAt(q) && q < kNoEnd) {
                ChordPoint edge = *held;
                edge.quarter = q;
                edges.push_back(edge);
            }
        chords.insert(chords.end(), edges.begin(), edges.end());
        bool any = !edges.empty();
        for (auto& p : chords)
            if (p.quarter >= qa - 1e-6 && p.quarter < qb - 1e-6 && p.type != "none") {
                p.root = wrap12(p.root + semitones);
                if (p.bass >= 0) p.bass = wrap12(p.bass + semitones);
                any = true;
            }
        std::sort(chords.begin(), chords.end(), [](const ChordPoint& x, const ChordPoint& y) { return x.quarter < y.quarter; });
        if (any && !setChords(id, std::move(chords), error)) return -1;
    }

    // The key over the section, where a clock has one.
    for (const auto& id : withKey && !part ? clockIds : std::vector<std::string>{}) {
        const ClockModel* c = findClockModel(id);
        if (!c || (c->keyScale.empty() && c->keyChanges.empty())) continue;
        const double qa = quarterAt(id, a), qb = toEnd ? kNoEnd : quarterAt(id, b);
        const int baseRoot = c->keyRoot;
        const std::string baseScale = c->keyScale;
        const auto old = c->keyChanges;
        auto keyAt = [&](double q) {
            KeyChange k{q, baseRoot, baseScale};
            for (const auto& x : old)
                if (x.quarter <= q + 1e-6) {
                    k.root = x.root;
                    k.scale = x.scale;
                }
            return k;
        };
        const KeyChange atStart = keyAt(qa), atEnd = keyAt(qb);
        std::vector<KeyChange> changes;
        for (const auto& x : old)
            if (x.quarter < qa - 1e-6) changes.push_back(x);
        if (qa > 1e-6) {
            if (!atStart.scale.empty()) changes.push_back({qa, wrap12(atStart.root + semitones), atStart.scale});
        } else if (!baseScale.empty()) {
            // The section starts the song: the clock's own key moves, and comes back at the section's end.
            if (!setClockKey(id, wrap12(baseRoot + semitones), baseScale, error)) return -1;
        }
        for (const auto& x : old)
            if (x.quarter > qa + 1e-6 && x.quarter < qb - 1e-6) {
                KeyChange moved = x;
                if (!moved.scale.empty()) moved.root = wrap12(moved.root + semitones);
                changes.push_back(moved);
            }
        if (!atEnd.scale.empty() && !toEnd) changes.push_back({qb, atEnd.root, atEnd.scale});
        for (const auto& x : old)
            if (x.quarter > qb + 1e-6) changes.push_back(x);
        if (!setKeyChanges(id, std::move(changes), error)) return -1;
    }

    // The notes of what lies inside.
    std::vector<std::string> moving;
    for (const auto& t : tracks_)
        if (transposesWithSong(t.id) && (!part || std::find(onlyTracks.begin(), onlyTracks.end(), t.id) != onlyTracks.end())) moving.push_back(t.id);
    splitClipsAt(clipsBetween(moving, a, b), {a, b});
    int clips = 0;
    for (const auto& r : clipsBetween(moving, a, b)) {
        const TrackModel* m = findModel(r.track);
        const Clip* c = nullptr;
        if (m)
            for (const auto& x : m->clips)
                if (x.id == r.clip) c = &x;
        if (!c || c->type != Clip::Type::Midi || c->notes.empty()) continue;
        if (secondsAt(m->clock, c->start) < a - 1e-4 || secondsAt(m->clock, clipEndQuarter(*m, *c)) > b + 1e-4) continue;
        if (!c->link.empty()) unlinkClips({r});
        if (transposeClip(r.track, r.clip, semitones) > 0) ++clips;
    }
    return clips;
}

int Session::fadeSection(const std::string& markerId, bool out, std::string& error) {
    double a = 0.0, b = 0.0;
    if (!sectionRange(markerId, a, b)) {
        error = "No section starts at marker '" + markerId + "'";
        return -1;
    }
    bool last = true;  // nothing after this section
    for (const auto& m : markers_)
        if (m.seconds > a + 1e-6) last = false;
    struct Strip {
        std::string id, clock;
        float gain;
    };
    std::vector<Strip> strips;
    const std::string mix = mixTarget();
    for (const auto& bus : buses())
        if (bus.output == mix) strips.push_back({bus.id, bus.clock, bus.gain});
    for (const auto& t : state().tracks) {
        StripInfo info;
        if (stripInfo(t.id, info) && info.output == mix) strips.push_back({t.id, t.clock, t.gain});
    }
    if (strips.empty()) {
        error = "Nothing reaches the mix outputs (" + mix + ")";
        return -1;
    }
    EditScope editScope(*this, out ? "Fade out section" : "Fade in section");
    const float bend = -0.25f;  // a squared ramp: fast at first, then easing, which sounds even on a linear gain
    const double edge = 1.0 / 256.0;
    int done = 0;
    for (const auto& strip : strips) {
        const double qa = quarterAt(strip.clock, a), qb = quarterAt(strip.clock, b);
        if (!(qb > qa + 4.0 * edge)) continue;
        StripInfo info;
        stripInfo(strip.id, info);
        std::vector<AutomationPoint> old;
        for (const auto& lane : info.automation)
            if (lane.target == "gain") old = lane.points;
        const auto levelAt = [&](double q) { return old.empty() ? strip.gain : automationValueAt(old, q); };
        const float atStart = levelAt(qa), atEnd = levelAt(qb);
        // The point that closes the section carries on as the lane did there: the bend (or hold) of
        // the old point at or before the section's end.
        AutomationPoint closing{qb, atEnd, false, 0.0f};
        for (const auto& p : old)
            if (p.quarter < qb + 1e-9) {
                closing.step = p.step;
                closing.curve = p.curve;
            }
        std::vector<AutomationPoint> points;
        for (const auto& p : old)
            if (p.quarter < qa - 1e-9) points.push_back(p);
        if (out) {
            points.push_back({qa, atStart, false, bend});
            points.push_back({qb - edge, 0.0f, false, 0.0f});
            if (!last) points.push_back(closing);
        } else {
            if (qa > edge) points.push_back({qa - edge, atStart, false, 0.0f});
            points.push_back({qa, 0.0f, false, bend});
            points.push_back(closing);
        }
        if (!(out && last))
            for (const auto& p : old)
                if (p.quarter > qb + 1e-9) points.push_back(p);
        if (!setAutomation(strip.id, "gain", std::move(points), error)) return -1;
        ++done;
    }
    return done;
}

int Session::muteSectionTrack(const std::string& markerId, const std::string& trackId, bool muted, std::string& error) {
    double a = 0.0, b = 0.0;
    if (!sectionRange(markerId, a, b)) {
        error = "No section starts at marker '" + markerId + "'";
        return -1;
    }
    if (!findModel(trackId)) {
        error = "No track '" + trackId + "'";
        return -1;
    }
    // Which clips would change, before anything is cut: none means no undo step.
    auto inside = [&](bool onlyWrong) {
        std::vector<ClipRef> out;
        const TrackModel* m = findModel(trackId);
        for (const auto& r : clipsBetween({trackId}, a, b))
            for (const auto& c : m->clips)
                if (c.id == r.clip && (!onlyWrong || c.muted != muted)) out.push_back(r);
        return out;
    };
    if (inside(true).empty()) return 0;
    EditScope editScope(*this, muted ? "Mute track in section" : "Unmute track in section");
    splitClipsAt(inside(true), {a, b});
    int changed = 0;
    for (const auto& r : inside(true)) {
        const TrackModel* m = findModel(trackId);
        const Clip* c = nullptr;
        for (const auto& x : m->clips)
            if (x.id == r.clip) c = &x;
        if (!c) continue;
        // Only the pieces that lie in the section.
        if (secondsAt(m->clock, c->start) < a - 1e-4 || secondsAt(m->clock, clipEndQuarter(*m, *c)) > b + 1e-4) continue;
        if (setClipMuted(trackId, r.clip, muted)) ++changed;
    }
    return changed;
}

int Session::breakDownSection(const std::string& markerId, const std::string& keep, std::string& error) {
    double a = 0.0, b = 0.0;
    if (!sectionRange(markerId, a, b)) {
        error = "No section starts at marker '" + markerId + "'";
        return -1;
    }
    if (keep != "drums" && keep != "rhythm" && keep != "noDrums" && keep != "all") {
        error = "keep is drums, rhythm, noDrums or all";
        return -1;
    }
    // The parts in the section, told apart as sketchSong does.
    std::vector<std::string> playing, drums;
    std::string bass;
    double bassPitch = 48.0;
    for (const auto& t : tracks_) {
        const auto refs = clipsBetween({t.id}, a, b);
        if (refs.empty()) continue;
        playing.push_back(t.id);
        if (t.kind == "trigger" || (t.kind == "midi" && !transposesWithSong(t.id))) {
            drums.push_back(t.id);
            continue;
        }
        if (t.kind != "midi") continue;
        double sum = 0.0;
        int count = 0;
        for (const auto& r : refs)
            for (const auto& c : t.clips)
                if (c.id == r.clip)
                    for (const auto& n : c.notes) sum += n.pitch, ++count;
        if (count > 0 && sum / count < bassPitch) bassPitch = sum / count, bass = t.id;
    }
    const auto isDrums = [&](const std::string& id) { return std::find(drums.begin(), drums.end(), id) != drums.end(); };
    const auto kept = [&](const std::string& id) {
        if (keep == "all") return true;
        if (keep == "noDrums") return !isDrums(id);
        return isDrums(id) || (keep == "rhythm" && id == bass);
    };
    if (keep != "all" && keep != "noDrums" && drums.empty()) {
        error = "No drum track plays in the section";
        return -1;
    }
    if (std::none_of(playing.begin(), playing.end(), kept)) {
        error = "Nothing would be left playing in the section";
        return -1;
    }
    // What would change, before anything is cut: nothing means no undo step.
    std::vector<std::pair<std::string, bool>> todo;
    for (const auto& id : playing) {
        const bool mute = !kept(id);
        const TrackModel* m = findModel(id);
        bool wrong = false;
        for (const auto& r : clipsBetween({id}, a, b))
            for (const auto& c : m->clips)
                if (c.id == r.clip && c.muted != mute) wrong = true;
        if (wrong) todo.emplace_back(id, mute);
    }
    if (todo.empty()) return 0;
    EditScope editScope(*this, "Break down section");
    int changed = 0;
    for (const auto& [id, mute] : todo) {
        const int n = muteSectionTrack(markerId, id, mute, error);
        if (n > 0) changed += n;
    }
    return changed;
}

int Session::staggerSection(const std::string& markerId, bool out, std::string& error) {
    double a = 0.0, b = 0.0;
    if (!sectionRange(markerId, a, b)) {
        error = "No section starts at marker '" + markerId + "'";
        return -1;
    }
    // The parts in the section: drums, then the bass, then the rest from the top.
    std::vector<std::string> drums, rest;
    std::string bass;
    double bassPitch = 48.0;
    for (const auto& t : tracks_) {
        const auto refs = clipsBetween({t.id}, a, b);
        bool sounding = false;
        double sum = 0.0;
        int count = 0;
        for (const auto& r : refs)
            for (const auto& c : t.clips)
                if (c.id == r.clip && !c.muted) {
                    sounding = true;
                    for (const auto& n : c.notes) sum += n.pitch, ++count;
                }
        if (!sounding) continue;
        if (t.kind == "trigger" || (t.kind == "midi" && !transposesWithSong(t.id))) {
            drums.push_back(t.id);
            continue;
        }
        rest.push_back(t.id);
        if (t.kind == "midi" && count > 0 && sum / count < bassPitch) bassPitch = sum / count, bass = t.id;
    }
    std::vector<std::string> order = drums;
    if (!bass.empty()) order.push_back(bass);
    for (const auto& id : rest)
        if (id != bass) order.push_back(id);
    if (order.size() < 2) {
        error = "Fewer than two tracks play in the section";
        return -1;
    }
    const auto clocks = state().clocks;
    if (clocks.empty()) {
        error = "There is no clock";
        return -1;
    }
    const auto& info = clocks.front();
    const double qa = quarterAt(info.id, a), qb = quarterAt(info.id, b);
    const double bar = info.map ? info.map->meterAt(qa).quartersPerBar() : Meter{info.numerator, info.denominator}.quartersPerBar();
    const int bars = static_cast<int>(std::floor((qb - qa) / bar + 1e-6));
    if (bars < 2) {
        error = "The section is shorter than two bars";
        return -1;
    }
    const int steps = static_cast<int>(order.size());
    const int stride = std::max(1, bars / steps);
    EditScope editScope(*this, out ? "Take the tracks out" : "Bring the tracks in");
    int muted = 0;
    for (int i = 1; i < steps; ++i) {
        // How long this track waits (or how early it leaves), kept inside the section.
        const double span = std::min(i * stride, bars - 1) * bar;
        const double from = out ? secondsAt(info.id, qb - span) : a;
        const double to = out ? b : secondsAt(info.id, qa + span);
        const std::string& id = order[static_cast<size_t>(i)];
        splitClipsAt(clipsBetween({id}, from, to), {from, to});
        for (const auto& r : clipsBetween({id}, from, to)) {
            const TrackModel* m = findModel(id);
            const Clip* c = nullptr;
            if (m)
                for (const auto& x : m->clips)
                    if (x.id == r.clip) c = &x;
            if (!c || c->muted) continue;
            if (secondsAt(m->clock, c->start) < from - 1e-4 || secondsAt(m->clock, clipEndQuarter(*m, *c)) > to + 1e-4) continue;
            if (setClipMuted(id, r.clip, true)) ++muted;
        }
    }
    return muted;
}

int Session::sectionDrumFeel(const std::string& markerId, bool halfTime, std::string& error) {
    double a = 0.0, b = 0.0;
    if (!sectionRange(markerId, a, b)) {
        error = "No section starts at marker '" + markerId + "'";
        return -1;
    }
    const auto drumClips = [&] {
        std::vector<ClipRef> out;
        for (const auto& t : tracks_) {
            if (t.kind != "trigger" && !(t.kind == "midi" && !transposesWithSong(t.id))) continue;
            for (const auto& r : clipsBetween({t.id}, a, b))
                for (const auto& c : t.clips)
                    if (c.id == r.clip && c.type == Clip::Type::Midi && (!c.notes.empty() || !c.pattern.empty())) out.push_back(r);
        }
        return out;
    };
    if (drumClips().empty()) {
        error = "No drum clip plays in the section";
        return -1;
    }
    const auto findClip = [](std::vector<Clip>& clips, const std::string& id) -> Clip* {
        for (auto& x : clips)
            if (x.id == id) return &x;
        return nullptr;
    };
    const double factor = halfTime ? 2.0 : 0.5;
    EditScope editScope(*this, halfTime ? "Half-time drums" : "Double-time drums");
    splitClipsAt(drumClips(), {a, b});
    int changed = 0;
    for (const auto& r : drumClips()) {
        TrackModel* m = findModel(r.track);
        Clip* c = m ? findClip(m->clips, r.clip) : nullptr;
        if (!c) continue;
        // Only the pieces that lie in the section.
        if (secondsAt(m->clock, c->start) < a - 1e-4 || secondsAt(m->clock, clipEndQuarter(*m, *c)) > b + 1e-4) continue;
        if (!c->pattern.empty()) {
            // The text stays; its cycle takes twice or half the time, from the same place in the music.
            double cycle = c->patternCycle;
            if (!(cycle > 0.0)) {
                const ClockModel* clock = findClockModel(m->clock);
                cycle = clock ? clock->meter.quartersPerBar() : 4.0;
            }
            if (cycle * factor < 0.25 || cycle * factor > 256.0) continue;
            const std::string text = c->pattern;
            const double offset = c->offset * factor;
            std::string problem;
            if (!setClipPattern(r.track, r.clip, text, cycle * factor, problem)) continue;
            m = findModel(r.track);
            c = m ? findClip(m->clips, r.clip) : nullptr;
            if (c) {
                c->offset = c->loopLength > 0.0 ? std::fmod(offset, c->loopLength) : offset;
                clipsChanged(*m);
            }
            ++changed;
            continue;
        }
        if (!c->link.empty()) {
            unlinkClips({r});
            m = findModel(r.track);
            c = m ? findClip(m->clips, r.clip) : nullptr;
            if (!c) continue;
        }
        std::vector<ClipNote> heard, notes;
        std::vector<ClipControl> heardControls, controls;
        heardContent(*c, heard, heardControls);
        const double length = c->length;
        for (const double from : halfTime ? std::vector<double>{0.0} : std::vector<double>{0.0, length / 2.0}) {
            for (ClipNote n : heard) {
                n.start = from + n.start * factor;
                if (n.start >= length - 1e-9) continue;
                n.length = std::min(n.length * factor, length - n.start);
                notes.push_back(n);
            }
            for (ClipControl k : heardControls) {
                k.quarter = from + k.quarter * factor;
                if (k.quarter < length - 1e-9) controls.push_back(k);
            }
        }
        c->notes = std::move(notes);
        c->controls = std::move(controls);
        c->offset = 0.0;
        c->loopLength = 0.0;
        clipsChanged(*m);
        ++changed;
    }
    return changed;
}

int Session::swapSectionParts(const std::string& markerId, const std::string& a, const std::string& b, std::string& error) {
    double from = 0.0, to = 0.0;
    if (!sectionRange(markerId, from, to)) {
        error = "No section starts at marker '" + markerId + "'";
        return -1;
    }
    const TrackModel* one = findModel(a);
    const TrackModel* two = findModel(b);
    if (!one || !two) {
        error = "no track '" + (one ? b : a) + "'";
        return -1;
    }
    if (a == b) {
        error = "a track cannot trade parts with itself";
        return -1;
    }
    bool midiA = false, midiB = false;
    for (const auto& t : state().tracks) {
        if (t.id == a) midiA = t.holdsType("midi");
        if (t.id == b) midiB = t.holdsType("midi");
    }
    if (!midiA || !midiB || one->clock != two->clock) {
        error = "both tracks must hold MIDI clips and follow the same clock";
        return -1;
    }
    if (transposesWithSong(a) != transposesWithSong(b)) {
        error = "a drum track and a track that plays notes cannot trade parts";
        return -1;
    }
    const std::vector<ClipRef> here = clipsBetween({a, b}, from, to);
    if (here.empty()) {
        error = "neither track has a clip in the section";
        return -1;
    }
    for (const auto& r : here)
        for (const TrackModel* m : {one, two})
            for (const auto& c : m->clips)
                if (m->id == r.track && c.id == r.clip && c.type != Clip::Type::Midi) {
                    error = "only MIDI clips can trade tracks";
                    return -1;
                }
    EditScope editScope(*this, "Trade parts in a section");
    splitClipsAt(here, {from, to});
    TrackModel* first = findModel(a);
    TrackModel* second = findModel(b);
    if (!first || !second) return 0;
    // The pieces that now lie inside the section leave their track for the other one.
    const auto inside = [&](const TrackModel& m, const Clip& c) {
        return secondsAt(m.clock, c.start) >= from - 1e-4 && secondsAt(m.clock, clipEndQuarter(m, c)) <= to + 1e-4;
    };
    const auto take = [&](TrackModel& m) {
        std::vector<Clip> out;
        for (auto it = m.clips.begin(); it != m.clips.end();) {
            if (inside(m, *it)) {
                out.push_back(std::move(*it));
                it = m.clips.erase(it);
            } else {
                ++it;
            }
        }
        return out;
    };
    std::vector<Clip> fromFirst = take(*first), fromSecond = take(*second);
    const int moved = static_cast<int>(fromFirst.size() + fromSecond.size());
    for (auto& c : fromFirst) second->clips.push_back(std::move(c));
    for (auto& c : fromSecond) first->clips.push_back(std::move(c));
    clipsChanged(*first);
    clipsChanged(*second);
    return moved;
}

int Session::simplerSectionDrums(const std::string& markerId, std::string& error, bool apply, bool toRide) {
    double a = 0.0, b = 0.0;
    if (!sectionRange(markerId, a, b)) {
        error = "No section starts at marker '" + markerId + "'";
        return -1;
    }
    // The kick, the rim, the snare and the clap carry the beat; a crash stays where it marks a start.
    const auto kept = [](int pitch) { return (pitch >= 35 && pitch <= 40) || pitch == 49 || pitch == 57; };
    const auto clockInfos = state().clocks;
    // A fill (a clip of a bar or less that runs up to the section's end) and a crash on a section's first beat
    // are there to be heard as written: they are passed over.
    const auto drumClips = [&] {
        std::vector<ClipRef> out;
        for (const auto& t : tracks_) {
            if (t.kind != "trigger" && !(t.kind == "midi" && !transposesWithSong(t.id))) continue;
            double bar = 4.0;
            for (const auto& info : clockInfos)
                if (info.id == t.clock) bar = Meter{info.numerator, info.denominator}.quartersPerBar();
            for (const auto& r : clipsBetween({t.id}, a, b))
                for (const auto& c : t.clips) {
                    if (c.id != r.clip || c.type != Clip::Type::Midi || c.notes.empty()) continue;
                    const bool fill = c.length <= bar + 1e-6 && std::abs(secondsAt(t.clock, clipEndQuarter(t, c)) - b) < 1e-3 &&
                                      secondsAt(t.clock, c.start) > a + 1e-3;
                    if (fill || c.name == "Crash") continue;
                    out.push_back(r);
                }
        }
        return out;
    };
    const auto findClip = [](std::vector<Clip>& clips, const std::string& id) -> Clip* {
        for (auto& x : clips)
            if (x.id == id) return &x;
        return nullptr;
    };
    // What a clip plays, and whether thinning it leaves something and takes something.
    const auto thins = [&](const Clip& c, std::vector<ClipNote>& notes, std::vector<ClipControl>& controls) {
        std::vector<ClipNote> heard;
        heardContent(c, heard, controls);
        if (toRide) {
            // The closed and pedal hats move to the ride; everything else plays on.
            bool moved = false;
            for (ClipNote n : heard) {
                if (n.pitch == 42 || n.pitch == 44) n.pitch = 51, moved = true;
                notes.push_back(n);
            }
            return moved;
        }
        for (const auto& n : heard)
            if (kept(n.pitch)) notes.push_back(n);
        return !notes.empty() && notes.size() < heard.size();
    };
    if (drumClips().empty()) {
        error = "No drum clip plays in the section";
        return -1;
    }
    // Only the clips with something to lose are cut at the section's edges.
    std::vector<ClipRef> toCut;
    for (const auto& r : drumClips()) {
        TrackModel* m = findModel(r.track);
        const Clip* c = m ? findClip(m->clips, r.clip) : nullptr;
        std::vector<ClipNote> notes;
        std::vector<ClipControl> controls;
        if (c && thins(*c, notes, controls)) toCut.push_back(r);
    }
    if (toCut.empty()) return 0;
    if (!apply) return static_cast<int>(toCut.size());
    EditScope editScope(*this, toRide ? "Ride cymbal" : "Simpler drums");
    splitClipsAt(toCut, {a, b});
    int changed = 0;
    for (const auto& r : drumClips()) {
        TrackModel* m = findModel(r.track);
        Clip* c = m ? findClip(m->clips, r.clip) : nullptr;
        if (!c) continue;
        if (secondsAt(m->clock, c->start) < a - 1e-4 || secondsAt(m->clock, clipEndQuarter(*m, *c)) > b + 1e-4) continue;
        std::vector<ClipNote> notes;
        std::vector<ClipControl> controls;
        if (!thins(*c, notes, controls)) continue;
        if (!c->link.empty()) {
            unlinkClips({r});
            m = findModel(r.track);
            c = m ? findClip(m->clips, r.clip) : nullptr;
            if (!c) continue;
        }
        c->pattern.clear();
        c->notes = std::move(notes);
        c->controls = std::move(controls);
        c->offset = 0.0;
        c->loopLength = 0.0;
        clipsChanged(*m);
        ++changed;
    }
    return changed;
}

bool Session::deleteSection(const std::string& markerId, std::string& error) {
    double from = 0.0, to = 0.0;
    if (!sectionRange(markerId, from, to)) {
        error = "No section starts at marker '" + markerId + "': it is unknown or nothing comes after it";
        return false;
    }
    EditScope editScope(*this, "Delete section");
    return deleteTime(from, to, error);
}

bool Session::moveSection(const std::string& markerId, bool later, std::string& error) {
    const MarkerInfo* asked = nullptr;
    for (const auto& m : markers_)
        if (m.id == markerId) asked = &m;
    if (!asked) {
        error = "No marker '" + markerId + "'";
        return false;
    }
    // The pair to swap: `first` starts the earlier section, `second` the later.
    const MarkerInfo* other = nullptr;
    for (const auto& m : markers_) {
        if (later ? m.seconds <= asked->seconds + kSecondsEps : m.seconds >= asked->seconds - kSecondsEps) continue;
        if (!other || (later ? m.seconds < other->seconds : m.seconds > other->seconds)) other = &m;
    }
    if (!other) {
        error = later ? "The section at marker '" + markerId + "' is already the last one"
                      : "The section at marker '" + markerId + "' is already the first one";
        return false;
    }
    MarkerInfo first = later ? *asked : *other;
    const MarkerInfo second = later ? *other : *asked;
    double a = 0.0, b = 0.0, c = 0.0, ignoredFrom = 0.0;
    if (!sectionRange(first.id, a, b) || !sectionRange(second.id, ignoredFrom, c)) {
        error = "Nothing comes after marker '" + second.id + "', so there is no section to swap with";
        return false;
    }
    // A B becomes A B A' B', then the first A and the last B' are taken out.
    // The first marker is moved onto A' before its old place goes, so both
    // markers keep their ids.
    EditScope editScope(*this, "Move section");
    if (!duplicateTime(a, c, error)) return false;
    first.seconds = c;
    if (!updateMarker(first, error)) return false;
    if (!deleteTime(a, b, error)) return false;
    return deleteTime(c, c + (c - b), error);
}

void Session::editTime(int kindIndex, double a, double b, const char* label) {
    const TimeEdit kind = kindIndex == 0 ? TimeEdit::Insert : kindIndex == 1 ? TimeEdit::Delete : TimeEdit::Duplicate;
    EditScope editScope(*this, label);
    const double length = b - a;
    auto mapFor = [&](const std::string& clock) {
        return TimeEditMap{kind, a, b, [this, clock](double q) { return secondsAt(clock, q); },
                           [this, clock](double s) { return quarterAt(clock, std::max(0.0, s)); }};
    };
    const std::string firstClock = clocks_.empty() ? std::string() : clocks_.front().id;

    // Clips: cut where the edit's edges fall inside one, then move, drop or copy whole clips.
    std::vector<ClipRef> all;
    std::vector<std::string> trackIds;
    for (const auto& t : tracks_) {
        trackIds.push_back(t.id);
        for (const auto& c : t.clips) all.push_back({t.id, c.id});
    }
    splitClipsAt(all, kind == TimeEdit::Insert ? std::vector<double>{a} : std::vector<double>{a, b});
    for (const auto& id : trackIds) {
        TrackModel* m = findModel(id);
        if (!m) continue;
        const TimeEditMap map = mapFor(m->clock);
        if (!m->clips.empty()) {
            std::vector<Clip> out;
            bool changed = false;
            const std::vector<Clip> was = m->clips;
            for (const auto& c : was) {
                if (map.before(c.start)) {
                    out.push_back(c);
                    continue;
                }
                changed = true;
                Clip moved = c;
                if (kind == TimeEdit::Insert) {
                    moved.start = map.later(c.start);
                    out.push_back(moved);
                } else if (kind == TimeEdit::Delete) {
                    if (map.inside(c.start)) continue;
                    moved.start = map.earlier(c.start);
                    out.push_back(moved);
                } else if (map.inside(c.start)) {
                    out.push_back(c);
                    moved.id.clear();  // named once the list is in place
                    moved.start = map.later(c.start);
                    out.push_back(moved);
                } else {
                    moved.start = map.later(c.start);
                    out.push_back(moved);
                }
            }
            if (changed) {
                m->clips = std::move(out);
                for (auto& c : m->clips)
                    if (c.id.empty()) c.id = newClipId();
                clipsChanged(*m);
            }
        }
        if (m->holdsSignal && m->signal.loop <= 0.0) {
            SignalTrack signal = m->signal;
            bool changed = false;
            for (auto& lane : signal.lanes) {
                changed = editPlaces(lane.points, map) || changed;
                changed = editPlaces(lane.cues, map) || changed;
            }
            std::string ignored;
            if (changed) setSignalTrack(id, std::move(signal), ignored);
        }
    }

    // Automation, on every track and group.
    std::vector<std::pair<std::string, std::string>> strips;  // id, clock
    for (const auto& t : tracks_) strips.push_back({t.id, t.clock});
    for (const auto& g : mixer_->buses) strips.push_back({g.id, g.clock.empty() ? firstClock : g.clock});
    for (const auto& [id, clock] : strips) {
        SessionMixer::Ref r = SessionMixer::find(*this, id);
        if (!r.model) continue;
        const TimeEditMap map = mapFor(clock);
        std::vector<std::pair<std::string, std::vector<AutomationPoint>>> changes;
        for (const auto& l : r.model->lanes) {
            std::vector<AutomationPoint> pts = l.points;
            if (editLane(pts, map)) changes.push_back({l.target, std::move(pts)});
        }
        std::string ignored;
        for (auto& [target, pts] : changes) setAutomation(id, target, std::move(pts), ignored);
    }

    // Markers.
    const std::vector<MarkerInfo> markersWere = markers_;
    auto movedEnd = [&](double s) {  // an end marker inside a deleted range comes to its start
        if (s < 0.0) return s;
        if (kind == TimeEdit::Delete) return s < a ? s : s < b ? a : s - length;
        const double edge = kind == TimeEdit::Duplicate ? b : a;
        return s < edge - kSecondsEps ? s : s + length;
    };
    for (auto mk : markersWere) {
        std::string ignored;
        double end = movedEnd(mk.end);
        if (mk.seconds < (kind == TimeEdit::Duplicate ? b : a) - kSecondsEps) {
            if (end != mk.end) {
                mk.end = end > mk.seconds + kSecondsEps ? end : -1.0;
                updateMarker(mk, ignored, true);
            }
            continue;
        }
        if (kind == TimeEdit::Delete) {
            if (mk.seconds < b - kSecondsEps) {
                removeMarker(mk.id);
                continue;
            }
            mk.seconds -= length;
        } else {
            mk.seconds += length;
        }
        mk.end = end;
        updateMarker(mk, ignored, true);
    }

    // The loop.
    {
        const double start = static_cast<double>(engine_->loopStart()) / sampleRate_;
        const double end = static_cast<double>(engine_->loopEnd()) / sampleRate_;
        if (end > start) {
            auto moved = [&](double s) {
                if (kind == TimeEdit::Delete) return s < a ? s : s < b ? a : s - length;
                const double edge = kind == TimeEdit::Duplicate ? b : a;
                return s < edge - kSecondsEps ? s : s + length;
            };
            // A loop that starts at or after the edit moves whole; one the edit falls inside grows or shrinks.
            const double edge = kind == TimeEdit::Duplicate ? b : a;
            const double newStart = moved(start);
            const double newEnd = kind == TimeEdit::Delete ? moved(end) : end <= edge + kSecondsEps ? end : end + length;
            if (newStart != start || newEnd != end) {
                if (newEnd > newStart + kSecondsEps) setLoop(engine_->loopEnabled(), newStart, newEnd);
                else setLoop(false, 0.0, 0.0);
            }
        }
    }

    // Chords and key changes along each clock.
    std::vector<std::string> clockIds;
    for (const auto& c : clocks_) clockIds.push_back(c.id);
    for (const auto& id : clockIds) {
        const ClockModel* c = findClockModel(id);
        if (!c) continue;
        const TimeEditMap map = mapFor(id);
        std::string ignored;
        std::vector<ChordPoint> chords = c->chords;
        if (editHeld(chords, map, std::optional<ChordPoint>())) setChords(id, std::move(chords), ignored);
        c = findClockModel(id);
        if (!c) continue;
        std::vector<KeyChange> keys = c->keyChanges;
        KeyChange base{0.0, c->keyRoot, c->keyScale};
        if (editHeld(keys, map, std::optional<KeyChange>(base))) {
            // A change that lands on the start becomes the clock's key.
            for (const auto& k : keys)
                if (k.quarter <= 1e-9) base = k;
            std::erase_if(keys, [](const KeyChange& k) { return k.quarter <= 1e-9; });
            if (base.root != c->keyRoot || base.scale != c->keyScale) setClockKey(id, base.root, base.scale, ignored);
            setKeyChanges(id, std::move(keys), ignored);
        }
    }
    markDirty();
}

}  // namespace signalbox
