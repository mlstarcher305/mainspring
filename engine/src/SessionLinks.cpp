// Linked clips: MIDI clips that share one set of notes. Each keeps its own
// place, length, offset, name and mute; the notes, controller points and loop
// length are the same in all of them, and an edit to one is an edit to all.
// Audio clips of one file link too: they share their gain and gain envelope
// (both belong to the sound, not to where a clip sits), and keep their own
// trim, fades, speed and warp markers.
//
// Every clip edit ends in pushClips(), so that is where a change is noticed:
// the clip whose content no longer matches what its link held was the one
// edited, and its content goes to the others.
#include "signalbox/Session.h"

#include <algorithm>

namespace signalbox {

namespace {
bool sameNotes(const std::vector<ClipNote>& a, const std::vector<ClipNote>& b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const ClipNote& x, const ClipNote& y) {
               return x.start == y.start && x.length == y.length && x.pitch == y.pitch && x.velocity == y.velocity &&
                      x.chance == y.chance && x.expression == y.expression;
           });
}
bool sameControls(const std::vector<ClipControl>& a, const std::vector<ClipControl>& b) {
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const ClipControl& x, const ClipControl& y) {
               return x.quarter == y.quarter && x.cc == y.cc && x.value == y.value;
           });
}
bool sameEnvelope(const std::vector<GainPoint>& a, const std::vector<GainPoint>& b) {
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](const GainPoint& x, const GainPoint& y) { return x.time == y.time && x.gain == y.gain; });
}
bool isAudio(const Clip& c) { return c.type == Clip::Type::Audio; }
bool linkable(const Clip&) { return true; }
// Two audio clips play the same sound: one file, or one recording not saved yet.
bool sameSource(const Clip& a, const Clip& b) { return (a.audio && a.audio == b.audio) || (!a.file.empty() && a.file == b.file); }
}  // namespace

bool Session::LinkContent::holds(const Clip& c) const {
    if (isAudio(c)) return gain == c.gain && sameEnvelope(envelope, c.envelope);
    return loopLength == c.loopLength && pattern == c.pattern && patternCycle == c.patternCycle && sameNotes(notes, c.notes) &&
           sameControls(controls, c.controls);
}

void Session::LinkContent::take(const Clip& c) {
    if (isAudio(c)) {
        gain = c.gain;
        envelope = c.envelope;
        return;
    }
    notes = c.notes;
    controls = c.controls;
    loopLength = c.loopLength;
    pattern = c.pattern;
    patternCycle = c.patternCycle;
}

void Session::LinkContent::give(Clip& c) const {
    if (isAudio(c)) {
        c.gain = gain;
        c.envelope = envelope;
        return;
    }
    c.notes = notes;
    c.controls = controls;
    c.loopLength = loopLength;
    c.pattern = pattern;
    c.patternCycle = patternCycle;
}

// Reads the links from the clips as they are (after a project opens, or an
// undo): a link nobody shares any more is dropped.
void Session::rememberLinks() {
    links_.clear();
    std::map<std::string, int> members;
    for (const auto& t : tracks_)
        for (const auto& c : t.clips)
            if (!c.link.empty() && linkable(c)) ++members[c.link];
    // A link is of one sort: the first clip found says which, and audio clips must play the same sound.
    std::map<std::string, const Clip*> first;
    for (auto& t : tracks_)
        for (auto& c : t.clips) {
            if (c.link.empty()) continue;
            if (!linkable(c) || members[c.link] < 2) {
                c.link.clear();
                continue;
            }
            auto [it, isNew] = first.try_emplace(c.link, &c);
            if (!isNew && (isAudio(*it->second) != isAudio(c) || (isAudio(c) && !sameSource(*it->second, c)))) {
                c.link.clear();
                continue;
            }
            if (isNew) links_[c.link].take(c);
        }
    // Dropping a misfit can leave a clip alone in its link.
    members.clear();
    for (const auto& t : tracks_)
        for (const auto& c : t.clips)
            if (!c.link.empty()) ++members[c.link];
    for (auto& t : tracks_)
        for (auto& c : t.clips)
            if (!c.link.empty() && members[c.link] < 2) {
                links_.erase(c.link);
                c.link.clear();
            }
}

void Session::syncLinks(TrackModel& m) {
    if (applying_) return;
    std::vector<TrackModel*> others;
    bool left = false;
    for (auto& c : m.clips) {
        if (c.link.empty() || !linkable(c)) continue;
        if (isAudio(c)) {
            // An audio clip that plays another sound now (it was reversed, bounced or joined) leaves its link.
            bool shared = false;
            for (const auto& t : tracks_)
                for (const auto& o : t.clips) shared = shared || (o.link == c.link && o.id != c.id && isAudio(o) && sameSource(o, c));
            if (!shared) {
                c.link.clear();
                left = true;
                continue;
            }
        }
        auto it = links_.find(c.link);
        if (it == links_.end()) {
            links_[c.link].take(c);
            continue;
        }
        if (it->second.holds(c)) continue;
        it->second.take(c);
        for (auto& t : tracks_)
            for (auto& o : t.clips) {
                if (o.link != c.link || o.id == c.id || !linkable(o) || it->second.holds(o)) continue;
                it->second.give(o);
                if (&t != &m && std::find(others.begin(), others.end(), &t) == others.end()) others.push_back(&t);
            }
    }
    if (left) rememberLinks();  // the clip it left behind may be alone now
    for (TrackModel* t : others) {
        pushClips(*t);
        notify(SessionEvent::Kind::Clips, t->id);
    }
}

bool Session::linkClips(const std::vector<ClipRef>& refs, std::string& error) {
    std::vector<std::pair<TrackModel*, Clip*>> found;
    for (const auto& r : refs) {
        TrackModel* m = findModel(r.track);
        Clip* clip = nullptr;
        if (m)
            for (auto& c : m->clips)
                if (c.id == r.clip) clip = &c;
        if (!clip) {
            error = "no clip '" + r.clip + "' on track '" + r.track + "'";
            return false;
        }
        if (isAudio(*clip) && !clip->audio) {
            error = "'" + r.clip + "' has no audio to share";
            return false;
        }
        if (!found.empty() && isAudio(*found.front().second) != isAudio(*clip)) {
            error = "A link holds MIDI clips or audio clips, not both";
            return false;
        }
        if (!found.empty() && isAudio(*clip) && !sameSource(*found.front().second, *clip)) {
            error = "Linked audio clips play the same file: '" + r.clip + "' plays another";
            return false;
        }
        const bool twice = std::any_of(found.begin(), found.end(), [&](const auto& f) { return f.second == clip; });
        if (!twice) found.push_back({m, clip});
    }
    if (found.size() < 2) {
        error = "Linking takes two or more clips";
        return false;
    }
    EditScope editScope(*this, "Link clips");
    // Joining a link one of them is already in keeps that link; otherwise a new one.
    std::string id = found.front().second->link;
    if (id.empty()) {
        auto used = [&](const std::string& s) {
            if (links_.count(s)) return true;
            for (const auto& t : tracks_)
                for (const auto& c : t.clips)
                    if (c.link == s) return true;
            return false;
        };
        for (int n = 1; id.empty() || used(id); ++n) id = "k" + std::to_string(n);
    }
    LinkContent content;
    content.take(*found.front().second);
    links_[id] = content;
    for (auto& [m, clip] : found) {
        clip->link = id;
        content.give(*clip);
    }
    rememberLinks();  // a link someone left with one clip is gone
    std::vector<TrackModel*> pushed;
    for (auto& f : found)
        if (std::find(pushed.begin(), pushed.end(), f.first) == pushed.end()) pushed.push_back(f.first);
    for (TrackModel* m : pushed) clipsChanged(*m);
    notify(SessionEvent::Kind::Tracks);
    return true;
}

bool Session::unlinkClips(const std::vector<ClipRef>& refs) {
    std::vector<Clip*> found;
    for (const auto& r : refs)
        if (TrackModel* m = findModel(r.track))
            for (auto& c : m->clips)
                if (c.id == r.clip && !c.link.empty()) found.push_back(&c);
    if (found.empty()) return false;
    EditScope editScope(*this, "Unlink clips");
    for (Clip* c : found) c->link.clear();
    rememberLinks();
    notify(SessionEvent::Kind::Tracks);
    markDirty();
    return true;
}

std::vector<Session::ClipRef> Session::linkedClips(const std::string& trackId, const std::string& clipId) const {
    std::string link;
    for (const auto& t : tracks_)
        if (t.id == trackId)
            for (const auto& c : t.clips)
                if (c.id == clipId) link = c.link;
    std::vector<ClipRef> out;
    if (link.empty()) return out;
    for (const auto& t : tracks_)
        for (const auto& c : t.clips)
            if (c.link == link) out.push_back({t.id, c.id});
    return out;
}

}  // namespace signalbox
