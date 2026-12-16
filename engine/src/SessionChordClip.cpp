// A MIDI clip written from the chords along the track's clock.
#include "SessionInternal.h"

#include "signalbox/Quantize.h"
#include "signalbox/StarterBeats.h"

#include <cctype>

namespace signalbox {

std::string Session::clipFromChords(const std::string& trackId, ChordPart part, double from, double to,
                                    std::string& error, int variation) {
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
    std::vector<ClipNote> notes;
    if (part == ChordPart::BassKick) {
        // Where the kick drum hits: drum tracks on this clock, their clips as heard.
        std::vector<double> hits;
        for (const auto& t : tracks_) {
            if (t.clock != clock->id || t.id == trackId || transposesWithSong(t.id)) continue;
            for (const auto& c : t.clips) {
                if (c.type != Clip::Type::Midi || c.muted) continue;
                std::vector<ClipNote> played;
                std::vector<ClipControl> controls;
                heardContent(c, played, controls);
                for (const auto& n : played)
                    if ((n.pitch == 35 || n.pitch == 36) && c.start + n.start >= from - 1e-9 && c.start + n.start < to - 1e-9)
                        hits.push_back(c.start + n.start);
            }
        }
        if (hits.empty()) {
            error = "no kick drum plays in that stretch: add a beat on a drum track first";
            return {};
        }
        notes = bassOnHits(chords, from, to, std::move(hits));
    } else if (part == ChordPart::Answer || part == ChordPart::Harmony) {
        // The tune to answer or to sing under: the other pitched part on this clock that sits highest in the stretch.
        std::vector<ClipNote> tune;
        double highest = -1.0;
        for (const auto& t : tracks_) {
            if (t.clock != clock->id || t.id == trackId || !transposesWithSong(t.id)) continue;
            std::vector<ClipNote> sounding;
            double sum = 0.0;
            for (const auto& c : t.clips) {
                if (c.type != Clip::Type::Midi || c.muted) continue;
                std::vector<ClipNote> played;
                std::vector<ClipControl> controls;
                heardContent(c, played, controls);
                for (ClipNote n : played) {
                    n.start += c.start;
                    if (n.start < from - 1e-9 || n.start >= to - 1e-9) continue;
                    sum += n.pitch;
                    sounding.push_back(n);
                }
            }
            if (sounding.empty()) continue;
            const double mean = sum / static_cast<double>(sounding.size());
            if (mean > highest) {
                highest = mean;
                tune = std::move(sounding);
            }
        }
        if (tune.empty()) {
            error = "no other part plays in that stretch: write a melody first";
            return {};
        }
        if (part == ChordPart::Harmony) {
            notes = harmonyUnder(chords, from, to, tune);
        } else {
            std::vector<std::pair<double, double>> sounding;
            for (const auto& n : tune) sounding.emplace_back(n.start, n.start + n.length);
            notes = answerInRests(chords, from, to, std::move(sounding));
            if (notes.empty()) {
                error = "the highest part never rests for a beat or holds a long note in that stretch";
                return {};
            }
        }
    } else {
        // In 6/8, 9/8 and 12/8 the beat is a dotted quarter, and a tune and the rhythm parts move on those beats.
        const Meter meter = clock->map ? clock->map->meterAt(from) : Meter{};
        const bool dotted = meter.denominator == 8 && meter.numerator >= 6 && meter.numerator % 3 == 0;
        notes = notesFromChords(chords, from, to, part, bar, keyRoot, key ? key->mask : 0, variation, dotted ? 1.5 : 1.0);
    }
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
                      part == ChordPart::BassWalk || part == ChordPart::BassKick || part == ChordPart::BassOctaves;
    renameClip(trackId, id, part == ChordPart::Strum ? "Strum" : part == ChordPart::Pedal ? "Pedal note" : bass ? "Bass line" : part == ChordPart::Arpeggio ? "Arpeggio" : part == ChordPart::Melody ? "Melody" : part == ChordPart::Line ? "Line" : part == ChordPart::Answer ? "Answer" : part == ChordPart::Harmony ? "Harmony" : "Chords");
    return id;
}

namespace {
// What a style changes: the stock beat, the chord player's part and the bass's.
struct SongStyle {
    const char* id;
    const char* beat;
    ChordPart chords;
    const char* chordsId;
    ChordPart bass;
    const char* bassId;
    bool swung = false;  // the beat plays its eighths long-short, so the pitched tracks do too
    int beats = 4;  // 3: only for a clock in 3/4. 5: only in 5/4. 6: only in 6/8. 7: only in 7/8. 12: only in 12/8. 4: any other bar
};
const SongStyle kSongStyles[] = {
    {"rock", "Backbeat", ChordPart::Chords, "chords", ChordPart::BassFifths, "bassFifths"},
    {"ballad", "Half-time", ChordPart::Chords, "chords", ChordPart::Bass, "bass"},
    {"disco", "Disco", ChordPart::Offbeat, "offbeat", ChordPart::BassOctaves, "bassOctaves"},
    {"reggae", "One drop", ChordPart::Offbeat, "offbeat", ChordPart::Bass, "bass"},
    {"bossa", "Bossa nova", ChordPart::Stabs, "stabs", ChordPart::BassFifths, "bassFifths"},
    {"swing", "Ride swing", ChordPart::Stabs, "stabs", ChordPart::BassWalk, "bassWalk", true},
    {"house", "Four on the floor", ChordPart::Offbeat, "offbeat", ChordPart::BassOctaves, "bassOctaves"},
    {"hiphop", "Boom bap", ChordPart::Chords, "chords", ChordPart::Bass, "bass"},
    {"shuffle", "Shuffle", ChordPart::Stabs, "stabs", ChordPart::BassWalk, "bassWalk", true},
    {"motown", "Motown", ChordPart::Stabs, "stabs", ChordPart::BassFifths, "bassFifths"},
    {"funk", "Funk", ChordPart::Stabs, "stabs", ChordPart::BassOctaves, "bassOctaves"},
    {"reggaeton", "Dembow", ChordPart::Offbeat, "offbeat", ChordPart::Bass, "bass"},
    {"trap", "Trap", ChordPart::Chords, "chords", ChordPart::Bass, "bass"},
    {"waltz", "Waltz", ChordPart::Afterbeats, "afterbeats", ChordPart::Bass, "bass", false, 3},
    {"sixeight", "Six eight", ChordPart::Arpeggio, "arpeggio", ChordPart::Bass, "bass", false, 6},
    {"twelveeight", "Slow blues", ChordPart::Arpeggio, "arpeggio", ChordPart::Bass, "bass", false, 12},
    {"fivefour", "Five four", ChordPart::Stabs, "stabs", ChordPart::Bass, "bass", false, 5},
    {"seveneight", "Seven eight", ChordPart::Arpeggio, "arpeggio", ChordPart::Bass, "bass", false, 7},
};
// A waltz belongs in 3/4 and the six eight style in 6/8; the styles in four go on any bar that is not
// three quarters long.
bool styleFitsBar(const SongStyle& style, const Meter& meter) {
    const bool threeQuarters = std::abs(meter.quartersPerBar() - 3.0) < 1e-6;
    if (style.beats == 3) return threeQuarters && meter.denominator == 4;
    if (style.beats == 6) return threeQuarters && meter.denominator == 8;
    const bool twelveEight = meter.numerator == 12 && meter.denominator == 8;
    if (style.beats == 12) return twelveEight;
    const bool fiveFour = meter.numerator == 5 && meter.denominator == 4;
    if (style.beats == 5) return fiveFour;
    const bool sevenEight = meter.numerator == 7 && meter.denominator == 8;
    if (style.beats == 7) return sevenEight;
    return !threeQuarters && !twelveEight && !fiveFour && !sevenEight;
}
// What to say when a style does not fit the bar.
std::string styleMeterError(const SongStyle& style) {
    if (style.beats == 3) return "A waltz is three beats to the bar: set the meter to 3/4 first";
    if (style.beats == 6) return "The six eight style is six eighths to the bar: set the meter to 6/8 first";
    if (style.beats == 12) return "The slow blues is twelve eighths to the bar: set the meter to 12/8 first";
    if (style.beats == 5) return "The five four style is five beats to the bar: set the meter to 5/4 first";
    if (style.beats == 7) return "The seven eight style is seven eighths to the bar: set the meter to 7/8 first";
    return std::string("The ") + style.id + " style is four beats to the bar, and this song is in three, 5/4, 6/8, 7/8 or 12/8";
}
}  // namespace

namespace {
// A progression per style, each chord as semitones above the key's first note and the chord's suffix.
struct StockSong {
    const char* id;
    bool minor;
    int bpm;
    const char* verse;
    const char* chorus;
    const char* meter = "4/4";
};
const StockSong kStockSongs[] = {
    {"rock", false, 120, "0: 7: 9:m 5:", "5: 0: 7: 7:"},
    {"ballad", false, 72, "0: 9:m 5: 7:", "9:m 5: 0: 7:"},
    {"disco", true, 118, "0:m 5:m 10: 3:", "8: 10: 0:m 0:m"},
    {"reggae", false, 76, "0: 5: 0: 7:", "5: 7: 0: 0:"},
    {"bossa", false, 132, "0:maj7 9:m7 2:m7 7:7", "5:maj7 4:m7 2:m7 7:7"},
    {"swing", false, 140, "0: 9:m7 2:m7 7:7", "5: 5:m 0: 7:7"},
    {"house", true, 124, "0:m 8: 3: 10:", "8: 10: 0:m 0:m"},
    {"hiphop", true, 90, "0:m 0:m 8: 10:", "5:m 0:m 8: 7:"},
    {"shuffle", false, 100, "0:7 0:7 0:7 0:7 5:7 5:7 0:7 0:7 7:7 5:7 0:7 7:7", "0:7 0:7 0:7 0:7 5:7 5:7 0:7 0:7 7:7 5:7 0:7 7:7"},
    {"motown", false, 112, "0: 9:m 5: 7:", "0: 5: 7: 5:"},
    {"funk", true, 104, "0:m7 0:m7 5:7 5:7", "8:maj7 10:7 0:m7 0:m7"},
    {"reggaeton", true, 92, "0:m 8: 3: 10:", "5:m 0:m 8: 10:"},
    {"trap", true, 140, "0:m 0:m 8: 7:", "5:m 5:m 0:m 7:"},
    {"waltz", false, 96, "0: 9:m 5: 7:", "5: 7: 0: 0:", "3/4"},
    {"sixeight", false, 84, "0: 4:m 5: 7:", "9:m 5: 0: 7:", "6/8"},
    {"twelveeight", false, 90, "0:7 5:7 0:7 0:7 5:7 5:7 0:7 0:7 7:7 5:7 0:7 7:7", "0:7 5:7 0:7 0:7 5:7 5:7 0:7 0:7 7:7 5:7 0:7 7:7", "12/8"},
    {"fivefour", true, 152, "0:m 7:m7 0:m 7:m7", "8:maj7 10:7 0:m 0:m", "5/4"},
    {"seveneight", false, 126, "0: 5: 7: 5:", "9:m 5: 0: 7:", "7/8"},
};
// Two more progressions per style, for the second and third song from scratch. Key, tempo and meter are the style's.
struct OtherSong {
    const char* id;
    const char* verse;
    const char* chorus;
};
const OtherSong kOtherSongs[] = {
    {"rock", "0: 5: 7: 5:", "9:m 5: 0: 7:"},
    {"rock", "0: 10: 5: 0:", "5: 7: 0: 9:m"},
    {"ballad", "0: 7: 9:m 5:", "5: 7: 0: 9:m"},
    {"ballad", "0: 4:m 5: 7:", "2:m 7: 0: 9:m"},
    {"disco", "0:m 3: 10: 5:m", "8: 3: 10: 0:m"},
    {"disco", "0:m 10: 8: 10:", "5:m 10: 3: 8:"},
    {"reggae", "0: 0: 5: 7:", "9:m 5: 0: 7:"},
    {"reggae", "0: 2:m 0: 2:m", "5: 7: 0: 9:m"},
    {"bossa", "0:maj7 9:7 2:m7 7:7", "4:m7 9:7 2:m7 7:7"},
    {"bossa", "0:maj7 5:maj7 2:m7 7:7", "9:m7 2:m7 7:7 0:maj7"},
    {"swing", "0: 0:7 5: 5:m", "2:m7 7:7 0: 9:7"},
    {"swing", "0: 9:7 2:m7 7:7", "4:m7 9:7 2:m7 7:7"},
    {"house", "0:m 10: 8: 10:", "8: 3: 10: 0:m"},
    {"house", "0:m 5:m 8: 10:", "3: 10: 0:m 8:"},
    {"hiphop", "0:m 8: 3: 10:", "0:m 5:m 8: 7:"},
    {"hiphop", "0:m 10: 8: 7:", "5:m 0:m 3: 10:"},
    {"shuffle", "0:7 5:7 0:7 0:7 5:7 5:7 0:7 0:7 7:7 5:7 0:7 7:7", "0:7 5:7 0:7 0:7 5:7 5:7 0:7 0:7 7:7 5:7 0:7 7:7"},
    {"shuffle", "0:7 0:7 0:7 0:7 5:7 5:7 0:7 0:7 7:7 7:7 0:7 7:7", "0:7 0:7 0:7 0:7 5:7 5:7 0:7 0:7 7:7 7:7 0:7 7:7"},
    {"motown", "0: 5: 0: 7:", "9:m 2:m 5: 7:"},
    {"motown", "0: 4:m 5: 7:", "5: 7: 4:m 9:m"},
    {"funk", "0:m7 3: 5:7 0:m7", "5:m7 10:7 3:maj7 7:7"},
    {"funk", "0:m7 10: 8: 10:", "3: 10: 5:m7 7:7"},
    {"reggaeton", "0:m 10: 8: 7:", "8: 10: 0:m 0:m"},
    {"reggaeton", "0:m 5:m 8: 3:", "8: 3: 10: 0:m"},
    {"trap", "0:m 8: 0:m 10:", "8: 10: 0:m 0:m"},
    {"trap", "0:m 3: 8: 7:", "5:m 8: 0:m 7:"},
    {"waltz", "0: 5: 7: 0:", "9:m 2:m 7: 0:"},
    {"waltz", "0: 4:m 9:m 7:", "5: 0: 7: 0:"},
    {"sixeight", "0: 9:m 5: 7:", "5: 7: 0: 9:m"},
    {"sixeight", "0: 7: 9:m 5:", "2:m 7: 0: 0:"},
    {"twelveeight", "0:7 0:7 0:7 0:7 5:7 5:7 0:7 0:7 7:7 5:7 0:7 7:7", "0:7 0:7 0:7 0:7 5:7 5:7 0:7 0:7 7:7 5:7 0:7 7:7"},
    {"twelveeight", "0:7 5:7 0:7 0:7 5:7 5:7 0:7 9:7 2:m7 7:7 0:7 7:7", "0:7 5:7 0:7 0:7 5:7 5:7 0:7 9:7 2:m7 7:7 0:7 7:7"},
    {"fivefour", "0:m 5:m 10: 0:m", "8: 10: 3: 0:m"},
    {"fivefour", "0:m 8: 10: 0:m", "5:m 0:m 8: 7:"},
    {"seveneight", "0: 10: 5: 0:", "5: 7: 9:m 7:"},
    {"seveneight", "0: 9:m 5: 7:", "2:m 5: 0: 7:"},
};
}  // namespace

int Session::stockChartCount(const std::string& style) {
    int count = 0;
    for (const auto& s : kStockSongs) count += style == s.id ? 1 : 0;
    for (const auto& s : kOtherSongs) count += style == s.id ? 1 : 0;
    return count;
}

std::string Session::stockChart(const std::string& style, int root, std::string& error, int variation, bool bridge) {
    std::string lower;
    for (char ch : style) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (lower.empty()) lower = "rock";
    const StockSong* song = nullptr;
    std::string names;
    for (const auto& s : kStockSongs) {
        if (lower == s.id) song = &s;
        names += (names.empty() ? "" : ", ") + std::string(s.id);
    }
    if (!song) {
        error = "No style '" + style + "': the styles are " + names;
        return {};
    }
    if (root < -1 || root > 11) {
        error = "A key's first note is 0 (C) to 11 (B)";
        return {};
    }
    if (root < 0) root = song->minor ? 9 : 0;
    // A chart in a flat key is written with flats.
    const bool flats = keySpellsFlat(root, song->minor ? "minor" : "major");
    const auto named = [root, flats](const char* tokens) {
        std::vector<std::string> out;
        std::string word;
        for (const char* at = tokens;; ++at) {
            if (*at && *at != ' ') {
                word += *at;
                continue;
            }
            const auto colon = word.find(':');
            if (colon != std::string::npos)
                out.push_back(std::string(noteName(root + std::stoi(word.substr(0, colon)), flats)) + word.substr(colon + 1));
            word.clear();
            if (!*at) break;
        }
        return out;
    };
    // Four bars to a line; a four-bar progression is played twice to make a section.
    const auto rows = [](std::vector<std::string> chords, size_t from = 0, bool twice = true) {
        if (twice && chords.size() == 4) {
            const std::vector<std::string> again = chords;
            chords.insert(chords.end(), again.begin(), again.end());
        }
        std::string out;
        for (size_t i = from; i < chords.size(); ++i) out += chords[i] + ((i - from) % 4 == 3 || i + 1 == chords.size() ? "\n" : " | ");
        return out;
    };
    // The style's own progression first, then the others in turn; past the last it starts over.
    const char* verseTokens = song->verse;
    const char* chorusTokens = song->chorus;
    {
        std::vector<const OtherSong*> others;
        for (const auto& o : kOtherSongs)
            if (lower == o.id) others.push_back(&o);
        const int count = 1 + static_cast<int>(others.size());
        const int turn = ((variation % count) + count) % count;
        if (turn > 0) verseTokens = others[static_cast<size_t>(turn - 1)]->verse, chorusTokens = others[static_cast<size_t>(turn - 1)]->chorus;
    }
    const auto verse = named(verseTokens), chorus = named(chorusTokens);
    const std::string home = verse.front();
    std::string text = std::string(noteName(root, flats)) + (song->minor ? " Minor, " : " Major, ") + std::to_string(song->bpm) + " BPM, " + song->meter + "\n";
    text += "Intro:\n" + rows(verse, verse.size() - 4, false);
    for (int round = 0; round < 2; ++round) text += "Verse:\n" + rows(verse) + "Chorus:\n" + rows(chorus);
    // The longer form: eight bars that go somewhere else and a last chorus. 
    if (bridge && verse.size() == 4) text += "Bridge:\n" + rows(named(song->minor ? "8: 10: 5:m 7:" : "9:m 5: 2:m 7:")) + "Chorus:\n" + rows(chorus);
    // A blues takes a solo there instead: one more time round the twelve bars for the lead, then the last chorus.
    else if (bridge) text += "Solo:\n" + rows(verse) + "Chorus:\n" + rows(chorus);
    text += "Outro:\n" + home + " | " + home + "\n";
    return text;
}

int Session::songStyleBeats(const std::string& style) {
    for (const auto& s : kSongStyles)
        if (style == s.id) return s.beats;
    return 4;
}

bool Session::songStyleFitsMeter(const std::string& style, int numerator, int denominator) {
    for (const auto& s : kSongStyles)
        if (style == s.id) return numerator > 0 && denominator > 0 && styleFitsBar(s, Meter{numerator, denominator});
    return false;
}

std::string Session::songStyleForMeter(int numerator, int denominator) {
    if (numerator > 0 && denominator > 0)
        for (const auto& s : kSongStyles)
            if (s.beats != 4 && styleFitsBar(s, Meter{numerator, denominator})) return s.id;
    return "rock";
}

bool Session::songStyleSwings(const std::string& style) {
    for (const auto& s : kSongStyles)
        if (style == s.id) return s.swung;
    return false;
}

std::vector<std::string> Session::songStyles() {
    std::vector<std::string> out;
    for (const auto& s : kSongStyles) out.emplace_back(s.id);
    return out;
}

std::vector<Session::SongStyleInfo> Session::songStyleList() {
    std::vector<SongStyleInfo> out;
    for (const auto& s : kSongStyles) {
        SongStyleInfo i;
        i.id = s.id;
        i.beat = s.beat;
        i.chords = s.chordsId;
        i.bass = s.bassId;
        i.swung = s.swung;
        i.beats = s.beats;
        i.meter = "4/4";
        for (const auto& song : kStockSongs)
            if (i.id == song.id) {
                i.minor = song.minor;
                i.bpm = song.bpm;
                i.meter = song.meter;
            }
        out.push_back(std::move(i));
    }
    return out;
}

std::string Session::songStyleInUse(const std::string& clockId) const {
    for (const auto& t : state().tracks) {
        if (t.clock != clockId || !t.holdsType("midi")) continue;
        const TrackModel* m = findModel(t.id);
        if (!m) continue;
        for (const auto& c : m->clips)
            for (const auto& s : kSongStyles)
                if (c.type == Clip::Type::Midi && c.name == s.beat) return s.id;
    }
    return {};
}

int Session::restyleSong(const std::string& clockId, const std::string& style, std::vector<ChordPartClip>& changed,
                         std::string& error, bool tempo) {
    changed.clear();
    std::string lower;
    for (char ch : style) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    const SongStyle* how = nullptr;
    std::string names;
    for (const auto& s : kSongStyles) {
        if (lower == s.id) how = &s;
        names += (names.empty() ? "" : ", ") + std::string(s.id);
    }
    if (!how) {
        error = "No style '" + style + "': the styles are " + names;
        return -1;
    }
    const ClockModel* clock = findClockModel(clockId);
    if (!clock) {
        error = "No clock '" + clockId + "'";
        return -1;
    }
    if (clock->chords.empty()) {
        error = "The clock has no chords to play a style from";
        return -1;
    }
    {
        if (!styleFitsBar(*how, clock->map ? clock->map->meterAt(clock->chords.front().quarter) : Meter{})) {
            error = styleMeterError(*how);
            return -1;
        }
    }
    const std::string was = songStyleInUse(clockId);
    if (was == how->id) {
        error = std::string("The song already plays in the ") + how->id + " style";
        return -1;
    }
    const StarterBeat* stock = nullptr;
    for (const auto& b : kStarterBeats)
        if (!b.fill && std::string(b.name) == how->beat) stock = &b;
    const auto styleBeat = [](const std::string& name) {
        for (const auto& s : kSongStyles)
            if (name == s.beat) return true;
        return false;
    };
    // What to write, found before anything changes.
    struct Job {
        std::string track, clip;
        int what;  // 0 the beat, 1 the chords, 2 the bass
    };
    std::vector<Job> jobs;
    for (const auto& t : tracks_) {
        if (t.clock != clockId) continue;
        for (const auto& c : t.clips) {
            if (c.type != Clip::Type::Midi) continue;
            // A stock beat is a drum part whatever the track is called.
            if (styleBeat(c.name)) {
                if (stock && (!c.pattern.empty() || c.link.empty())) jobs.push_back({t.id, c.id, 0});
            } else if (!transposesWithSong(t.id)) {
                continue;
            } else if (c.pattern.empty() && c.link.empty() && c.loopLength == 0.0) {
                if (c.name == "Chords") jobs.push_back({t.id, c.id, 1});
                if (c.name == "Bass line") jobs.push_back({t.id, c.id, 2});
            }
        }
    }
    if (jobs.empty()) {
        error = "Nothing here is played in a style: no stock beat, and no clip named Chords or Bass line";
        return -1;
    }
    const auto kept = [](int pitch) { return (pitch >= 35 && pitch <= 40) || pitch == 49 || pitch == 57; };
    EditScope editScope(*this, "Song style");
    for (const auto& job : jobs) {
        TrackModel* m = findModel(job.track);
        Clip* c = nullptr;
        if (m)
            for (auto& x : m->clips)
                if (x.id == job.clip) c = &x;
        if (!c) continue;
        if (job.what == 0) {
            // A clip of plain notes was thinned or moved to the ride after it was written: the new beat gets the same.
            bool plain = c->pattern.empty(), simple = plain, ride = false, hats = false;
            for (const auto& n : c->notes) {
                simple = simple && kept(n.pitch);
                ride = ride || n.pitch == 51;
                hats = hats || n.pitch == 42 || n.pitch == 44;
            }
            ride = plain && ride && !hats && c->name != "Ride swing";
            const double bar = clock->map ? clock->map->meterAt(c->start).quartersPerBar() : 4.0;
            const double cycle = c->patternCycle > 0.0 ? c->patternCycle : bar;
            std::string ignored;
            if (plain) c->offset = 0.0;
            if (!setClipPattern(job.track, job.clip, stock->pattern, cycle, ignored)) continue;
            m = findModel(job.track);
            c = nullptr;
            if (m)
                for (auto& x : m->clips)
                    if (x.id == job.clip) c = &x;
            if (!c) continue;
            if (simple || ride) {
                std::vector<ClipNote> heard, notes;
                std::vector<ClipControl> controls;
                heardContent(*c, heard, controls);
                for (ClipNote n : heard) {
                    if (ride && (n.pitch == 42 || n.pitch == 44)) n.pitch = 51;
                    if (!simple || kept(n.pitch)) notes.push_back(n);
                }
                if (!notes.empty()) {
                    c->pattern.clear();
                    c->notes = std::move(notes);
                    c->controls = std::move(controls);
                    c->offset = 0.0;
                    c->loopLength = 0.0;
                }
            }
            c->name = stock->name;
            clipsChanged(*m);
            changed.push_back({job.track, job.clip, "beat"});
            continue;
        }
        const double from = c->start, to = c->start + c->length;
        int keyRoot = clock->keyRoot;
        const std::string* scale = &clock->keyScale;
        for (const auto& k : clock->keyChanges)
            if (k.quarter <= from + 1e-9) {
                keyRoot = k.root;
                scale = &k.scale;
            }
        const ScaleDef* key = scale->empty() ? nullptr : findScale(*scale);
        const Meter meter = clock->map ? clock->map->meterAt(from) : Meter{};
        const double bar = meter.quartersPerBar();
        const bool dotted = meter.denominator == 8 && meter.numerator >= 6 && meter.numerator % 3 == 0;
        auto notes = notesFromChords(clock->chords, from, to, job.what == 1 ? how->chords : how->bass, bar, keyRoot,
                                     key ? key->mask : 0, 0, dotted ? 1.5 : 1.0);
        if (notes.empty()) continue;  // no chord sounds under it
        c->notes = std::move(notes);
        c->offset = 0.0;  // a piece cut from a longer clip showed a window of it; the new notes start where it does
        clipsChanged(*m);
        changed.push_back({job.track, job.clip, job.what == 1 ? how->chordsId : how->bassId});
    }
    // The ride swings its eighths, so the pitched parts do too; leaving the style straightens them again.
    const bool toSwing = how->swung;
    if (toSwing != songStyleSwings(was)) {
        std::vector<std::string> ids;
        for (const auto& t : tracks_) {
            bool drums = false;
            for (const auto& w : changed) drums = drums || (w.track == t.id && w.part == "beat");
            if (t.clock != clockId || t.kind != "midi" || !transposesWithSong(t.id) || drums) continue;
            const bool swung = std::abs(t.groove.swing - 1.0 / 3.0) < 1e-6 && t.groove.grid == 0.5 && t.groove.active();
            if (toSwing ? !t.groove.active() : swung) ids.push_back(t.id);
        }
        std::string ignored;
        if (!ids.empty()) swingSong(toSwing ? 1.0 / 3.0 : 0.0, 0.5, ids, ignored);
    }
    if (changed.empty()) error = "No chord sounds under the parts";
    if (tempo && !changed.empty()) {
        const ClockModel* c = findClockModel(clockId);
        const bool own = c && c->linkedTo.empty() && c->tempoChanges.empty() && !c->baseRamp &&
                         clockId != sync_.midiClockIn && clockId != sync_.externalClock;
        for (const auto& song : kStockSongs)
            if (own && std::string(how->id) == song.id && std::abs(c->bpm - song.bpm) > 1e-9) setTempo(clockId, song.bpm);
    }
    return static_cast<int>(changed.size());
}

std::vector<Session::ChordPartClip> Session::partsFromChords(const std::string& clockId, double from, double to,
                                                            std::string& error, const std::string& beat, const std::string& style) {
    std::vector<ChordPartClip> written;
    const auto lowered = [](std::string text) {
        for (char& ch : text) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return text;
    };
    const SongStyle* how = &kSongStyles[0];
    if (!style.empty()) {
        how = nullptr;
        std::string names;
        for (const auto& s : kSongStyles) {
            if (lowered(style) == s.id) how = &s;
            names += (names.empty() ? "" : ", ") + std::string(s.id);
        }
        if (!how) {
            error = "no style '" + style + "': the styles are " + names;
            return written;
        }
    }
    const StarterBeat* stock = &kStarterBeats[1];
    for (const auto& b : kStarterBeats)
        if (!b.fill && std::string(b.name) == how->beat) stock = &b;
    if (!beat.empty()) {
        stock = nullptr;
        std::string names;
        for (const auto& b : kStarterBeats) {
            if (b.fill) continue;
            if (lowered(b.name) == lowered(beat)) stock = &b;
            names += (names.empty() ? "" : ", ") + std::string(b.name);
        }
        if (!stock) {
            error = "no stock beat '" + beat + "': the beats are " + names;
            return written;
        }
    }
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
    if (how->beats != 4 && !styleFitsBar(*how, clock->map ? clock->map->meterAt(from) : Meter{})) {
        error = styleMeterError(*how);
        return written;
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
    // A name claims a part; what is left is handed chords, an arpeggio and a melody in track order. The
    // strum and the slow line go only to tracks whose names ask for them.
    struct Role {
        ChordPart part;
        const char* id;
        std::vector<const char*> words;
        std::vector<const char*> second;  // names that take the part only when no first word did
        bool nameOnly = false;
        std::string track;
    };
    Role roles[] = {
        {how->chords, how->chordsId, {"keys", "piano", "chord", "rhodes"}, {"pad", "organ", "string", "choir"}},
        // When the style's own chord part is the arpeggio, the arpeggio player holds the chords instead.
        {how->chords == ChordPart::Arpeggio ? ChordPart::Chords : ChordPart::Arpeggio, how->chords == ChordPart::Arpeggio ? "chords" : "arpeggio",
         {"arp", "pluck", "harp", "kalimba"}, {}},
        {ChordPart::Melody, "melody", {"lead", "melody", "flute", "vocal", "voice"}, {}},
        {ChordPart::Strum, "strum", {"guitar", "strum", "ukulele", "banjo"}, {}, true},
        {ChordPart::Line, "line", {}, {"pad", "organ", "string", "choir"}, true},
    };
    std::vector<bool> used(pitched.size(), false);
    for (const bool second : {false, true})
        for (auto& role : roles)
            for (size_t i = 0; i < pitched.size(); ++i)
                if (!used[i] && role.track.empty() && named(pitched[i].second, second ? role.second : role.words))
                    role.track = pitched[i].first, used[i] = true;
    for (auto& role : roles)
        for (size_t i = 0; i < pitched.size(); ++i)
            if (!role.nameOnly && !used[i] && role.track.empty()) role.track = pitched[i].first, used[i] = true;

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
        const std::string id = clipFromChords(bass, how->bass, from, to, problem);
        if (!id.empty()) written.push_back({bass, id, how->bassId});
    }
    if (!drums.empty()) {
        // The beat starts on a bar line, so a stretch that starts inside a bar gets it from the next one.
        const double first = clock->map ? clock->map->nextBarAtOrAfter(from - 1e-6) : from;
        if (to > first + 1e-9) {
            const std::string id = addMidiClip(drums, first, to - first);
            std::string patternError;
            if (!id.empty() && setClipPattern(drums, id, stock->pattern, bar, patternError)) {
                renameClip(drums, id, stock->name);
                written.push_back({drums, id, "beat"});
            } else if (!id.empty()) {
                removeClip(drums, id);
            }
        }
    }
    if (written.empty()) error = problem.empty() ? "no empty track on this clock holds MIDI clips" : problem;
    return written;
}

std::string Session::addCountIn(const std::string& clockId, int bars, std::string& clip, std::string& error) {
    const ClockModel* clock = findClockModel(clockId);
    if (!clock) {
        error = "no clock '" + clockId + "'";
        return {};
    }
    if (bars != 1 && bars != 2) {
        error = "a count-in is 1 or 2 bars long";
        return {};
    }
    std::string drums;
    for (const auto& t : state().tracks) {
        if (t.clock != clockId || !t.holdsType("midi") || !drums.empty()) continue;
        std::string lower;
        for (char ch : t.name) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        bool kit = !transposesWithSong(t.id);
        for (const char* w : {"drum", "kit", "perc", "beat"}) kit = kit || lower.find(w) != std::string::npos;
        if (kit) drums = t.id;
    }
    if (drums.empty()) {
        error = "no drum track on this clock to count in on";
        return {};
    }
    // The clicks are the meter's own beats: three in 3/4, seven eighths in 7/8. A bar of dotted beats
    // counts those (four in 12/8), except 6/8, where two clicks say too little and the six eighths are counted.
    const Meter meter = clock->map ? clock->map->meterAt(0.0) : Meter{};
    const double bar = meter.quartersPerBar();
    const bool compound = meter.denominator == 8 && meter.numerator >= 6 && meter.numerator % 3 == 0;
    const int beats = std::max(1, compound && meter.numerator >= 9 ? meter.numerator / 3 : meter.numerator);
    const double seconds = secondsAt(clockId, bar * bars) - secondsAt(clockId, 0.0);
    EditScope editScope(*this, "Add a count-in");
    if (!insertTime(0.0, seconds, error)) return {};
    clip = addMidiClip(drums, 0.0, bar * bars);
    if (clip.empty()) {
        error = "the count-in could not be written";
        return {};
    }
    // Two bars count "one, two" and then "one two three four".
    const std::string every = "rim*" + std::to_string(beats);
    std::string text = every;
    if (bars == 2 && compound && meter.numerator == 6) text = "<rim*2 " + every + ">";  // the two dotted beats, then the eighths
    else if (bars == 2 && beats % 2 == 0) text = "<[rim ~]*" + std::to_string(beats / 2) + " " + every + ">";
    std::string patternError;
    if (!setClipPattern(drums, clip, text, bar, patternError)) {
        error = patternError;
        return {};
    }
    renameClip(drums, clip, "Count-in");
    return drums;
}

std::vector<Session::ChordPartClip> Session::addEnding(const std::string& clockId, int bars, std::string& error) {
    std::vector<ChordPartClip> written;
    const ClockModel* clock = findClockModel(clockId);
    if (!clock) {
        error = "no clock '" + clockId + "'";
        return written;
    }
    if (bars < 1 || bars > 8) {
        error = "an ending is 1 to 8 bars long";
        return written;
    }
    // The tracks that play, and where the last of their clips ends.
    struct Part {
        std::string id;
        bool drums = false, low = false;
    };
    std::vector<Part> parts;
    double last = -1.0;
    for (const auto& t : state().tracks) {
        if (t.clock != clockId || !t.holdsType("midi")) continue;
        const TrackModel* m = findModel(t.id);
        if (!m) continue;
        double sum = 0.0, end = -1.0;
        int count = 0;
        for (const auto& c : m->clips) {
            if (c.type != Clip::Type::Midi) continue;
            end = std::max(end, c.start + c.length);
            for (const auto& n : c.notes) sum += n.pitch, ++count;
        }
        if (end < 0.0) continue;
        last = std::max(last, end);
        std::string lower;
        for (char ch : t.name) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        bool drums = !transposesWithSong(t.id);
        for (const char* w : {"drum", "kit", "perc", "beat"}) drums = drums || lower.find(w) != std::string::npos;
        parts.push_back({t.id, drums, !drums && count > 0 && sum / count < 48.0});
    }
    if (parts.empty()) {
        error = "no track on this clock has MIDI clips to end";
        return written;
    }
    const double from = clock->map ? clock->map->nextBarAtOrAfter(last - 1e-6) : last;
    const double bar = clock->map ? clock->map->meterAt(from).quartersPerBar() : 4.0;
    const double length = bar * bars;
    // The home chord: the key's, else the first chord written.
    ChordPoint home{from, 0, "maj", -1};
    int keyRoot = clock->keyRoot;
    const std::string* scale = &clock->keyScale;
    for (const auto& k : clock->keyChanges)
        if (k.quarter <= from + 1e-9) {
            keyRoot = k.root;
            scale = &k.scale;
        }
    if (const ScaleDef* key = scale->empty() ? nullptr : findScale(*scale)) {
        home.root = keyRoot;
        home.type = ((key->mask >> 3) & 1) && !((key->mask >> 4) & 1) ? "min" : "maj";
    } else {
        const ChordPoint* first = nullptr;
        for (const auto& c : clock->chords) {
            const ChordDef* def = findChord(c.type);
            if (!first && def && def->mask != 0) first = &c;
        }
        if (!first) {
            error = "the clock has no key and no chords to end on: set a key or write a chord";
            return written;
        }
        home.root = first->root;
        home.type = first->type;
    }
    EditScope editScope(*this, "Add an ending");
    for (const auto& part : parts) {
        std::string id;
        if (part.drums) {
            id = addMidiClip(part.id, from, bar);
            std::string patternError;
            if (!id.empty() && !setClipPattern(part.id, id, "[bd,cr] ~ ~ ~", bar, patternError)) {
                removeClip(part.id, id);
                id.clear();
            }
        } else {
            // One bar as long as the ending, so the chord is struck once and held.
            const auto notes = notesFromChords({home}, from, from + length, part.low ? ChordPart::Bass : ChordPart::Chords, length);
            if (!notes.empty()) id = addMidiClip(part.id, from, length, notes);
        }
        if (id.empty()) continue;
        renameClip(part.id, id, "Ending");
        written.push_back({part.id, id, part.drums ? "hit" : part.low ? "bass" : "chord"});
    }
    if (written.empty()) error = "the ending could not be written";
    return written;
}

}  // namespace signalbox
