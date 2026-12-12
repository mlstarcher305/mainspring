// The scales Signalbox knows by name: used by the Scale MIDI effect, by a
// clock's key and by editors that show which notes are in key.
#pragma once

#include <array>
#include <cstdint>
#include <string>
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
