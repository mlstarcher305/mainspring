// A MIDI clip written from the chords along the track's clock.
#include "SessionInternal.h"

#include "signalbox/Quantize.h"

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

}  // namespace signalbox
