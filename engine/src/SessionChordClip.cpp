// A MIDI clip written from the chords along the track's clock.
#include "SessionInternal.h"

#include "signalbox/Quantize.h"
#include "signalbox/StarterBeats.h"

#include <cctype>

namespace signalbox {

std::string Session::clipFromChords(const std::string& trackId, ChordPart part, double from, double to,
                                    std::string& error) {
    TrackModel* m = findModel(trackId);
    bool holdsMidi = false;
    if (m)
        for (const auto& t : state().tracks)
            if (t.id == trackId) holdsMidi = t.holdsType("midi");
    if (!m || !holdsMidi) {
        error = "no track '" + trackId + "' that holds MIDI clips";
        return {};
    }
    const ClockModel* clock = findClockModel(m->clock);
    if (!clock || clock->chords.empty()) {
        error = "the track's clock has no chords: write some on the chord lane or with clocks.writeChords";
        return {};
    }
    if (!std::isfinite(from) || !std::isfinite(to) || from > 1e6 || to > 1e6) {
        error = "from and to are quarters of the track's clock";
        return {};
    }
    // By default: from the first chord to the end of the bar the last one starts in.
    if (from < 0.0) from = clock->chords.front().quarter;
    const double bar = clock->map ? clock->map->meterAt(from).quartersPerBar() : 4.0;
    if (!(to > from)) {
        const double last = std::max(from, clock->chords.back().quarter);
        to = clock->map ? clock->map->nextBarAtOrAfter(last + 1e-6) : last + bar;
    }
    std::vector<ChordPoint> chords = clock->chords;
    // The chord that holds at `from` plays from there.
    // The key at `from`, for the parts that step through it.
    int keyRoot = clock->keyRoot;
    const std::string* scale = &clock->keyScale;
    for (const auto& k : clock->keyChanges)
        if (k.quarter <= from + 1e-9) {
            keyRoot = k.root;
            scale = &k.scale;
        }
    const ScaleDef* key = scale->empty() ? nullptr : findScale(*scale);
    std::vector<ClipNote> notes = notesFromChords(chords, from, to, part, bar, keyRoot, key ? key->mask : 0);
    if (notes.empty()) {
        error = "no chord sounds in that stretch";
        return {};
    }
    EditScope editScope(*this, "Chords to clip");
    const std::string id = addMidiClip(trackId, from, to - from, notes);
    if (id.empty()) {
        error = "the clip could not be made";
        return {};
    }
    const bool bass = part == ChordPart::Bass || part == ChordPart::BassEighths || part == ChordPart::BassFifths ||
                      part == ChordPart::BassWalk;
    renameClip(trackId, id, bass ? "Bass line" : part == ChordPart::Arpeggio ? "Arpeggio" : part == ChordPart::Melody ? "Melody" : "Chords");
    return id;
}

std::vector<Session::ChordPartClip> Session::partsFromChords(const std::string& clockId, double from, double to,
                                                            std::string& error) {
    std::vector<ChordPartClip> written;
    const ClockModel* clock = findClockModel(clockId);
    if (!clock) {
        error = "no clock '" + clockId + "'";
        return written;
    }
    if (clock->chords.empty()) {
        error = "the clock has no chords: write some on the chord lane or with clocks.writeChords";
        return written;
    }
    if (!std::isfinite(from) || !std::isfinite(to) || from > 1e6 || to > 1e6) {
        error = "from and to are quarters of the clock";
        return written;
    }
    // The same stretch clipFromChords takes by default.
    if (from < 0.0) from = clock->chords.front().quarter;
    const double bar = clock->map ? clock->map->meterAt(from).quartersPerBar() : 4.0;
    if (!(to > from)) {
        const double last = std::max(from, clock->chords.back().quarter);
        to = clock->map ? clock->map->nextBarAtOrAfter(last + 1e-6) : last + bar;
    }
    // The empty tracks, in order, sorted into drums, a bass and the rest.
    const auto named = [](const std::string& name, const std::vector<const char*>& words) {
        std::string lower;
        for (char ch : name) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        for (const char* w : words)
            if (lower.find(w) != std::string::npos) return true;
        return false;
    };
    std::string drums, bass;
    std::vector<std::pair<std::string, std::string>> pitched;  // id, name
    for (const auto& t : state().tracks) {
        if (t.clock != clockId || !t.holdsType("midi")) continue;
        const TrackModel* m = findModel(t.id);
        if (!m) continue;
        bool taken = false;
        for (const auto& c : m->clips)
            taken = taken || c.type != Clip::Type::Midi || (c.start < to - 1e-9 && c.start + c.length > from + 1e-9);
        if (taken) continue;
        if (!transposesWithSong(t.id) || named(t.name, {"drum", "kit", "perc", "beat"})) {
            if (drums.empty()) drums = t.id;
        } else if (bass.empty() && named(t.name, {"bass"})) {
            bass = t.id;
        } else {
            pitched.emplace_back(t.id, t.name);
        }
    }
    // Three pitched parts at most: a name claims one, the rest are handed out in track order.
    struct Role {
        ChordPart part;
        const char* id;
        std::vector<const char*> words;
        std::string track;
    };
    Role roles[] = {
        {ChordPart::Chords, "chords", {"pad", "keys", "piano", "organ", "string", "chord"}, {}},
        {ChordPart::Arpeggio, "arpeggio", {"arp", "pluck", "guitar", "harp", "kalimba"}, {}},
        {ChordPart::Melody, "melody", {"lead", "melody", "flute", "vocal", "voice"}, {}},
    };
    std::vector<bool> used(pitched.size(), false);
    for (auto& role : roles)
        for (size_t i = 0; i < pitched.size(); ++i)
            if (!used[i] && role.track.empty() && named(pitched[i].second, role.words)) role.track = pitched[i].first, used[i] = true;
    for (auto& role : roles)
        for (size_t i = 0; i < pitched.size(); ++i)
            if (!used[i] && role.track.empty()) role.track = pitched[i].first, used[i] = true;

    // Nothing to fill: refuse before an undo step is opened.
    if (pitched.empty() && bass.empty() && drums.empty()) {
        error = "no empty track on this clock holds MIDI clips";
        return written;
    }
    EditScope editScope(*this, "Parts from the chords");
    std::string problem;
    for (const auto& role : roles) {
        if (role.track.empty()) continue;
        const std::string id = clipFromChords(role.track, role.part, from, to, problem);
        if (!id.empty()) written.push_back({role.track, id, role.id});
    }
    if (!bass.empty()) {
        const std::string id = clipFromChords(bass, ChordPart::BassFifths, from, to, problem);
        if (!id.empty()) written.push_back({bass, id, "bassFifths"});
    }
    if (!drums.empty()) {
        // The beat starts on a bar line, so a stretch that starts inside a bar gets it from the next one.
        const double first = clock->map ? clock->map->nextBarAtOrAfter(from - 1e-6) : from;
        if (to > first + 1e-9) {
            const std::string id = addMidiClip(drums, first, to - first);
            std::string patternError;
            if (!id.empty() && setClipPattern(drums, id, kStarterBeats[1].pattern, bar, patternError)) {
                renameClip(drums, id, kStarterBeats[1].name);
                written.push_back({drums, id, "beat"});
            } else if (!id.empty()) {
                removeClip(drums, id);
            }
        }
    }
    if (written.empty()) error = problem.empty() ? "no empty track on this clock holds MIDI clips" : problem;
    return written;
}

}  // namespace signalbox
