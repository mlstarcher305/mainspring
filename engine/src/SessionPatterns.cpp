// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Pattern clips: MIDI clips whose notes are written as a line of text
// (PatternText.h). The text is read when it is set and becomes ordinary
// notes, so playback, export, linking and every editor work as for any clip.
// The clip keeps its text for as long as its notes are the ones the text
// makes; an edit by hand makes it an ordinary clip.
#include <algorithm>
#include <cmath>

#include "signalbox/PatternText.h"
#include "signalbox/Session.h"

namespace signalbox {

namespace {
bool madeBy(const Clip& c, const PatternNotes& made) {
    if (!made.ok || c.loopLength != made.cycles * c.patternCycle || c.notes.size() != made.notes.size()) return false;
    return std::equal(c.notes.begin(), c.notes.end(), made.notes.begin(), [](const ClipNote& x, const ClipNote& y) {
        return x.start == y.start && x.length == y.length && x.pitch == y.pitch && x.velocity == y.velocity && x.chance == y.chance &&
               x.expression.empty();
    });
}
}  // namespace

bool Session::setClipPattern(const std::string& trackId, const std::string& clipId, const std::string& text, double cycleQuarters,
                             std::string& error, int* errorAt) {
    EditScope editScope(*this, "Pattern");
    TrackModel* m = findModel(trackId);
    Clip* c = nullptr;
    if (m)
        for (auto& x : m->clips)
            if (x.id == clipId) c = &x;
    if (!c || c->type != Clip::Type::Midi) {
        error = "Only MIDI clips can be written as a pattern";
        return false;
    }
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        if (c->pattern.empty()) return true;
        c->pattern.clear();
        clipsChanged(*m);
        return true;
    }
    const std::string trimmed = text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
    double cycle = cycleQuarters;
    if (!(cycle > 0.0)) cycle = c->patternCycle;
    if (!(cycle > 0.0)) {
        const ClockModel* clock = findClockModel(m->clock);
        cycle = clock ? clock->meter.quartersPerBar() : 4.0;
    }
    if (!std::isfinite(cycle)) cycle = 4.0;
    const PatternNotes made = patternNotes(trimmed, cycle);
    if (!made.ok) {
        error = made.error;
        // Counted in the text as it was given.
        if (errorAt) *errorAt = made.errorAt + static_cast<int>(first);
        return false;
    }
    c->pattern = trimmed;
    c->patternCycle = cycle;
    c->notes = made.notes;
    c->loopLength = made.cycles * cycle;
    clipsChanged(*m);
    return true;
}

void Session::checkPatterns(TrackModel& m) {
    if (applying_) return;
    for (auto& c : m.clips) {
        if (c.pattern.empty()) continue;
        if (c.type != Clip::Type::Midi || !madeBy(c, patternNotes(c.pattern, c.patternCycle))) c.pattern.clear();
    }
}

}  // namespace signalbox
