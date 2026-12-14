// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The cue list: markers in play order, each with a follow action. The list is
// part of the project (saved and undoable like markers). The engine follows a
// plan built from it, so cue ends, jumps, stops and loops happen on the exact
// sample in the audio thread; this file keeps that plan in step with the
// list, the markers and the sample rate.
#include <algorithm>
#include <cmath>

#include "signalbox/Session.h"

namespace signalbox {

using json = nlohmann::json;

namespace {

const char* followName(CueFollow f) {
    switch (f) {
        case CueFollow::Stop: return "stop";
        case CueFollow::Wait: return "wait";
        case CueFollow::Loop: return "loop";
        case CueFollow::Next: break;
    }
    return "next";
}

CueFollow followFrom(const std::string& s) {
    if (s == "stop") return CueFollow::Stop;
    if (s == "wait") return CueFollow::Wait;
    if (s == "loop") return CueFollow::Loop;
    return CueFollow::Next;
}

const MarkerInfo* findMarker(const std::vector<MarkerInfo>& markers, const std::string& id) {
    for (const auto& m : markers)
        if (m.id == id) return &m;
    return nullptr;
}

constexpr double kMaxWait = 3600.0;

}  // namespace

int Session::cueIndex(const std::string& id) const {
    for (size_t i = 0; i < cues_.size(); ++i)
        if (cues_[i].id == id) return static_cast<int>(i);
    return -1;
}

std::string Session::cueForMarker(const std::string& markerId) const {
    for (const auto& q : cues_)
        if (q.marker == markerId) return q.id;
    return {};
}

bool Session::ensureMarkerCues() {
    bool changed = false;
    // Markers are sorted by time, so each one's earlier neighbour already has
    // its cue by the time we reach it.
    for (size_t mi = 0; mi < markers_.size(); ++mi) {
        const auto& m = markers_[mi];
        if (!cueForMarker(m.id).empty()) continue;
        int index = 0;
        if (mi > 0) {
            const int prev = cueIndex(cueForMarker(markers_[mi - 1].id));
            index = prev >= 0 ? prev + 1 : static_cast<int>(cues_.size());
        }
        CueInfo q;
        q.id = "q" + std::to_string(++cueCounter_);
        q.marker = m.id;
        cues_.insert(cues_.begin() + index, q);
        changed = true;
    }
    if (changed) ++cuesGen_;
    return changed;
}

void Session::cuesFromJson(const json& project) {
    std::vector<CueInfo> list;
    int counter = 0;
    if (project.contains("cues") && project["cues"].is_array())
        for (const auto& c : project["cues"]) {
            if (!c.is_object()) continue;
            CueInfo q;
            q.id = c.value("id", std::string());
            q.marker = c.value("marker", std::string());
            q.endMarker = c.value("end", std::string());
            q.name = c.value("name", std::string());
            q.follow = followFrom(c.value("follow", std::string("next")));
            q.wait = std::clamp(c.value("wait", 0.0), 0.0, kMaxWait);
            q.skip = c.value("skip", false);
            q.loopFrom = std::clamp(c.value("loopFrom", 0), 0, 9999);
            q.loopTo = std::clamp(c.value("loopTo", 0), 0, 9999);
            if (q.marker.empty()) continue;
            if (q.id.empty()) q.id = "q" + std::to_string(counter + 1);
            if (q.id.size() > 1 && q.id[0] == 'q') counter = std::max(counter, std::atoi(q.id.c_str() + 1));
            list.push_back(q);
        }
    const bool same = list.size() == cues_.size() &&
                      std::equal(list.begin(), list.end(), cues_.begin(), [](const CueInfo& a, const CueInfo& b) {
                          return a.id == b.id && a.marker == b.marker && a.endMarker == b.endMarker &&
                                 a.name == b.name && a.follow == b.follow && a.wait == b.wait && a.skip == b.skip &&
                                 a.loopFrom == b.loopFrom && a.loopTo == b.loopTo;
                      });
    cueCounter_ = std::max(counter, static_cast<int>(list.size()));
    if (!same) {
        cues_ = std::move(list);
        ++cuesGen_;
    }
    // Projects from before markers and cues were one thing can have markers
    // with no cue.
    ensureMarkerCues();
    syncCuePlan(true);  // the engine may be a new one (a project was opened)
}

json Session::cuesToJson() const {
    json out = json::array();
    for (const auto& q : cues_) {
        json j = {{"id", q.id}, {"marker", q.marker}, {"follow", followName(q.follow)}};
        if (!q.endMarker.empty()) j["end"] = q.endMarker;
        if (!q.name.empty()) j["name"] = q.name;
        if (q.follow == CueFollow::Wait) j["wait"] = q.wait;
        if (q.skip) j["skip"] = true;
        if (q.loopFrom > 0 && q.loopTo >= q.loopFrom) {
            j["loopFrom"] = q.loopFrom;
            j["loopTo"] = q.loopTo;
        }
        out.push_back(j);
    }
    return out;
}

std::vector<Session::CueSpan> Session::cueSpans() const {
    std::vector<CueSpan> spans;
    spans.reserve(cues_.size());
    for (const auto& q : cues_) {
        CueSpan span;
        if (q.skip) {  // a skipped cue has no span, so nothing plays it
            spans.push_back(span);
            continue;
        }
        if (const MarkerInfo* m = findMarker(markers_, q.marker)) {
            span.start = m->seconds;
            if (!q.endMarker.empty()) {
                if (const MarkerInfo* e = findMarker(markers_, q.endMarker); e && e->seconds > m->seconds)
                    span.end = e->seconds;
            } else {
                // The next marker after it in time (markers are kept sorted).
                for (const auto& n : markers_)
                    if (n.seconds > m->seconds) {
                        span.end = n.seconds;
                        break;
                    }
            }
            if (q.follow == CueFollow::Loop && q.loopFrom > 0 && q.loopTo >= q.loopFrom) {
                // Bars of the first clock, counted from the bar the marker is in.
                if (!clocks_.empty() && clocks_.front().map) {
                    const auto& map = *clocks_.front().map;
                    const int first = map.barAt(map.quarterAt(span.start) + 1e-9);
                    double from = map.secondsAt(map.barQuarter(first + q.loopFrom - 1));
                    double to = map.secondsAt(map.barQuarter(first + q.loopTo));
                    from = std::max(from, span.start);
                    if (span.end >= 0) to = std::min(to, span.end);
                    if (to > from + 1e-6) {
                        span.loopStart = from;
                        span.loopEnd = to;
                    }
                }
            }
        }
        spans.push_back(span);
    }
    return spans;
}

namespace {
const char* const kQuantizeNames[] = {"none", "1/4", "1/2", "1bar", "2bars", "4bars", "8bars"};
}

int Session::quantizeMode(const std::string& name) {
    for (int i = 0; i < 7; ++i)
        if (name == kQuantizeNames[i]) return i;
    return -1;
}

bool Session::setLaunchQuantize(const std::string& mode) {
    for (int i = 0; i < 7; ++i)
        if (mode == kQuantizeNames[i]) {
            if (quantize_ != i) {
                quantize_ = i;
                engine_->setLaunchQuantize(i);
                markDirty();
                notify(SessionEvent::Kind::Transport);
            }
            return true;
        }
    return false;
}

std::string Session::launchQuantize() const { return kQuantizeNames[std::clamp(quantize_, 0, 6)]; }

Session::PendingTransport Session::pendingTransport() const {
    PendingTransport p;
    const auto v = engine_->pending();
    if (v.kind == 0 || sampleRate_ <= 0) return p;
    p.kind = v.kind == 2 ? "stop" : "locate";
    p.atSeconds = static_cast<double>(v.at) / sampleRate_;
    if (v.kind == 1) p.targetSeconds = static_cast<double>(v.target) / sampleRate_;
    return p;
}

void Session::syncCuePlan(bool force) {
    const Engine* engine = engine_.get();
    // Loop bars move with the first clock's tempo and meter (a new map).
    const TimeMap* map = clocks_.empty() ? nullptr : clocks_.front().map.get();
    if (engine_->launchQuantize() != quantize_) engine_->setLaunchQuantize(quantize_);
    if (!force && cuePlanCues_ == cuesGen_ && cuePlanMarkers_ == markersGen_ && cuePlanRate_ == sampleRate_ &&
        cuePlanEngine_ == engine && cuePlanMap_ == map)
        return;
    cuePlanCues_ = cuesGen_;
    cuePlanMarkers_ = markersGen_;
    cuePlanRate_ = sampleRate_;
    cuePlanEngine_ = engine;
    cuePlanMap_ = map;
    if (cues_.empty()) {
        engine_->setCuePlan(nullptr);
        return;
    }
    auto plan = std::make_unique<Engine::CuePlan>();
    const auto spans = cueSpans();
    auto toSamples = [this](double seconds) { return static_cast<int64_t>(std::llround(seconds * sampleRate_)); };
    for (size_t i = 0; i < cues_.size(); ++i) {
        Engine::CueStep st;
        if (spans[i].start >= 0) {
            st.start = toSamples(spans[i].start);
            st.end = spans[i].end >= 0 ? toSamples(spans[i].end) : -1;
            if (st.end >= 0 && st.end <= st.start) st.end = -1;
            if (cues_[i].follow == CueFollow::Loop && spans[i].loopEnd > spans[i].loopStart && spans[i].loopStart >= 0) {
                // Vamping bars: the cue ends at the last of them, and each pass starts at the first.
                st.end = toSamples(spans[i].loopEnd);
                st.loopStart = toSamples(spans[i].loopStart);
            }
        }
        st.follow = static_cast<Engine::CueFollow>(static_cast<int>(cues_[i].follow));
        st.wait = toSamples(cues_[i].wait);
        // A loop with no end can't come round: it just plays on.
        if (st.follow == Engine::CueFollow::Loop && st.end < 0) st.follow = Engine::CueFollow::Next;
        plan->steps.push_back(st);
    }
    // The step after each one: the next that can play.
    int next = -1;
    for (int i = static_cast<int>(plan->steps.size()) - 1; i >= 0; --i) {
        plan->steps[static_cast<size_t>(i)].next = next;
        if (plan->steps[static_cast<size_t>(i)].start >= 0) next = i;
    }
    engine_->setCuePlan(std::move(plan));
}

int Session::cueBars(const std::string& id) const {
    const int i = cueIndex(id);
    if (i < 0 || clocks_.empty() || !clocks_.front().map) return 0;
    CueInfo whole = cues_[static_cast<size_t>(i)];
    const MarkerInfo* m = findMarker(markers_, whole.marker);
    if (!m) return 0;
    double end = -1.0;
    if (!whole.endMarker.empty()) {
        if (const MarkerInfo* e = findMarker(markers_, whole.endMarker); e && e->seconds > m->seconds) end = e->seconds;
    } else {
        for (const auto& n : markers_)
            if (n.seconds > m->seconds) {
                end = n.seconds;
                break;
            }
    }
    if (end < 0) return 0;
    const auto& map = *clocks_.front().map;
    const int first = map.barAt(map.quarterAt(m->seconds) + 1e-9);
    const int last = map.barAt(map.quarterAt(end) - 1e-6);  // the bar the end falls in (or closes)
    return std::max(1, last - first + 1);
}

std::string Session::addCue(const CueInfo& cue, int index, std::string& error) {
    if (!findMarker(markers_, cue.marker)) {
        error = "no marker " + cue.marker;
        return {};
    }
    if (!cue.endMarker.empty() && !findMarker(markers_, cue.endMarker)) {
        error = "no marker " + cue.endMarker;
        return {};
    }
    EditScope editScope(*this, "Add cue");
    CueInfo q = cue;
    q.id = "q" + std::to_string(++cueCounter_);
    q.wait = std::isfinite(q.wait) ? std::clamp(q.wait, 0.0, kMaxWait) : 0.0;
    if (index < 0 || index > static_cast<int>(cues_.size())) index = static_cast<int>(cues_.size());
    cues_.insert(cues_.begin() + index, q);
    ++cuesGen_;
    markDirty();
    syncCuePlan();
    return q.id;
}

bool Session::updateCue(const CueInfo& cue, std::string& error) {
    const int i = cueIndex(cue.id);
    if (i < 0) {
        error = "no cue " + cue.id;
        return false;
    }
    if (!findMarker(markers_, cue.marker)) {
        error = "no marker " + cue.marker;
        return false;
    }
    if (!cue.endMarker.empty() && !findMarker(markers_, cue.endMarker)) {
        error = "no marker " + cue.endMarker;
        return false;
    }
    if (!std::isfinite(cue.wait)) {
        error = "a wait needs a number of seconds";
        return false;
    }
    if (cue.loopFrom < 0 || cue.loopTo < 0 || (cue.loopFrom > 0) != (cue.loopTo > 0) || cue.loopTo < cue.loopFrom) {
        error = "loop bars need a first bar of 1 or more and a last bar at or after it (0 and 0 loop the whole cue)";
        return false;
    }
    EditScope editScope(*this, "Change cue");
    CueInfo q = cue;
    q.wait = std::clamp(q.wait, 0.0, kMaxWait);
    cues_[static_cast<size_t>(i)] = q;
    ++cuesGen_;
    ensureMarkerCues();  // the marker it left keeps a cue of its own
    markDirty();
    syncCuePlan();
    return true;
}

bool Session::removeCue(const std::string& id) {
    const int i = cueIndex(id);
    if (i < 0) return false;
    const std::string marker = cues_[static_cast<size_t>(i)].marker;
    const bool last = std::count_if(cues_.begin(), cues_.end(), [&](const CueInfo& q) { return q.marker == marker; }) == 1;
    if (last && findMarker(markers_, marker)) return removeMarker(marker);  // takes its cues with it
    EditScope editScope(*this, "Remove cue");
    cues_.erase(cues_.begin() + i);
    ++cuesGen_;
    markDirty();
    syncCuePlan();
    return true;
}

bool Session::moveCue(const std::string& id, int index) {
    const int i = cueIndex(id);
    if (i < 0) return false;
    index = std::clamp(index, 0, static_cast<int>(cues_.size()) - 1);
    if (index == i) return true;
    EditScope editScope(*this, "Move cue");
    CueInfo q = cues_[static_cast<size_t>(i)];
    cues_.erase(cues_.begin() + i);
    cues_.insert(cues_.begin() + index, q);
    ++cuesGen_;
    markDirty();
    syncCuePlan();
    return true;
}

void Session::cuesFromMarkers() {
    EditScope editScope(*this, "Cues in timeline order");
    std::vector<CueInfo> list;
    for (const auto& m : markers_) {
        const int at = cueIndex(cueForMarker(m.id));
        CueInfo q;
        if (at >= 0) {
            q = cues_[static_cast<size_t>(at)];
        } else {
            q.id = "q" + std::to_string(++cueCounter_);
            q.marker = m.id;
        }
        list.push_back(q);
    }
    cues_ = std::move(list);
    ++cuesGen_;
    markDirty();
    syncCuePlan();
}

CueState Session::cueState() const {
    CueState s;
    const auto view = engine_->cueView();
    const auto spans = cueSpans();
    const bool fresh = cuePlanCues_ == cuesGen_;  // indexes match the list
    auto idAt = [&](int i) -> std::string {
        return fresh && i >= 0 && i < static_cast<int>(cues_.size()) ? cues_[static_cast<size_t>(i)].id : std::string();
    };
    s.current = idAt(view.current);
    s.queued = idAt(view.queued);
    if (!s.queued.empty()) s.queuedWhen = view.queuedAt >= 0 ? "bar" : "end";
    s.waitLeft = view.waitLeft >= 0 && sampleRate_ > 0 ? static_cast<double>(view.waitLeft) / sampleRate_ : -1.0;
    s.playing = engine_->isPlaying();
    s.positionSeconds = sampleRate_ > 0 ? static_cast<double>(engine_->position()) / sampleRate_ : 0.0;
    if (!s.current.empty()) {
        s.startSeconds = spans[static_cast<size_t>(view.current)].start;
        s.endSeconds = spans[static_cast<size_t>(view.current)].end;
    }
    return s;
}

bool Session::cueGo(std::string& error) {
    syncCuePlan();
    if (cues_.empty()) {
        error = "the cue list is empty";
        return false;
    }
    const auto view = engine_->cueView();
    const auto spans = cueSpans();
    auto playable = [&](int i) { return i >= 0 && i < static_cast<int>(spans.size()) && spans[static_cast<size_t>(i)].start >= 0; };
    auto nextPlayable = [&](int from) {
        for (int i = from; i < static_cast<int>(spans.size()); ++i)
            if (playable(i)) return i;
        return -1;
    };
    if (view.waitLeft >= 0 && playable(view.current)) {  // skip the rest of the wait
        engine_->cueJump(view.current, Engine::CueWhen::Now, true);
    } else if (!engine_->isPlaying()) {
        const int at = playable(view.current) ? view.current : nextPlayable(0);
        if (at < 0) {
            error = "no cue can play (their markers are missing)";
            return false;
        }
        if (at == view.current)
            engine_->play();  // from where it stands ready
        else
            engine_->cueJump(at, Engine::CueWhen::Now, true);
    } else {
        const int next = nextPlayable(view.current + 1);
        if (view.current < 0) {
            const int first = nextPlayable(0);
            if (first < 0) {
                error = "no cue can play (their markers are missing)";
                return false;
            }
            engine_->cueJump(first, Engine::CueWhen::Now, true);
        } else if (next < 0) {
            error = "this is the last cue";
            return false;
        } else {
            engine_->cueJump(next, Engine::CueWhen::End, true);
        }
    }
    notify(SessionEvent::Kind::Transport);
    return true;
}

bool Session::cueJump(const std::string& id, const std::string& when, bool play, std::string& error) {
    syncCuePlan();
    const int i = cueIndex(id);
    if (i < 0) {
        error = "no cue " + id;
        return false;
    }
    if (cueSpans()[static_cast<size_t>(i)].start < 0) {
        error = cues_[static_cast<size_t>(i)].skip ? "cue " + id + " is skipped" : "cue " + id + " has no marker to start from";
        return false;
    }
    Engine::CueWhen w = Engine::CueWhen::Now;
    if (when == "bar")
        w = Engine::CueWhen::Bar;
    else if (when == "end")
        w = Engine::CueWhen::End;
    else if (!when.empty() && when != "now") {
        error = "when is now, bar or end";
        return false;
    }
    engine_->cueJump(i, w, play);
    notify(SessionEvent::Kind::Transport);
    return true;
}

void Session::cueCancel() { engine_->cueCancel(); }

}  // namespace signalbox
