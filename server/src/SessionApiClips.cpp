// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The clips.* methods for editing clips: trim, split, duplicate, loop,
// fades, gain, tempo following, names, and the audio editor's envelope,
// reverse, normalize, transients, slices and waveform peaks.
#include <algorithm>
#include <cmath>
#include <functional>

#include "signalbox/api/Api.h"
#include "signalbox/api/SessionApi.h"

namespace signalbox::api {

void SessionApi::bindClips() {
    // Runs `edit` on an existing clip; NotFound when it doesn't exist,
    // InvalidValue (with the session's reason when it gives one) when refused.
    auto edit = [this](const json& p, const std::function<bool(const std::string&, const std::string&, std::string&)>& f) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);
        std::string error;
        if (!f(t, c, error))
            throw ApiError(errc::InvalidValue, error.empty() ? "Could not change clip '" + c + "'" : error);
        return clipById(t, c);
    };
    auto pieces = [this](const std::string& t, const std::vector<std::string>& ids) {
        json list = json::array();
        for (const auto& id : ids) list.push_back(clipById(t, id));
        return json{{"clips", list}};
    };

    api_.on("clips.trim", [this, edit](const json& p, CallContext&) {
        return edit(p, [&](const std::string& t, const std::string& c, std::string&) {
            return session_.trimClip(t, c, p["start"].get<double>(), p["end"].get<double>());
        });
    });
    api_.on("clips.split", [this, pieces](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);
        const std::string right = session_.splitClip(t, c, p["at"].get<double>());
        if (right.empty()) throw ApiError(errc::InvalidValue, "The split point must be inside the clip");
        return pieces(t, {c, right});
    });
    api_.on("clips.arrange", [this, pieces](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>();
        track(session_.state(), p["track"]);
        const auto order = p["clips"].get<std::vector<std::string>>();
        for (const auto& c : order) clipById(t, c);
        std::string error;
        if (!session_.arrangeClips(t, order, error)) throw ApiError(errc::InvalidValue, error);
        return pieces(t, order);
    });
    api_.on("clips.splitAt", [this](const json& p, CallContext&) {
        std::vector<Session::ClipRef> refs;
        if (p.contains("clips"))
            for (const auto& r : p["clips"]) {
                const std::string t = r["track"].get<std::string>(), c = r["clip"].get<std::string>();
                clipById(t, c);
                refs.push_back({t, c});
            }
        if (p.contains("tracks"))
            for (const auto& t : p["tracks"]) {
                track(session_.state(), t);
                const auto on = session_.clipsBetween({t.get<std::string>()}, 0.0, 1e12);
                refs.insert(refs.end(), on.begin(), on.end());
            }
        if (!p.contains("clips") && !p.contains("tracks"))
            throw ApiError(errc::InvalidValue, "Name the clips or the tracks to cut");
        const auto made = session_.splitClipsAt(refs, p["at"].get<std::vector<double>>());
        json list = json::array();
        for (const auto& r : made) list.push_back({{"track", r.track}, {"clip", r.clip}});
        return json{{"pieces", list}};
    });
    auto clipRefs = [this](const json& list) {
        std::vector<Session::ClipRef> refs;
        for (const auto& r : list) {
            const std::string t = r["track"].get<std::string>(), c = r["clip"].get<std::string>();
            clipById(t, c);
            refs.push_back({t, c});
        }
        return refs;
    };
    api_.on("clips.crop", [this, clipRefs](const json& p, CallContext&) {
        std::vector<Session::ClipRef> refs;
        if (p.contains("clips")) refs = clipRefs(p["clips"]);
        if (p.contains("tracks"))
            for (const auto& t : p["tracks"]) {
                track(session_.state(), t);
                const auto on = session_.clipsBetween({t.get<std::string>()}, 0.0, 1e12);
                refs.insert(refs.end(), on.begin(), on.end());
            }
        if (!p.contains("clips") && !p.contains("tracks"))
            throw ApiError(errc::InvalidValue, "Name the clips or the tracks to crop");
        const double from = p["from"].get<double>(), to = p["to"].get<double>();
        if (!(to > from)) throw ApiError(errc::InvalidValue, "'to' must be after 'from'");
        json list = json::array();
        for (const auto& r : session_.cropClips(refs, from, to)) list.push_back(clipById(r.track, r.clip));
        return json{{"clips", list}};
    });
    api_.on("clips.clear", [this](const json& p, CallContext&) {
        std::vector<std::string> tracks;
        if (p.contains("tracks"))
            for (const auto& t : p["tracks"]) {
                track(session_.state(), t);
                tracks.push_back(t.get<std::string>());
            }
        const double from = p["from"].get<double>(), to = p["to"].get<double>();
        if (!(to > from)) throw ApiError(errc::InvalidValue, "'to' must be after 'from'");
        if (p.contains("tracks") && tracks.empty()) return json{{"removed", 0}};
        return json{{"removed", std::max(0, session_.clearTime(tracks, from, to))}};
    });
    api_.on("clips.link", [this, clipRefs](const json& p, CallContext&) {
        const auto refs = clipRefs(p["clips"]);
        std::string error;
        if (!session_.linkClips(refs, error)) throw ApiError(errc::InvalidValue, error);
        json list = json::array();
        for (const auto& r : session_.linkedClips(refs.front().track, refs.front().clip))
            list.push_back({{"track", r.track}, {"clip", r.clip}});
        return json{{"link", clipById(refs.front().track, refs.front().clip).value("link", std::string())}, {"clips", list}};
    });
    api_.on("clips.capture", [this](const json& p, CallContext&) {
        const std::string track = p.value("track", std::string());
        if (!track.empty()) {
            bool found = false;
            for (const auto& t : session_.state().tracks) found = found || t.id == track;
            if (!found) throw ApiError(errc::NotFound, "No track with id '" + track + "'", json{{"track", track}});
        }
        std::string error;
        const auto made = session_.captureMidi(track, error);
        if (made.empty()) throw ApiError(errc::InvalidValue, error.empty() ? "Nothing was played to capture" : error);
        json list = json::array();
        for (const auto& r : made) list.push_back({{"track", r.track}, {"clip", r.clip}});
        return json{{"clips", list}};
    });
    api_.on("clips.unlink", [this, clipRefs](const json& p, CallContext&) {
        const auto refs = clipRefs(p["clips"]);
        int linked = 0;
        for (const auto& r : refs) linked += clipById(r.track, r.clip).contains("link") ? 1 : 0;
        session_.unlinkClips(refs);
        return json{{"unlinked", linked}};
    });
    api_.on("clips.join", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>();
        const auto ids = p["clips"].get<std::vector<std::string>>();
        for (const auto& c : ids) clipById(t, c);
        std::string error;
        const std::string joined = session_.joinClips(t, ids, error);
        if (joined.empty()) throw ApiError(errc::InvalidValue, error);
        return clipById(t, joined);
    });
    api_.on("clips.duplicate", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);
        const std::string id = session_.duplicateClip(t, c, p["start"].get<double>());
        if (id.empty()) throw ApiError(errc::InvalidValue, "Could not duplicate clip '" + c + "'");
        return clipById(t, id);
    });
    api_.on("clips.repeat", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);
        const bool toEnd = p.value("toEnd", false);
        if ((p.contains("times") ? 1 : 0) + (p.contains("until") ? 1 : 0) + (toEnd ? 1 : 0) > 1)
            throw ApiError(errc::InvalidValue, "Give at most one of times, until and toEnd");
        std::vector<std::string> ids;
        if (toEnd || p.contains("until")) {
            const double until = toEnd ? -1.0 : p["until"].get<double>();
            if (!toEnd && !(until >= 0.0)) throw ApiError(errc::InvalidValue, "until must be 0 or more");
            std::string error;
            ids = session_.repeatClipUntil(t, c, until, error);
            if (ids.empty()) throw ApiError(errc::InvalidValue, error);
        } else {
            ids = session_.repeatClip(t, c, p.value("times", 1));
        }
        if (ids.empty()) throw ApiError(errc::InvalidValue, "Could not repeat clip '" + c + "'");
        json clips = json::array();
        for (const auto& id : ids) clips.push_back(clipById(t, id));
        return json{{"clips", clips}};
    });
    api_.on("clips.setLoop", [this, edit](const json& p, CallContext&) {
        return edit(p, [&](const std::string& t, const std::string& c, std::string& error) {
            error = "Only MIDI clips and audio clips that follow the tempo can loop";
            return session_.setClipLoop(t, c, p["loop"].get<double>());
        });
    });
    api_.on("clips.setPattern", [this, edit](const json& p, CallContext&) {
        return edit(p, [&](const std::string& t, const std::string& c, std::string& error) {
            int at = 0;
            const bool ok = session_.setClipPattern(t, c, p["pattern"].get<std::string>(), p.value("cycle", 0.0), error, &at);
            // Where the text went wrong goes with the error, for an editor to point at.
            if (!ok && at >= 0 && error.rfind("Only MIDI", 0) != 0) throw ApiError(errc::InvalidValue, error, json{{"at", at}});
            return ok;
        });
    });
    api_.on("clips.setFades", [this, edit](const json& p, CallContext&) {
        return edit(p, [&](const std::string& t, const std::string& c, std::string& error) {
            error = "Only audio clips have fades";
            return session_.setClipFades(t, c, p.value("fadeIn", 0.0), p.value("fadeOut", 0.0));
        });
    });
    api_.on("clips.setWarp", [this, edit](const json& p, CallContext&) {
        return edit(p, [&](const std::string& t, const std::string& c, std::string& error) {
            std::vector<WarpPoint> points;
            for (const auto& w : p["markers"]) points.push_back({w["quarter"].get<double>(), w["time"].get<double>()});
            return session_.setClipWarp(t, c, std::move(points), error);
        });
    });
    api_.on("clips.warpToGrid", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);
        std::string error;
        const int moved = session_.warpClipToGrid(t, c, p.value("grid", 0.25), p.value("strength", 1.0),
                                                  p.value("sensitivity", 0.5), error);
        if (moved < 0) throw ApiError(errc::InvalidValue, error);
        return json{{"moved", moved}, {"clip", clipById(t, c)}};
    });
    api_.on("clips.crossfade", [this, edit](const json& p, CallContext&) {
        return edit(p, [&](const std::string& t, const std::string& c, std::string& error) {
            return session_.crossfadeClip(t, c, p.value("seconds", 0.02), error);
        });
    });
    api_.on("clips.setGain", [this, edit](const json& p, CallContext&) {
        return edit(p, [&](const std::string& t, const std::string& c, std::string&) {
            return session_.setClipGain(t, c, p["gain"].get<float>());
        });
    });
    api_.on("clips.setFollowTempo", [this, edit](const json& p, CallContext&) {
        return edit(p, [&](const std::string& t, const std::string& c, std::string& error) {
            error = "Only audio clips can follow the tempo";
            return session_.setClipStretch(t, c, p["on"].get<bool>(), p.value("bpm", 0.0));
        });
    });
    api_.on("clips.rename", [this, edit](const json& p, CallContext&) {
        return edit(p, [&](const std::string& t, const std::string& c, std::string&) {
            return session_.renameClip(t, c, p["name"].get<std::string>());
        });
    });

    // ---- takes and comping
    api_.on("clips.setMuted", [this, edit](const json& p, CallContext&) {
        return edit(p, [&](const std::string& t, const std::string& c, std::string&) {
            return session_.setClipMuted(t, c, p["muted"].get<bool>());
        });
    });
    api_.on("clips.setColour", [this, edit](const json& p, CallContext&) {
        return edit(p, [&](const std::string& t, const std::string& c, std::string&) {
            return session_.setClipColour(t, c, p["colour"].get<int>());
        });
    });
    api_.on("clips.setLane", [this, edit](const json& p, CallContext&) {
        return edit(p, [&](const std::string& t, const std::string& c, std::string&) {
            return session_.setClipLane(t, c, p["lane"].get<int>());
        });
    });
    api_.on("clips.comp", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);
        std::string error;
        const std::string heard = session_.compClip(t, c, p.value("start", 0.0), p.value("end", 1e18), error);
        if (heard.empty()) throw ApiError(errc::InvalidValue, error.empty() ? "Could not comp clip '" + c + "'" : error);
        json all = json::array();
        const SessionState s = session_.state();
        for (const auto& tr : s.tracks)
            if (tr.id == t)
                for (const auto& k : tr.clips) all.push_back(clipById(t, k.id));
        return json{{"clip", clipById(t, heard)}, {"clips", all}};
    });

    // ---- the audio editor
    api_.on("clips.setEnvelope", [this, edit](const json& p, CallContext&) {
        return edit(p, [&](const std::string& t, const std::string& c, std::string& error) {
            std::vector<GainPoint> points;
            for (const auto& k : p["envelope"]) points.push_back({k["at"].get<double>(), k["gain"].get<float>()});
            return session_.setClipEnvelope(t, c, std::move(points), error);
        });
    });
    api_.on("clips.reverse", [this, edit](const json& p, CallContext&) {
        return edit(p, [&](const std::string& t, const std::string& c, std::string& error) {
            return session_.reverseClip(t, c, error);
        });
    });
    api_.on("clips.normalize", [this, edit](const json& p, CallContext&) {
        return edit(p, [&](const std::string& t, const std::string& c, std::string& error) {
            return session_.normalizeClip(t, c, p.value("peak", 0.0), error);
        });
    });
    api_.on("clips.transients", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        const json clip = clipById(t, c);
        if (clip["type"] != "audio") throw ApiError(errc::InvalidValue, "Only audio clips have transients");
        json list = json::array();
        for (double q : session_.clipTransients(t, c, p.value("sensitivity", 0.5)))
            list.push_back(std::round(q * 1e6) / 1e6);
        return json{{"transients", list}};
    });
    api_.on("clips.toMidi", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        const json clip = clipById(t, c);
        if (clip["type"] != "audio") throw ApiError(errc::InvalidValue, "Only audio clips can be converted to MIDI");
        const std::string to = p.value("toTrack", std::string());
        if (!to.empty()) track(session_.state(), json(to));
        Session::ClipToMidi made;
        std::string error;
        if (!session_.clipToMidi(t, c, p.value("mode", std::string("melody")), to, p.value("sensitivity", 0.5), made, error))
            throw ApiError(errc::InvalidValue, error);
        return json{{"track", made.track}, {"clip", clipById(made.track, made.clip)}, {"notes", made.notes}};
    });
    api_.on("clips.fromLooper", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>();
        track(session_.state(), json(t));
        const std::string to = p.value("toTrack", std::string());
        if (!to.empty()) track(session_.state(), json(to));
        Session::ClipRef made;
        std::string error;
        if (!session_.looperToClip(t, p["slot"].get<int>(), to, p.contains("start") ? p["start"].get<double>() : -1.0, made, error))
            throw ApiError(errc::InvalidValue, error);
        return json{{"track", made.track}, {"clip", clipById(made.track, made.clip)}};
    });
    api_.on("clips.slice", [this, pieces](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);
        std::vector<double> at;
        const bool bars = p.value("bars", false);
        if (static_cast<int>(p.contains("at")) + static_cast<int>(bars) + static_cast<int>(p.contains("every")) > 1)
            throw ApiError(errc::InvalidValue, "Give one of 'at', 'bars' and 'every'");
        if (p.contains("at")) {
            at = p["at"].get<std::vector<double>>();
        } else if (bars || p.contains("every")) {
            at = session_.gridCuts(t, c, bars ? 0.0 : p["every"].get<double>());
            if (at.empty()) throw ApiError(errc::InvalidValue, "No grid line falls inside the clip, or there would be more than 256 pieces");
        } else {
            at = session_.clipTransients(t, c, p.value("sensitivity", 0.5));
        }
        std::string error;
        const auto ids = session_.sliceClip(t, c, at, error);
        if (ids.empty()) throw ApiError(errc::InvalidValue, error);
        return pieces(t, ids);
    });
    api_.on("clips.peaks", [this](const json& p, CallContext&) {
        const std::string t = p["track"].get<std::string>(), c = p["clip"].get<std::string>();
        clipById(t, c);
        const SessionState s = session_.state();
        const Clip* clip = nullptr;
        for (const auto& ti : s.tracks)
            if (ti.id == t)
                for (const auto& x : ti.clips)
                    if (x.id == c) clip = &x;
        if (!clip || !clip->audio) throw ApiError(errc::InvalidValue, "Only audio clips have a waveform");
        const AudioData& a = *clip->audio;
        const auto total = static_cast<int64_t>(a.numFrames());
        const int64_t from = std::clamp<int64_t>(p.value("from", int64_t{0}), 0, total);
        const int64_t to = std::clamp<int64_t>(p.value("to", total), from, total);
        const int points = p.value("points", 512);
        json mins = json::array(), maxs = json::array();
        const double per = static_cast<double>(to - from) / points;
        for (int i = 0; i < points && to > from; ++i) {
            const auto a0 = from + static_cast<int64_t>(std::floor(i * per));
            const auto a1 = std::max(a0 + 1, std::min(to, from + static_cast<int64_t>(std::floor((i + 1) * per))));
            float lo = 0.0f, hi = 0.0f;
            for (const auto& ch : a.channels)
                for (int64_t k = a0; k < a1 && k < total; ++k) {
                    lo = std::min(lo, ch[static_cast<size_t>(k)]);
                    hi = std::max(hi, ch[static_cast<size_t>(k)]);
                }
            mins.push_back(std::round(lo * 1e4) / 1e4);
            maxs.push_back(std::round(hi * 1e4) / 1e4);
        }
        return json{{"from", from}, {"to", to}, {"min", mins}, {"max", maxs}};
    });
}

}  // namespace signalbox::api
