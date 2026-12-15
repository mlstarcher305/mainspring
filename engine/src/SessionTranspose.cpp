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

int Session::humanizeSong(double timing, float velocity, uint32_t seed, const std::vector<std::string>& trackIds, int& notes,
                          std::string& error) {
    notes = 0;
    if (!std::isfinite(timing) || !std::isfinite(velocity) || timing < 0.0 || timing > 0.25 || velocity < 0.0f || velocity > 0.5f ||
        (timing == 0.0 && velocity == 0.0f)) {
        error = "Starts move by up to a sixteenth (0.25) and velocities by up to 0.5, and one of the two is above 0";
        return -1;
    }
    for (const auto& id : trackIds)
        if (!findModel(id)) {
            error = "No track '" + id + "'";
            return -1;
        }
    // Worked out first, so a song with nothing to loosen takes no undo step.
    struct Change {
        std::string track, clip;
        std::vector<ClipNote> notes;
    };
    std::vector<Change> changes;
    std::set<std::string> linksDone;
    uint32_t turn = 0;
    for (const auto& t : tracks_) {
        if (!trackIds.empty() && std::find(trackIds.begin(), trackIds.end(), t.id) == trackIds.end()) continue;
        for (const auto& c : t.clips) {
            if (c.type != Clip::Type::Midi || c.notes.empty() || !c.pattern.empty()) continue;
            if (!c.link.empty() && !linksDone.insert(c.link).second) continue;
            auto loose = c.notes;
            // Each clip gets its own chances, or parts written alike would stay locked together.
            const int n = humanizeNotes(loose, {}, timing, velocity, seed + 7919u * turn++);
            if (n <= 0) continue;
            notes += n;
            changes.push_back({t.id, c.id, std::move(loose)});
        }
    }
    if (changes.empty()) return 0;
    EditScope editScope(*this, "Humanize song");
    for (auto& change : changes)
        editClipNotes(change.track, change.clip, "Humanize song", [&](std::vector<ClipNote>& now) {
            now = std::move(change.notes);
            return 1;
        });
    return static_cast<int>(changes.size());
}

int Session::swingSong(double swing, double grid, const std::vector<std::string>& trackIds, std::string& error) {
    if (!(swing >= 0.0 && swing <= Groove::kMaxSwing) || (grid != 0.5 && grid != 0.25)) {
        error = "Swing goes from 0 (straight) to 0.75, on eighths (0.5) or sixteenths (0.25)";
        return -1;
    }
    for (const auto& id : trackIds)
        if (!findModel(id)) {
            error = "No track '" + id + "'";
            return -1;
        }
    std::vector<std::string> changing;
    for (const auto& t : tracks_) {
        if (trackIds.empty() ? (t.kind != "midi" && t.kind != "trigger") : std::find(trackIds.begin(), trackIds.end(), t.id) == trackIds.end())
            continue;
        // Straight is straight on either grid.
        const bool same = swing == 0.0 ? !t.groove.active() : (t.groove.swing == swing && t.groove.grid == grid);
        if (!same) changing.push_back(t.id);
    }
    if (changing.empty()) return 0;
    EditScope editScope(*this, "Swing song");
    for (const auto& id : changing) setSwing(id, swing, grid);
    return static_cast<int>(changing.size());
}

}  // namespace signalbox
