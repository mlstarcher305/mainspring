// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Tuning.h"

#include <cmath>
#include <cstdlib>
#include <sstream>

namespace signalbox {

double Tuning::pitch(int key) const {
    if (cents.empty()) return key;
    const int n = static_cast<int>(cents.size());
    const int d = key - root;
    const int period = d >= 0 ? d / n : -((-d + n - 1) / n);  // floor
    const int degree = d - period * n;
    const double c = period * cents.back() + (degree == 0 ? 0.0 : cents[static_cast<size_t>(degree - 1)]);
    return root + c / 100.0;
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

}  // namespace signalbox
