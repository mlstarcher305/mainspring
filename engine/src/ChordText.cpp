// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Chords written the way people write them: "F#m7", and "C Am | F G7" for a
// run of bars.

#include <array>
#include <cctype>
#include <utility>

#include "signalbox/Scales.h"

namespace signalbox {

bool parseChordName(std::string_view text, int& root, std::string& type) {
    int bass = -1;
    return parseChordName(text, root, type, bass) && bass < 0;
}

bool parseChordName(std::string_view text, int& root, std::string& type, int& bass) {
    bass = -1;
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front()))) text.remove_prefix(1);
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) text.remove_suffix(1);
    if (text.empty()) return false;
    if (text == "N.C." || text == "NC" || text == "N.C" || text == "nc" || text == "none" || text == "-") {
        root = 0;
        type = "none";
        return true;
    }
    static constexpr int kLetters[7] = {9, 11, 0, 2, 4, 5, 7};  // A B C D E F G
    // A note: a letter, then "b" as a flat only straight after it; sharps and
    // flats may also be the real signs. Takes it off the front of `from`.
    auto note = [&](std::string_view& from, int& n) {
        if (from.empty()) return false;
        const char letter = static_cast<char>(std::toupper(static_cast<unsigned char>(from.front())));
        if (letter < 'A' || letter > 'G') return false;
        n = kLetters[letter - 'A'];
        from.remove_prefix(1);
        auto eat = [&](std::string_view sign, int by) {
            if (from.substr(0, sign.size()) != sign) return false;
            from.remove_prefix(sign.size());
            n = ((n + by) % 12 + 12) % 12;
            return true;
        };
        if (!eat("#", 1) && !eat("\xe2\x99\xaf", 1) && !eat("b", -1)) eat("\xe2\x99\xad", -1);
        return true;
    };
    int r = 0;
    if (!note(text, r)) return false;
    // "6/9" is a type, not a slash chord: read it as "69" from here on.
    std::string plain(text);
    if (const auto sixNine = plain.find("6/9"); sixNine != std::string::npos) plain.erase(sixNine + 1, 1);
    text = plain;
    // A slash chord: the bass note after the last "/".
    int under = -1;
    if (const auto slash = text.rfind('/'); slash != std::string_view::npos) {
        std::string_view low = text.substr(slash + 1);
        if (!note(low, under) || !low.empty()) return false;
        text = text.substr(0, slash);
    }
    static const std::array<std::pair<std::string_view, const char*>, 65> kSpellings = {{
        {"", "maj"},        {"M", "maj"},       {"maj", "maj"},     {"major", "maj"},
        {"m", "min"},       {"min", "min"},     {"minor", "min"},   {"-", "min"},
        {"dim", "dim"},     {"o", "dim"},       {"\xc2\xb0", "dim"},
        {"aug", "aug"},     {"+", "aug"},
        {"sus2", "sus2"},   {"sus4", "sus4"},   {"sus", "sus4"},
        {"6", "6"},         {"m6", "m6"},       {"min6", "m6"},
        {"7", "7"},         {"dom7", "7"},
        {"maj7", "maj7"},   {"M7", "maj7"},     {"\xce\x94", "maj7"},  {"\xce\x94" "7", "maj7"},
        {"m7", "m7"},       {"min7", "m7"},     {"-7", "m7"},
        {"m7b5", "m7b5"},   {"\xc3\xb8", "m7b5"}, {"min7b5", "m7b5"},
        {"dim7", "dim7"},   {"o7", "dim7"},
        {"9", "9"},
        {"maj9", "maj9"},   {"M9", "maj9"},     {"\xce\x94" "9", "maj9"},
        {"m9", "m9"},       {"min9", "m9"},     {"-9", "m9"},
        {"add9", "add9"},   {"add2", "add9"},
        {"7sus4", "7sus4"}, {"7sus", "7sus4"},
        {"11", "11"},
        {"m11", "m11"},     {"min11", "m11"},   {"-11", "m11"},
        {"13", "13"},
        {"69", "69"},       {"6add9", "69"},
        {"7b9", "7b9"},     {"7-9", "7b9"},
        {"7#9", "7#9"},     {"7+9", "7#9"},
        {"7#11", "7#11"},   {"7+11", "7#11"},
        {"7b13", "7b13"},   {"7-13", "7b13"},
        {"7b5", "7b5"},     {"7-5", "7b5"},
        {"7#5", "7#5"},     {"7+5", "7#5"},     {"aug7", "7#5"},    {"+7", "7#5"},
    }};
    for (const auto& [spelling, id] : kSpellings)
        if (text == spelling) {
            root = ((r % 12) + 12) % 12;
            type = id;
            bass = under == root ? -1 : under;
            return true;
        }
    return false;
}

bool parseChordText(std::string_view text, double at, double barQuarters, std::vector<ChordPoint>& chords, double& end,
                    std::string& error) {
    chords.clear();
    end = at;
    if (!(barQuarters > 0.0)) {
        error = "a bar has no length";
        return false;
    }
    // Words, with "|" a word of its own wherever it stands.
    std::vector<std::string> words;
    std::string word;
    auto flush = [&] {
        if (!word.empty()) words.push_back(std::move(word));
        word.clear();
    };
    bool barred = false;
    for (const char ch : text) {
        if (ch == '|' || ch == '\n') {
            flush();
            words.emplace_back("|");
            barred = true;
        } else if (std::isspace(static_cast<unsigned char>(ch)) || ch == ',') {
            flush();
        } else {
            word += ch;
        }
    }
    flush();
    // Bars of words.
    std::vector<std::vector<std::string>> bars(1);
    for (auto& w : words) {
        if (w == "|") bars.emplace_back();
        else if (barred) bars.back().push_back(std::move(w));
        else {
            bars.back().push_back(std::move(w));
            bars.emplace_back();
        }
    }
    // A bar line at either end of the text, or two in a row, makes no empty bar.
    std::erase_if(bars, [](const auto& b) { return b.empty(); });
    if (bars.empty()) {
        error = "no chords in the text";
        return false;
    }
    double barStart = at;
    for (const auto& bar : bars) {
        const double each = barQuarters / static_cast<double>(bar.size());
        for (size_t i = 0; i < bar.size(); ++i) {
            if (bar[i] == "%") continue;  // the chord before holds
            ChordPoint p;
            p.quarter = barStart + each * static_cast<double>(i);
            if (!parseChordName(bar[i], p.root, p.type, p.bass)) {
                error = "'" + bar[i] + "' is not a chord (try C, F#m7, Bbmaj7, Gsus4, C/E, N.C.)";
                chords.clear();
                return false;
            }
            chords.push_back(std::move(p));
        }
        barStart += barQuarters;
    }
    end = barStart;
    return true;
}

}  // namespace signalbox
