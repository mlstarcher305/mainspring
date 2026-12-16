// The scales Signalbox knows by name: used by the Scale MIDI effect, by a
// clock's key and by editors that show which notes are in key.
#pragma once

#include <cmath>
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include <string_view>

namespace signalbox {

struct ScaleDef {
    const char* id;    // in files and the API, e.g. "harmonicMinor"
    const char* name;  // shown to people
    uint16_t mask;     // bit n: n semitones above the root is in the scale
};

namespace scale_detail {
constexpr uint16_t bits(std::initializer_list<int> steps) {
    uint16_t m = 0;
    for (int s : steps) m = static_cast<uint16_t>(m | (1u << s));
    return m;
}
}  // namespace scale_detail

// The order is the Scale effect's "scale" parameter: add new ones at the end.
inline constexpr std::array<ScaleDef, 14> kScales = {{
    {"major", "Major", scale_detail::bits({0, 2, 4, 5, 7, 9, 11})},
    {"minor", "Minor", scale_detail::bits({0, 2, 3, 5, 7, 8, 10})},
    {"dorian", "Dorian", scale_detail::bits({0, 2, 3, 5, 7, 9, 10})},
    {"phrygian", "Phrygian", scale_detail::bits({0, 1, 3, 5, 7, 8, 10})},
    {"lydian", "Lydian", scale_detail::bits({0, 2, 4, 6, 7, 9, 11})},
    {"mixolydian", "Mixolydian", scale_detail::bits({0, 2, 4, 5, 7, 9, 10})},
    {"harmonicMinor", "Harmonic minor", scale_detail::bits({0, 2, 3, 5, 7, 8, 11})},
    {"majorPentatonic", "Major pentatonic", scale_detail::bits({0, 2, 4, 7, 9})},
    {"minorPentatonic", "Minor pentatonic", scale_detail::bits({0, 3, 5, 7, 10})},
    {"blues", "Blues", scale_detail::bits({0, 3, 5, 6, 7, 10})},
    {"wholeTone", "Whole tone", scale_detail::bits({0, 2, 4, 6, 8, 10})},
    {"chromatic", "Chromatic", 0x0FFF},
    {"melodicMinor", "Melodic minor", scale_detail::bits({0, 2, 3, 5, 7, 9, 11})},
    {"locrian", "Locrian", scale_detail::bits({0, 1, 3, 5, 6, 8, 10})},
}};


inline constexpr std::array<const char*, 12> kNoteNames = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
inline constexpr std::array<const char*, 12> kFlatNoteNames = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};

// Whether a key is written with flats: F, Bb, Eb, Ab and Db when its scale has a major third, D, G, C, F,
// Bb and Eb when it has a minor one. Every other key, and no key (mask 0), is written with sharps.
inline constexpr bool keySpellsFlat(int root, uint16_t mask) {
    if (mask == 0 || mask == 0x0FFF) return false;
    const int r = ((root % 12) + 12) % 12;
    const bool minor = (mask & (1u << 3)) != 0 && (mask & (1u << 4)) == 0;
    return minor ? (r == 2 || r == 7 || r == 0 || r == 5 || r == 10 || r == 3) : (r == 5 || r == 10 || r == 3 || r == 8 || r == 1);
}

// A note's name, 0-11 or any pitch, with a flat or a sharp.
inline constexpr const char* noteName(int pitch, bool flats = false) {
    const auto at = static_cast<size_t>(((pitch % 12) + 12) % 12);
    return flats ? kFlatNoteNames[at] : kNoteNames[at];
}

// Chords by name, for the chords along a clock.
struct ChordDef {
    const char* id;      // in files and the API, e.g. "m7"
    const char* name;    // in menus
    const char* suffix;  // after the root when written: "Cm7"
    uint16_t mask;       // bit n: n semitones above the root is a chord tone
};

inline constexpr std::array<ChordDef, 29> kChords = {{
    {"maj", "Major", "", scale_detail::bits({0, 4, 7})},
    {"min", "Minor", "m", scale_detail::bits({0, 3, 7})},
    {"dim", "Diminished", "dim", scale_detail::bits({0, 3, 6})},
    {"aug", "Augmented", "aug", scale_detail::bits({0, 4, 8})},
    {"sus2", "Sus 2", "sus2", scale_detail::bits({0, 2, 7})},
    {"sus4", "Sus 4", "sus4", scale_detail::bits({0, 5, 7})},
    {"6", "Sixth", "6", scale_detail::bits({0, 4, 7, 9})},
    {"m6", "Minor sixth", "m6", scale_detail::bits({0, 3, 7, 9})},
    {"7", "Seventh", "7", scale_detail::bits({0, 4, 7, 10})},
    {"maj7", "Major seventh", "maj7", scale_detail::bits({0, 4, 7, 11})},
    {"m7", "Minor seventh", "m7", scale_detail::bits({0, 3, 7, 10})},
    {"m7b5", "Half diminished", "m7b5", scale_detail::bits({0, 3, 6, 10})},
    {"dim7", "Diminished seventh", "dim7", scale_detail::bits({0, 3, 6, 9})},
    {"9", "Ninth", "9", scale_detail::bits({0, 2, 4, 7, 10})},
    {"maj9", "Major ninth", "maj9", scale_detail::bits({0, 2, 4, 7, 11})},
    {"m9", "Minor ninth", "m9", scale_detail::bits({0, 2, 3, 7, 10})},
    {"add9", "Added ninth", "add9", scale_detail::bits({0, 2, 4, 7})},
    {"7sus4", "Seventh sus 4", "7sus4", scale_detail::bits({0, 5, 7, 10})},
    {"11", "Eleventh", "11", scale_detail::bits({0, 2, 4, 5, 7, 10})},
    {"m11", "Minor eleventh", "m11", scale_detail::bits({0, 2, 3, 5, 7, 10})},
    {"13", "Thirteenth", "13", scale_detail::bits({0, 2, 4, 7, 9, 10})},
    {"69", "Six nine", "6/9", scale_detail::bits({0, 2, 4, 7, 9})},
    {"7b9", "Seventh flat nine", "7b9", scale_detail::bits({0, 1, 4, 7, 10})},
    {"7#9", "Seventh sharp nine", "7#9", scale_detail::bits({0, 3, 4, 7, 10})},
    {"7#11", "Seventh sharp eleven", "7#11", scale_detail::bits({0, 4, 6, 7, 10})},
    {"7b13", "Seventh flat thirteen", "7b13", scale_detail::bits({0, 4, 7, 8, 10})},
    {"7b5", "Seventh flat five", "7b5", scale_detail::bits({0, 4, 6, 10})},
    {"7#5", "Seventh sharp five", "7#5", scale_detail::bits({0, 4, 8, 10})},
    // No chord from here on, until the next one.
    {"none", "No chord", "N.C.", 0},
}};

inline const ChordDef* findChord(std::string_view id) {
    for (const auto& c : kChords)
        if (id == c.id) return &c;
    return nullptr;
}

// A chord on a clock: from `quarter` until the next one.
struct ChordPoint {
    double quarter = 0.0;
    int root = 0;  // 0-11, C = 0
    std::string type = "maj";  // a ChordDef id
    // The note under the chord when it is not the root ("C/E" has 4), 0-11,
    // or -1 for none. It counts as a chord tone.
    int bass = -1;
    bool operator==(const ChordPoint&) const = default;
};

// As written on a chart: "F#m7", "C/E", "N.C.".
// With `flats` the black keys are written as flats ("Bbm7"), as a flat key's chart has them.
inline std::string chordName(int root, std::string_view type, int bass = -1, bool flats = false) {
    const ChordDef* def = findChord(type);
    if (!def) return {};
    if (def->mask == 0) return def->suffix;
    std::string name = std::string(noteName(root, flats)) + def->suffix;
    if (bass >= 0 && bass % 12 != ((root % 12) + 12) % 12) name += std::string("/") + noteName(bass, flats);
    return name;
}

// A chord's tones as bits above its root, the bass note of a slash chord
// included. 0 for "no chord" and for a type nobody knows.
inline uint16_t chordTones(const ChordPoint& c) {
    const ChordDef* def = findChord(c.type);
    if (!def || def->mask == 0) return 0;
    uint16_t mask = def->mask;
    if (c.bass >= 0) mask = static_cast<uint16_t>(mask | (1u << (((c.bass - c.root) % 12 + 12) % 12)));
    return mask;
}

// Reads a chord as written on a chart ("F#m7", "Bb", "Asus4", "C/E",
// "N.C."): the root as a letter with an optional # or b, then the type, then
// for a slash chord "/" and the bass note. The usual other spellings are
// understood too (min, -, M7, +, sus, ...). `bass` is -1 without a slash.
// False for anything else.
bool parseChordName(std::string_view text, int& root, std::string& type, int& bass);
// The same for callers with no use for a bass note: a slash chord is false.
bool parseChordName(std::string_view text, int& root, std::string& type);

// Reads a line of chords into places along a clock. Bars are separated by
// "|" and the chords inside a bar share it evenly ("C Am | F G7" is two bars
// of two chords); without any "|" each chord gets a bar of its own. "%"
// holds the chord before it. `at` is where the first bar starts and
// `barQuarters` how long a bar is. Gives the chords and the quarter where
// the text ends; false with `error` naming the word that is not a chord.
// A word that is not a chord name may be a chord's place in a key instead
// when `keyRoot` is 0..11: a Roman numeral ("I", "vi", "V7", "bVII",
// "iiø7") or a number ("1", "6m", "5sus4"), read with parseChordNumeral.
bool parseChordText(std::string_view text, double at, double barQuarters, std::vector<ChordPoint>& chords, double& end,
                    std::string& error, int keyRoot = -1, uint16_t scaleMask = 0);

// A chord written as its place in a key, the other way round from
// chordNumeral: "V7" in C major is G7, "vi" is A minor, "bVII" is B flat,
// "iiø7" is D half diminished. The steps are those of the key's own scale
// when it has seven notes and of the major scale otherwise; "b" or "#" in
// front moves the root a semitone. Small letters make the chord minor (or
// diminished with a "°", "dim" or "ø" after them); what follows the numeral is a
// chord type as parseChordName reads it. Numbers work too: "1", "4", "6m",
// "5sus4", "2m7". False for anything else, slash chords included.
bool parseChordNumeral(std::string_view text, int keyRoot, uint16_t scaleMask, int& root, std::string& type);

// nullptr for an id that is not a scale.
inline const ScaleDef* findScale(std::string_view id) {
    for (const auto& s : kScales)
        if (id == s.id) return &s;
    return nullptr;
}

// The same for a scale by its id; an id that is not a scale is "no key".
inline bool keySpellsFlat(int root, std::string_view scale) {
    const ScaleDef* def = findScale(scale);
    return def && keySpellsFlat(root, def->mask);
}

// A key as written: "Bb Major", "F# Minor". Empty for an id that is not a scale.
inline std::string keyName(int root, std::string_view scale) {
    const ScaleDef* def = findScale(scale);
    return def ? std::string(noteName(root, keySpellsFlat(root, def->mask))) + " " + def->name : std::string();
}

// Is `pitch` one of the notes of the scale `mask` on `root`? A mask of 0
// means "no key": every note is.
inline bool inScale(int pitch, int root, uint16_t mask) {
    return mask == 0 || ((mask >> (((pitch - root) % 12 + 12) % 12)) & 1);
}

// The nearest note of the scale (ties go down).
inline int toScale(int pitch, int root, uint16_t mask) {
    if (mask == 0) return pitch;
    for (int d = 0; d <= 6; ++d) {
        if (pitch - d >= 0 && inScale(pitch - d, root, mask)) return pitch - d;
        if (pitch + d <= 127 && inScale(pitch + d, root, mask)) return pitch + d;
    }
    return pitch;
}

// The chords a key offers: one on each step of a seven-note scale, built in
// thirds from the notes of the scale (C major gives C, Dm, Em, F, G, Am,
// Bdim; with `sevenths`, Cmaj7, Dm7, Em7, Fmaj7, G7, Am7, Bm7b5). A step
// whose stack is not a chord in the list is left out, and so is every step
// of a scale that does not have seven notes. `quarter` holds the step, from 1.
inline std::vector<ChordPoint> chordsOfKey(int root, uint16_t scaleMask, bool sevenths = false) {
    std::vector<ChordPoint> out;
    std::vector<int> steps;
    for (int i = 0; i < 12; ++i)
        if ((scaleMask >> i) & 1) steps.push_back(i);
    if (steps.size() != 7) return out;
    for (int d = 0; d < 7; ++d) {
        uint16_t mask = 0;
        for (int k = 0; k < (sevenths ? 4 : 3); ++k) {
            const int at = d + 2 * k;
            const int above = (steps[static_cast<size_t>(at % 7)] + 12 * (at / 7) - steps[static_cast<size_t>(d)]) % 12;
            mask = static_cast<uint16_t>(mask | (1u << above));
        }
        for (const auto& def : kChords)
            if (def.mask == mask) {
                ChordPoint p;
                p.quarter = d + 1;
                p.root = (((root + steps[static_cast<size_t>(d)]) % 12) + 12) % 12;
                p.type = def.id;
                out.push_back(p);
                break;
            }
    }
    return out;
}

// A chord's place in a key, as a Roman numeral: G7 in C major is "V7", A minor
// "vi", Bb "bVII". The numeral counts the steps of the key's own scale when it
// has seven notes (so in A minor, C is "III"), and of the major scale
// otherwise; a root between two steps is the step above it flattened, or
// sharpened from the step below when nothing lies above. Small letters when
// the chord has a minor third and no major one. Empty for "no chord" and
// unknown types. `inKey`, when given, says whether every tone of the chord
// (and a slash chord's bass note) is a note of the scale.
inline std::string chordNumeral(const ChordPoint& chord, int keyRoot, uint16_t scaleMask, bool* inKey = nullptr) {
    const ChordDef* def = findChord(chord.type);
    if (!def || def->mask == 0) return {};
    std::vector<int> steps;
    for (int i = 0; i < 12; ++i)
        if ((scaleMask >> i) & 1) steps.push_back(i);
    if (steps.size() != 7) steps = {0, 2, 4, 5, 7, 9, 11};
    const int above = (((chord.root - keyRoot) % 12) + 12) % 12;
    static constexpr const char* kUpper[] = {"I", "II", "III", "IV", "V", "VI", "VII"};
    static constexpr const char* kLower[] = {"i", "ii", "iii", "iv", "v", "vi", "vii"};
    int degree = -1;
    std::string accidental;
    for (int d = 0; d < 7; ++d)
        if (steps[static_cast<size_t>(d)] == above) degree = d;
    for (int d = 0; d < 7 && degree < 0; ++d)
        if (steps[static_cast<size_t>(d)] == above + 1) {
            degree = d;
            accidental = "b";
        }
    for (int d = 0; d < 7 && degree < 0; ++d)
        if (steps[static_cast<size_t>(d)] == above - 1) {
            degree = d;
            accidental = "#";
        }
    if (degree < 0) return {};
    const bool minor = (def->mask & (1u << 3)) && !(def->mask & (1u << 4));
    std::string_view type = def->id, suffix = def->suffix;
    if (type == "dim") suffix = "\xC2\xB0";             // the degree sign
    else if (type == "dim7") suffix = "\xC2\xB0" "7";
    else if (type == "m7b5") suffix = "\xC3\xB8" "7";   // o with a stroke: half diminished
    else if (type == "aug") suffix = "+";
    else if (minor && !suffix.empty() && suffix.front() == 'm') suffix.remove_prefix(1);
    if (inKey) {
        uint16_t tones = 0;
        for (int n = 0; n < 12; ++n)
            if (def->mask & (1u << n)) tones = static_cast<uint16_t>(tones | (1u << ((above + n) % 12)));
        if (chord.bass >= 0) tones = static_cast<uint16_t>(tones | (1u << ((((chord.bass - keyRoot) % 12) + 12) % 12)));
        *inKey = (tones & ~scaleMask) == 0;
    }
    return accidental + (minor ? kLower : kUpper)[degree] + std::string(suffix);
}

// The chords from `from` (a quarter) on, spread out or pulled together around
// it: with factor 2 each lasts twice as long, with 0.5 half as long. Chords
// before `from` stay. Returns how many moved.
inline int scaleChordTimes(std::vector<ChordPoint>& chords, double from, double factor) {
    if (!(factor > 0.0)) return 0;
    int moved = 0;
    for (auto& c : chords)
        if (c.quarter > from + 1e-9) {
            const double to = from + (c.quarter - from) * factor;
            if (to != c.quarter) ++moved;
            c.quarter = to;
        }
    return moved;
}

// Pushed chords: each chord that starts on a whole quarter after `from` and
// before `to` comes in `by` quarters early (an eighth with 0.5), the way a
// band anticipates a change. A chord already off the beat stays, so doing it
// twice changes nothing more, and so does one that would land on or before
// the chord ahead of it. With `by` 0 the chords in the stretch that are off
// the beat go to the next whole quarter instead, unless a chord is there.
// Returns how many moved.
inline int pushChords(std::vector<ChordPoint>& chords, double from, double to, double by) {
    int moved = 0;
    for (size_t i = 0; i < chords.size(); ++i) {
        ChordPoint& c = chords[i];
        if (!(c.quarter > from + 1e-9) || !(c.quarter < to - 1e-9)) continue;
        const bool onBeat = std::abs(c.quarter - std::round(c.quarter)) < 1e-6;
        if (by > 0.0) {
            const double at = c.quarter - by;
            if (!onBeat || at < 0.0 || (i > 0 && at <= chords[i - 1].quarter + 1e-9)) continue;
            c.quarter = at;
            ++moved;
        } else if (!onBeat) {
            const double at = std::ceil(c.quarter - 1e-9);
            if (i + 1 < chords.size() && at >= chords[i + 1].quarter - 1e-9) continue;
            c.quarter = at;
            ++moved;
        }
    }
    return moved;
}

// The chords that start in [from, to) made plainer or richer: `level` 0
// turns each into its triad, 1 gives it a seventh, 2 a ninth. With a key
// (`mask` not 0) the seventh and the ninth are the key's own, so in C major
// C becomes Cmaj7, G becomes G7 and E minor stays a seventh when a ninth is
// asked for, its ninth being outside the key. Without one a major chord
// gets a major seventh, a minor chord a minor seventh, and a chord that
// already has a seventh keeps its kind. Suspended and augmented chords and
// "no chord" are left alone; a bass note stays. Returns how many changed.
inline int colourChords(std::vector<ChordPoint>& chords, double from, double to, int level, int root = 0, uint16_t mask = 0) {
    int changed = 0;
    for (auto& c : chords) {
        if (c.quarter < from - 1e-9 || c.quarter >= to - 1e-9) continue;
        const ChordDef* def = findChord(c.type);
        if (!def || def->mask == 0) continue;
        const auto has = [&](int semitones) { return (def->mask >> semitones) & 1; };
        const bool major = has(4), minor = has(3) && !has(4);
        if ((!major && !minor) || (has(8) && !has(7))) continue;
        const bool diminished = minor && has(6) && !has(7);
        const auto inKey = [&](int semitones) { return mask != 0 && ((mask >> ((((c.root + semitones - root) % 12) + 12) % 12)) & 1); };
        // The seventh: the chord's own, else the key's, else the usual one for the triad.
        bool majorSeventh = major;
        if (has(10)) majorSeventh = false;
        else if (has(11)) majorSeventh = true;
        else if (mask != 0 && (inKey(10) || inKey(11))) majorSeventh = inKey(11) && !inKey(10);
        if (minor) majorSeventh = false;
        const bool ninth = level >= 2 && !diminished && (mask == 0 || inKey(2));
        std::string type;
        if (level <= 0) type = diminished ? "dim" : minor ? "min" : "maj";
        else if (diminished) type = "m7b5";
        else if (minor) type = ninth ? "m9" : "m7";
        else if (majorSeventh) type = ninth ? "maj9" : "maj7";
        else type = ninth ? "9" : "7";
        if (type != c.type) {
            c.type = type;
            ++changed;
        }
    }
    return changed;
}

// A bass line that moves by step: among the chords that start in [from, to),
// one whose root leaps from the bass note before it gets its third or its
// fifth in the bass when that note lies a step (one or two semitones) from
// the bass note before and from the bass note after, as C G Am becomes
// C G/B Am. Chords that already connect, and those no inversion helps, are
// left alone. With `roots` every bass note in the stretch is taken away
// instead. Returns how many chords changed.
inline int stepBass(std::vector<ChordPoint>& chords, double from, double to, bool roots = false) {
    const auto apart = [](int a, int b) {
        const int d = (((a - b) % 12) + 12) % 12;
        return d < 12 - d ? d : 12 - d;
    };
    const auto sounds = [](const ChordPoint& c) {
        const ChordDef* def = findChord(c.type);
        return def && def->mask != 0;
    };
    const auto bassOf = [](const ChordPoint& c) { return (((c.bass >= 0 ? c.bass : c.root) % 12) + 12) % 12; };
    int changed = 0;
    for (size_t i = 0; i < chords.size(); ++i) {
        ChordPoint& c = chords[i];
        if (c.quarter < from - 1e-9 || c.quarter >= to - 1e-9 || !sounds(c)) continue;
        if (roots) {
            if (c.bass >= 0) c.bass = -1, ++changed;
            continue;
        }
        if (i == 0 || i + 1 >= chords.size() || !sounds(chords[i - 1]) || !sounds(chords[i + 1]) || c.bass >= 0) continue;
        const int before = bassOf(chords[i - 1]), after = bassOf(chords[i + 1]);
        if (apart(before, c.root) <= 2) continue;
        const ChordDef* def = findChord(c.type);
        for (int tone : {4, 3, 7, 6, 8}) {
            if (!((def->mask >> tone) & 1)) continue;
            const int note = (c.root + tone) % 12;
            const int toBefore = apart(before, note), toAfter = apart(note, after);
            if (toBefore >= 1 && toBefore <= 2 && toAfter >= 1 && toAfter <= 2) {
                c.bass = note;
                ++changed;
                break;
            }
        }
    }
    return changed;
}

// Chords that can stand in for one: its relative, the same root in the other
// mode, a suspension, a seventh, the plain triad, the chord a tritone away for
// a dominant. `what` says which, for a menu. The bass note is dropped.
struct ChordSwap {
    const char* what = "";
    int root = 0;
    std::string type;
};
inline std::vector<ChordSwap> chordSwaps(const ChordPoint& chord) {
    std::vector<ChordSwap> out;
    const ChordDef* def = findChord(chord.type);
    if (!def || def->mask == 0) return out;
    const auto has = [&](int step) { return (def->mask & (1u << step)) != 0; };
    const bool major = has(4), minor = has(3) && !has(4), flatFive = has(6) && !has(7);
    const bool seventh = has(10), majorSeventh = has(11);
    const bool dominant = major && seventh;
    const int root = ((chord.root % 12) + 12) % 12;
    const auto add = [&](const char* what, int r, const char* type) {
        r = ((r % 12) + 12) % 12;
        if (r == root && chord.type == type) return;
        for (const auto& o : out)
            if (o.root == r && o.type == type) return;
        out.push_back({what, r, type});
    };
    if (major && !dominant) add("relative minor", root + 9, seventh || majorSeventh || has(9) ? "m7" : "min");
    if (minor && !flatFive) add("relative major", root + 3, seventh ? "maj7" : "maj");
    if (major && !dominant) add("minor on the same root", root, majorSeventh ? "m7" : "min");
    if (minor && !flatFive) add("major on the same root", root, seventh ? "maj7" : "maj");
    if (dominant) add("tritone substitute", root + 6, "7");
    if (major || minor) add("suspended", root, seventh ? "7sus4" : "sus4");
    if (!seventh && !majorSeventh) {
        if (major) {
            add("with a major seventh", root, "maj7");
            add("with a seventh", root, "7");
        } else if (minor) add("with a seventh", root, flatFive ? "m7b5" : "m7");
    } else {
        if (chord.type == "7") add("with a ninth", root, "9");
        if (chord.type == "maj7") add("with a ninth", root, "maj9");
        if (chord.type == "m7") add("with a ninth", root, "m9");
    }
    add("plain", root, major ? (has(8) && !has(7) ? "aug" : "maj") : minor ? (flatFive ? "dim" : "min") : chord.type.c_str());
    return out;
}

// The dominant seventh that leads into `next`, placed half way between
// `chord` and it (`chord` is an index; the next chord must exist and be a
// chord). Returns the index of the new chord, or -1 when there is no next
// chord, no room (under a quarter) or `chord` is already a dominant seventh
// on that root.
inline int leadIntoNext(std::vector<ChordPoint>& chords, size_t chord) {
    if (chord + 1 >= chords.size()) return -1;
    const ChordPoint next = chords[chord + 1];
    const ChordDef* def = findChord(next.type);
    if (!def || def->mask == 0) return -1;
    const double span = next.quarter - chords[chord].quarter;
    if (span < 1.0 - 1e-9) return -1;
    ChordPoint lead;
    lead.quarter = chords[chord].quarter + span / 2.0;
    lead.root = (((next.root + 7) % 12) + 12) % 12;
    lead.type = "7";
    // A dominant on that root already leads there, whatever its extensions.
    const ChordDef* here = findChord(chords[chord].type);
    if (here && chords[chord].root == lead.root && (here->mask & (1u << 4)) && (here->mask & (1u << 10))) return -1;
    chords.insert(chords.begin() + static_cast<long>(chord) + 1, lead);
    return static_cast<int>(chord) + 1;
}

// The chords of [from, to) again and again from `to` up to `until` (all in
// quarters), over what was there. The chord sounding at `from` opens each
// pass, and the chord that sounded at `until` is put back there when the
// passes covered it. Returns how many chords were added, 0 when the stretch
// holds no chord or `until` is not after `to`.
inline int repeatChords(std::vector<ChordPoint>& chords, double from, double to, double until) {
    if (!(to > from + 1e-9) || !(until > to + 1e-9)) return 0;
    std::sort(chords.begin(), chords.end(), [](const ChordPoint& a, const ChordPoint& b) { return a.quarter < b.quarter; });
    std::vector<ChordPoint> pass;
    const ChordPoint* opening = nullptr;
    const ChordPoint* closing = nullptr;
    for (const auto& c : chords) {
        if (c.quarter < from + 1e-9) opening = &c;
        if (c.quarter < until + 1e-9) closing = &c;
        if (c.quarter > from + 1e-9 && c.quarter < to - 1e-9) pass.push_back(c);
    }
    if (opening) {
        ChordPoint first = *opening;
        first.quarter = from;
        pass.insert(pass.begin(), first);
    }
    if (pass.empty()) return 0;
    for (auto& c : pass) c.quarter -= from;
    // What sounded at `until` when the passes are about to cover where it started.
    std::vector<ChordPoint> back;
    if (closing && closing->quarter > to - 1e-9 && closing->quarter < until - 1e-9) {
        back.push_back(*closing);
        back[0].quarter = until;
    }
    chords.erase(std::remove_if(chords.begin(), chords.end(),
                                [&](const ChordPoint& c) { return c.quarter > to - 1e-9 && c.quarter < until - 1e-9; }),
                 chords.end());
    int added = 0;
    for (double base = to; base < until - 1e-9; base += to - from)
        for (ChordPoint c : pass) {
            c.quarter += base;
            if (c.quarter < until - 1e-9) {
                chords.push_back(c);
                ++added;
            }
        }
    for (const auto& c : back) chords.push_back(c);
    std::sort(chords.begin(), chords.end(), [](const ChordPoint& a, const ChordPoint& b) { return a.quarter < b.quarter; });
    return added;
}

// Stock chord progressions, written as steps of the key (1 to 7), a bar each.
// Content: add a line to add one. A name is shown as it is; without one the
// menu shows the chords themselves.
struct Progression {
    const char* name;  // "" to show the chords
    std::vector<int> steps;
    bool sevenths = false;
};

inline const std::vector<Progression>& progressions() {
    static const std::vector<Progression> list = {
        {"", {1, 5, 6, 4}},
        {"", {1, 6, 4, 5}},
        {"", {6, 4, 1, 5}},
        {"", {1, 4, 5, 4}},
        {"", {1, 7, 6, 5}},
        {"", {2, 5, 1, 6}, true},
        {"", {1, 6, 2, 5}, true},
        {"", {1, 4, 6, 5}},
        {"", {6, 5, 4, 5}},
        {"", {4, 1, 5, 6}},
        {"", {6, 2, 5, 1}, true},
        {"", {4, 5, 3, 6}, true},
        {"Canon", {1, 5, 6, 3, 4, 1, 4, 5}},
        {"Twelve-bar blues", {1, 1, 1, 1, 4, 4, 1, 1, 5, 4, 1, 5}},
    };
    return list;
}

// A progression in a key, as the chord text writeChords reads: "C | G | Am | F".
// Empty when the key does not offer a chord on one of its steps.
inline std::string progressionText(const Progression& progression, int root, uint16_t scaleMask) {
    const auto offered = chordsOfKey(root, scaleMask, progression.sevenths);
    std::string text;
    for (const int step : progression.steps) {
        const ChordPoint* chord = nullptr;
        for (const auto& c : offered)
            if (static_cast<int>(c.quarter + 0.5) == step) chord = &c;
        if (!chord) return {};
        if (!text.empty()) text += " | ";
        text += chordName(chord->root, chord->type);
    }
    return text;
}

}  // namespace signalbox
