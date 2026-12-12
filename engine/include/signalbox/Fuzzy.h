// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Fuzzy matching for pick lists (the command palette): the letters of the
// query must appear in the text in order, and a match scores higher when
// they start words and sit together.
#pragma once

#include <algorithm>
#include <cctype>
#include <string_view>

namespace signalbox {

// -1 when `query` does not match `text`; otherwise higher is better. Case is
// ignored and spaces in the query are skipped ("bnc sel" finds "Bounce
// Selection"). An empty query matches everything with 0.
inline int fuzzyScore(std::string_view query, std::string_view text) {
    auto lower = [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); };
    auto wordStart = [&](size_t i) {
        return i == 0 || !std::isalnum(static_cast<unsigned char>(text[i - 1])) ||
               (std::isupper(static_cast<unsigned char>(text[i])) && std::islower(static_cast<unsigned char>(text[i - 1])));
    };
    int score = 0;
    size_t t = 0;
    bool first = true, previousMatched = false;
    for (char qc : query) {
        if (qc == ' ') {
            previousMatched = false;
            continue;
        }
        // Prefer a word start for this letter when one is ahead; else the next place it occurs.
        size_t found = std::string_view::npos, start = std::string_view::npos;
        for (size_t i = t; i < text.size(); ++i) {
            if (lower(text[i]) != lower(qc)) continue;
            if (found == std::string_view::npos) found = i;
            if (wordStart(i)) {
                start = i;
                break;
            }
        }
        if (found == std::string_view::npos) return -1;
        // Carrying on a run beats jumping ahead to a word start.
        size_t at = (previousMatched && found == t) ? found : (start != std::string_view::npos ? start : found);
        score += 1;
        if (wordStart(at)) score += 8;
        if (previousMatched && at == t) score += 5;
        if (first && at == 0) score += 10;
        score -= static_cast<int>(std::min<size_t>(at - t, 4));  // letters skipped
        t = at + 1;
        previousMatched = true;
        first = false;
    }
    return std::max(0, score + 20);
}

}  // namespace signalbox
