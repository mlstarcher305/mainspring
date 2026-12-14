// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Takes and comping. A take is an ordinary clip: what makes takes work is
// two clip fields every clip has (muted, lane) and one edit (comp) that
// decides which of several overlapping clips is heard where. They work the
// same for audio and MIDI clips.
#include <algorithm>
#include <string>
#include <vector>

#include "signalbox/Session.h"

namespace signalbox {

namespace {

Clip* clipIn(std::vector<Clip>& clips, const std::string& id) {
    for (auto& c : clips)
        if (c.id == id) return &c;
    return nullptr;
}

constexpr double kEps = 1e-6;

}  // namespace

bool Session::setClipMuted(const std::string& trackId, const std::string& clipId, bool muted) {
    EditScope editScope(*this, muted ? "Mute clip" : "Unmute clip");
    TrackModel* m = findModel(trackId);
    Clip* c = m ? clipIn(m->clips, clipId) : nullptr;
    if (!c) return false;
    if (c->muted == muted) return true;
    c->muted = muted;
    clipsChanged(*m);
    return true;
}

bool Session::setClipColour(const std::string& trackId, const std::string& clipId, int colour) {
    TrackModel* m = findModel(trackId);
    Clip* c = m ? clipIn(m->clips, clipId) : nullptr;
    if (!c || colour < -1 || colour > 5) return false;
    if (c->colour == colour) return true;
    EditScope editScope(*this, "Colour clip");
    c->colour = colour;
    clipsChanged(*m);
    return true;
}

bool Session::setClipLane(const std::string& trackId, const std::string& clipId, int lane) {
    EditScope editScope(*this, "Move clip to lane");
    TrackModel* m = findModel(trackId);
    Clip* c = m ? clipIn(m->clips, clipId) : nullptr;
    if (!c || lane < 0 || lane >= kMaxLanes) return false;
    if (c->lane == lane) return true;
    c->lane = lane;
    keepLaneClear(*m, clipId);
    clipsChanged(*m);
    return true;
}

std::string Session::compClip(const std::string& trackId, const std::string& clipId, double start, double end,
                              std::string& error) {
    EditScope editScope(*this, "Comp");
    TrackModel* m = findModel(trackId);
    Clip* chosen = m ? clipIn(m->clips, clipId) : nullptr;
    if (!chosen) {
        error = "no clip '" + clipId + "'";
        return {};
    }
    const Clip::Type type = chosen->type;
    const double cs = chosen->start, ce = clipEndQuarter(*m, *chosen);
    if (end <= start) {
        start = cs;
        end = ce;
    }
    start = std::max(start, cs);
    end = std::min(end, ce);
    if (end - start <= kEps) {
        error = "the range must overlap the clip";
        return {};
    }

    // Splits clip `id` at the range's edges; returns the piece inside [start, end).
    auto inside = [&](std::string id) {
        const Clip* c = clipIn(m->clips, id);
        if (!c) return std::string();
        if (start > c->start + kEps) {
            const std::string right = splitClip(trackId, id, start);
            if (!right.empty()) id = right;
        }
        c = clipIn(m->clips, id);
        if (c && end < clipEndQuarter(*m, *c) - kEps) splitClip(trackId, id, end);
        return id;
    };

    // The others first: ids are collected before any split changes the list.
    std::vector<std::string> others;
    for (const auto& c : m->clips) {
        if (c.id == clipId || c.type != type || c.muted) continue;
        if (c.start < end - kEps && clipEndQuarter(*m, c) > start + kEps) others.push_back(c.id);
    }
    for (const auto& id : others)
        if (Clip* piece = clipIn(m->clips, inside(id))) piece->muted = true;
    const std::string heard = inside(clipId);
    if (Clip* piece = clipIn(m->clips, heard)) piece->muted = false;
    clipsChanged(*m);
    return heard;
}

void Session::placeTake(TrackModel& m, const std::string& clipId) {
    Clip* take = clipIn(m.clips, clipId);
    if (!take) return;
    const double s = take->start, e = clipEndQuarter(m, *take);
    int top = -1;
    for (const auto& c : m.clips)
        if (c.id != clipId && c.start < e - kEps && clipEndQuarter(m, c) > s + kEps) top = std::max(top, c.lane);
    if (top < 0) return;  // nothing under it: an ordinary recording
    take->lane = std::min(top + 1, kMaxLanes - 1);
    // Audio takes replace what was there; MIDI takes layer, as an overdub.
    if (take->type == Clip::Type::Audio) {
        std::string error;
        compClip(m.id, clipId, s, e, error);
    }
}

// ------------------------------------------------------------------ one lane, no overlaps

void Session::keepLaneClear(TrackModel& m, const std::string& clipId) {
    if (applying_) return;
    if (groupDepth_ == 0) {
        lanePushes_.clear();
    } else {
        // A drag: clips this one pushed earlier in the drag start from where
        // they were, so dragging back lets them return.
        for (auto it = lanePushes_.begin(); it != lanePushes_.end();) {
            if (it->second.track == m.id && it->second.anchor == clipId && it->first != clipId) {
                if (Clip* c = clipIn(m.clips, it->first)) c->start = it->second.rest;
                it = lanePushes_.erase(it);
            } else {
                ++it;
            }
        }
    }
    Clip* a = clipIn(m.clips, clipId);
    if (!a) return;
    std::vector<Clip*> lane;
    for (auto& c : m.clips)
        if (c.id != clipId && c.lane == a->lane) lane.push_back(&c);
    std::stable_sort(lane.begin(), lane.end(), [](const Clip* x, const Clip* y) { return x->start < y->start; });
    // Landing inside an earlier clip: start where it ends.
    size_t i = 0;
    for (; i < lane.size() && lane[i]->start < a->start - kEps; ++i) {
        const double end = clipEndQuarter(m, *lane[i]);
        if (end > a->start + kEps) a->start = end;
    }
    // Then everything after it that it now runs into moves later, in a chain.
    double cursor = clipEndQuarter(m, *a);
    for (; i < lane.size(); ++i) {
        Clip* c = lane[i];
        if (c->start < a->start - kEps) continue;  // ends before the anchor's new start (checked above)
        if (c->start >= cursor - kEps) break;
        if (!lanePushes_.count(c->id)) lanePushes_[c->id] = LanePush{m.id, clipId, c->start};
        c->start = cursor;
        cursor = clipEndQuarter(m, *c);
    }
}

double Session::laneFloor(const TrackModel& m, const Clip& c, double oldStart) const {
    double floor = 0.0;
    for (const auto& o : m.clips) {
        if (o.id == c.id || o.lane != c.lane || o.start >= oldStart - kEps) continue;
        const double end = clipEndQuarter(m, o);
        if (end <= oldStart + kEps) floor = std::max(floor, end);
    }
    return floor;
}

}  // namespace signalbox
