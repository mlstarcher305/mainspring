// Transpose the song: every key, chord and note moves by the same number of
// semitones, so the song sounds the same in a new key.
#include "SessionInternal.h"

#include <algorithm>
#include <map>
#include <set>

namespace signalbox {

namespace {

int wrap12(int note) { return ((note % 12) + 12) % 12; }

std::vector<int> pitchesOf(const std::vector<ClipNote>& notes) {
    std::vector<int> out;
    out.reserve(notes.size());
    for (const auto& n : notes) out.push_back(n.pitch);
    return out;
}

}  // namespace

bool Session::transposesWithSong(const std::string& trackId) const {
    const TrackModel* m = findModel(trackId);
    if (!m || m->kind != "midi") return false;
    for (const auto& s : m->slots)
        if (s.kind == "drums") return false;
    return true;
}

int Session::transposeSong(int semitones, const std::vector<std::string>& trackIds, std::string& error) {
    if (semitones == 0 || semitones < -24 || semitones > 24) {
        error = "A song moves by 1 to 24 semitones up or down";
        return -1;
    }
    for (const auto& id : trackIds)
        if (!findModel(id)) {
            error = "No track '" + id + "'";
            return -1;
        }
    auto moves = [&](const TrackModel& t) {
        if (trackIds.empty()) return transposesWithSong(t.id);
        return std::find(trackIds.begin(), trackIds.end(), t.id) != trackIds.end();
    };

    EditScope editScope(*this, "Transpose song");

    // What each pattern clip plays before the keys move: one written in steps
    // of the key follows the key by itself, and must not be moved twice.
    std::map<std::string, std::vector<int>> patternsWere;
    for (const auto& t : tracks_)
        if (moves(t))
            for (const auto& c : t.clips)
                if (c.type == Clip::Type::Midi && !c.pattern.empty()) patternsWere[t.id + "/" + c.id] = pitchesOf(c.notes);

    // Keys, key changes and chords, on every clock.
    std::vector<std::string> clockIds;
    for (const auto& c : clocks_) clockIds.push_back(c.id);
    for (const auto& id : clockIds) {
        const ClockModel* c = findClockModel(id);
        if (!c) continue;
        const std::string scale = c->keyScale;
        const int root = c->keyRoot;
        auto changes = c->keyChanges;
        auto chords = c->chords;
        if (!scale.empty() && !setClockKey(id, wrap12(root + semitones), scale, error)) return -1;
        if (!changes.empty()) {
            for (auto& k : changes)
                if (!k.scale.empty()) k.root = wrap12(k.root + semitones);
            if (!setKeyChanges(id, std::move(changes), error)) return -1;
        }
        if (!chords.empty()) {
            for (auto& p : chords) {
                p.root = wrap12(p.root + semitones);
                if (p.bass >= 0) p.bass = wrap12(p.bass + semitones);
            }
            if (!setChords(id, std::move(chords), error)) return -1;
        }
    }

    // The notes. Linked clips share their notes, so one of each link is moved
    // and the rest follow it.
    int clips = 0;
    std::set<std::string> linksDone;
    for (auto& t : tracks_) {
        if (!moves(t)) continue;
        bool any = false;
        for (auto& c : t.clips) {
            if (c.type != Clip::Type::Midi || c.notes.empty()) continue;
            if (!c.link.empty() && !linksDone.insert(c.link).second) {
                ++clips;
                continue;
            }
            const auto was = patternsWere.find(t.id + "/" + c.id);
            if (was != patternsWere.end() && was->second != pitchesOf(c.notes)) {
                ++clips;  // its pattern followed the key
                continue;
            }
            if (transposeNotes(c.notes, {}, semitones) > 0) {
                any = true;
                ++clips;
            }
        }
        if (any) {
            pushClips(t);
            notify(SessionEvent::Kind::Clips, t.id);
        }
    }
    markDirty();
    return clips;
}

}  // namespace signalbox
