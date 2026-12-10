// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/api/Layouts.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>

#include "SignalboxLayouts.h"  // generated: kBuiltinLayouts
#include "signalbox/api/Api.h"

namespace signalbox::api {

namespace fs = std::filesystem;

namespace {

std::string readFile(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

std::string defaultUserDir() {
    const char* home = std::getenv("HOME");
    if (!home) return std::string();
    return (fs::path(home) / ".signalbox" / "layouts").string();
}

const std::regex& idPattern() {
    static const std::regex re("^[a-z0-9][a-z0-9-]{0,63}$");
    return re;
}

const std::regex& viewPattern() {
    static const std::regex re("^[A-Za-z0-9][A-Za-z0-9._:/-]{0,127}$");
    return re;
}

json defaultRegion(const std::string& region) {
    const int size = region == "bottom" ? 360 : region == "right" ? 340 : 300;
    return {{"open", false}, {"size", size}, {"views", json::array()}, {"active", ""}};
}

bool isNumber(const json& j) { return j.is_number(); }

}  // namespace

const std::vector<std::pair<std::string, int>>& LayoutStore::trackElements() {
    // id, default width in pixels (0: fills what is left of its row).
    static const std::vector<std::pair<std::string, int>> e = {
        {"name", 118},   {"clock", 52},  {"arm", 28},        {"mute", 28}, {"solo", 28},  {"volume", 0},
        {"input", 104},  {"monitor", 88}, {"instrument", 0}, {"fx", 40},   {"edit", 36}, {"remove", 24},
        {"meter", 5},    {"kind", 60}};
    return e;
}

json LayoutStore::defaultTracks() {
    auto el = [](const char* id, int row, const char* align) { return json{{"id", id}, {"row", row}, {"align", align}}; };
    return {{"header", "left"},
            {"width", 380},
            {"height", 72},
            {"elements", json::array({el("name", 1, "left"), el("clock", 1, "left"), el("arm", 1, "left"),
                                      el("mute", 1, "left"), el("solo", 1, "left"), el("volume", 1, "fill"),
                                      el("input", 2, "left"), el("monitor", 2, "left"), el("remove", 2, "right"),
                                      el("edit", 2, "right"), el("fx", 2, "right"), el("instrument", 2, "fill"),
                                      el("meter", 1, "right")})}};
}

const std::vector<std::string>& LayoutStore::regions() {
    static const std::vector<std::string> r = {"left", "right", "bottom"};
    return r;
}

LayoutStore::LayoutStore(Options options) : options_(std::move(options)) {
    if (options_.userDir.empty()) options_.userDir = defaultUserDir();
    if (options_.userDir == "-") options_.userDir.clear();
    if (!options_.userDir.empty()) currentFile_ = (fs::path(options_.userDir).parent_path() / "layout.json").string();
    rescan();
    current_ = get("default");
    loadCurrent();
}

std::string LayoutStore::idFromName(const std::string& name) {
    std::string id;
    for (char c : name) {
        const auto u = static_cast<unsigned char>(c);
        if (std::isalnum(u)) id += static_cast<char>(std::tolower(u));
        else if (!id.empty() && id.back() != '-') id += '-';
    }
    while (!id.empty() && id.back() == '-') id.pop_back();
    if (id.size() > 64) id.resize(64);
    return id.empty() ? std::string("layout") : id;
}

std::vector<std::string> LayoutStore::check(const json& layout) {
    std::vector<std::string> problems;
    if (!layout.is_object()) return {"A layout must be a JSON object"};
    if (!layout.contains("id") || !layout["id"].is_string() || !std::regex_match(layout["id"].get<std::string>(), idPattern()))
        problems.push_back("\"id\" must be lower-case letters, digits and dashes, such as my-layout");
    for (const char* k : {"name", "description", "author"})
        if (layout.contains(k) && !layout[k].is_string()) problems.push_back(std::string("\"") + k + "\" must be a string");
    static const std::set<std::string> known = {"id", "name", "description", "author", "regions", "floating", "tracks", "$schema"};
    for (const auto& [k, v] : layout.items())
        if (!known.count(k)) problems.push_back("Unknown key \"" + k + "\"");
    auto checkView = [&](const json& v, const std::string& where) {
        if (!v.is_string() || !std::regex_match(v.get<std::string>(), viewPattern()))
            problems.push_back(where + " must be a view id such as \"mix\"");
    };
    if (layout.contains("regions")) {
        const auto& rs = layout["regions"];
        if (!rs.is_object()) {
            problems.push_back("\"regions\" must be an object");
        } else {
            for (const auto& [name, r] : rs.items()) {
                const auto& names = regions();
                if (std::find(names.begin(), names.end(), name) == names.end()) {
                    problems.push_back("Unknown region \"" + name + "\" (left, right or bottom)");
                    continue;
                }
                if (!r.is_object()) {
                    problems.push_back("regions." + name + " must be an object");
                    continue;
                }
                for (const auto& [k, v] : r.items()) {
                    const std::string where = "regions." + name + "." + k;
                    if (k == "open") {
                        if (!v.is_boolean()) problems.push_back(where + " must be true or false");
                    } else if (k == "size") {
                        if (!isNumber(v) || v.get<double>() < 40 || v.get<double>() > 4000)
                            problems.push_back(where + " must be a number of pixels from 40 to 4000");
                    } else if (k == "views") {
                        if (!v.is_array()) problems.push_back(where + " must be a list of view ids");
                        else
                            for (const auto& id : v) checkView(id, where + "[]");
                    } else if (k == "active") {
                        if (!v.is_string()) problems.push_back(where + " must be a view id or \"\"");
                    } else {
                        problems.push_back("Unknown key \"" + where + "\"");
                    }
                }
            }
        }
    }
    if (layout.contains("floating")) {
        const auto& fl = layout["floating"];
        if (!fl.is_array()) {
            problems.push_back("\"floating\" must be a list");
        } else {
            for (const auto& f : fl) {
                if (!f.is_object() || !f.contains("view")) {
                    problems.push_back("Each floating entry needs a \"view\"");
                    continue;
                }
                checkView(f["view"], "floating[].view");
                for (const auto& [k, v] : f.items()) {
                    if (k == "view") continue;
                    if (k == "open") {
                        if (!v.is_boolean()) problems.push_back("floating[].open must be true or false");
                    } else if (k == "x" || k == "y" || k == "w" || k == "h") {
                        if (!isNumber(v)) problems.push_back("floating[]." + k + " must be a number");
                    } else {
                        problems.push_back("Unknown key \"floating[]." + k + "\"");
                    }
                }
            }
        }
    }
    if (layout.contains("tracks")) {
        const auto& t = layout["tracks"];
        if (!t.is_object()) {
            problems.push_back("\"tracks\" must be an object");
        } else {
            for (const auto& [k, v] : t.items()) {
                const std::string where = "tracks." + k;
                if (k == "header") {
                    if (v != "left" && v != "right") problems.push_back(where + " must be \"left\" or \"right\"");
                } else if (k == "width") {
                    if (!isNumber(v) || v.get<double>() < 120 || v.get<double>() > 900)
                        problems.push_back(where + " must be a number of pixels from 120 to 900");
                } else if (k == "height") {
                    if (!isNumber(v) || v.get<double>() < 24 || v.get<double>() > 600)
                        problems.push_back(where + " must be a number of pixels from 24 to 600");
                } else if (k == "elements") {
                    if (!v.is_array()) {
                        problems.push_back(where + " must be a list");
                        continue;
                    }
                    for (const auto& e : v) {
                        if (!e.is_object() || !e.contains("id") || !e["id"].is_string()) {
                            problems.push_back("Each of tracks.elements needs an \"id\" such as \"mute\"");
                            continue;
                        }
                        for (const auto& [ek, ev] : e.items()) {
                            const std::string w = "tracks.elements[" + e["id"].get<std::string>() + "]." + ek;
                            if (ek == "id") continue;
                            if (ek == "row") {
                                if (!ev.is_number_integer() || ev.get<int>() < 1 || ev.get<int>() > 6)
                                    problems.push_back(w + " must be a row number from 1 to 6");
                            } else if (ek == "align") {
                                if (ev != "left" && ev != "right" && ev != "fill")
                                    problems.push_back(w + " must be \"left\", \"right\" or \"fill\"");
                            } else if (ek == "width") {
                                if (!isNumber(ev) || ev.get<double>() < 0 || ev.get<double>() > 600)
                                    problems.push_back(w + " must be a number of pixels from 0 to 600");
                            } else {
                                problems.push_back("Unknown key \"" + w + "\"");
                            }
                        }
                    }
                } else {
                    problems.push_back("Unknown key \"" + where + "\"");
                }
            }
        }
    }
    return problems;
}

json LayoutStore::normalized(const json& in) {
    json out = in.is_object() ? in : json::object();
    json rs = out.contains("regions") && out["regions"].is_object() ? out["regions"] : json::object();
    std::set<std::string> placed;
    json fixed = json::object();
    for (const auto& name : regions()) {
        json r = defaultRegion(name);
        if (rs.contains(name) && rs[name].is_object())
            for (const auto& [k, v] : rs[name].items()) r[k] = v;
        json views = json::array();
        for (const auto& v : r["views"])
            if (v.is_string() && placed.insert(v.get<std::string>()).second) views.push_back(v);
        r["views"] = views;
        // The active view is one of the region's views, else its first.
        const std::string active = r["active"].is_string() ? r["active"].get<std::string>() : std::string();
        const bool found = std::any_of(views.begin(), views.end(), [&](const json& v) { return v == active; });
        r["active"] = found ? active : views.empty() ? std::string() : views[0].get<std::string>();
        fixed[name] = r;
    }
    out["regions"] = fixed;
    json floating = json::array();
    if (out.contains("floating") && out["floating"].is_array())
        for (const auto& f : out["floating"])
            if (f.is_object() && f.contains("view") && f["view"].is_string() &&
                placed.insert(f["view"].get<std::string>()).second)
                floating.push_back(f);
    out["floating"] = floating;
    // Track headers: what the layout says, the defaults for the rest.
    json tracks = defaultTracks();
    if (out.contains("tracks") && out["tracks"].is_object())
        for (const auto& [k, v] : out["tracks"].items()) tracks[k] = v;
    out["tracks"] = tracks;
    return out;
}

void LayoutStore::rescan() {
    std::vector<Entry> next;
    auto add = [&](Entry e, const std::string& text, const std::string& idPrefix) {
        json j = json::parse(text, nullptr, false);
        if (j.is_discarded()) {
            e.error = "Not valid JSON";
        } else {
            const auto problems = check(j);
            if (!problems.empty()) e.error = problems.front();
            if (j.is_object() && j.contains("id") && j["id"].is_string()) e.id = idPrefix + j["id"].get<std::string>();
            if (j.is_object() && j.contains("name") && j["name"].is_string()) e.name = j["name"].get<std::string>();
            if (j.is_object() && j.contains("description") && j["description"].is_string())
                e.description = j["description"].get<std::string>();
            e.doc = j;
        }
        if (e.id.empty()) e.id = idPrefix + fs::path(e.file).stem().string();
        if (e.name.empty()) e.name = e.id;
        // The first layout with an id wins: built-ins can't be replaced.
        for (const auto& x : next)
            if (x.id == e.id) return;
        next.push_back(std::move(e));
    };
    for (const auto& b : kBuiltinLayouts) {
        Entry e;
        e.source = "built-in";
        e.file = b.file;
        add(std::move(e), b.text, "");
    }
    std::error_code ec;
    if (!options_.userDir.empty() && fs::is_directory(options_.userDir, ec)) {
        std::vector<fs::path> files;
        for (const auto& f : fs::directory_iterator(options_.userDir, ec))
            if (f.path().extension() == ".json") files.push_back(f.path());
        std::sort(files.begin(), files.end());
        for (const auto& f : files) {
            Entry e;
            e.source = "user";
            e.file = f.string();
            add(std::move(e), readFile(f), "");
        }
    }
    for (const auto& [ext, file] : extensionFiles_) {
        Entry e;
        e.source = "extension:" + ext;
        e.file = file;
        add(std::move(e), readFile(file), ext + "/");
    }
    entries_ = std::move(next);
}

const LayoutStore::Entry* LayoutStore::find(const std::string& id) const {
    for (const auto& e : entries_)
        if (e.id == id) return &e;
    return nullptr;
}

json LayoutStore::list() const {
    const_cast<LayoutStore*>(this)->rescan();
    json out = json::array();
    for (const auto& e : entries_) {
        json j = {{"id", e.id}, {"name", e.name}, {"description", e.description}, {"source", e.source}};
        if (!e.error.empty()) j["error"] = e.error;
        out.push_back(j);
    }
    return out;
}

json LayoutStore::get(const std::string& id) const {
    const Entry* e = find(id);
    if (!e) {
        const_cast<LayoutStore*>(this)->rescan();
        e = find(id);
    }
    if (!e) throw ApiError(errc::NotFound, "No layout " + id);
    if (!e->error.empty()) throw ApiError(errc::InvalidValue, "Layout " + id + " can't be used: " + e->error);
    json out = normalized(e->doc);
    out["id"] = e->id;
    out["name"] = e->name;
    return out;
}

bool LayoutStore::modified() const {
    try {
        json a = current_, b = get(baseId_);
        a.erase("id"), a.erase("name"), a.erase("description");
        b.erase("id"), b.erase("name"), b.erase("description");
        return a != b;
    } catch (const ApiError&) {
        return true;
    }
}

void LayoutStore::setCurrent(const json& layout) {
    json l = layout;
    if (l.is_object() && !l.contains("id")) l["id"] = idFromName(baseId_);
    if (l.is_object() && l["id"].is_string() && !std::regex_match(l["id"].get<std::string>(), idPattern()))
        l["id"] = idFromName(l["id"].get<std::string>());
    const auto problems = check(l);
    if (!problems.empty()) throw ApiError(errc::InvalidValue, problems.front(), json{{"problems", problems}});
    current_ = normalized(l);
    saveCurrent();
    bump();
}

void LayoutStore::apply(const std::string& id) {
    current_ = get(id);
    baseId_ = id;
    saveCurrent();
    bump();
}

std::string LayoutStore::save(const json& layout) {
    if (options_.userDir.empty()) throw ApiError(errc::Unavailable, "This Signalbox has no layouts folder");
    const auto problems = check(layout);
    if (!problems.empty()) throw ApiError(errc::InvalidValue, problems.front(), json{{"problems", problems}});
    const std::string id = layout["id"].get<std::string>();
    if (const Entry* e = find(id); e && e->source != "user")
        throw ApiError(errc::InvalidValue, "Layout " + id + " is " + e->source + "; save it under another id");
    std::error_code ec;
    fs::create_directories(options_.userDir, ec);
    std::ofstream(fs::path(options_.userDir) / (id + ".json"), std::ios::trunc) << normalized(layout).dump(2) << "\n";
    rescan();
    return id;
}

std::string LayoutStore::saveCurrentAs(const std::string& name) {
    std::string id = idFromName(name);
    // Never overwrite a built-in or extension layout: pick a free id instead.
    for (int n = 2; find(id) && find(id)->source != "user"; ++n) id = idFromName(name) + "-" + std::to_string(n);
    json l = current_;
    l["id"] = id;
    l["name"] = name;
    save(l);
    current_ = get(id);
    baseId_ = id;
    saveCurrent();
    bump();
    return id;
}

void LayoutStore::remove(const std::string& id) {
    rescan();
    const Entry* e = find(id);
    if (!e) throw ApiError(errc::NotFound, "No layout " + id);
    if (e->source != "user") throw ApiError(errc::InvalidValue, "Only layouts in the user folder can be removed");
    std::error_code ec;
    fs::remove(e->file, ec);
    rescan();
    if (baseId_ == id) baseId_ = "default";
    saveCurrent();
    bump();
}

void LayoutStore::bind(Api& api) {
    api.on("layout.list", [this](const json&, CallContext&) {
        return json{{"layouts", list()}, {"active", baseId_}, {"modified", modified()}};
    });
    api.on("layout.get", [this](const json& p, CallContext&) {
        return p.contains("id") ? get(p["id"].get<std::string>()) : current_;
    });
    api.on("layout.set", [this](const json& p, CallContext&) {
        apply(p["id"].get<std::string>());
        return current_;
    });
    api.on("layout.save", [this](const json& p, CallContext&) {
        const std::string id = save(p["layout"]);
        if (p.value("activate", false)) apply(id);
        else bump();  // the list changed
        return get(id);
    });
    api.on("layout.remove", [this](const json& p, CallContext&) {
        remove(p["id"].get<std::string>());
        return json{{"removed", true}};
    });
    api.on("layout.check", [](const json& p, CallContext&) {
        const auto problems = check(p["layout"]);
        return json{{"ok", problems.empty()}, {"problems", problems}};
    });
}

void LayoutStore::setExtensionLayouts(std::vector<std::pair<std::string, std::string>> files) {
    extensionFiles_ = std::move(files);
    rescan();
}

void LayoutStore::loadCurrent() {
    if (currentFile_.empty()) return;
    const json j = json::parse(readFile(currentFile_), nullptr, false);
    if (!j.is_object()) return;
    if (j.contains("base") && j["base"].is_string() && find(j["base"].get<std::string>())) baseId_ = j["base"].get<std::string>();
    try {
        current_ = get(baseId_);
    } catch (const ApiError&) {
        baseId_ = "default";
        current_ = get(baseId_);
    }
    // A broken saved layout is ignored: the preset it came from is used.
    if (j.contains("layout") && check(j["layout"]).empty()) current_ = normalized(j["layout"]);
}

void LayoutStore::saveCurrent() const {
    if (currentFile_.empty()) return;
    std::error_code ec;
    fs::create_directories(fs::path(currentFile_).parent_path(), ec);
    std::ofstream(currentFile_, std::ios::trunc) << json{{"base", baseId_}, {"layout", current_}}.dump(2) << "\n";
}

}  // namespace signalbox::api
