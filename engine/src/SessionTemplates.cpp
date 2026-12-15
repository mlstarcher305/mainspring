// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Project templates: a project to start a new one from. Built-in templates
// are project documents handed over by the host (they hold no audio); a
// person's own templates are ordinary project folders in the templates
// folder, audio included.
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>

#include "signalbox/Session.h"

namespace fs = std::filesystem;
using nlohmann::json;

namespace signalbox {

namespace {
// A template's name as a folder name: letters, digits, spaces, - and _.
std::string folderName(const std::string& name) {
    std::string out;
    for (char ch : name)
        out += (std::isalnum(static_cast<unsigned char>(ch)) || ch == '-' || ch == '_' || ch == ' ') ? ch : '_';
    while (!out.empty() && out.back() == ' ') out.pop_back();
    while (!out.empty() && out.front() == ' ') out.erase(out.begin());
    return out;
}
}  // namespace

void Session::setTemplateFolder(const std::string& folder) { templateFolder_ = folder; }

void Session::addBuiltinTemplate(const std::string& id, const std::string& jsonText) {
    TemplateInfo info;
    info.id = id;
    info.name = id;
    info.builtin = true;
    const json j = json::parse(jsonText, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return;
    if (j.contains("template") && j["template"].is_object()) {
        info.name = j["template"].value("name", id);
        info.description = j["template"].value("description", std::string());
    }
    for (auto& b : builtinTemplates_)
        if (b.first.id == id) {
            b = {info, jsonText};
            return;
        }
    builtinTemplates_.push_back({info, jsonText});
}

void Session::addRackPreset(const RackPreset& preset) {
    if (preset.name.empty()) return;
    for (auto& p : rackPresets_)
        if (p.name == preset.name) {
            p = preset;
            return;
        }
    rackPresets_.push_back(preset);
}

std::vector<TemplateInfo> Session::templates() const {
    std::vector<TemplateInfo> out, own;
    std::error_code ec;
    if (!templateFolder_.empty() && fs::is_directory(templateFolder_, ec)) {
        for (const auto& e : fs::directory_iterator(templateFolder_, ec)) {
            if (!e.is_directory(ec) || e.path().extension() != ".signalbox") continue;
            if (!fs::exists(e.path() / "project.json", ec)) continue;
            TemplateInfo t;
            t.id = e.path().stem().string();
            t.name = t.id;
            own.push_back(std::move(t));
        }
    }
    std::sort(own.begin(), own.end(), [](const TemplateInfo& a, const TemplateInfo& b) { return a.name < b.name; });
    // A person's template with a built-in's id stands in for it.
    for (const auto& b : builtinTemplates_)
        if (std::none_of(own.begin(), own.end(), [&](const TemplateInfo& t) { return t.id == b.first.id; })) out.push_back(b.first);
    out.insert(out.end(), own.begin(), own.end());
    return out;
}

bool Session::newFromTemplate(const std::string& id, std::string& error) {
    std::error_code ec;
    const fs::path folder = templateFolder_.empty() ? fs::path() : fs::path(templateFolder_) / (id + ".signalbox");
    if (!folder.empty() && id == folderName(id) && fs::exists(folder / "project.json", ec)) {
        // Opened like any project, then cut loose from its folder: saving
        // asks for a place and copies the audio there, so the template stays as it is.
        if (!open(folder.string(), error)) return false;
        projectPath_.clear();
        dirty_ = false;
        notify(SessionEvent::Kind::Project);
        return true;
    }
    for (const auto& b : builtinTemplates_) {
        if (b.first.id != id) continue;
        if (!loadJson(b.second, {}, error)) return false;
        projectPath_.clear();
        dirty_ = false;
        notify(SessionEvent::Kind::Project);
        return true;
    }
    error = "no template '" + id + "'";
    return false;
}

bool Session::saveTemplate(const std::string& name, bool replace, std::string& error, std::string* id) {
    const std::string stem = folderName(name);
    if (stem.empty()) {
        error = "a template needs a name";
        return false;
    }
    if (templateFolder_.empty()) {
        error = "this Signalbox has no templates folder";
        return false;
    }
    std::error_code ec;
    const fs::path folder = fs::path(templateFolder_) / (stem + ".signalbox");
    if (fs::exists(folder, ec) && !replace) {
        error = "there is a template called '" + stem + "' already";
        return false;
    }
    // save() makes the session that project. A template is a copy, so the
    // session goes back to being the project it was: its folder, its unsaved
    // state and the files its clips play from.
    const std::string wasPath = projectPath_;
    const bool wasDirty = dirty_;
    std::vector<std::pair<Clip*, std::string>> files;
    for (auto& m : tracks_) {
        for (auto& c : m.clips) files.emplace_back(&c, c.file);
        if (m.frozen) files.emplace_back(&*m.frozen, m.frozen->file);
    }
    const bool ok = save(folder.string(), error);
    for (auto& f : files) f.first->file = f.second;
    projectPath_ = wasPath;
    dirty_ = wasDirty;
    notify(SessionEvent::Kind::Project);
    if (ok && id) *id = stem;
    return ok;
}

}  // namespace signalbox
