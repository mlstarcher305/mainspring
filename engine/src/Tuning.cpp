// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Tuning.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>

namespace signalbox {

double Tuning::shift() const { return a4 == 440.0 ? 0.0 : 12.0 * std::log2(a4 / 440.0); }

namespace {
int floorDiv(int a, int n) { return a >= 0 ? a / n : -((-a + n - 1) / n); }
}  // namespace

bool Tuning::sounds(int key) const {
    if (key < firstKey || key > lastKey) return false;
    if (keys.empty()) return true;
    const int m = static_cast<int>(keys.size());
    const int d = key - root;
    return keys[static_cast<size_t>(d - floorDiv(d, m) * m)] >= 0;
}

double Tuning::scalePitch(int key) const {
    if (cents.empty() && keys.empty()) return key;
    // Which note of the scale the key plays, counted from the root's.
    int note = key - root;
    if (!keys.empty()) {
        const int m = static_cast<int>(keys.size());
        const int round = floorDiv(note, m);
        int at = note - round * m;
        while (at > 0 && keys[static_cast<size_t>(at)] < 0) --at;
        const int span = keysOctave > 0 ? keysOctave : (cents.empty() ? 12 : static_cast<int>(cents.size()));
        note = round * span + std::max(0, keys[static_cast<size_t>(at)]);
    }
    if (cents.empty()) return root + note;
    const int n = static_cast<int>(cents.size());
    const int period = floorDiv(note, n);
    const int degree = note - period * n;
    const double c = period * cents.back() + (degree == 0 ? 0.0 : cents[static_cast<size_t>(degree - 1)]);
    return root + c / 100.0;
}

std::string Tuning::keysProblem(const std::vector<int>& keys, int keysOctave) {
    if (keys.size() > static_cast<size_t>(kMaxKeys)) return "a keyboard map has at most " + std::to_string(kMaxKeys) + " keys";
    if (keysOctave < 0 || keysOctave > kMaxSteps) return "a keyboard map repeats from 1 to " + std::to_string(kMaxSteps) + " notes higher";
    bool any = keys.empty();
    for (int k : keys) {
        if (k < -1 || k >= kMaxSteps) return "each key of a keyboard map plays a note from 0 to " + std::to_string(kMaxSteps - 1) + ", or -1 for none";
        any = any || k >= 0;
    }
    if (!any) return "a keyboard map needs at least one key that plays";
    return {};
}

std::string Tuning::problem(const std::vector<double>& cents) {
    if (cents.empty()) return {};
    if (cents.size() > static_cast<size_t>(kMaxSteps)) return "a tuning has at most " + std::to_string(kMaxSteps) + " steps";
    double last = 0.0;
    for (double c : cents) {
        if (!std::isfinite(c) || c <= last) return "the steps of a tuning rise, each above the one before and above 0";
        last = c;
    }
    if (cents.back() > 12000.0) return "the period of a tuning is at most 12000 cents";
    return {};
}

std::vector<double> equalSteps(int steps, double period) {
    std::vector<double> out;
    for (int i = 1; i <= steps; ++i) out.push_back(period * i / steps);
    return out;
}

namespace {
double ratio(double a, double b) { return 1200.0 * std::log2(a / b); }

std::vector<TuningPreset> makePresets() {
    std::vector<TuningPreset> p;
    // Five-limit just intonation: the pure thirds and fifths of the root's major and minor keys.
    p.push_back({"just", "Just intonation",
                 {ratio(16, 15), ratio(9, 8), ratio(6, 5), ratio(5, 4), ratio(4, 3), ratio(45, 32), ratio(3, 2), ratio(8, 5),
                  ratio(5, 3), ratio(9, 5), ratio(15, 8), 1200.0}});
    // Pure fifths stacked from the root (E flat to G sharp).
    p.push_back({"pythagorean", "Pythagorean",
                 {ratio(2187, 2048), ratio(9, 8), ratio(32, 27), ratio(81, 64), ratio(4, 3), ratio(729, 512), ratio(3, 2),
                  ratio(6561, 4096), ratio(27, 16), ratio(16, 9), ratio(243, 128), 1200.0}});
    // Quarter-comma meantone: pure major thirds, narrow fifths.
    {
        const double fifth = 1200.0 * std::log2(std::pow(5.0, 0.25));
        auto at = [&](int fifths) {
            double c = std::fmod(fifths * fifth, 1200.0);
            if (c < 0) c += 1200.0;
            return c;
        };
        // C#, D, Eb, E, F, F#, G, G#, A, Bb, B as fifths from C.
        p.push_back({"meantone", "Quarter-comma meantone",
                     {at(7), at(2), at(-3), at(4), at(-1), at(6), at(1), at(8), at(3), at(-2), at(5), 1200.0}});
    }
    p.push_back({"werckmeister3", "Werckmeister III",
                 {90.225, 192.18, 294.135, 390.225, 498.045, 588.27, 696.09, 792.18, 888.27, 996.09, 1092.18, 1200.0}});
    p.push_back({"kirnberger3", "Kirnberger III",
                 {90.225, 193.157, 294.135, 386.314, 498.045, 590.224, 696.578, 792.18, 889.735, 996.09, 1088.269, 1200.0}});
    p.push_back({"5equal", "5 equal steps", equalSteps(5)});
    p.push_back({"7equal", "7 equal steps", equalSteps(7)});
    p.push_back({"19equal", "19 equal steps", equalSteps(19)});
    p.push_back({"22equal", "22 equal steps", equalSteps(22)});
    p.push_back({"24equal", "24 equal steps (quarter tones)", equalSteps(24)});
    p.push_back({"31equal", "31 equal steps", equalSteps(31)});
    p.push_back({"53equal", "53 equal steps", equalSteps(53)});
    // Thirteen equal steps to the "tritave" (3:1).
    p.push_back({"bohlen-pierce", "Bohlen-Pierce", equalSteps(13, ratio(3, 1))});
    return p;
}
}  // namespace

const std::vector<TuningPreset>& tuningPresets() {
    static const std::vector<TuningPreset> presets = makePresets();
    return presets;
}

const TuningPreset* findTuning(const std::string& id) {
    for (const auto& p : tuningPresets())
        if (id == p.id) return &p;
    return nullptr;
}

void Retuner::reset() {
    heldOn_.fill(0);
    sounding_.fill(0);
    used_.fill(0);
    rawBend_.fill(0.0f);
    detune_.fill(0.0f);
    counter_ = 0;
}

void Retuner::allNotesOff(std::vector<MidiEvent>& out) {
    for (uint8_t ch = 0; ch < 16; ++ch) {
        if (out.size() + 2 > out.capacity()) return;
        out.push_back({0, static_cast<uint8_t>(0xB0 | ch), 123, 0});
        out.push_back({0, static_cast<uint8_t>(0xE0 | ch), 0, 64});
    }
}

void Retuner::process(const std::vector<MidiEvent>& in, std::vector<MidiEvent>& out, const std::array<float, 128>& pitch,
                      float bendRange) {
    if (!(bendRange >= 1.0f)) bendRange = 48.0f;
    auto room = [&](size_t n) { return out.size() + n <= out.capacity(); };
    auto bend = [&](int offset, uint8_t ch, float semitones) {
        const float x = std::clamp(semitones / bendRange, -1.0f, 1.0f);
        const int v = std::clamp(static_cast<int>(std::lround(8192.0f + x * 8191.0f)), 0, 16383);
        out.push_back({offset, static_cast<uint8_t>(0xE0 | ch), static_cast<uint8_t>(v & 0x7F), static_cast<uint8_t>(v >> 7)});
    };
    auto keyOf = [&](uint8_t key, float& detune) {
        const float sounds = std::clamp(pitch[key & 0x7F], 0.0f, 127.0f);
        const int nearest = std::clamp(static_cast<int>(std::lround(sounds)), 0, 127);
        detune = sounds - static_cast<float>(nearest);
        return static_cast<uint8_t>(nearest);
    };
    for (const MidiEvent& e : in) {
        const uint8_t kind = e.status & 0xF0;
        const uint8_t ch = e.status & 0x0F;
        if (e.status >= 0xF0 || kind < 0x80) {
            if (room(1)) out.push_back(e);
            continue;
        }
        // A key the keyboard map leaves silent plays nothing: its note-on, note-off and pressure are dropped.
        if (kind <= 0xA0 && pitch[e.data1 & 0x7F] < 0.0f) continue;
        if (e.isNoteOn()) {
            float detune = 0.0f;
            const uint8_t key = keyOf(e.data1, detune);
            uint8_t to = ch;
            if (ch == 0) {
                // A channel of its own: one with nothing sounding if there is one, and of those (or of
                // all) the one left alone the longest.
                int pick = 1;
                for (int c = 2; c < 16; ++c) {
                    const bool freer = (sounding_[static_cast<size_t>(c)] == 0) != (sounding_[static_cast<size_t>(pick)] == 0)
                                           ? sounding_[static_cast<size_t>(c)] == 0
                                           : used_[static_cast<size_t>(c)] < used_[static_cast<size_t>(pick)];
                    if (freer) pick = c;
                }
                to = static_cast<uint8_t>(pick);
                // The same key again before its end: the first one ends.
                if (const uint8_t was = heldOn_[e.data1 & 0x7F]; was != 0 && room(1)) {
                    float ignored = 0.0f;
                    out.push_back({e.offset, static_cast<uint8_t>(0x80 | was), keyOf(e.data1, ignored), 0});
                    sounding_[was] = std::max(0, sounding_[was] - 1);
                }
                heldOn_[e.data1 & 0x7F] = to;
                rawBend_[to] = 0.0f;
            }
            if (!room(2)) continue;
            detune_[to] = detune;
            used_[to] = ++counter_;
            ++sounding_[to];
            bend(e.offset, to, rawBend_[to] + detune);
            out.push_back({e.offset, static_cast<uint8_t>(0x90 | to), key, e.data2});
        } else if (e.isNoteOff() || kind == 0xA0) {
            float ignored = 0.0f;
            const uint8_t key = keyOf(e.data1, ignored);
            uint8_t to = ch;
            if (ch == 0) {
                to = heldOn_[e.data1 & 0x7F];
                if (kind != 0xA0) heldOn_[e.data1 & 0x7F] = 0;
            }
            if (kind != 0xA0 && sounding_[to] > 0 && (ch != 0 || to != 0)) --sounding_[to];
            // A note-off for a key nothing holds (a "stop everything" sweep) goes out on channel 1 as it came.
            if (room(1)) out.push_back({e.offset, static_cast<uint8_t>(kind | to), key, e.data2});
        } else if (kind == 0xE0 && ch != 0) {
            // A note's own bend: the tuning's share rides along.
            rawBend_[ch] = static_cast<float>((e.data1 | (e.data2 << 7)) - 8192) / 8191.0f * bendRange;
            if (room(1)) bend(e.offset, ch, rawBend_[ch] + detune_[ch]);
        } else {
            if (room(1)) out.push_back(e);
        }
    }
}

bool parseScala(const std::string& text, Tuning& out, std::string& error) {
    std::istringstream in(text);
    std::string line;
    std::vector<std::string> lines;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto first = line.find_first_not_of(" \t");
        if (first != std::string::npos && line[first] == '!') continue;
        lines.push_back(first == std::string::npos ? std::string() : line.substr(first));
        if (lines.size() > static_cast<size_t>(Tuning::kMaxSteps) + 2) break;
    }
    // The description may be empty; the count comes on the line after it.
    if (lines.size() < 2) {
        error = "not a Scala file: it needs a description line and a count of notes";
        return false;
    }
    char* end = nullptr;
    const long count = std::strtol(lines[1].c_str(), &end, 10);
    if (end == lines[1].c_str() || count < 1 || count > Tuning::kMaxSteps) {
        error = "not a Scala file: the second line is the number of notes, from 1 to " + std::to_string(Tuning::kMaxSteps);
        return false;
    }
    if (lines.size() < static_cast<size_t>(count) + 2) {
        error = "the Scala file says " + std::to_string(count) + " notes but has " + std::to_string(lines.size() - 2);
        return false;
    }
    std::vector<double> cents;
    for (long i = 0; i < count; ++i) {
        // The pitch is the first word; anything after it is a comment.
        std::string word = lines[static_cast<size_t>(i) + 2];
        word = word.substr(0, word.find_first_of(" \t"));
        double value = 0.0;
        if (word.find('.') != std::string::npos) {
            value = std::strtod(word.c_str(), &end);
            if (end == word.c_str()) value = -1.0;
        } else {
            const auto slash = word.find('/');
            const double a = std::strtod(word.substr(0, slash).c_str(), &end);
            const double b = slash == std::string::npos ? 1.0 : std::strtod(word.substr(slash + 1).c_str(), nullptr);
            value = a > 0 && b > 0 ? 1200.0 * std::log2(a / b) : -1.0;
        }
        if (!(value > 0.0) || !std::isfinite(value)) {
            error = "note " + std::to_string(i + 1) + " of the Scala file (\"" + word + "\") is not a pitch above the root";
            return false;
        }
        cents.push_back(value);
    }
    error = Tuning::problem(cents);
    if (!error.empty()) {
        error = "the Scala file's notes must rise: " + error;
        return false;
    }
    out.cents = std::move(cents);
    out.name = lines[0].substr(0, 100);
    return true;
}

bool applyKeyboardMapping(const std::string& text, Tuning& tuning, std::string& error) {
    std::istringstream in(text);
    std::string line;
    std::vector<std::string> words;
    while (std::getline(in, line) && words.size() < 7 + static_cast<size_t>(Tuning::kMaxSteps)) {
        const auto first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos || line[first] == '!') continue;
        const auto last = line.find_first_of(" \t\r", first);
        words.push_back(line.substr(first, last == std::string::npos ? last : last - first));
    }
    if (words.size() < 7) {
        error = "not a keyboard mapping: it needs seven numbers (map size, first and last key, middle key, reference key, its frequency, the octave's step)";
        return false;
    }
    auto whole = [&](size_t i, long& out) {
        char* end = nullptr;
        out = std::strtol(words[i].c_str(), &end, 10);
        return end != words[i].c_str() && *end == 0;
    };
    long size = 0, middle = 0, reference = 0, first = 0, last = 127;
    char* end = nullptr;
    const double frequency = std::strtod(words[5].c_str(), &end);
    if (!whole(0, size) || !whole(3, middle) || !whole(4, reference) || end == words[5].c_str() || size < 0 || middle < 0 || middle > 127 ||
        reference < 0 || reference > 127 || !std::isfinite(frequency) || frequency <= 0.0) {
        error = "not a keyboard mapping: the map size, the middle and reference keys (0 to 127) and the frequency must be numbers";
        return false;
    }
    std::vector<int> keys;
    long octave = 0;
    // The range of keys that play. One that does not hold together (or is left as text) means every key.
    if (!whole(1, first) || !whole(2, last) || first < 0 || last > 127 || first > last) {
        first = 0;
        last = 127;
    }
    if (size != 0) {
        const long steps = tuning.cents.empty() ? 12 : static_cast<long>(tuning.cents.size());
        if (size > Tuning::kMaxKeys || words.size() < 7 + static_cast<size_t>(size)) {
            error = "this keyboard mapping says " + std::to_string(size) + " keys but lists " + std::to_string(words.size() - 7) +
                    "; a map has at most " + std::to_string(Tuning::kMaxKeys);
            return false;
        }
        if (!whole(6, octave) || octave < 1 || octave > Tuning::kMaxSteps) {
            error = "not a keyboard mapping: the octave's step must be a number from 1 to " + std::to_string(Tuning::kMaxSteps);
            return false;
        }
        bool straight = size == steps && octave == steps;
        for (long i = 0; i < size; ++i) {
            const std::string& word = words[7 + static_cast<size_t>(i)];
            long degree = -1;
            // An "x" is a key that plays nothing.
            if (word != "x" && word != "X" && (!whole(7 + static_cast<size_t>(i), degree) || degree < 0 || degree >= Tuning::kMaxSteps)) {
                error = "key " + std::to_string(i + 1) + " of the keyboard mapping (\"" + word + "\") is not a note of the scale or an x";
                return false;
            }
            straight = straight && degree == i;
            keys.push_back(static_cast<int>(degree));
        }
        if (straight) keys.clear();
        error = Tuning::keysProblem(keys, static_cast<int>(octave));
        if (!error.empty()) return false;
    }
    Tuning t = tuning;
    t.root = static_cast<int>(middle);
    t.keys = std::move(keys);
    t.keysOctave = t.keys.empty() ? 0 : static_cast<int>(octave);
    t.firstKey = static_cast<int>(first);
    t.lastKey = static_cast<int>(last);
    if (!t.sounds(static_cast<int>(reference))) {
        error = "the keyboard mapping's reference key plays no note, so it cannot set the pitch";
        return false;
    }
    // Where the reference key sits at 440, and where its frequency says it should.
    const double wanted = 69.0 + 12.0 * std::log2(frequency / 440.0);
    const double a4 = 440.0 * std::pow(2.0, (wanted - t.scalePitch(static_cast<int>(reference))) / 12.0);
    if (!std::isfinite(a4) || a4 < Tuning::kMinA4 || a4 > Tuning::kMaxA4) {
        error = "this keyboard mapping puts A at " + std::to_string(static_cast<int>(std::lround(a4))) + " Hz; concert pitch is from 380 to 480 Hz";
        return false;
    }
    // A reference that lands within a hundredth of a cent of 440 is 440.
    t.a4 = std::abs(1200.0 * std::log2(a4 / 440.0)) < 0.01 ? 440.0 : a4;
    tuning = std::move(t);
    return true;
}

}  // namespace signalbox
