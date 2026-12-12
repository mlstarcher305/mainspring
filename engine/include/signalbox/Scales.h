// The scales Signalbox knows by name: used by the Scale MIDI effect, by a
// clock's key and by editors that show which notes are in key.
#pragma once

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

// Chords by name, for the chords along a clock.
struct ChordDef {
    const char* id;      // in files and the API, e.g. "m7"
    const char* name;    // in menus
    const char* suffix;  // after the root when written: "Cm7"
    uint16_t mask;       // bit n: n semitones above the root is a chord tone
};

inline constexpr std::array<ChordDef, 15> kChords = {{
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
    bool operator==(const ChordPoint&) const = default;
};

// As written on a chart: "F#m7", "N.C.".
inline std::string chordName(int root, std::string_view type) {
    const ChordDef* def = findChord(type);
    if (!def) return {};
    if (def->mask == 0) return def->suffix;
    return std::string(kNoteNames[static_cast<size_t>(((root % 12) + 12) % 12)]) + def->suffix;
}

// Reads a chord as written on a chart ("F#m7", "Bb", "Asus4", "N.C."): the
// root as a letter with an optional # or b, then the type. The usual other
// spellings are understood too (min, -, M7, +, sus, ...). False for anything
// else, slash chords included.
bool parseChordName(std::string_view text, int& root, std::string& type);

// Reads a line of chords into places along a clock. Bars are separated by
// "|" and the chords inside a bar share it evenly ("C Am | F G7" is two bars
// of two chords); without any "|" each chord gets a bar of its own. "%"
// holds the chord before it. `at` is where the first bar starts and
// `barQuarters` how long a bar is. Gives the chords and the quarter where
// the text ends; false with `error` naming the word that is not a chord.
bool parseChordText(std::string_view text, double at, double barQuarters, std::vector<ChordPoint>& chords, double& end,
                    std::string& error);

// nullptr for an id that is not a scale.
inline const ScaleDef* findScale(std::string_view id) {
    for (const auto& s : kScales)
        if (id == s.id) return &s;
    return nullptr;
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

}  // namespace signalbox
