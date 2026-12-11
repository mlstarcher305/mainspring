// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Missing audio: a project whose files moved opens anyway, with silent clips
// that remember the path they expect, and relinking points them at the file
// in its new place.
#include <algorithm>
#include <filesystem>
#include <map>

#include "signalbox/Session.h"

namespace signalbox {

namespace fs = std::filesystem;

std::vector<Session::MissingAudio> Session::missingAudio() const {
    std::map<std::string, MissingAudio> byFile;
    for (const auto& m : tracks_) {
        auto add = [&](const Clip& c) {
            if (c.type != Clip::Type::Audio || !c.missing) return;
            auto& entry = byFile[c.file];
            entry.file = c.file;
            entry.frames = std::max(entry.frames, c.sourceOffset + c.sourceFrames);
            entry.clips.emplace_back(m.id, c.id);
        };
        for (const auto& c : m.clips) add(c);
        if (m.frozen) add(*m.frozen);
    }
    std::vector<MissingAudio> out;
    for (auto& [file, entry] : byFile) out.push_back(std::move(entry));
    return out;
}

int Session::relinkAudio(const std::string& from, const std::string& to, std::string& error) {
    std::error_code ec;
    const std::string target = fs::absolute(to, ec).string();
    auto audio = std::make_shared<AudioData>();
    if (!readWav(target, *audio, error)) return -1;
    if (audio->numFrames() == 0) {
        error = "the file has no audio";
        return -1;
    }
    bool uses = false;
    for (const auto& m : tracks_) {
        for (const auto& c : m.clips) uses = uses || (c.type == Clip::Type::Audio && c.file == from);
        if (m.frozen) uses = uses || m.frozen->file == from;
    }
    if (!uses) {
        error = "no clip uses " + from;
        return -1;
    }

    EditScope editScope(*this, "Relink audio");
    audioCache_[target] = audio;
    const auto total = static_cast<int64_t>(audio->numFrames());
    int changed = 0;
    for (auto& m : tracks_) {
        bool touched = false;
        auto fix = [&](Clip& c) {
            if (c.type != Clip::Type::Audio || c.file != from) return;
            c.file = target;
            c.audio = audio;
            c.missing = false;
            // Keep the same part of the source, as far as the new file reaches.
            c.sourceOffset = std::clamp<int64_t>(c.sourceOffset, 0, total - 1);
            if (c.sourceFrames <= 0 || c.sourceOffset + c.sourceFrames > total) c.sourceFrames = total - c.sourceOffset;
            ++changed;
            touched = true;
        };
        for (auto& c : m.clips) fix(c);
        if (m.frozen) fix(*m.frozen);
        if (touched) {
            pushClips(m);
            notify(SessionEvent::Kind::Clips, m.id);
        }
    }
    markDirty();
    return changed;
}

}  // namespace signalbox
