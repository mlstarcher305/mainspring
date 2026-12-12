// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "signalbox/Processor.h"

namespace signalbox {

// A tuning: where each key of the keyboard sounds, when it is not the usual
// twelve equal steps to the octave.
//
// `cents` are the steps of one period above the root, rising, in cents; the
// last one is the period itself (1200 for an octave). So twelve equal steps
// are {100, 200, ... 1200}, and a scale with N entries repeats every N keys:
// a tuning with 19 steps puts an octave 19 keys apart. This is how Scala
// (.scl) files describe a scale, and parseScala() reads them.
//
// `root` is the key (0-127, 60 = middle C) that keeps its usual pitch; the
// scale is laid out from there in both directions.
struct Tuning {
    std::string name;           // a preset's id, a Scala file's description, or anything; only shown
    std::vector<double> cents;  // empty = twelve equal steps (no tuning)
    int root = 60;
    // Concert pitch: what the A above middle C sounds at in twelve equal
    // steps, in Hz. Anything but 440 moves every key by the same amount,
    // with or without a scale in `cents`.
    double a4 = 440.0;

    // A keyboard map, when the keys do not simply take the notes of the scale one after another: one entry
    // for each key of a round starting at `root`, each the note of the scale that key plays (0 = the root's
    // own note) or -1 for a key that stays silent. After the last entry the map starts again, `keysOctave`
    // notes of the scale higher (0 = one period of the scale). Empty = every key plays the next note. This
    // is what a Scala keyboard mapping (.kbm) holds; applyKeyboardMapping() reads one.
    std::vector<int> keys;
    int keysOctave = 0;
    // The keys that play at all: those below `firstKey` or above `lastKey` stay silent.
    int firstKey = 0, lastKey = 127;

    static constexpr double kMinA4 = 380.0, kMaxA4 = 480.0;
    static constexpr int kMaxKeys = 128;

    bool active() const { return !cents.empty() || a4 != 440.0 || !keys.empty() || firstKey > 0 || lastKey < 127; }
    // False for a key the keyboard map leaves silent.
    bool sounds(int key) const;
    // Where `key` sounds, as a MIDI pitch with a fraction (60.0 = middle C in
    // twelve equal steps at 440). Without a tuning, the key itself.
    double pitch(int key) const { return scalePitch(key) + shift(); }
    // The same before concert pitch moves it: where the scale alone puts the key. A silent key gets the
    // pitch of the nearest key below it that sounds in its round of the map (the root's, if none does).
    double scalePitch(int key) const;
    // How far concert pitch moves every key, in semitones.
    double shift() const;
    bool operator==(const Tuning& o) const {
        return name == o.name && cents == o.cents && root == o.root && a4 == o.a4 && keys == o.keys && keysOctave == o.keysOctave &&
               firstKey == o.firstKey && lastKey == o.lastKey;
    }
    bool operator!=(const Tuning& o) const { return !(*this == o); }

    static constexpr int kMaxSteps = 512;
    // Says what is wrong with `cents` ("" when they make a tuning).
    static std::string problem(const std::vector<double>& cents);
    // The same for a keyboard map.
    static std::string keysProblem(const std::vector<int>& keys, int keysOctave);
};

struct TuningPreset {
    const char* id;
    const char* name;
    std::vector<double> cents;
};

// The tunings that come with Signalbox. New ones go at the end.
const std::vector<TuningPreset>& tuningPresets();
const TuningPreset* findTuning(const std::string& id);
// N equal steps to the octave ("19 equal").
std::vector<double> equalSteps(int steps, double period = 1200.0);

// Plays a stream of MIDI in a tuning, block by block, on the audio thread: each note is moved to the key
// nearest to where the tuning puts it and to a channel of its own (2 to 16), with a pitch bend for the
// rest, which is how MPE instruments expect it. Notes that already come on a channel of their own (notes
// with expression) stay there, and their bends are moved by the same amount. Everything else passes.
class Retuner {
public:
    void reset();
    // `pitch[key]` is where the key sounds (a MIDI pitch with a fraction; under 0 for a key that stays silent); `bendRange` is how many
    // semitones a full bend is on channels 2 to 16. `out` is appended to and never grown past its capacity.
    void process(const std::vector<MidiEvent>& in, std::vector<MidiEvent>& out, const std::array<float, 128>& pitch, float bendRange);
    // Ends every note on every channel and straightens the bends.
    static void allNotesOff(std::vector<MidiEvent>& out);

private:
    std::array<uint8_t, 128> heldOn_{};   // for notes that came on channel 1: the channel each sounds on (0 = none)
    std::array<int, 16> sounding_{};      // notes sounding per channel
    std::array<uint32_t, 16> used_{};     // when each channel was last given a note
    std::array<float, 16> rawBend_{};     // the bend the stream itself asked for, in semitones
    std::array<float, 16> detune_{};      // what the tuning adds on that channel
    uint32_t counter_ = 0;
};

// Reads the text of a Scala scale file (.scl): a description line, the
// number of notes, then one pitch per line as cents ("701.955") or a ratio
// ("3/2", "2"). Lines that start with ! are comments.
bool parseScala(const std::string& text, Tuning& out, std::string& error);

// Reads the text of a Scala keyboard mapping (.kbm) into a tuning that
// already has its scale: the key the scale starts on becomes the root, and
// the reference key and its frequency set the concert pitch. Mappings that
// give every key the next note of the scale are read (a map size of 0, or a
// map that counts 0, 1, 2... through the whole scale); ones that skip or
// reorder keys are refused, and so is a reference further than 380 to 480 Hz
// for A. The range of keys to retune is not used: every key is tuned.
bool applyKeyboardMapping(const std::string& text, Tuning& tuning, std::string& error);

}  // namespace signalbox
