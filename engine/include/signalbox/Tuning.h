// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <string>
#include <vector>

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

    bool active() const { return !cents.empty(); }
    // Where `key` sounds, as a MIDI pitch with a fraction (60.0 = middle C in
    // twelve equal steps). Without a tuning, the key itself.
    double pitch(int key) const;
    bool operator==(const Tuning& o) const { return name == o.name && cents == o.cents && root == o.root; }
    bool operator!=(const Tuning& o) const { return !(*this == o); }

    static constexpr int kMaxSteps = 512;
    // Says what is wrong with `cents` ("" when they make a tuning).
    static std::string problem(const std::vector<double>& cents);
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

// Reads the text of a Scala scale file (.scl): a description line, the
// number of notes, then one pitch per line as cents ("701.955") or a ratio
// ("3/2", "2"). Lines that start with ! are comments.
bool parseScala(const std::string& text, Tuning& out, std::string& error);

}  // namespace signalbox
