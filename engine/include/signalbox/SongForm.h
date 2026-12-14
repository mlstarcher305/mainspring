// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A song's form as text: "Intro 4 | Verse 8 | Chorus 8 | Verse 8 | Chorus 8 | Outro 4".
#pragma once

#include <cctype>
#include <string>
#include <string_view>
#include <vector>

namespace signalbox {

struct FormSection {
    std::string name;
    int bars = 8;
    bool operator==(const FormSection&) const = default;
};

// Reads sections separated by |, commas or line breaks. Each is a name and a
// number of bars ("Verse 8", "Verse x8", "Verse: 8 bars"); a section with no
// number gets eight bars. Names are kept as written, 60 letters at most; bars
// run from 1 to 999 and there are 200 sections at most. False with `error`
// when the text holds no section or a part cannot be read.
inline bool parseSongForm(std::string_view text, std::vector<FormSection>& sections, std::string& error) {
    sections.clear();
    auto trim = [](std::string s) {
        while (!s.empty() && (std::isspace(static_cast<unsigned char>(s.back())) || s.back() == ':')) s.pop_back();
        size_t i = 0;
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
        return s.substr(i);
    };
    std::string part;
    auto take = [&]() {
        std::string s = trim(part);
        part.clear();
        if (s.empty()) return true;
        // An ending of "bars" or "bar" says nothing more than the number before it.
        for (const char* word : {"bars", "bar"}) {
            const std::string w = word;
            if (s.size() > w.size() && s.compare(s.size() - w.size(), w.size(), w) == 0 &&
                std::isspace(static_cast<unsigned char>(s[s.size() - w.size() - 1]))) {
                s = trim(s.substr(0, s.size() - w.size()));
                break;
            }
        }
        FormSection section;
        size_t end = s.size();
        while (end > 0 && std::isdigit(static_cast<unsigned char>(s[end - 1]))) --end;
        if (end == 0) {
            error = "a section needs a name before its number of bars";
            return false;
        }
        if (end < s.size()) {
            const std::string digits = s.substr(end);
            size_t nameEnd = end;
            if (s[nameEnd - 1] == 'x' || s[nameEnd - 1] == 'X') {
                // "Verse x8": the x belongs to the number only when it stands by itself.
                if (nameEnd >= 2 && std::isspace(static_cast<unsigned char>(s[nameEnd - 2]))) --nameEnd;
            }
            if (std::isspace(static_cast<unsigned char>(s[end - 1])) || nameEnd != end || s[end - 1] == ':') {
                if (digits.size() > 3 || std::stoi(digits) < 1) {
                    error = "'" + s + "': a section lasts 1 to 999 bars";
                    return false;
                }
                section.bars = std::stoi(digits);
                s = trim(s.substr(0, nameEnd));
            }
        }
        if (s.empty()) {
            error = "a section needs a name before its number of bars";
            return false;
        }
        if (s.size() > 60) {
            error = "'" + s.substr(0, 20) + "...': a section's name has 60 letters at most";
            return false;
        }
        section.name = s;
        if (sections.size() >= 200) {
            error = "a form has 200 sections at most";
            return false;
        }
        sections.push_back(std::move(section));
        return true;
    };
    for (char ch : text) {
        if (ch == '|' || ch == ',' || ch == '\n' || ch == '\r' || ch == ';') {
            if (!take()) return false;
        } else {
            part.push_back(ch);
        }
    }
    if (!take()) return false;
    if (sections.empty()) {
        error = "no sections: write them like  Intro 4 | Verse 8 | Chorus 8";
        return false;
    }
    return true;
}

}  // namespace signalbox
