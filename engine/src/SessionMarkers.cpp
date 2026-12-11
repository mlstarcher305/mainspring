// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Markers: named places on the timeline, saved with the project and undoable
// like any other edit (they ride along in the project JSON snapshots).
#include <algorithm>
#include <cmath>

#include "signalbox/Session.h"

namespace signalbox {

using json = nlohmann::json;

namespace {

void sortMarkers(std::vector<MarkerInfo>& list) {
    std::stable_sort(list.begin(), list.end(), [](const MarkerInfo& a, const MarkerInfo& b) { return a.seconds < b.seconds; });
}

// "A", "B", ... "Z", "AA", "AB": the first one no marker is called yet.
std::string freeLetterName(const std::vector<MarkerInfo>& list) {
    for (int n = 0;; ++n) {
        std::string name;
        int k = n;
        do {
            name.insert(name.begin(), static_cast<char>('A' + k % 26));
            k = k / 26 - 1;
        } while (k >= 0);
        if (std::none_of(list.begin(), list.end(), [&](const MarkerInfo& m) { return m.name == name; })) return name;
    }
}

}  // namespace

void Session::markersFromJson(const json& project) {
    std::vector<MarkerInfo> list;
    int counter = 0;
    if (project.contains("markers") && project["markers"].is_array())
        for (const auto& m : project["markers"]) {
            if (!m.is_object()) continue;
            MarkerInfo info;
            info.id = m.value("id", std::string());
            info.name = m.value("name", std::string());
            info.seconds = std::max(0.0, m.value("seconds", 0.0));
            info.colour = m.value("colour", -1);
            if (info.id.empty()) info.id = "m" + std::to_string(counter + 1);
            if (info.id.size() > 1 && info.id[0] == 'm')
                counter = std::max(counter, std::atoi(info.id.c_str() + 1));
            list.push_back(info);
        }
    sortMarkers(list);
    const bool same = list.size() == markers_.size() &&
                      std::equal(list.begin(), list.end(), markers_.begin(), [](const MarkerInfo& a, const MarkerInfo& b) {
                          return a.id == b.id && a.name == b.name && a.seconds == b.seconds && a.colour == b.colour;
                      });
    markerCounter_ = std::max(counter, static_cast<int>(list.size()));
    if (same) return;
    markers_ = std::move(list);
    ++markersGen_;
}

json Session::markersToJson() const {
    json out = json::array();
    for (const auto& m : markers_) {
        json j = {{"id", m.id}, {"name", m.name}, {"seconds", m.seconds}};
        if (m.colour >= 0) j["colour"] = m.colour;
        out.push_back(j);
    }
    return out;
}

std::string Session::addMarker(double seconds, const std::string& name, int colour) {
    EditScope editScope(*this, "Add marker");
    MarkerInfo m;
    m.id = "m" + std::to_string(++markerCounter_);
    m.name = name.empty() ? freeLetterName(markers_) : name;
    m.seconds = std::isfinite(seconds) ? std::max(0.0, seconds) : 0.0;
    m.colour = colour;
    markers_.push_back(m);
    sortMarkers(markers_);
    ++markersGen_;
    markDirty();
    return m.id;
}

bool Session::updateMarker(const MarkerInfo& marker, std::string& error) {
    auto it = std::find_if(markers_.begin(), markers_.end(), [&](const MarkerInfo& m) { return m.id == marker.id; });
    if (it == markers_.end()) {
        error = "no marker " + marker.id;
        return false;
    }
    if (marker.name.empty()) {
        error = "a marker needs a name";
        return false;
    }
    if (!std::isfinite(marker.seconds)) {
        error = "a marker needs a time";
        return false;
    }
    EditScope editScope(*this, "Change marker");
    it->name = marker.name;
    it->seconds = std::max(0.0, marker.seconds);
    it->colour = marker.colour;
    sortMarkers(markers_);
    ++markersGen_;
    markDirty();
    return true;
}

bool Session::removeMarker(const std::string& id) {
    auto it = std::find_if(markers_.begin(), markers_.end(), [&](const MarkerInfo& m) { return m.id == id; });
    if (it == markers_.end()) return false;
    EditScope editScope(*this, "Remove marker");
    markers_.erase(std::find_if(markers_.begin(), markers_.end(), [&](const MarkerInfo& m) { return m.id == id; }));
    // Cues that start at it go with it; cues that end at it end at the next marker instead.
    const size_t before = cues_.size();
    std::erase_if(cues_, [&](const CueInfo& q) { return q.marker == id; });
    bool cuesChanged = cues_.size() != before;
    for (auto& q : cues_)
        if (q.endMarker == id) {
            q.endMarker.clear();
            cuesChanged = true;
        }
    if (cuesChanged) ++cuesGen_;
    ++markersGen_;
    markDirty();
    return true;
}

}  // namespace signalbox
