// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/api/Themes.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>

#include "SignalboxThemes.h"  // generated: kBuiltinThemes
#include "signalbox/api/Api.h"
#include "signalbox/api/ThemeTokens.h"

namespace signalbox::api {

namespace fs = std::filesystem;

namespace {

int64_t nowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

std::string readFile(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

int64_t stampOf(const fs::path& p) {
    std::error_code ec;
    const auto t = fs::last_write_time(p, ec);
    if (ec) return 0;
    return static_cast<int64_t>(t.time_since_epoch().count()) ^ static_cast<int64_t>(fs::file_size(p, ec));
}

struct TokenDef {
    const char* group;
    const char* name;
    json def;
    const char* description;
};

const std::vector<TokenDef>& tokenDefs() {
    static const std::vector<TokenDef> defs = [] {
        std::vector<TokenDef> d;
#define SB_COLOUR(n, v, desc) d.push_back({"colors", #n, v, desc});
#define SB_FONT(n, v, desc) d.push_back({"fonts", #n, v, desc});
#define SB_METRIC(n, v, desc) d.push_back({"metrics", #n, v, desc});
        SIGNALBOX_THEME_COLOURS(SB_COLOUR)
        SIGNALBOX_THEME_FONTS(SB_FONT)
        SIGNALBOX_THEME_METRICS(SB_METRIC)
#undef SB_COLOUR
#undef SB_FONT
#undef SB_METRIC
        return d;
    }();
    return defs;
}

const TokenDef* findToken(const std::string& group, const std::string& name) {
    for (const auto& t : tokenDefs())
        if (group == t.group && name == t.name) return &t;
    return nullptr;
}

const std::regex& idPattern() {
    static const std::regex re("^[a-z0-9][a-z0-9-]{0,63}$");
    return re;
}

std::string defaultUserDir() {
    const char* home = std::getenv("HOME");
    if (!home) return std::string();
    return (fs::path(home) / ".signalbox" / "themes").string();
}

}  // namespace

ThemeStore::ThemeStore(Options options) : options_(std::move(options)) {
    if (options_.userDir.empty()) options_.userDir = defaultUserDir();
    if (options_.userDir == "-") options_.userDir.clear();
    if (!options_.userDir.empty()) settingsFile_ = (fs::path(options_.userDir).parent_path() / "theme.json").string();
    rescan();
    loadSettings();
    if (!find(activeId_) || !find(activeId_)->error.empty()) activeId_ = "dark";
    lastActiveJson_ = active().dump();
}

bool ThemeStore::parseColour(const std::string& text, uint32_t& argb) {
    static const std::regex re("^#([0-9a-fA-F]{3}|[0-9a-fA-F]{6}|[0-9a-fA-F]{8})$");
    if (!std::regex_match(text, re)) return false;
    std::string hex = text.substr(1);
    if (hex.size() == 3) hex = {hex[0], hex[0], hex[1], hex[1], hex[2], hex[2]};
    const uint32_t v = static_cast<uint32_t>(std::stoul(hex, nullptr, 16));
    if (hex.size() == 6) argb = 0xff000000u | v;
    else argb = ((v & 0xffu) << 24) | (v >> 8);  // RRGGBBAA -> AARRGGBB
    return true;
}

json ThemeStore::tokens() {
    json out = json::array();
    for (const auto& t : tokenDefs())
        out.push_back({{"group", t.group}, {"name", t.name}, {"default", t.def}, {"description", t.description}});
    return out;
}

std::vector<std::string> ThemeStore::check(const json& theme) {
    std::vector<std::string> problems;
    if (!theme.is_object()) return {"A theme must be a JSON object"};
    if (!theme.contains("id") || !theme["id"].is_string() || !std::regex_match(theme["id"].get<std::string>(), idPattern()))
        problems.push_back("\"id\" must be lower-case letters, digits and dashes, such as my-theme");
    if (theme.contains("name") && !theme["name"].is_string()) problems.push_back("\"name\" must be a string");
    if (theme.contains("base") && !theme["base"].is_string()) problems.push_back("\"base\" must be a theme id");
    if (theme.contains("dark") && !theme["dark"].is_boolean()) problems.push_back("\"dark\" must be true or false");
    static const std::set<std::string> known = {"id", "name", "base", "dark", "author", "description",
                                                "colors", "fonts", "metrics", "$schema"};
    for (const auto& [k, v] : theme.items())
        if (!known.count(k)) problems.push_back("Unknown key \"" + k + "\"");
    for (const char* group : {"colors", "fonts", "metrics"}) {
        if (!theme.contains(group)) continue;
        const auto& g = theme[group];
        if (!g.is_object()) {
            problems.push_back(std::string("\"") + group + "\" must be an object");
            continue;
        }
        for (const auto& [name, value] : g.items()) {
            if (!findToken(group, name)) {
                problems.push_back(std::string("Unknown token ") + group + "." + name + " (see theme.tokens)");
                continue;
            }
            const std::string where = std::string(group) + "." + name;
            uint32_t c = 0;
            if (std::string(group) == "colors" && (!value.is_string() || !parseColour(value.get<std::string>(), c)))
                problems.push_back(where + " must be a colour like #4fb3ff or #4fb3ff80");
            if (std::string(group) == "fonts" && !value.is_string()) problems.push_back(where + " must be a font name");
            if (std::string(group) == "metrics" && (!value.is_number() || value.get<double>() < 0 || value.get<double>() > 1000))
                problems.push_back(where + " must be a number from 0 to 1000");
        }
    }
    return problems;
}

void ThemeStore::rescan() {
    std::vector<Entry> next;
    auto add = [&](Entry e, const std::string& text, const std::string& idPrefix) {
        json j = json::parse(text, nullptr, false);
        if (j.is_discarded()) {
            e.error = "Not valid JSON";
            if (e.id.empty()) e.id = idPrefix + fs::path(e.file).stem().string();
        } else {
            const auto problems = check(j);
            if (!problems.empty()) e.error = problems.front();
            if (j.is_object() && j.contains("id") && j["id"].is_string()) e.id = idPrefix + j["id"].get<std::string>();
            else e.id = idPrefix + fs::path(e.file).stem().string();
            if (j.is_object() && j.contains("name") && j["name"].is_string()) e.name = j["name"].get<std::string>();
            e.doc = j;
        }
        if (e.name.empty()) e.name = e.id;
        // The first theme with an id wins: built-ins can't be replaced.
        for (const auto& x : next)
            if (x.id == e.id) return;
        next.push_back(std::move(e));
    };
    for (const auto& b : kBuiltinThemes) {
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
            e.stamp = stampOf(f);
            add(std::move(e), readFile(f), "");
        }
    }
    for (const auto& [ext, file] : extensionFiles_) {
        Entry e;
        e.source = "extension:" + ext;
        e.file = file;
        e.stamp = stampOf(file);
        add(std::move(e), readFile(file), ext + "/");
    }
    entries_ = std::move(next);
}

void ThemeStore::loadSettings() {
    if (settingsFile_.empty()) return;
    const json j = json::parse(readFile(settingsFile_), nullptr, false);
    if (j.is_object() && j.contains("theme") && j["theme"].is_string()) activeId_ = j["theme"].get<std::string>();
}

void ThemeStore::saveSettings() const {
    if (settingsFile_.empty()) return;
    std::error_code ec;
    fs::create_directories(fs::path(settingsFile_).parent_path(), ec);
    std::ofstream(settingsFile_, std::ios::trunc) << json{{"theme", activeId_}}.dump(2) << "\n";
}

const ThemeStore::Entry* ThemeStore::find(const std::string& id) const {
    for (const auto& e : entries_)
        if (e.id == id) return &e;
    return nullptr;
}

json ThemeStore::resolve(const Entry& e, int depth) const {
    json out;
    // Start from the base (the dark theme unless the theme names another),
    // or from the token defaults at the root.
    std::string base = e.id == "dark" ? std::string() : std::string("dark");
    if (e.doc.is_object() && e.doc.contains("base") && e.doc["base"].is_string()) base = e.doc["base"].get<std::string>();
    const Entry* b = base.empty() || base == e.id || depth > 8 ? nullptr : find(base);
    if (!b && !base.empty() && base != e.id && depth <= 8) {
        // An extension theme may name a sibling without its prefix.
        const auto slash = e.id.find('/');
        if (slash != std::string::npos) b = find(e.id.substr(0, slash + 1) + base);
    }
    if (b && b->error.empty()) {
        out = resolve(*b, depth + 1);
    } else {
        out = {{"colors", json::object()}, {"fonts", json::object()}, {"metrics", json::object()}, {"dark", true}};
        for (const auto& t : tokenDefs()) out[t.group][t.name] = t.def;
    }
    out["id"] = e.id;
    out["name"] = e.name;
    out["source"] = e.source;
    if (e.doc.is_object()) {
        if (e.doc.contains("dark") && e.doc["dark"].is_boolean()) out["dark"] = e.doc["dark"];
        for (const char* key : {"author", "description"})
            if (e.doc.contains(key) && e.doc[key].is_string()) out[key] = e.doc[key];
            else out.erase(key);
        for (const char* group : {"colors", "fonts", "metrics"})
            if (e.doc.contains(group) && e.doc[group].is_object())
                for (const auto& [name, value] : e.doc[group].items())
                    if (findToken(group, name)) out[group][name] = value;
    }
    // Colours as #RRGGBBAA, the one spelling consumers have to handle.
    for (auto& [name, value] : out["colors"].items()) {
        uint32_t c = 0;
        if (!value.is_string() || !parseColour(value.get<std::string>(), c)) {
            const auto* t = findToken("colors", name);
            parseColour(t->def.get<std::string>(), c);
        }
        char buf[10];
        std::snprintf(buf, sizeof buf, "#%06x%02x", c & 0xffffffu, c >> 24);
        value = buf;
    }
    return out;
}

json ThemeStore::resolved(const std::string& id) const {
    const Entry* e = find(id);
    if (!e) throw ApiError(errc::NotFound, "No theme " + id);
    if (!e->error.empty()) throw ApiError(errc::InvalidValue, "Theme " + id + " can't be used: " + e->error);
    return resolve(*e, 0);
}

json ThemeStore::list() const {
    json out = json::array();
    for (const auto& e : entries_) {
        json j = {{"id", e.id}, {"name", e.name}, {"source", e.source}, {"active", e.id == activeId_}};
        bool dark = true;
        if (e.error.empty()) dark = resolve(e, 0)["dark"].get<bool>();
        j["dark"] = dark;
        if (!e.error.empty()) j["error"] = e.error;
        out.push_back(j);
    }
    return out;
}

void ThemeStore::setActive(const std::string& id) {
    resolved(id);  // throws when it can't be used
    activeId_ = id;
    saveSettings();
    fireIfChanged(true);
}

std::string ThemeStore::save(const json& theme) {
    if (options_.userDir.empty()) throw ApiError(errc::Unavailable, "This Signalbox has no themes folder");
    const auto problems = check(theme);
    if (!problems.empty()) throw ApiError(errc::InvalidValue, problems.front(), json{{"problems", problems}});
    const std::string id = theme["id"].get<std::string>();
    if (const Entry* e = find(id); e && e->source != "user")
        throw ApiError(errc::InvalidValue, "Theme " + id + " is " + e->source + "; save it under another id");
    std::error_code ec;
    fs::create_directories(options_.userDir, ec);
    std::ofstream(fs::path(options_.userDir) / (id + ".json"), std::ios::trunc) << theme.dump(2) << "\n";
    rescan();
    fireIfChanged(false);
    return id;
}

void ThemeStore::remove(const std::string& id) {
    const Entry* e = find(id);
    if (!e) throw ApiError(errc::NotFound, "No theme " + id);
    if (e->source != "user") throw ApiError(errc::InvalidValue, "Only themes in the user folder can be removed");
    std::error_code ec;
    fs::remove(e->file, ec);
    rescan();
    if (activeId_ == id) {
        activeId_ = "dark";
        saveSettings();
    }
    fireIfChanged(false);
}

void ThemeStore::setExtensionThemes(std::vector<std::pair<std::string, std::string>> files) {
    if (files == extensionFiles_) return;
    extensionFiles_ = std::move(files);
    rescan();
    fireIfChanged(false);
}

void ThemeStore::poll() {
    const int64_t now = nowMs();
    if (now - lastScanMs_ < 1000) return;
    lastScanMs_ = now;
    // Cheap check first: has any file we know changed, or a new one appeared?
    bool changed = false;
    for (const auto& e : entries_)
        if (e.source != "built-in" && stampOf(e.file) != e.stamp) changed = true;
    std::error_code ec;
    if (!changed && !options_.userDir.empty() && fs::is_directory(options_.userDir, ec)) {
        size_t n = 0;
        for (const auto& f : fs::directory_iterator(options_.userDir, ec))
            if (f.path().extension() == ".json") ++n;
        size_t have = 0;
        for (const auto& e : entries_)
            if (e.source == "user") ++have;
        changed = n != have;
    }
    if (!changed) return;
    rescan();
    fireIfChanged(false);
}

void ThemeStore::fireIfChanged(bool force) {
    json a;
    try {
        a = active();
    } catch (const ApiError&) {
        // The theme in use broke (a typo while editing it): keep drawing with
        // the last good version until it is fixed.
        return;
    }
    const std::string text = a.dump();
    if (!force && text == lastActiveJson_) {
        changedForApi_ = true;  // the list may have changed
        return;
    }
    lastActiveJson_ = text;
    changedForApi_ = true;
    for (const auto& [id, fn] : listeners_) fn(a);
}

int ThemeStore::addListener(std::function<void(const json&)> fn) {
    listeners_[nextListener_] = std::move(fn);
    return nextListener_++;
}

void ThemeStore::removeListener(int id) { listeners_.erase(id); }

void ThemeStore::bind(Api& api) {
    api.on("theme.list", [this](const json&, CallContext&) { return json{{"themes", list()}, {"active", activeId_}}; });
    api.on("theme.get", [this](const json& p, CallContext&) {
        return resolved(p.contains("id") ? p["id"].get<std::string>() : activeId_);
    });
    api.on("theme.set", [this](const json& p, CallContext&) {
        setActive(p["id"].get<std::string>());
        return active();
    });
    api.on("theme.save", [this](const json& p, CallContext&) {
        const std::string id = save(p["theme"]);
        if (p.value("activate", false)) setActive(id);
        return resolved(id);
    });
    api.on("theme.remove", [this](const json& p, CallContext&) {
        remove(p["id"].get<std::string>());
        return json{{"removed", true}};
    });
    api.on("theme.tokens", [](const json&, CallContext&) { return json{{"tokens", tokens()}}; });
    api.on("theme.check", [](const json& p, CallContext&) {
        const auto problems = check(p["theme"]);
        return json{{"ok", problems.empty()}, {"problems", problems}};
    });
}

}  // namespace signalbox::api
