// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/Quantize.h"

#include "signalbox/Scales.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>

namespace signalbox {

double quantizeTarget(double q, const QuantizeOptions& o) {
    if (!(o.grid > 0.0)) return q;
    const double x = (q - o.origin) / o.grid;
    const double swing = std::clamp(o.swing, 0.0, Groove::kMaxSwing);
    if (swing <= 0.0) return std::round(x) * o.grid + o.origin;
    // With swing the odd lines sit late, so the nearest line is found among
    // the neighbours and not by rounding.
    const double base = std::floor(x);
    double best = 0.0, bestDistance = 1e300;
    for (double k = base - 1.0; k <= base + 2.0; k += 1.0) {
        const bool odd = std::fmod(std::fabs(k), 2.0) > 0.5;
        const double line = k + (odd ? swing : 0.0);
        const double d = std::fabs(line - x);
        if (d < bestDistance) {
            bestDistance = d;
            best = line;
        }
    }
    return best * o.grid + o.origin;
}

int quantizeNotes(std::vector<ClipNote>& notes, const QuantizeOptions& o, const std::vector<int>& which) {
    if (!(o.grid > 0.0)) return 0;
    const double strength = std::clamp(o.strength, 0.0, 1.0);
    int changed = 0;
    auto one = [&](ClipNote& n) {
        const double start0 = n.start, length0 = n.length;
        const double end = n.start + n.length;
        n.start = std::max(0.0, n.start + (quantizeTarget(n.start, o) - n.start) * strength);
        if (o.ends) {
            const double newEnd = end + (quantizeTarget(end, o) - end) * strength;
            n.length = std::max(strength >= 1.0 ? o.grid : std::min(length0, o.grid), newEnd - n.start);
        }
        if (std::fabs(n.start - start0) > 1e-9 || std::fabs(n.length - length0) > 1e-9) ++changed;
    };
    if (which.empty()) {
        for (auto& n : notes) one(n);
    } else {
        std::vector<int> unique = which;
        std::sort(unique.begin(), unique.end());
        unique.erase(std::unique(unique.begin(), unique.end()), unique.end());
        for (int i : unique)
            if (i >= 0 && i < static_cast<int>(notes.size())) one(notes[static_cast<size_t>(i)]);
    }
    return changed;
}

int glideNotes(std::vector<ClipNote>& notes, const std::vector<int>& which, double glide) {
    std::vector<size_t> chosen;
    if (which.empty()) {
        for (size_t i = 0; i < notes.size(); ++i) chosen.push_back(i);
    } else {
        for (int i : which)
            if (i >= 0 && static_cast<size_t>(i) < notes.size()) chosen.push_back(static_cast<size_t>(i));
    }
    int changed = 0;
    for (size_t i : chosen) {
        auto& n = notes[i];
        const double end = n.start + n.length;
        // The next start after this note's own, if it comes while the note still sounds or just after.
        const ClipNote* next = nullptr;
        for (size_t j : chosen) {
            const auto& o = notes[j];
            if (j == i || o.start <= n.start + 1e-9 || o.start < n.start + n.length * 0.5 || o.start > end + 0.25) continue;
            if (!next || o.start < next->start - 1e-9 ||
                (o.start < next->start + 1e-9 && std::abs(o.pitch - n.pitch) < std::abs(next->pitch - n.pitch)))
                next = &o;
        }
        if (!next || next->pitch == n.pitch || std::abs(next->pitch - n.pitch) > static_cast<int>(NoteExpression::kBendRange)) continue;
        const double from = std::max(n.length * 0.5, n.length - std::max(glide, 0.0));
        std::vector<NoteExpression> expression;
        for (const auto& p : n.expression)
            if (p.kind != NoteExpression::Bend) expression.push_back(p);
        expression.push_back({from, NoteExpression::Bend, 0.0f});
        expression.push_back({n.length, NoteExpression::Bend, static_cast<float>(next->pitch - n.pitch)});
        tidyExpression(expression);
        if (expression == n.expression) continue;
        n.expression = std::move(expression);
        ++changed;
    }
    return changed;
}

int strumNotes(std::vector<ClipNote>& notes, const std::vector<int>& which, double step, bool down) {
    if (!(step > 0.0) || !std::isfinite(step)) return 0;
    std::vector<size_t> chosen;
    if (which.empty()) {
        for (size_t i = 0; i < notes.size(); ++i) chosen.push_back(i);
    } else {
        for (int i : which)
            if (i >= 0 && static_cast<size_t>(i) < notes.size()) chosen.push_back(static_cast<size_t>(i));
    }
    // By start, then in the order the hand crosses them.
    std::sort(chosen.begin(), chosen.end(), [&](size_t a, size_t b) {
        if (std::abs(notes[a].start - notes[b].start) > 1e-6) return notes[a].start < notes[b].start;
        if (notes[a].pitch != notes[b].pitch) return down ? notes[a].pitch > notes[b].pitch : notes[a].pitch < notes[b].pitch;
        return a < b;
    });
    chosen.erase(std::unique(chosen.begin(), chosen.end()), chosen.end());
    int changed = 0;
    for (size_t g = 0; g < chosen.size();) {
        size_t end = g + 1;
        while (end < chosen.size() && std::abs(notes[chosen[end]].start - notes[chosen[g]].start) <= 1e-6) ++end;
        for (size_t k = g + 1; k < end; ++k) {
            auto& n = notes[chosen[k]];
            // As late as its place in the chord asks, while a step of it is left to sound.
            const double late = std::min(static_cast<double>(k - g) * step, n.length - step);
            if (!(late > 1e-9)) continue;
            n.start += late;
            n.length -= late;
            // What the note carries over its length starts with it.
            for (auto& p : n.expression) p.at = std::max(0.0, p.at - late);
            ++changed;
        }
        g = end;
    }
    return changed;
}

namespace {
std::vector<size_t> chosenNotes(const std::vector<ClipNote>& notes, const std::vector<int>& which) {
    std::vector<size_t> chosen;
    if (which.empty()) {
        for (size_t i = 0; i < notes.size(); ++i) chosen.push_back(i);
    } else {
        for (int i : which)
            if (i >= 0 && static_cast<size_t>(i) < notes.size()) chosen.push_back(static_cast<size_t>(i));
    }
    return chosen;
}
}  // namespace

int arpeggiateNotes(std::vector<ClipNote>& notes, const std::vector<int>& which, double step, ArpOrder order) {
    if (!(step > 0.0) || !std::isfinite(step)) return 0;
    auto chosen = chosenNotes(notes, which);
    std::sort(chosen.begin(), chosen.end(), [&](size_t x, size_t y) { return notes[x].start != notes[y].start ? notes[x].start < notes[y].start : x < y; });
    chosen.erase(std::unique(chosen.begin(), chosen.end()), chosen.end());
    std::vector<bool> gone(notes.size(), false);
    std::vector<ClipNote> made;
    int changed = 0;
    for (size_t g = 0; g < chosen.size();) {
        size_t end = g + 1;
        while (end < chosen.size() && notes[chosen[end]].start - notes[chosen[g]].start <= 0.125) ++end;
        // One note for each pitch, lowest first, and where the chord stops sounding.
        std::vector<ClipNote> tones;
        double stop = 0.0;
        for (size_t k = g; k < end; ++k) {
            const auto& n = notes[chosen[k]];
            stop = std::max(stop, n.start + n.length);
            if (std::none_of(tones.begin(), tones.end(), [&](const ClipNote& t) { return t.pitch == n.pitch; })) tones.push_back(n);
        }
        std::sort(tones.begin(), tones.end(), [](const ClipNote& x, const ClipNote& y) { return x.pitch < y.pitch; });
        const double start = notes[chosen[g]].start;
        if (tones.size() >= 2 && stop - start > step + 1e-9 && made.size() < 100000) {
            std::vector<size_t> round;
            for (size_t k = 0; k < tones.size(); ++k) round.push_back(order == ArpOrder::Down ? tones.size() - 1 - k : k);
            if (order == ArpOrder::UpDown)
                for (size_t k = tones.size() - 1; k-- > 1;) round.push_back(k);
            for (size_t k = 0; start + static_cast<double>(k) * step < stop - 1e-9 && made.size() < 100000; ++k) {
                ClipNote n = tones[round[k % round.size()]];
                n.start = start + static_cast<double>(k) * step;
                n.length = std::min(step, stop - n.start);
                n.expression.clear();
                made.push_back(std::move(n));
            }
            for (size_t k = g; k < end; ++k) gone[chosen[k]] = true;
            ++changed;
        }
        g = end;
    }
    if (changed == 0) return 0;
    std::vector<ClipNote> out;
    for (size_t i = 0; i < notes.size(); ++i)
        if (!gone[i]) out.push_back(std::move(notes[i]));
    out.insert(out.end(), made.begin(), made.end());
    notes = std::move(out);
    return changed;
}

int legatoNotes(std::vector<ClipNote>& notes, const std::vector<int>& which) {
    const auto chosen = chosenNotes(notes, which);
    std::vector<double> starts;
    for (size_t i : chosen) starts.push_back(notes[i].start);
    std::sort(starts.begin(), starts.end());
    int changed = 0;
    for (size_t i : chosen) {
        const auto next = std::upper_bound(starts.begin(), starts.end(), notes[i].start + 1e-9);
        if (next == starts.end()) continue;
        const double length = *next - notes[i].start;
        if (std::abs(length - notes[i].length) < 1e-9) continue;
        notes[i].length = length;
        ++changed;
    }
    return changed;
}

int humanizeNotes(std::vector<ClipNote>& notes, const std::vector<int>& which, double timing, float velocity, uint32_t seed) {
    if (!std::isfinite(timing) || !std::isfinite(velocity)) return 0;
    timing = std::max(0.0, timing);
    velocity = std::max(0.0f, velocity);
    // A small generator of its own, so a seed gives the same notes on every machine.
    uint32_t state = seed * 2654435761u + 0x9E3779B9u;
    auto unit = [&] {  // -1..1
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<double>(state) / 2147483648.0 - 1.0;
    };
    int changed = 0;
    for (size_t i : chosenNotes(notes, which)) {
        auto& n = notes[i];
        const double start = std::max(0.0, n.start + unit() * timing);
        const float vel = std::clamp(n.velocity + static_cast<float>(unit()) * velocity, 0.05f, 1.0f);
        if (start == n.start && vel == n.velocity) continue;
        n.start = start;
        n.velocity = vel;
        ++changed;
    }
    return changed;
}

int transposeNotes(std::vector<ClipNote>& notes, const std::vector<int>& which, int steps, int root, uint16_t mask) {
    if (steps == 0) return 0;
    int changed = 0;
    for (size_t i : chosenNotes(notes, which)) {
        int pitch = notes[i].pitch;
        if (mask == 0) {
            pitch += steps;
        } else {
            pitch = toScale(pitch, root, mask);
            for (int left = std::abs(steps); left > 0 && pitch >= 0 && pitch <= 127; --left) {
                pitch += steps > 0 ? 1 : -1;
                while (pitch >= 0 && pitch <= 127 && !inScale(pitch, root, mask)) pitch += steps > 0 ? 1 : -1;
            }
        }
        if (pitch < 0 || pitch > 127 || pitch == notes[i].pitch) continue;
        notes[i].pitch = pitch;
        ++changed;
    }
    return changed;
}

int harmonizeNotes(std::vector<ClipNote>& notes, const std::vector<int>& which, int steps, int root, uint16_t mask) {
    if (steps == 0) return 0;
    std::vector<ClipNote> added;
    for (size_t i : chosenNotes(notes, which)) {
        std::vector<ClipNote> one = {notes[i]};
        if (transposeNotes(one, {}, steps, root, mask) != 1) continue;
        const auto taken = [&](const ClipNote& n) { return n.pitch == one[0].pitch && std::abs(n.start - one[0].start) < 1e-6; };
        if (std::any_of(notes.begin(), notes.end(), taken) || std::any_of(added.begin(), added.end(), taken)) continue;
        one[0].velocity = std::max(0.01f, one[0].velocity * 0.85f);
        added.push_back(one[0]);
    }
    notes.insert(notes.end(), added.begin(), added.end());
    return static_cast<int>(added.size());
}

int echoNotes(std::vector<ClipNote>& notes, const std::vector<int>& which, double step, int repeats, double decay, double end) {
    if (!std::isfinite(step) || step < 1.0 / 64.0 || repeats < 1 || repeats > 16 || !std::isfinite(decay)) return 0;
    decay = std::clamp(decay, 0.1, 1.0);
    std::vector<ClipNote> added;
    for (size_t i : chosenNotes(notes, which)) {
        ClipNote echo = notes[i];
        for (int k = 1; k <= repeats; ++k) {
            echo.start = notes[i].start + step * k;
            echo.velocity = std::max(0.01f, echo.velocity * static_cast<float>(decay));
            if (end > 0.0 && echo.start >= end - 1e-9) break;
            const auto taken = [&](const ClipNote& n) { return n.pitch == echo.pitch && std::abs(n.start - echo.start) < 1e-6; };
            if (std::any_of(notes.begin(), notes.end(), taken) || std::any_of(added.begin(), added.end(), taken)) continue;
            added.push_back(echo);
        }
    }
    notes.insert(notes.end(), added.begin(), added.end());
    return static_cast<int>(added.size());
}

int scaleNoteTimes(std::vector<ClipNote>& notes, const std::vector<int>& which, double factor) {
    if (!std::isfinite(factor) || factor < 1.0 / 16.0 || factor > 16.0 || factor == 1.0) return 0;
    const auto chosen = chosenNotes(notes, which);
    double from = 0.0;
    if (!which.empty() && !chosen.empty()) {
        from = notes[chosen.front()].start;
        for (size_t i : chosen) from = std::min(from, notes[i].start);
    }
    int changed = 0;
    for (size_t i : chosen) {
        ClipNote& n = notes[i];
        n.start = from + (n.start - from) * factor;
        n.length = std::max(n.length * factor, 1.0 / 1024.0);
        for (auto& x : n.expression) x.at *= factor;
        ++changed;
    }
    return changed;
}

int divideNotes(std::vector<ClipNote>& notes, const std::vector<int>& which, int parts) {
    if (parts < 2 || parts > 64) return 0;
    const auto chosen = chosenNotes(notes, which);
    std::vector<bool> divide(notes.size(), false);
    for (size_t i : chosen) divide[i] = notes[i].length / parts >= 1.0 / 64.0;
    std::vector<ClipNote> out;
    out.reserve(notes.size() + chosen.size() * static_cast<size_t>(parts - 1));
    int divided = 0;
    for (size_t i = 0; i < notes.size(); ++i) {
        if (!divide[i]) {
            out.push_back(std::move(notes[i]));
            continue;
        }
        ClipNote piece = notes[i];
        piece.expression.clear();
        piece.length = notes[i].length / parts;
        for (int k = 0; k < parts; ++k) {
            piece.start = notes[i].start + piece.length * k;
            out.push_back(piece);
        }
        ++divided;
    }
    if (divided > 0) notes = std::move(out);
    return divided;
}

int changeNoteLengths(std::vector<ClipNote>& notes, const std::vector<int>& which, double scale, double fixed) {
    if (!std::isfinite(scale) || !std::isfinite(fixed) || (!(fixed > 0.0) && !(scale > 0.0))) return 0;
    int changed = 0;
    for (size_t i : chosenNotes(notes, which)) {
        const double next = std::clamp(fixed > 0.0 ? fixed : notes[i].length * scale, 1.0 / 64.0, 4096.0);
        if (std::abs(next - notes[i].length) < 1e-9) continue;
        notes[i].length = next;
        ++changed;
    }
    return changed;
}

int joinNotes(std::vector<ClipNote>& notes, const std::vector<int>& which) {
    auto chosen = chosenNotes(notes, which);
    // By pitch, then by start: each note is joined to the run before it when it starts inside or at its end.
    std::stable_sort(chosen.begin(), chosen.end(), [&](size_t a, size_t b) {
        return notes[a].pitch != notes[b].pitch ? notes[a].pitch < notes[b].pitch : notes[a].start < notes[b].start;
    });
    std::vector<bool> gone(notes.size(), false);
    int removed = 0;
    size_t run = notes.size();
    for (size_t i : chosen) {
        if (run < notes.size() && notes[run].pitch == notes[i].pitch && notes[i].start <= notes[run].start + notes[run].length + 1e-6) {
            notes[run].length = std::max(notes[run].length, notes[i].start + notes[i].length - notes[run].start);
            gone[i] = true;
            ++removed;
        } else {
            run = i;
        }
    }
    if (removed == 0) return 0;
    std::vector<ClipNote> out;
    out.reserve(notes.size() - static_cast<size_t>(removed));
    for (size_t i = 0; i < notes.size(); ++i)
        if (!gone[i]) out.push_back(std::move(notes[i]));
    notes = std::move(out);
    return removed;
}

int keepNoteLine(std::vector<ClipNote>& notes, const std::vector<int>& which, NoteLine line) {
    const auto chosen = chosenNotes(notes, which);
    std::vector<bool> gone(notes.size(), false);
    int removed = 0;
    for (size_t i : chosen)
        for (size_t j : chosen) {
            if (i == j) continue;
            const bool beats = line == NoteLine::Top ? notes[j].pitch > notes[i].pitch : notes[j].pitch < notes[i].pitch;
            if (!beats) continue;
            const double together = std::min(notes[i].start + notes[i].length, notes[j].start + notes[j].length) -
                                    std::max(notes[i].start, notes[j].start);
            if (together > 1.0 / 64.0) {
                gone[i] = true;
                ++removed;
                break;
            }
        }
    if (removed == 0) return 0;
    std::vector<ClipNote> out;
    out.reserve(notes.size() - static_cast<size_t>(removed));
    for (size_t i = 0; i < notes.size(); ++i)
        if (!gone[i]) out.push_back(std::move(notes[i]));
    notes = std::move(out);
    return removed;
}

int rotateNotes(std::vector<ClipNote>& notes, const std::vector<int>& which, double by, double span) {
    if (!std::isfinite(by) || !std::isfinite(span) || !(span > 1.0 / 64.0)) return 0;
    by = std::fmod(by, span);
    if (std::abs(by) < 1e-9) return 0;
    int moved = 0;
    for (size_t i : chosenNotes(notes, which)) {
        ClipNote& n = notes[i];
        if (n.start < 0.0 || n.start >= span) continue;
        double at = std::fmod(n.start + by, span);
        if (at < 0.0) at += span;
        if (span - at < 1e-9) at = 0.0;
        n.start = at;
        n.length = std::max(std::min(n.length, span - at), 1.0 / 1024.0);
        ++moved;
    }
    return moved;
}

std::vector<ClipNote> notesInRhythm(const std::vector<ClipNote>& notes, const std::vector<ClipNote>& rhythm, double rhythmSpan,
                                    double span) {
    std::vector<ClipNote> out;
    if (notes.empty() || rhythm.empty() || !(rhythmSpan > 0.0) || !(span > 0.0)) return out;
    struct Place {
        double start, length;
        float velocity;
    };
    std::vector<ClipNote> ordered = rhythm;
    std::stable_sort(ordered.begin(), ordered.end(), [](const ClipNote& a, const ClipNote& b) { return a.start < b.start; });
    std::vector<Place> places;
    for (const auto& n : ordered) {
        if (n.start < -1e-9 || n.start >= rhythmSpan - 1e-9) continue;
        if (!places.empty() && n.start - places.back().start <= 1.0 / 64.0) {
            places.back().length = std::max(places.back().length, n.length);
            places.back().velocity = std::max(places.back().velocity, n.velocity);
        } else {
            places.push_back({std::max(0.0, n.start), n.length, n.velocity});
        }
    }
    double first = notes.front().start;
    for (const auto& n : notes) first = std::min(first, n.start);
    for (double tile = 0.0; tile < span - 1e-9 && out.size() < 100000; tile += rhythmSpan) {
        for (const auto& place : places) {
            const double at = tile + place.start;
            if (at >= span - 1e-9) break;
            // What sounds here; in a gap, what started last; before everything, what starts first.
            std::vector<int> pitches;
            for (const auto& n : notes)
                if (n.start <= at + 1e-6 && at < n.start + n.length - 1e-6) pitches.push_back(n.pitch);
            if (pitches.empty()) {
                double last = -1e18;
                for (const auto& n : notes)
                    if (n.start <= at + 1e-6) last = std::max(last, n.start);
                if (last < -1e17) last = first;
                for (const auto& n : notes)
                    if (std::abs(n.start - last) <= 1.0 / 64.0) pitches.push_back(n.pitch);
            }
            std::sort(pitches.begin(), pitches.end());
            pitches.erase(std::unique(pitches.begin(), pitches.end()), pitches.end());
            for (const int pitch : pitches) {
                ClipNote n;
                n.start = at;
                n.length = std::max(1.0 / 64.0, std::min(place.length, span - at));
                n.pitch = pitch;
                n.velocity = place.velocity;
                out.push_back(n);
            }
        }
    }
    return out;
}

int foldNotes(std::vector<ClipNote>& notes, const std::vector<int>& which, int low, int high) {
    if (low < 0 || high > 127 || high - low < 11) return -1;
    int moved = 0;
    for (const size_t i : chosenNotes(notes, which)) {
        int pitch = notes[i].pitch;
        while (pitch < low) pitch += 12;
        while (pitch > high) pitch -= 12;
        if (pitch == notes[i].pitch) continue;
        notes[i].pitch = pitch;
        ++moved;
    }
    return moved;
}

int thinNotes(std::vector<ClipNote>& notes, const std::vector<int>& which, NoteThin keep, double offset, double bar) {
    auto chosen = chosenNotes(notes, which);
    std::vector<bool> gone(notes.size(), false);
    int removed = 0;
    if (keep == NoteThin::OddBars || keep == NoteThin::EvenBars) {
        if (!(bar > 0.0)) return 0;
        for (size_t i : chosen) {
            // A note played a hair before the bar line belongs to the bar it leads into.
            const long long index = static_cast<long long>(std::floor((notes[i].start + offset) / bar + 1.0 / 64.0));
            const bool odd = ((index % 2) + 2) % 2 == 0;  // the first bar is index 0
            if (odd != (keep == NoteThin::OddBars)) gone[i] = true, ++removed;
        }
    } else if (keep == NoteThin::OnBeats) {
        for (size_t i : chosen) {
            const double at = notes[i].start + offset;
            if (std::abs(at - std::round(at)) > 1.0 / 32.0) gone[i] = true, ++removed;
        }
    } else {
        std::stable_sort(chosen.begin(), chosen.end(), [&](size_t a, size_t b) { return notes[a].start < notes[b].start; });
        int place = -1;
        double placeStart = 0.0;
        for (size_t i : chosen) {
            if (place < 0 || notes[i].start - placeStart > 1.0 / 64.0) {
                ++place;
                placeStart = notes[i].start;
            }
            if (place % 2 == 1) gone[i] = true, ++removed;
        }
    }
    if (removed == 0) return 0;
    std::vector<ClipNote> out;
    out.reserve(notes.size() - static_cast<size_t>(removed));
    for (size_t i = 0; i < notes.size(); ++i)
        if (!gone[i]) out.push_back(std::move(notes[i]));
    notes = std::move(out);
    return removed;
}

int mirrorNotes(std::vector<ClipNote>& notes, const std::vector<int>& which, NoteMirror axis) {
    const auto chosen = chosenNotes(notes, which);
    if (chosen.empty()) return 0;
    int changed = 0;
    if (axis == NoteMirror::Pitch) {
        int low = 127, high = 0;
        for (size_t i : chosen) low = std::min(low, notes[i].pitch), high = std::max(high, notes[i].pitch);
        for (size_t i : chosen) {
            const int pitch = low + high - notes[i].pitch;
            if (pitch == notes[i].pitch) continue;
            notes[i].pitch = pitch;
            ++changed;
        }
        return changed;
    }
    double from = notes[chosen.front()].start, to = from;
    for (size_t i : chosen) {
        from = std::min(from, notes[i].start);
        to = std::max(to, notes[i].start + notes[i].length);
    }
    for (size_t i : chosen) {
        ClipNote& n = notes[i];
        const double start = from + (to - (n.start + n.length));
        if (std::abs(start - n.start) > 1e-9) ++changed;
        n.start = std::max(0.0, start);
        if (!n.expression.empty()) {
            for (auto& e : n.expression) e.at = std::max(0.0, n.length - e.at);
            std::stable_sort(n.expression.begin(), n.expression.end(), [](const auto& x, const auto& y) { return x.at < y.at; });
            ++changed;
        }
    }
    return std::min(changed, static_cast<int>(chosen.size()));
}

int changeNoteVelocities(std::vector<ClipNote>& notes, const std::vector<int>& which, const VelocityChange& change) {
    const auto chosen = chosenNotes(notes, which);
    if (chosen.empty() || !std::isfinite(change.scale) || !std::isfinite(change.offset)) return 0;
    const bool ramp = change.rampFrom >= 0.0 && change.rampTo >= 0.0;
    double first = notes[chosen.front()].start, last = first;
    for (size_t i : chosen) first = std::min(first, notes[i].start), last = std::max(last, notes[i].start);
    int changed = 0;
    for (size_t i : chosen) {
        ClipNote& n = notes[i];
        double v = n.velocity * change.scale + change.offset;
        if (ramp) {
            const double along = last > first ? (n.start - first) / (last - first) : 0.0;
            v = change.rampFrom + (change.rampTo - change.rampFrom) * along;
        }
        if (change.accent > 0.0 && std::isfinite(change.accent) && change.accentEvery >= 1.0 / 64.0) {
            const double at = (n.start + change.accentOffset) / change.accentEvery;
            const bool on = std::abs(at - std::round(at)) * change.accentEvery <= 1.0 / 32.0;
            v += on ? change.accent : -change.accent / 2.0;
        }
        const float next = static_cast<float>(std::clamp(v, 0.01, 1.0));
        if (std::abs(next - n.velocity) < 1e-6f) continue;
        n.velocity = next;
        ++changed;
    }
    return changed;
}

namespace {
// A tune over the chords: a four-bar phrase of long and short notes. The long ones land on a tone
// of the chord sounding there, the short ones step between them through the key (or, without a
// key, through the chord), and each phrase comes to rest on its chord's root.
std::vector<ClipNote> melodyFromChords(const std::vector<ChordPoint>& chords, double from, double to, double bar,
                                       int keyRoot, uint16_t keyMask, int variation, double beat) {
    // Eight tunes, and the same eight again as solos (8 to 15): busier, in eighth notes, with more room at the top.
    variation = ((variation % 16) + 16) % 16;
    const bool busy = variation >= 8;
    variation %= 8;
    // What a variation changes: the note the tune starts near, which bar's rhythm comes when, and the way the phrases turn.
    static const int kAnchors[4] = {72, 76, 67, 79};
    const int anchor = kAnchors[variation % 4];
    const int turn = variation >= 4 ? -1 : 1;
    std::vector<ClipNote> out;
    struct Beat {
        double at, length;
        bool strong;
    };
    static const std::vector<Beat> kBars[4] = {
        {{0.0, 1.0, true}, {1.0, 0.5, false}, {1.5, 0.5, false}, {2.0, 1.5, true}},
        {{0.0, 0.5, true}, {0.5, 0.5, false}, {1.0, 1.0, false}, {2.0, 2.0, true}},
        {{0.0, 1.0, true}, {1.0, 0.5, false}, {1.5, 0.5, false}, {2.0, 1.5, true}},
        {{0.0, 1.0, true}, {1.0, 1.0, false}, {2.0, 2.0, true}},
    };
    // Where the beat is a dotted quarter (6/8, 9/8, 12/8) the rhythms are written for two such beats:
    // a quarter and an eighth, three eighths, a dotted quarter.
    static const std::vector<Beat> kDotted[4] = {
        {{0.0, 1.0, true}, {1.0, 0.5, false}, {1.5, 1.5, true}},
        {{0.0, 0.5, true}, {0.5, 0.5, false}, {1.0, 0.5, false}, {1.5, 1.5, true}},
        {{0.0, 1.0, true}, {1.0, 0.5, false}, {1.5, 1.0, true}, {2.5, 0.5, false}},
        {{0.0, 1.5, true}, {1.5, 1.5, true}},
    };
    static const std::vector<Beat> kBusy[4] = {
        {{0.0, 0.5, true}, {0.5, 0.5, false}, {1.0, 0.5, false}, {1.5, 0.5, false}, {2.0, 0.5, true}, {2.5, 0.5, false}, {3.0, 1.0, true}},
        {{0.0, 1.0, true}, {1.0, 0.5, false}, {1.5, 0.5, false}, {2.0, 0.5, true}, {2.5, 0.5, false}, {3.0, 0.5, false}, {3.5, 0.5, false}},
        {{0.0, 0.5, true}, {0.5, 0.5, false}, {1.0, 1.0, true}, {2.0, 0.5, false}, {2.5, 0.5, false}, {3.0, 0.5, true}, {3.5, 0.5, false}},
        {{0.0, 0.5, true}, {0.5, 0.5, false}, {1.0, 0.5, false}, {1.5, 0.5, false}, {2.0, 2.0, true}},
    };
    static const std::vector<Beat> kBusyDotted[4] = {
        {{0.0, 0.5, true}, {0.5, 0.5, false}, {1.0, 0.5, false}, {1.5, 0.5, true}, {2.0, 0.5, false}, {2.5, 0.5, false}},
        {{0.0, 1.0, true}, {1.0, 0.5, false}, {1.5, 0.5, true}, {2.0, 0.5, false}, {2.5, 0.5, false}},
        {{0.0, 0.5, true}, {0.5, 0.5, false}, {1.0, 0.5, false}, {1.5, 1.0, true}, {2.5, 0.5, false}},
        {{0.0, 0.5, true}, {0.5, 0.5, false}, {1.0, 0.5, false}, {1.5, 1.5, true}},
    };
    const bool dotted = std::abs(beat - 1.5) < 1e-9;
    const double span = dotted ? 3.0 : 4.0;
    const int spans = std::max(1, static_cast<int>(std::ceil(bar / span - 1e-9)));
    const int kLow = 64, kHigh = busy ? 88 : 84;
    const auto sounding = [&](double at) -> const ChordPoint* {
        const ChordPoint* found = nullptr;
        for (const auto& c : chords)
            if (c.quarter <= at + 1e-9) found = &c;
        return found;
    };
    const auto pitchClassOf = [](int pitch, int root) { return ((pitch - root) % 12 + 12) % 12; };
    int previous = -1;
    const double firstBar = std::floor(from / bar + 1e-9);
    for (double b = firstBar; b * bar < to - 1e-9; b += 1.0) {
        const int inPhrase = static_cast<int>(b - firstBar) % 4;
        // A bar longer than one rhythm takes the next one after it; a phrase's last bar ends on one long note.
        std::vector<Beat> beats;
        for (int u = 0; u < spans; ++u) {
            const bool last = inPhrase == 3 && u + 1 == spans;
            if (last && spans > 1) {
                beats.push_back({u * span, span, true});
                continue;
            }
            const int row = last ? 3 : (inPhrase + variation + u) % 3;
            for (Beat one : busy ? (dotted ? kBusyDotted[row] : kBusy[row]) : dotted ? kDotted[row] : kBars[row]) {
                one.at += u * span;
                beats.push_back(one);
            }
        }
        for (size_t k = 0; k < beats.size(); ++k) {
            const double at = b * bar + beats[k].at;
            if (beats[k].at >= bar - 1e-9 || at < from - 1e-9 || at >= to - 1e-9) continue;
            const ChordPoint* c = sounding(at);
            const ChordDef* def = c ? findChord(c->type) : nullptr;
            if (!def || def->mask == 0) continue;
            const auto inChord = [&](int pitch) { return (def->mask & (1u << pitchClassOf(pitch, c->root))) != 0; };
            const auto inKey = [&](int pitch) { return keyMask != 0 && (keyMask & (1u << pitchClassOf(pitch, keyRoot))) != 0; };
            // A note of the key a semitone from a chord tone from outside the key is the note that
            // tone replaced (C under the C sharp of an A7 in C major), so it is passed over.
            const auto inScale = [&](int pitch) {
                if (inChord(pitch)) return true;
                if (!inKey(pitch)) return false;
                for (int beside : {pitch - 1, pitch + 1})
                    if (inChord(beside) && !inKey(beside)) return false;
                return true;
            };
            int direction = (inPhrase % 2 == 0 ? 1 : -1) * turn;
            if (previous >= 0 && previous >= kHigh - 3) direction = -1;
            if (previous >= 0 && previous <= kLow + 3) direction = 1;
            const bool rest = inPhrase == 3 && (k + 1 == beats.size() || beats[k + 1].at >= bar - 1e-9);
            int pitch = -1;
            if (previous < 0) {
                // The chord's tone nearest the C above middle C (or the variation's own note).
                for (int d = 0; d < 12 && pitch < 0; ++d)
                    for (int candidate : {anchor + d, anchor - d})
                        if (pitch < 0 && inChord(candidate)) pitch = candidate;
            } else if (rest) {
                for (int d = 0; d < 12 && pitch < 0; ++d)
                    for (int candidate : {previous - d, previous + d})
                        if (pitch < 0 && candidate >= kLow && candidate <= kHigh && pitchClassOf(candidate, c->root) == 0)
                            pitch = candidate;
            } else if (beats[k].strong) {
                // The chord tone nearest a step on from the last note, in the way the phrase is going.
                const int target = previous + 2 * direction;
                for (int d = 0; d < 12 && pitch < 0; ++d)
                    for (int candidate : {target + d * direction, target - d * direction})
                        if (pitch < 0 && candidate >= kLow && candidate <= kHigh && inChord(candidate)) pitch = candidate;
            } else {
                for (int d = 1; d < 12 && pitch < 0; ++d) {
                    const int candidate = previous + d * direction;
                    if (candidate >= kLow && candidate <= kHigh && inScale(candidate)) pitch = candidate;
                }
            }
            if (pitch < 0) pitch = previous >= 0 ? previous : anchor;
            previous = pitch;
            ClipNote n;
            n.start = at - from;
            n.length = std::min({beats[k].length, (b + 1.0) * bar - at, to - at}) - (beats[k].strong ? 0.0625 : 0.0);
            n.pitch = pitch;
            n.velocity = beats[k].strong ? 0.8f : 0.65f;
            out.push_back(n);
        }
    }
    return out;
}
}  // namespace

std::vector<ClipNote> notesFromChords(const std::vector<ChordPoint>& chords, double from, double to, ChordPart part,
                                      double bar, int keyRoot, uint16_t keyMask, int variation, double beat) {
    std::vector<ClipNote> out;
    if (!(to > from) || !(bar > 0.0)) return out;
    if (part == ChordPart::Melody) return melodyFromChords(chords, from, to, bar, keyRoot, keyMask, variation, beat);
    // The lowest pitch at or above `low` with this pitch class.
    auto above = [](int low, int pitchClass) { return low + (((pitchClass - low) % 12) + 12) % 12; };
    int pedal = keyMask != 0 ? keyRoot : -1;
    // A beat of a dotted quarter (6/8, 9/8, 12/8): the rhythm parts count in those beats and their three eighths.
    const bool dotted = std::abs(beat - 1.5) < 1e-9;
    for (size_t i = 0; i < chords.size(); ++i) {
        const ChordPoint& c = chords[i];
        const double start = std::max(c.quarter, from);
        const double end = std::min(i + 1 < chords.size() ? chords[i + 1].quarter : to, to);
        if (!(end > start + 1e-9)) continue;
        const ChordDef* def = findChord(c.type);
        if (!def || def->mask == 0) continue;
        if (part == ChordPart::Pedal) {
            if (pedal < 0) pedal = c.root;
            ClipNote n;
            n.start = start - from;
            n.length = std::max((end - start) * 0.5, end - start - 0.0625);
            n.pitch = above(36, pedal);
            n.velocity = 0.7f;
            out.push_back(n);
            continue;
        }
        if (part == ChordPart::Line) {
            // The two tones that tell one chord from another: its third (or what stands in for it) and its seventh.
            auto first = [&](std::initializer_list<int> steps) {
                for (int step : steps)
                    if (def->mask & (1u << step)) return step;
                return 0;
            };
            const int third = first({4, 3, 5, 2}), seventh = first({10, 11, 9, 7, 8, 6});
            const bool opening = out.empty();
            const int near = opening ? 65 : out.back().pitch;
            int best = -1;
            for (int step : {third, seventh}) {
                if (opening && step != third) continue;
                for (int pitch = 57; pitch <= 79; ++pitch) {
                    if ((pitch - c.root - step) % 12 != 0) continue;
                    // The nearer one; of two as near, the lower, as these lines tend to fall.
                    if (best < 0 || std::abs(pitch - near) < std::abs(best - near)) best = pitch;
                }
            }
            if (best < 0) continue;
            ClipNote n;
            n.start = start - from;
            n.length = std::max((end - start) * 0.5, end - start - 0.0625);
            n.pitch = best;
            n.velocity = 0.6f;
            out.push_back(n);
            continue;
        }
        std::vector<int> pitches;
        const bool low = part == ChordPart::Bass || part == ChordPart::BassEighths || part == ChordPart::BassFifths ||
                         part == ChordPart::BassWalk || part == ChordPart::BassOctaves;
        if (low) {
            pitches.push_back(above(28, c.bass >= 0 ? c.bass : c.root));
        } else {
            for (int n = 0; n < 12; ++n)
                if (def->mask & (1u << n)) pitches.push_back(above(part == ChordPart::Chords || part == ChordPart::Strum ? 53 : 60, c.root + n));
            std::sort(pitches.begin(), pitches.end());
        }
        if (part == ChordPart::Strum) {
            // Down, down up, up down up over each four quarters, counted from the bar line.
            // In dotted beats: down on each beat, up on its last eighth, over each two beats.
            struct Stroke {
                double at;
                bool down;
            };
            static constexpr Stroke kFour[] = {{0.0, true}, {1.0, true}, {1.5, false}, {2.5, false}, {3.0, true}, {3.5, false}};
            static constexpr Stroke kSix[] = {{0.0, true}, {1.0, false}, {1.5, true}, {2.5, false}};
            const Stroke* kStrokes = dotted ? kSix : kFour;
            const size_t strokes = dotted ? 4 : 6;
            const double span = dotted ? 3.0 : 4.0;
            for (double b = std::floor(start / bar + 1e-9) * bar; b < end - 1e-9; b += bar)
                for (double group = 0.0; group < bar - 1e-9; group += span)
                    for (size_t k = 0; k < strokes; ++k) {
                        const double at = b + group + kStrokes[k].at;
                        if (at >= b + bar - 1e-9 || at < start - 1e-9 || at >= end - 1e-9) continue;
                        const double next = b + group + (k + 1 < strokes ? kStrokes[k + 1].at : span);
                        const double room = std::min({next, b + bar, end}) - at;
                        // An up stroke catches the top strings only, highest first.
                        std::vector<int> now = pitches;
                        if (!kStrokes[k].down) {
                            if (now.size() > 3) now.erase(now.begin(), now.end() - 3);
                            std::reverse(now.begin(), now.end());
                        }
                        for (size_t j = 0; j < now.size(); ++j) {
                            const double late = 0.02 * static_cast<double>(j);
                            ClipNote n;
                            n.start = at - from + late;
                            n.length = std::max(0.1, room - 0.03 - late);
                            n.pitch = now[j];
                            n.velocity = !kStrokes[k].down ? 0.55f : kStrokes[k].at == 0.0 ? 0.85f : 0.72f;
                            out.push_back(n);
                        }
                    }
            continue;
        }
        if (part == ChordPart::Arpeggio) {
            // The order the tones come in: up (0), down (1), up and down without repeating the ends (2),
            // broken as low, high, middle, high (3), up in sixteenths (4), up over two octaves (5).
            const int shape = ((variation % 6) + 6) % 6;
            std::vector<int> order = pitches;
            if (shape == 1) std::reverse(order.begin(), order.end());
            if (shape == 2)
                for (size_t k = pitches.size() - 1; k-- > 1;) order.push_back(pitches[k]);
            if (shape == 3 && pitches.size() >= 3) {
                order.clear();
                for (size_t k = 0; k + 1 < pitches.size(); ++k) {
                    order.push_back(pitches[k]);
                    order.push_back(pitches.back());
                }
            }
            if (shape == 5)
                for (const int pitch : pitches) order.push_back(pitch + 12);
            const double each = shape == 4 ? 0.25 : 0.5;
            int step = 0;
            for (double at = start; at < end - 1e-9; at += each, ++step) {
                ClipNote n;
                n.start = at - from;
                n.length = std::min(each, end - at);
                n.pitch = order[static_cast<size_t>(step) % order.size()];
                n.velocity = step % 2 == 0 ? 0.7f : 0.55f;
                out.push_back(n);
            }
            continue;
        }
        if (part == ChordPart::BassWalk) {
            // The chord's own tones above the bass note: third (or the suspended note), fifth, then
            // the seventh, the sixth or the third again.
            const auto tone = [&](std::initializer_list<int> steps, int fallback) {
                for (int s : steps)
                    if (def->mask & (1u << s)) return s;
                return fallback;
            };
            const int third = tone({4, 3, 5, 2}, 4), fifth = tone({7, 6, 8}, 7);
            const int top = tone({10, 11, 9}, third);
            const int root = pitches[0];
            // In rising order above the bass note, which over a slash chord is not the root.
            std::vector<int> walk = {root};
            for (int step : {0, third, fifth, top}) {
                const int pitch = above(root + 1, c.root + step);
                if ((pitch - root) % 12 != 0 && std::find(walk.begin(), walk.end(), pitch) == walk.end()) walk.push_back(pitch);
            }
            std::sort(walk.begin() + 1, walk.end());
            // Where the next chord's bass note is, when there is a chord there on another note.
            int next = -1;
            if (i + 1 < chords.size()) {
                const ChordDef* nd = findChord(chords[i + 1].type);
                const int nb = chords[i + 1].bass >= 0 ? chords[i + 1].bass : chords[i + 1].root;
                if (nd && nd->mask != 0 && ((nb - root) % 12 + 12) % 12 != 0) next = above(28, nb);
            }
            const double chordEnd = i + 1 < chords.size() ? chords[i + 1].quarter : to;
            int step = 0, last = root;
            for (double at = c.quarter; at < end - 1e-9; at += beat, ++step) {
                int pitch = walk[static_cast<size_t>(step) % walk.size()];
                if (step > 0 && next >= 0 && at + beat >= chordEnd - 1e-9) pitch = last < next ? next - 1 : next + 1;
                last = pitch;
                if (at < start - 1e-9) continue;
                ClipNote n;
                n.start = at - from;
                n.length = std::min(beat - 0.0625, end - at);
                n.pitch = pitch;
                n.velocity = step % 2 == 0 ? 0.8f : 0.72f;
                out.push_back(n);
            }
            continue;
        }
        if (part == ChordPart::Stabs || part == ChordPart::Offbeat || part == ChordPart::BassEighths || part == ChordPart::BassFifths ||
            part == ChordPart::BassOctaves || part == ChordPart::Afterbeats) {
            // A short note (or the chord) at each step from where the chord starts.
            const bool eighths = part == ChordPart::BassEighths || part == ChordPart::BassOctaves;
            // In dotted beats the stabs and the bass with its fifth land on the beats, and the offbeat chords
            // are the two eighths after each beat.
            const bool offEighths = dotted && part == ChordPart::Offbeat;
            const double every = eighths || offEighths ? 0.5 : part == ChordPart::Afterbeats ? 1.0 : beat;
            const double into = part == ChordPart::Offbeat && !dotted ? 0.5 : 0.0;
            const double sounds = part == ChordPart::Offbeat ? 0.25 : eighths ? 0.4375 : part == ChordPart::BassFifths ? beat - 0.125 : 0.5;
            // Which steps are the weak ones: every second, or in dotted beats the two eighths after a beat.
            const auto weak = [&](int at) { return dotted && every < 1.0 ? at % 3 != 0 : at % 2 == 1; };
            int step = 0;
            for (double at = c.quarter + into; at < end - 1e-9; at += every, ++step) {
                if (at < start - 1e-9) continue;
                if (offEighths && !weak(step)) continue;
                // The bar's first beat is the bass's.
                if (part == ChordPart::Afterbeats && bar > 0.0 && std::abs(at / bar - std::round(at / bar)) * bar < 1e-6) continue;
                std::vector<int> now = pitches;
                // On every second quarter the chord's fifth above the bass note (its own: flat in a
                // diminished chord, sharp in an augmented one), or the root over a slash chord's bass note.
                if (part == ChordPart::BassFifths && step % 2 == 1) {
                    const int fifth = (def->mask & (1u << 7)) ? 7 : (def->mask & (1u << 6)) ? 6 : (def->mask & (1u << 8)) ? 8 : 7;
                    const bool slash = c.bass >= 0 && (c.bass - c.root) % 12 != 0;
                    now = {above(pitches[0] + 1, slash ? c.root : c.root + fifth)};
                }
                // The octave above on the eighth between two beats.
                if (part == ChordPart::BassOctaves && weak(step)) now = {pitches[0] + 12};
                for (int pitch : now) {
                    ClipNote n;
                    n.start = at - from;
                    n.length = std::min(sounds, end - at);
                    n.pitch = pitch;
                    n.velocity = low ? (weak(step) ? 0.7f : 0.8f) : 0.7f;
                    out.push_back(n);
                }
            }
            continue;
        }
        // Played at the chord and again at each bar it lasts, with a breath before the next.
        for (double at = start; at < end - 1e-9; at += bar) {
            const double length = std::min(bar, end - at);
            for (int pitch : pitches) {
                ClipNote n;
                n.start = at - from;
                n.length = std::max(length * 0.5, length - 0.0625);
                n.pitch = pitch;
                n.velocity = part == ChordPart::Bass ? 0.8f : 0.7f;
                out.push_back(n);
            }
        }
    }
    return out;
}

std::vector<ClipNote> bassOnHits(const std::vector<ChordPoint>& chords, double from, double to, std::vector<double> hits) {
    std::vector<ClipNote> out;
    std::sort(hits.begin(), hits.end());
    hits.erase(std::unique(hits.begin(), hits.end(), [](double a, double b) { return std::abs(a - b) < 0.01; }), hits.end());
    for (size_t i = 0; i < hits.size(); ++i) {
        const double at = hits[i];
        if (at < from - 1e-9 || at >= to - 1e-9) continue;
        const ChordPoint* chord = nullptr;
        for (const auto& c : chords)
            if (c.quarter <= at + 1e-9) chord = &c;
        const ChordDef* def = chord ? findChord(chord->type) : nullptr;
        if (!def || def->mask == 0) continue;
        const int pitchClass = chord->bass >= 0 ? chord->bass : chord->root;
        const double next = std::min(i + 1 < hits.size() ? hits[i + 1] : to, to);
        ClipNote n;
        n.start = std::max(0.0, at - from);
        n.length = std::max(0.125, std::min(1.0, next - at) * 0.9);
        n.pitch = 28 + (((pitchClass - 28) % 12) + 12) % 12;
        n.velocity = 0.85f;
        out.push_back(n);
    }
    return out;
}

std::vector<ClipNote> answerInRests(const std::vector<ChordPoint>& chords, double from, double to,
                                    std::vector<std::pair<double, double>> sounding) {
    std::vector<ClipNote> out;
    std::sort(sounding.begin(), sounding.end());
    // The rests: from where everything heard so far has ended to the next start.
    std::vector<std::pair<double, double>> rests;
    bool begun = false;
    double heardUntil = from;
    for (const auto& [start, end] : sounding) {
        if (end <= from + 1e-9) continue;
        if (start >= to - 1e-9) break;
        if (begun && start - heardUntil >= 1.0 - 1e-9) rests.emplace_back(heardUntil, start);
        begun = true;
        heardUntil = std::max(heardUntil, end);
    }
    if (begun && to - heardUntil >= 1.0 - 1e-9) rests.emplace_back(heardUntil, to);
    // A long held note leaves room too: the answer moves under it from an eighth after it starts.
    for (size_t i = 0; i < sounding.size(); ++i) {
        const double start = sounding[i].first;
        if (start < from - 1e-9 || start >= to - 1e-9) continue;
        double end = std::min(sounding[i].second, to);
        for (size_t j = i + 1; j < sounding.size(); ++j)
            if (sounding[j].first > start + 1e-9) {
                end = std::min(end, sounding[j].first);
                break;
            }
        if (end - start >= 1.75 - 1e-9) rests.emplace_back(start + 0.5, end);
    }
    std::sort(rests.begin(), rests.end());
    for (const auto& [a, b] : rests) {
        const double first = std::ceil(a * 2.0 - 1e-6) / 2.0;
        const int slots = static_cast<int>(std::floor((b - first) * 2.0 + 1e-6));
        const int count = std::min(4, slots >= 3 ? slots - 1 : slots);
        int step = 0;
        for (int i = 0; i < count; ++i) {
            const double at = first + i * 0.5;
            const ChordPoint* chord = nullptr;
            for (const auto& c : chords)
                if (c.quarter <= at + 1e-9) chord = &c;
            const ChordDef* def = chord ? findChord(chord->type) : nullptr;
            if (!def || def->mask == 0) continue;
            std::vector<int> tones;
            for (int pitch = 55; pitch <= 74; ++pitch)
                if (def->mask & (1u << ((((pitch - chord->root) % 12) + 12) % 12))) tones.push_back(pitch);
            if (tones.empty()) continue;
            ClipNote n;
            n.start = at - from;
            n.length = i + 1 == count ? std::max(0.25, std::min(1.5, b - at - (slots >= 3 ? 0.5 : 0.0)) * 0.9) : 0.45;
            n.pitch = tones[std::min(static_cast<size_t>(step++), tones.size() - 1)];
            n.velocity = i + 1 == count ? 0.7f : 0.6f;
            out.push_back(n);
        }
    }
    return out;
}

std::vector<ClipNote> harmonyUnder(const std::vector<ChordPoint>& chords, double from, double to, const std::vector<ClipNote>& tune) {
    std::vector<ClipNote> out;
    for (const auto& note : tune) {
        if (note.start < from - 1e-9 || note.start >= to - 1e-9) continue;
        const ChordPoint* chord = nullptr;
        for (const auto& c : chords)
            if (c.quarter <= note.start + 1e-9) chord = &c;
        const ChordDef* def = chord ? findChord(chord->type) : nullptr;
        if (!def || def->mask == 0) continue;
        for (int pitch = note.pitch - 3; pitch >= note.pitch - 9 && pitch >= 0; --pitch) {
            if (!(def->mask & (1u << ((((pitch - chord->root) % 12) + 12) % 12)))) continue;
            ClipNote n = note;
            n.start = note.start - from;
            n.length = std::min(note.length, to - note.start);
            n.pitch = pitch;
            n.velocity = note.velocity * 0.85f;
            out.push_back(n);
            break;
        }
    }
    return out;
}

int turnChords(std::vector<ClipNote>& notes, const std::vector<int>& which, ChordTurn turn) {
    auto chosen = chosenNotes(notes, which);
    std::stable_sort(chosen.begin(), chosen.end(), [&](size_t a, size_t b) { return notes[a].start < notes[b].start; });
    int moved = 0;
    bool haveCentre = false;
    double centre = 0.0;
    for (size_t i = 0; i < chosen.size();) {
        size_t j = i;
        while (j + 1 < chosen.size() && notes[chosen[j + 1]].start - notes[chosen[i]].start <= 0.125) ++j;
        size_t low = chosen[i], high = chosen[i];
        for (size_t k = i; k <= j; ++k) {
            if (notes[chosen[k]].pitch < notes[low].pitch) low = chosen[k];
            if (notes[chosen[k]].pitch > notes[high].pitch) high = chosen[k];
        }
        const size_t first = i, last = j;
        i = j + 1;
        if (notes[low].pitch == notes[high].pitch) continue;  // one note, or one pitch doubled
        if (turn == ChordTurn::Smooth) {
            // Each note goes to the octave nearest the middle of the chord before, unless
            // another note of its chord is there already. The first chord sets the middle.
            if (haveCentre) {
                for (size_t k = first; k <= last; ++k) {
                    ClipNote& n = notes[chosen[k]];
                    int pitch = n.pitch;
                    while (pitch - centre > 6.0) pitch -= 12;
                    while (centre - pitch >= 6.0) pitch += 12;
                    if (pitch == n.pitch || pitch < 0 || pitch > 127) continue;
                    bool taken = false;
                    for (size_t o = first; o <= last; ++o) taken = taken || (o != k && notes[chosen[o]].pitch == pitch);
                    if (taken) continue;
                    n.pitch = pitch;
                    ++moved;
                }
            }
            double sum = 0.0;
            for (size_t k = first; k <= last; ++k) sum += notes[chosen[k]].pitch;
            centre = sum / static_cast<double>(last - first + 1);
            haveCentre = true;
            continue;
        }
        if (turn == ChordTurn::Open || turn == ChordTurn::Close) {
            auto taken = [&](size_t but, int pitch) {
                for (size_t k = first; k <= last; ++k)
                    if (chosen[k] != but && notes[chosen[k]].pitch == pitch) return true;
                return false;
            };
            if (turn == ChordTurn::Open) {
                // The second pitch from the top, counting each pitch once.
                std::vector<size_t> byPitch;
                for (size_t k = first; k <= last; ++k) byPitch.push_back(chosen[k]);
                std::sort(byPitch.begin(), byPitch.end(), [&](size_t a, size_t b) { return notes[a].pitch > notes[b].pitch; });
                byPitch.erase(std::unique(byPitch.begin(), byPitch.end(), [&](size_t a, size_t b) { return notes[a].pitch == notes[b].pitch; }),
                              byPitch.end());
                if (byPitch.size() < 3) continue;
                const size_t second = byPitch[1];
                const int pitch = notes[second].pitch - 12;
                if (pitch < 0 || taken(second, pitch)) continue;
                notes[second].pitch = pitch;
                ++moved;
            } else {
                const int floor = notes[low].pitch;
                for (size_t k = first; k <= last; ++k) {
                    const size_t at = chosen[k];
                    if (at == low || notes[at].pitch == floor) continue;
                    const int step = (notes[at].pitch - floor) % 12;
                    const int pitch = floor + (step == 0 ? 12 : step);
                    if (pitch == notes[at].pitch || pitch > 127 || taken(at, pitch)) continue;
                    notes[at].pitch = pitch;
                    ++moved;
                }
            }
            continue;
        }
        if (turn == ChordTurn::Up) {
            int pitch = notes[low].pitch;
            while (pitch <= notes[high].pitch) pitch += 12;
            if (pitch > 127) continue;
            notes[low].pitch = pitch;
        } else {
            int pitch = notes[high].pitch;
            while (pitch >= notes[low].pitch) pitch -= 12;
            if (pitch < 0) continue;
            notes[high].pitch = pitch;
        }
        ++moved;
    }
    return moved;
}

namespace {
// The best chord for the notes sounding in [a, b): false when fewer than three note names sound.
bool chordOver(const std::vector<ClipNote>& notes, double a, double b, ChordPoint& out, double& fit) {
    double held[12] = {};
    double low[128] = {};
    for (const auto& n : notes) {
        const double span = std::min(n.start + n.length, b) - std::max(n.start, a);
        if (span <= 1e-9 || n.pitch < 0 || n.pitch > 127) continue;
        held[n.pitch % 12] += span;
        low[n.pitch] += span;
    }
    double total = 0.0;
    int names = 0;
    for (const double h : held) {
        total += h;
        if (h > (b - a) * 0.02) ++names;
    }
    if (names < 3 || !(total > 0.0)) return false;
    // The bass: the lowest pitch that sounds for a real share of the stretch.
    int bass = -1;
    for (int p = 0; p < 128 && bass < 0; ++p)
        if (low[p] > (b - a) * 0.2) bass = p % 12;
    double best = -1e18;
    for (int root = 0; root < 12; ++root)
        for (const auto& def : kChords) {
            if (def.mask == 0) continue;
            double score = 0.0;
            int tones = 0;
            for (int n = 0; n < 12; ++n) {
                const double h = held[(root + n) % 12];
                if (def.mask & (1u << n)) {
                    ++tones;
                    score += h;
                    if (h <= (b - a) * 0.02) score -= total * 0.12;  // a tone nobody plays
                } else {
                    score -= h;
                }
            }
            if (root == bass) score += total * 0.15;
            // A fourth or fifth tone has to earn its place: a note heard for under a tenth of the time is passing.
            score -= std::max(0, tones - 3) * total * 0.2 + tones * total * 1e-4;
            if (score > best) {
                best = score;
                out.root = root;
                out.type = def.id;
                out.bass = -1;
            }
        }
    out.quarter = a;
    fit = best / total;  // 1 and a little: every sounding note is a tone of the chord
    return true;
}
}  // namespace

std::vector<ChordPoint> chordsByBar(const std::vector<ClipNote>& notes, const std::vector<double>& barLines) {
    std::vector<ChordPoint> out;
    auto add = [&](const ChordPoint& c) {
        if (!out.empty() && out.back().root == c.root && out.back().type == c.type) return;
        out.push_back(c);
    };
    for (size_t i = 0; i + 1 < barLines.size(); ++i) {
        const double a = barLines[i], b = barLines[i + 1], mid = (a + b) / 2.0;
        if (!(b > a)) continue;
        ChordPoint whole, first, second;
        double fitWhole = 0.0, fitFirst = 0.0, fitSecond = 0.0;
        const bool any = chordOver(notes, a, b, whole, fitWhole);
        // Two chords only when one chord explains the bar plainly worse than a chord for each half does.
        if (chordOver(notes, a, mid, first, fitFirst) && chordOver(notes, mid, b, second, fitSecond) && first.root != second.root &&
            (!any || (fitFirst + fitSecond) / 2.0 - fitWhole > 0.25)) {
            add(first);
            add(second);
        } else if (any) {
            add(whole);
        }
    }
    return out;
}

std::vector<ChordPoint> chordsFromNotes(const std::vector<ClipNote>& notes) {
    std::vector<ChordPoint> out;
    std::vector<double> starts;
    for (const auto& n : notes)
        if (std::isfinite(n.start) && n.length > 0) starts.push_back(n.start);
    std::sort(starts.begin(), starts.end());
    auto rotate = [](uint16_t mask, int by) {
        return static_cast<uint16_t>(((mask << by) | (mask >> (12 - by))) & 0x0FFF);
    };
    for (size_t i = 0; i < starts.size();) {
        // One place: the starts that follow one another within an eighth of a quarter.
        size_t j = i;
        while (j + 1 < starts.size() && starts[j + 1] - starts[i] <= 0.125) ++j;
        const double at = starts[i], when = starts[j] + 1e-6;
        i = j + 1;
        uint16_t sounding = 0;
        int lowest = 128;
        for (const auto& n : notes) {
            if (!(n.start <= when && n.start + n.length > when)) continue;
            sounding = static_cast<uint16_t>(sounding | (1u << (((n.pitch % 12) + 12) % 12)));
            lowest = std::min(lowest, n.pitch);
        }
        if (lowest > 127 || std::popcount(sounding) < 3) continue;
        const int bass = ((lowest % 12) + 12) % 12;
        ChordPoint found;
        bool any = false;
        // The lowest note as the root first, then every other root, simpler chords before richer ones.
        // Every tone first; then with the fifth left out, as players often do.
        for (int pass = 0; pass < 2 && !any; ++pass)
        for (int step = 0; step < 12 && !any; ++step) {
            const int root = (bass + step) % 12;
            const auto fifth = static_cast<uint16_t>(1u << ((root + 7) % 12));
            if (pass == 1 && (sounding & fifth)) continue;
            const auto heard = static_cast<uint16_t>(pass == 1 ? sounding | fifth : sounding);
            for (const auto& def : kChords) {
                if (def.mask == 0 || (pass == 1 && !(def.mask & (1u << 7))) || rotate(def.mask, root) != heard) continue;
                found.root = root;
                found.type = def.id;
                found.bass = root == bass ? -1 : bass;
                any = true;
                break;
            }
        }
        if (!any) continue;
        found.quarter = std::max(0.0, std::round(at * 4.0) / 4.0);
        if (!out.empty() && out.back().root == found.root && out.back().type == found.type && out.back().bass == found.bass) continue;
        if (!out.empty() && out.back().quarter >= found.quarter - 1e-9) out.pop_back();
        out.push_back(found);
    }
    return out;
}

int fitNotesToChords(std::vector<ClipNote>& notes, const std::vector<int>& which, const std::vector<ChordPoint>& chords,
                     double offset) {
    int moved = 0;
    for (size_t i : chosenNotes(notes, which)) {
        const double at = offset + notes[i].start;
        const ChordPoint* chord = nullptr;
        for (const auto& c : chords)
            if (c.quarter <= at + 1e-9 && (!chord || c.quarter >= chord->quarter)) chord = &c;
        const ChordDef* def = chord ? findChord(chord->type) : nullptr;
        if (!def || def->mask == 0) continue;
        auto mask = def->mask;
        if (chord->bass >= 0) mask = static_cast<uint16_t>(mask | (1u << (((chord->bass - chord->root) % 12 + 12) % 12)));
        const int pitch = toScale(notes[i].pitch, chord->root, mask);
        if (pitch == notes[i].pitch) continue;
        notes[i].pitch = pitch;
        ++moved;
    }
    return moved;
}

bool keyFromNotes(const std::vector<ClipNote>& notes, int& root, bool& minor) {
    static constexpr double kMajor[12] = {6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88};
    static constexpr double kMinor[12] = {6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17};
    double held[12] = {};
    int names = 0;
    for (const auto& n : notes) {
        if (!(n.length > 0) || !std::isfinite(n.length)) continue;
        double& h = held[((n.pitch % 12) + 12) % 12];
        if (h == 0.0) ++names;
        h += std::min(n.length, 8.0);
    }
    if (names < 3) return false;
    auto fit = [&](const double* profile, int tonic) {
        double meanH = 0.0, meanP = 0.0;
        for (int i = 0; i < 12; ++i) meanH += held[i] / 12.0, meanP += profile[i] / 12.0;
        double top = 0.0, a = 0.0, b = 0.0;
        for (int i = 0; i < 12; ++i) {
            const double h = held[(tonic + i) % 12] - meanH, p = profile[i] - meanP;
            top += h * p, a += h * h, b += p * p;
        }
        return a > 0.0 ? top / std::sqrt(a * b) : -1.0;
    };
    double best = -2.0;
    for (int tonic = 0; tonic < 12; ++tonic)
        for (int m = 0; m < 2; ++m) {
            const double r = fit(m ? kMinor : kMajor, tonic);
            if (r > best + 1e-12) best = r, root = tonic, minor = m == 1;
        }
    return true;
}

}  // namespace signalbox
