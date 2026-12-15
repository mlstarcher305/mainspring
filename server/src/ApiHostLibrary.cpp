// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The library.* methods: everything installed on this computer in one list
// (extensions, track kinds, signal track types, sound modules, themes and
// layouts), each with what it adds, where it came from, whether it is on,
// and what can be done with it. Settings > Extensions shows this list; the
// CLI and MCP clients see the same thing.
//
// The list is built from the same calls that manage each part
// (extensions.list, kinds.list, theme.list, ...), so it can't disagree with
// them, plus the sound modules folder, which only this file knows about.
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

#include "signalbox/api/ApiHost.h"
#include "signalbox/MidiEffects.h"

namespace signalbox::api {

namespace fs = std::filesystem;

namespace {

std::string readText(const fs::path& p, size_t limit = 1 << 20) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return {};
    std::string s(limit, '\0');
    in.read(s.data(), static_cast<std::streamsize>(limit));
    s.resize(static_cast<size_t>(in.gcount()));
    return s;
}

std::string trim(std::string s) {
    const auto b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) return {};
    const auto e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

// The first sentence of a text, at most about 200 characters.
std::string firstSentence(const std::string& text) {
    std::string t = trim(text);
    for (size_t i = 0; i + 1 < t.size(); ++i)
        if (t[i] == '.' && (t[i + 1] == ' ' || t[i + 1] == '\n')) {
            t = t.substr(0, i + 1);
            break;
        }
    if (t.size() > 220) t = t.substr(0, 217) + "...";
    return t;
}

// What a source file's opening comment says about it: the first paragraph
// after the title line, skipping licence lines. "// Title\n// SPDX..\n//\n//
// A stereo room reverb ..." gives "A stereo room reverb ...".
std::string describeFromComments(const std::string& source) {
    std::istringstream in(source);
    std::string line, para;
    bool afterBreak = false, sawText = false;
    int lines = 0;
    while (std::getline(in, line) && ++lines < 40) {
        const std::string t = trim(line);
        if (t.rfind("//", 0) != 0) {
            if (!t.empty() || !para.empty()) break;
            continue;
        }
        std::string body = trim(t.substr(2));
        if (body.rfind("SPDX", 0) == 0 || body.rfind("Copyright", 0) == 0 || body.rfind("Build:", 0) == 0) {
            if (!para.empty()) break;
            continue;
        }
        if (body.empty()) {
            if (!para.empty()) break;
            afterBreak = true;
            continue;
        }
        // The very first line is usually just the module's title.
        if (!sawText && !afterBreak && para.empty()) {
            sawText = true;
            // A first line that is a whole sentence is the description itself.
            if (body.find(':') == std::string::npos && body.back() != '.') continue;
        }
        sawText = true;
        para += (para.empty() ? "" : " ") + body;
    }
    return firstSentence(para);
}

// declare <key> "<value>"; in a Faust file.
std::string faustDeclare(const std::string& source, const std::string& key) {
    const std::string needle = "declare " + key + " \"";
    const auto at = source.find(needle);
    if (at == std::string::npos) return {};
    const auto start = at + needle.size();
    const auto end = source.find('"', start);
    return end == std::string::npos ? std::string() : source.substr(start, end - start);
}

std::string prettyName(const std::string& stem) {
    std::string out;
    bool up = true;
    for (char c : stem) {
        if (c == '-' || c == '_') {
            out += ' ';
            up = true;
            continue;
        }
        out += up ? static_cast<char>(std::toupper(static_cast<unsigned char>(c))) : c;
        up = false;
    }
    return out;
}

json can(bool toggle, bool reload, bool reveal, bool remove, bool use = false) {
    return {{"toggle", toggle}, {"reload", reload}, {"reveal", reveal}, {"remove", remove}, {"use", use}};
}

json add(const std::string& type, const std::string& name, const std::string& detail = {}) {
    return {{"type", type}, {"name", name}, {"detail", detail}};
}

json item(const std::string& type, const std::string& id, const std::string& name) {
    return {{"id", type + ":" + id},
            {"type", type},
            {"name", name},
            {"description", ""},
            {"version", ""},
            {"source", "built-in"},
            {"from", ""},
            {"fromName", ""},
            {"path", ""},
            {"enabled", true},
            {"active", false},
            {"status", "on"},
            {"problem", ""},
            {"inUse", 0},
            {"can", can(false, false, false, false)},
            {"adds", json::array()},
            {"permissions", json::array()},
            {"hardware", json::array()}};
}

std::string holdsText(const json& holds) {
    std::vector<std::string> words;
    for (const auto& h : holds) {
        const std::string s = h.get<std::string>();
        words.push_back(s == "audio" ? "audio clips" : s == "midi" ? "MIDI notes" : s == "signal" ? "signal lanes" : s);
    }
    std::string out;
    for (size_t i = 0; i < words.size(); ++i) out += (i ? (i + 1 == words.size() ? " and " : ", ") : "") + words[i];
    return out;
}

}  // namespace

// ------------------------------------------------------------------ modules

std::vector<std::string> ApiHost::disabledModules() const {
    std::vector<std::string> out;
    if (options_.modulesDir.empty()) return out;
    const json j = json::parse(readText(fs::path(options_.modulesDir) / "settings.json"), nullptr, false);
    if (j.is_object() && j.contains("disabled") && j["disabled"].is_array())
        for (const auto& id : j["disabled"])
            if (id.is_string()) out.push_back(id.get<std::string>());
    return out;
}

void ApiHost::setModuleEnabled(const std::string& id, bool on) {
    if (options_.modulesDir.empty())
        throw ApiError(errc::Unavailable, "This Signalbox has no modules folder to remember the choice in");
    auto list = disabledModules();
    list.erase(std::remove(list.begin(), list.end(), id), list.end());
    if (!on) list.push_back(id);
    std::error_code ec;
    fs::create_directories(options_.modulesDir, ec);
    std::ofstream out(fs::path(options_.modulesDir) / "settings.json", std::ios::trunc);
    out << json{{"disabled", list}}.dump(2) << "\n";
}

json ApiHost::moduleItems() {
    json out = json::array();
    const auto disabled = disabledModules();
    const std::set<std::string> off(disabled.begin(), disabled.end());
    // How many slots in the open project use each file.
    std::map<std::string, int> uses;
    for (const auto& t : session_.state().tracks)
        for (const auto& s : t.slots)
            if (!s.spec.path.empty()) {
                std::error_code ec;
                uses[fs::weakly_canonical(s.spec.path, ec).string()]++;
            }
    for (const auto& t : session_.state().tracks)
        for (const auto& fx : t.midiEffects)
            if (!fx.spec.path.empty()) {
                std::error_code ec;
                uses[fs::weakly_canonical(fx.spec.path, ec).string()]++;
            }
    // One sound module: an instrument, an effect or a MIDI effect.
    auto describe = [&](const fs::path& f, const std::string& rel, const std::string& source, const std::string& id) {
        std::error_code ec;
        const bool wasm = f.extension() == ".wasm";
        const std::string folder = rel.find('/') == std::string::npos ? std::string() : rel.substr(0, rel.find('/'));
        std::string text = wasm ? readText(f) : readText(f, 64 * 1024);
        auto says = [&](const char* key) {
            return text.find(std::string("\"") + key + "\":true") != std::string::npos ||
                   text.find(std::string("\"") + key + "\": true") != std::string::npos;
        };
        // Instrument, effect or MIDI effect: the folder says so, else the file does.
        std::string role = folder == "instruments" ? "instrument" : folder == "effects" ? "effect"
                           : folder == "midi-effects" ? "midi-effect" : "";
        if (role.empty()) {
            if (wasm) role = says("midiEffect") ? "midi-effect" : says("instrument") ? "instrument" : "effect";
            else role = text.find("[midi:on]") != std::string::npos || text.find("[nvoices:") != std::string::npos
                            ? "instrument" : "effect";
        }
        std::string name, description, category;
        if (wasm) {
            const auto meta = text.find("{\"name\":\"");
            if (meta != std::string::npos) {
                const auto start = meta + 9, end = text.find('"', start);
                if (end != std::string::npos && end - start < 80) name = text.substr(start, end - start);
            }
            // The C source beside it usually says what it is.
            fs::path src = f;
            src.replace_extension(".c");
            description = describeFromComments(readText(src, 16 * 1024));
        } else {
            name = faustDeclare(text, "name");
            description = faustDeclare(text, "description");
            category = faustDeclare(text, "category");
            if (description.empty()) description = describeFromComments(text);
        }
        if (name.empty()) name = prettyName(f.stem().string());
        const std::string what = role == "midi-effect" ? "MIDI effect" : role;
        if (description.empty())
            description = std::string(wasm ? "A WebAssembly " : "A Faust ") + what + " you can load into a track.";
        json j = item("module", id, name);
        j["description"] = description;
        if (!category.empty()) j["category"] = category;
        j["source"] = source;
        j["path"] = f.string();
        j["enabled"] = !off.count(id);
        j["status"] = off.count(id) ? "off" : "on";
        j["inUse"] = uses[fs::weakly_canonical(f, ec).string()];
        j["can"] = can(true, false, true, source == "user");
        j["adds"].push_back(add(what, name, wasm ? "WebAssembly" : "Faust"));
        j["kind"] = wasm ? "wasm" : "faust";
        j["instrument"] = role == "instrument";
        j["role"] = role;
        return j;
    };
    auto scan = [&](const std::string& root, const std::string& source) {
        if (root.empty()) return;
        std::error_code ec;
        if (!fs::is_directory(root, ec)) return;
        std::vector<fs::path> files;
        for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
             it != fs::recursive_directory_iterator(); it.increment(ec)) {
            if (ec) break;
            if (it.depth() > 2) {
                it.disable_recursion_pending();
                continue;
            }
            const auto ext = it->path().extension().string();
            if (it->is_regular_file(ec) && (ext == ".dsp" || ext == ".wasm")) files.push_back(it->path());
        }
        std::sort(files.begin(), files.end());
        for (const auto& f : files) {
            const std::string rel = fs::relative(f, root, ec).generic_string();
            out.push_back(describe(f, rel, source, source + "/" + rel));
        }
    };
    scan(options_.bundledModulesDir, "built-in");
    scan(options_.modulesDir, "user");
    // Modules that come with an extension (its manifest's "modules").
    if (extensions_)
        for (const auto& [ext, file] : extensions_->moduleFiles()) {
            const fs::path f(file);
            json j = describe(f, f.filename().string(), "extension", ext + "/" + f.filename().string());
            j["from"] = ext;
            j["can"] = can(true, false, true, false);
            out.push_back(std::move(j));
        }
    return out;
}

json ApiHost::enabledModules() {
    json out = json::array();
    for (const auto& m : moduleItems())
        if (m["enabled"].get<bool>())
            out.push_back({{"name", m["name"]},
                           {"path", m["path"]},
                           {"description", m.value("description", std::string())},
                           {"category", m.value("category", std::string())},
                           {"kind", m["kind"]},
                           {"instrument", m["instrument"]},
                           {"role", m["role"]},
                           {"from", m.value("from", std::string())},
                           {"source", m["source"]}});
    return out;
}

// Removed packages and files go to ~/.signalbox/removed, never straight to
// nothing, so a slip can be undone by moving them back.
std::string ApiHost::removeToTrash(const std::string& path) {
    fs::path base;
    if (!options_.modulesDir.empty()) base = fs::path(options_.modulesDir).parent_path();
    else if (!options_.kindsDir.empty()) base = fs::path(options_.kindsDir).parent_path();
    else base = fs::path(path).parent_path();
    const auto stamp = std::chrono::duration_cast<std::chrono::seconds>(
                           std::chrono::system_clock::now().time_since_epoch())
                           .count();
    const fs::path dest = base / "removed" / (std::to_string(stamp) + "-" + fs::path(path).filename().string());
    std::error_code ec;
    fs::create_directories(dest.parent_path(), ec);
    fs::rename(path, dest, ec);
    if (ec) {
        // Another disk: copy, then delete.
        ec.clear();
        fs::copy(path, dest, fs::copy_options::recursive, ec);
        if (!ec) fs::remove_all(path, ec);
    }
    if (ec) throw ApiError(errc::InvalidValue, "Could not move " + path + " to " + dest.string() + ": " + ec.message());
    return dest.string();
}

// ------------------------------------------------------------------ the list

json ApiHost::library() {
    CallContext app;  // the host itself: local, every permission
    app.peer = "library";
    auto call = [&](const std::string& method) {
        try {
            return api_->call(method, json::object(), app);
        } catch (const std::exception&) {
            return json::object();
        }
    };
    json items = json::array();
    const SessionState st = session_.state();

    // Who registered what over the API: connections, mapped to extensions.
    std::map<std::string, std::string> extName;
    std::map<std::string, json> extHardware;
    json extensions = call("extensions.list").value("extensions", json::array());
    for (const auto& e : extensions) {
        extName[e.value("id", "")] = e.value("name", "");
        extHardware[e.value("id", "")] = e.value("hardware", json::array());
    }
    // What an extension's track types and kinds drive: its hardware.
    auto addHardware = [&](json& j, const std::string& ext) {
        if (ext.empty() || !extHardware.count(ext)) return;
        j["hardware"] = extHardware[ext];
        for (const auto& h : extHardware[ext]) j["adds"].push_back(add("hardware", h.get<std::string>()));
    };
    auto ownerExt = [&](const std::string& owner) -> std::string {
        if (owner.rfind("conn:", 0) != 0 || !server_) return owner == "bundled" || owner == "folder" ? "" : owner;
        try {
            return server_->extensionOf(std::stoull(owner.substr(5)));
        } catch (const std::exception&) {
            return {};
        }
    };
    std::map<std::string, json> addsByExt;
    const auto ports = session_.ports();
    std::map<std::string, std::string> portNames;
    for (const auto& p : ports) {
        portNames[p.id] = p.name.empty() ? p.id : p.name;
        const std::string ext = ownerExt(p.owner);
        if (!ext.empty() && p.mirror.empty()) {
            char rate[32];
            std::snprintf(rate, sizeof rate, "%g frames a second", p.rateHz);
            addsByExt[ext].push_back(add("output", portNames[p.id], rate));
        }
    }

    // ---- track kinds
    std::map<std::string, int> kindUse;
    for (const auto& t : st.tracks) kindUse[t.kind]++;
    for (const auto& d : session_.kinds().list()) {
        json j = item("kind", d.id, d.name);
        j["description"] = d.description.empty() ? "Tracks that hold " + holdsText(d.holds) + "." : d.description;
        const bool on = session_.kinds().enabled(d.id);
        j["enabled"] = on;
        j["status"] = on ? "on" : "off";
        j["inUse"] = kindUse[d.id];
        const std::string ext = ownerExt(d.owner);
        if (d.owner == "bundled") {
            j["source"] = "built-in";
        } else if (d.owner == "folder") {
            j["source"] = "user";
            j["path"] = d.folder;
        } else if (!ext.empty()) {
            j["source"] = "extension";
            j["from"] = ext;
            j["fromName"] = extName.count(ext) ? extName[ext] : ext;
            addsByExt[ext].push_back(add("track kind", d.name, "holds " + holdsText(d.holds)));
        } else {
            j["source"] = "client";
        }
        std::string detail = "holds " + holdsText(d.holds);
        if (session_.kinds().replaced(d.id)) detail += "; replaces the built-in one";
        j["adds"].push_back(add("track kind", d.name + " track", detail));
        if (!d.controls.empty()) {
            const json c = json::parse(d.controls, nullptr, false);
            if (c.is_array() && !c.empty())
                j["adds"].push_back(add("mixer controls", std::to_string(c.size()) + " controls on its mixer strip"));
        }
        for (const auto& s : d.slots)
            if (!s.kind.empty() && s.kind != "builtin")
                j["adds"].push_back(add(s.slot == 0 ? "instrument" : "effect",
                                        s.name.empty() ? fs::path(s.path).stem().string() : s.name, s.kind));
        addHardware(j, ext);
        const bool folder = d.owner == "folder";
        j["can"] = can(true, folder, folder, folder);
        items.push_back(std::move(j));
    }

    // Packages in the kinds folder that were not taken: unreadable, or not a
    // track kind at all (an audio or MIDI track with a sound loaded). Listed
    // with the reason so they can be seen and removed.
    for (const auto& r : session_.kinds().refused()) {
        json j = item("kind", r.id, r.name);
        j["description"] = "A package in the track types folder that Signalbox did not load.";
        j["enabled"] = false;
        j["status"] = "error";
        j["problem"] = r.error;
        j["inUse"] = kindUse[r.id];
        j["source"] = "user";
        j["path"] = r.folder;
        j["can"] = can(false, true, true, true);
        items.push_back(std::move(j));
    }

    // ---- signal track types (presets of the signal kind, offered by extensions)
    for (const auto& t : session_.trackTypes()) {
        json j = item("signal-type", t.id, t.name);
        const std::string port = t.port.empty() ? std::string() : (portNames.count(t.port) ? portNames[t.port] : t.port);
        j["description"] = "A signal track with " + std::to_string(t.lanes.size()) +
                           (t.lanes.size() == 1 ? " lane" : " lanes") +
                           (port.empty() ? std::string(".") : ", played out through " + port + ".");
        const std::string ext = ownerExt(t.owner);
        j["source"] = ext.empty() ? "client" : "extension";
        j["from"] = ext;
        j["fromName"] = extName.count(ext) ? extName[ext] : ext;
        j["adds"].push_back(add("track type", t.name + " track", port.empty() ? "" : "sends to " + port));
        if (!port.empty()) j["adds"].push_back(add("output", port));
        addHardware(j, ext);
        if (!ext.empty()) addsByExt[ext].push_back(add("track type", t.name, port.empty() ? "" : "sends to " + port));
        items.push_back(std::move(j));
    }

    // ---- themes and layouts
    const json themes = call("theme.list");
    for (const auto& t : themes.value("themes", json::array())) {
        const std::string id = t.value("id", ""), source = t.value("source", "");
        json j = item("theme", id, t.value("name", id));
        j["description"] = std::string(t.value("dark", true) ? "A dark" : "A light") + " look for the whole window.";
        j["active"] = t.value("active", false);
        j["status"] = t.contains("error") ? "error" : t.value("active", false) ? "in use" : "on";
        j["problem"] = t.value("error", "");
        const bool user = source == "user";
        if (source.rfind("extension:", 0) == 0) {
            const std::string ext = source.substr(10);
            j["source"] = "extension";
            j["from"] = ext;
            j["fromName"] = extName.count(ext) ? extName[ext] : ext;
            addsByExt[ext].push_back(add("theme", t.value("name", id)));
        } else {
            j["source"] = user ? "user" : "built-in";
        }
        j["path"] = themes_->fileOf(id);
        j["adds"].push_back(add("theme", t.value("name", id), t.value("dark", true) ? "dark" : "light"));
        j["can"] = can(false, false, user, user && !t.value("active", false), !t.contains("error"));
        items.push_back(std::move(j));
    }
    const json layouts = call("layout.list");
    for (const auto& l : layouts.value("layouts", json::array())) {
        const std::string id = l.value("id", ""), source = l.value("source", "");
        json j = item("layout", id, l.value("name", id));
        j["description"] = l.value("description", "").empty() ? "An arrangement of the window's panels."
                                                              : l.value("description", "");
        const bool active = layouts.value("active", "") == id;
        j["active"] = active;
        j["status"] = l.contains("error") ? "error" : active ? "in use" : "on";
        j["problem"] = l.value("error", "");
        const bool user = source == "user";
        if (source.rfind("extension:", 0) == 0) {
            const std::string ext = source.substr(10);
            j["source"] = "extension";
            j["from"] = ext;
            j["fromName"] = extName.count(ext) ? extName[ext] : ext;
            addsByExt[ext].push_back(add("layout", l.value("name", id)));
        } else {
            j["source"] = user ? "user" : "built-in";
        }
        j["path"] = layouts_->fileOf(id);
        j["adds"].push_back(add("layout", l.value("name", id)));
        j["can"] = can(false, false, user, user && !active, !l.contains("error"));
        items.push_back(std::move(j));
    }

    // ---- sound modules
    for (auto& m : moduleItems()) {
        m.erase("kind");
        m.erase("instrument");
        m.erase("role");
        // A module an extension brought is listed under the extension too.
        const std::string ext = m.value("from", std::string());
        if (!ext.empty()) {
            for (const auto& a : m["adds"]) addsByExt[ext].push_back(a);
            for (const auto& e : extensions)
                if (e.value("id", "") == ext) m["fromName"] = e.value("name", ext);
        }
        items.push_back(std::move(m));
    }

    // ---- extensions, first, with everything they add
    json extItems = json::array();
    for (const auto& e : extensions) {
        const std::string id = e.value("id", "");
        json j = item("extension", id, e.value("name", id));
        j["description"] = e.value("description", "");
        j["version"] = e.value("version", "");
        j["source"] = "user";
        j["path"] = e.value("path", "");
        const bool on = e.value("enabled", false);
        j["enabled"] = on;
        const std::string state = e.value("state", "");
        j["status"] = !on ? std::string("off") : state.empty() ? std::string("on") : state;
        j["problem"] = e.value("error", "");
        j["permissions"] = e.value("permissions", json::array());
        j["pendingPermissions"] = e.value("pendingPermissions", json::array());
        j["usedPermissions"] = e.value("usedPermissions", json::array());
        j["refusedCalls"] = e.value("refusedCalls", json::array());
        if (!j["pendingPermissions"].empty() && j["problem"].get<std::string>().empty()) {
            std::string names;
            for (const auto& p : j["pendingPermissions"]) names += (names.empty() ? "" : ", ") + p.get<std::string>();
            j["problem"] = "It now asks for more (" + names + ") and runs without until you allow it.";
        }
        j["hardware"] = e.value("hardware", json::array());
        j["usage"] = e.value("usage", "");
        j["lastLine"] = e.contains("lastLine") ? e["lastLine"] : json(nullptr);
        if (!e.value("panel", "").empty()) j["adds"].push_back(add("panel", "Its own page", e.value("panel", "")));
        for (const auto& v : e.value("views", json::array()))
            j["adds"].push_back(add("view", v.value("title", ""), "in the " + v.value("region", "right") + " of the window"));
        if (addsByExt.count(id))
            for (const auto& a : addsByExt[id]) j["adds"].push_back(a);
        for (const auto& h : j["hardware"]) j["adds"].push_back(add("hardware", h.get<std::string>()));
        j["can"] = can(true, on, true, true);
        extItems.push_back(std::move(j));
    }
    for (auto& i : items) extItems.push_back(std::move(i));

    json folders = {{"kinds", options_.kindsDir},
                    {"modules", options_.modulesDir},
                    {"themes", themes_->userDir()},
                    {"layouts", layouts_->userDir()}};
    return {{"items", extItems}, {"folders", folders}};
}

// ------------------------------------------------------------------ methods

void ApiHost::bindLibrary() {
    auto find = [this](const json& p) {
        const std::string id = p["item"].get<std::string>();
        const json all = library();  // keep it alive while looking through it
        for (const auto& i : all["items"])
            if (i["id"] == id) return i;
        throw ApiError(errc::NotFound, "Nothing installed is called " + id);
    };
    auto inner = [this](const std::string& method, const json& params) {
        CallContext app;
        app.peer = "library";
        return api_->call(method, params, app);
    };
    auto after = [this, find](const json& p) -> json {
        try {
            return find(p);
        } catch (const ApiError&) {
            return nullptr;
        }
    };

    // What can go in a MIDI-effect chain: the built-ins, then the Wasm MIDI
    // effects that are turned on (from the modules folders and extensions).
    api_->on("midifx.catalog", [this](const json&, CallContext&) {
        json out = json::array();
        for (const auto& b : builtinMidiEffects())
            out.push_back({{"kind", "builtin"}, {"name", b.name}, {"title", b.title}, {"description", b.description},
                           {"source", "built-in"}, {"path", ""}, {"from", ""}});
        for (const auto& m : moduleItems()) {
            if (m.value("role", "") != "midi-effect" || !m.value("enabled", false) || m.value("kind", "") != "wasm") continue;
            out.push_back({{"kind", "wasm"}, {"name", m["name"]}, {"title", m["name"]}, {"description", m["description"]},
                           {"source", m["source"]}, {"path", m["path"]}, {"from", m.value("from", std::string())}});
        }
        return json{{"effects", out}};
    });
    // An instrument for each track that still plays the default one, picked by
    // the words of the track's name: "Bass" gets the bass guitar, "Strings"
    // the strings, a track named after an installed instrument gets that one.
    api_->on("tracks.instrumentsByName", [this](const json& p, CallContext&) {
        const SessionState state = session_.state();
        std::vector<std::string> only;
        if (p.contains("tracks"))
            for (const auto& id : p["tracks"]) {
                const std::string want = id.get<std::string>();
                if (std::none_of(state.tracks.begin(), state.tracks.end(), [&](const TrackInfo& t) { return t.id == want; }))
                    throw ApiError(errc::NotFound, "No track " + want);
                only.push_back(want);
            }
        const bool replace = p.value("replace", false);
        // The instruments that can be loaded, by the stem of their file ("bassguitar") and by their name.
        struct Module {
            std::string stem, name, kind, path;
        };
        std::vector<Module> modules;
        const auto lower = [](std::string text) {
            std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return text;
        };
        for (const auto& m : enabledModules()) {
            if (!m.value("instrument", false) || m.value("role", std::string()) == "midi-effect") continue;
            // Only what this build can load (one made without Faust has no use for a .dsp).
            const std::string kind = m.value("kind", std::string());
            if (std::find(options_.capabilities.begin(), options_.capabilities.end(), kind) == options_.capabilities.end()) continue;
            const std::string path = m.value("path", std::string());
            modules.push_back({lower(fs::path(path).stem().string()), m.value("name", std::string()), m.value("kind", std::string()), path});
        }
        const auto byStem = [&](const std::string& stem) -> const Module* {
            for (const auto& m : modules)
                if (m.stem == stem) return &m;
            return nullptr;
        };
        // A word of the name, then the instruments to try for it, the first installed one wins.
        // Two-word names come first so "upright bass" is not taken for any bass.
        static const std::vector<std::pair<std::string, std::vector<std::string>>> kWords = {
            {"upright bass", {"uprightbass"}}, {"double bass", {"uprightbass"}}, {"synth bass", {"bass", "bass808"}},
            {"sub bass", {"bass808", "bass"}}, {"electric guitar", {"electricguitar"}}, {"slide guitar", {"slideguitar"}},
            {"electric piano", {"keys"}}, {"pipe organ", {"pipeorgan"}}, {"music box", {"musicbox"}}, {"steel pan", {"steelpan"}},
            {"808", {"bass808"}}, {"bass", {"bassguitar", "uprightbass", "bass"}}, {"piano", {"piano"}}, {"keys", {"keys", "piano"}},
            {"rhodes", {"keys"}}, {"organ", {"organ"}}, {"guitar", {"guitar", "electricguitar"}}, {"strings", {"strings"}},
            {"pad", {"strings", "pulse"}}, {"violin", {"bow", "strings"}}, {"viola", {"bow", "strings"}}, {"cello", {"bow", "strings"}},
            {"flute", {"flute"}}, {"sax", {"sax"}}, {"saxophone", {"sax"}}, {"brass", {"brass"}}, {"horn", {"brass"}}, {"horns", {"brass"}},
            {"trumpet", {"brass"}}, {"trombone", {"brass"}}, {"clarinet", {"woodwind"}}, {"oboe", {"woodwind"}}, {"woodwind", {"woodwind"}},
            {"choir", {"choir"}}, {"voices", {"choir"}}, {"lead", {"lead", "synth"}}, {"melody", {"lead", "synth"}}, {"pluck", {"synthpluck"}},
            {"bell", {"bells"}}, {"bells", {"bells"}}, {"chimes", {"chimes"}}, {"kalimba", {"kalimba"}}, {"harp", {"guitar"}},
            {"marimba", {"mallet"}}, {"vibes", {"mallet"}}, {"vibraphone", {"mallet"}}, {"xylophone", {"mallet"}}, {"mallet", {"mallet"}},
            {"harpsichord", {"harpsichord"}}, {"clav", {"clav"}}, {"mandolin", {"mandolin"}}, {"sitar", {"sitar"}}, {"timpani", {"timpani"}},
            {"pizzicato", {"pizzicato"}}, {"arp", {"synthpluck"}}, {"drone", {"drone"}},
        };
        static const std::vector<std::string> kDrumWords = {"drums", "drum", "kit", "beat", "beats", "percussion"};
        const SlotSpec usual = session_.defaultInstrument();
        struct Pick {
            std::string track, instrument;
            SlotSpec spec;
        };
        std::vector<Pick> picks;
        for (const auto& t : state.tracks) {
            if (!only.empty() && std::find(only.begin(), only.end(), t.id) == only.end()) continue;
            if (!t.holdsType("midi") || t.holdsSignal) continue;
            const SlotSpec now = t.slots.empty() ? SlotSpec{} : t.slots.front().spec;
            const bool untouched = now.empty() || (now.kind == usual.kind && now.name == usual.name && now.path == usual.path);
            if (!untouched && !replace) continue;
            // The name as words, with a space either side so whole words match.
            std::string name = " ";
            for (unsigned char c : t.name) name += std::isalnum(c) ? static_cast<char>(std::tolower(c)) : ' ';
            name += ' ';
            const auto has = [&](const std::string& word) { return name.find(" " + word + " ") != std::string::npos; };
            Pick pick;
            pick.track = t.id;
            // The usual words first.
        for (const auto& [word, stems] : kWords) {
                if (!has(word)) continue;
                for (const auto& stem : stems)
                    if (const Module* m = byStem(stem)) {
                        pick.spec.kind = m->kind;
                        pick.spec.path = m->path;
                        pick.instrument = m->name;
                        break;
                    }
                if (!pick.spec.empty()) break;
            }
            // Drums are the Drum Machine, as in the templates.
            if (pick.spec.empty() && std::any_of(kDrumWords.begin(), kDrumWords.end(), has)) {
                pick.spec.kind = "drums";
                pick.spec.name = "Drum Machine";
                pick.spec.code = "boom";
                pick.instrument = "Drum Machine";
            }
            // Failing those, an installed instrument the track is named after.
            if (pick.spec.empty())
                for (const auto& m : modules)
                    if (m.stem.size() > 2 && (has(m.stem) || has(lower(m.name)))) {
                        pick.spec.kind = m.kind;
                        pick.spec.path = m.path;
                        pick.instrument = m.name;
                        break;
                    }
            if (pick.spec.empty()) continue;
            if (pick.spec.kind == now.kind && pick.spec.path == now.path && pick.spec.name == now.name) continue;  // it plays that already
            picks.push_back(std::move(pick));
        }
        json out = json::array();
        if (!picks.empty()) {
            if (p.value("apply", true)) {  // false: a look at what would be chosen
                session_.beginEdit("Instruments by name");
                for (const auto& pick : picks) session_.setSlot(pick.track, 0, pick.spec);
                session_.endEdit();
            }
            for (const auto& pick : picks)
                out.push_back({{"id", pick.track}, {"instrument", pick.instrument}, {"kind", pick.spec.kind}, {"path", pick.spec.path}});
        }
        return json{{"tracks", out}};
    });
    // The same for a first effect chain: one of the bundled rack presets by the track's name.
    api_->on("tracks.effectsByName", [this](const json& p, CallContext&) {
        const SessionState state = session_.state();
        std::vector<std::string> only;
        if (p.contains("tracks"))
            for (const auto& id : p["tracks"]) {
                const std::string want = id.get<std::string>();
                if (std::none_of(state.tracks.begin(), state.tracks.end(), [&](const TrackInfo& t) { return t.id == want; }))
                    throw ApiError(errc::NotFound, "No track " + want);
                only.push_back(want);
            }
        // A word of the name and the preset for it; the first row that fits wins.
        static const std::vector<std::pair<std::string, std::string>> kWords = {
            {"drums", "Glue"}, {"drum", "Glue"}, {"kit", "Glue"}, {"beat", "Glue"}, {"beats", "Glue"}, {"percussion", "Glue"},
            {"bass", "Low end"}, {"sub", "Low end"},
            {"electric guitar", "Crunch"}, {"lead guitar", "Crunch"}, {"rhythm guitar", "Crunch"},
            {"lead", "Space"}, {"melody", "Space"}, {"solo", "Space"}, {"vocal", "Space"}, {"vocals", "Space"}, {"vox", "Space"},
            {"voice", "Space"}, {"flute", "Space"}, {"sax", "Space"}, {"trumpet", "Space"}, {"bells", "Space"}, {"kalimba", "Space"},
            {"pad", "Wide beside dry"}, {"strings", "Wide beside dry"}, {"choir", "Wide beside dry"}, {"organ", "Wide beside dry"},
            {"keys", "Wide beside dry"}, {"rhodes", "Wide beside dry"}, {"synth", "Wide beside dry"},
            {"piano", "Room"}, {"guitar", "Room"}, {"acoustic", "Room"}, {"harp", "Room"},
        };
        // The presets are made of Faust effects: a build without Faust has nothing to load.
        const bool can = std::find(options_.capabilities.begin(), options_.capabilities.end(), "faust") != options_.capabilities.end();
        const auto presets = session_.rackPresets();
        struct Pick {
            std::string track, preset;
            SlotSpec spec;
        };
        std::vector<Pick> picks;
        for (const auto& t : state.tracks) {
            if (!can) break;
            if (!only.empty() && std::find(only.begin(), only.end(), t.id) == only.end()) continue;
            if (!t.holdsType("midi") || t.holdsSignal) continue;
            // Only a track nobody has given an effect yet.
            bool dry = true;
            for (size_t i = 1; i < t.slots.size(); ++i) dry = dry && t.slots[i].spec.empty();
            if (!dry) continue;
            std::string name = " ";
            for (unsigned char c : t.name) name += std::isalnum(c) ? static_cast<char>(std::tolower(c)) : ' ';
            name += ' ';
            for (const auto& [word, preset] : kWords) {
                if (name.find(" " + word + " ") == std::string::npos) continue;
                for (const auto& r : presets)
                    if (r.type == "audio" && r.name == preset) {
                        Pick pick;
                        pick.track = t.id;
                        pick.preset = preset;
                        pick.spec.kind = "rack";
                        pick.spec.name = "audio";
                        pick.spec.code = r.rack;
                        picks.push_back(std::move(pick));
                    }
                break;
            }
        }
        json out = json::array();
        if (!picks.empty()) {
            if (p.value("apply", true)) {  // false: a look at what would be chosen
                session_.beginEdit("Effects by name");
                for (const auto& pick : picks) session_.setSlot(pick.track, 1, pick.spec);
                session_.endEdit();
            }
            for (const auto& pick : picks) out.push_back({{"id", pick.track}, {"preset", pick.preset}, {"slot", 1}});
        }
        return json{{"tracks", out}};
    });
    api_->on("library.list", [this](const json& p, CallContext&) {
        json out = library();
        if (p.contains("type")) {
            json keep = json::array();
            for (auto& i : out["items"])
                if (i["type"] == p["type"]) keep.push_back(std::move(i));
            out["items"] = std::move(keep);
        }
        return out;
    });

    api_->on("library.setEnabled", [this, find, inner, after](const json& p, CallContext&) {
        const json it = find(p);
        const bool on = p["enabled"].get<bool>();
        const std::string type = it["type"], name = it["id"].get<std::string>().substr(type.size() + 1);
        if (!it["can"]["toggle"].get<bool>())
            throw ApiError(errc::InvalidValue, it["name"].get<std::string>() + " can't be turned off by itself" +
                                                   (it["from"] != "" ? "; turn off " + it["fromName"].get<std::string>() + " instead" : ""));
        if (type == "extension") inner("extensions.setEnabled", {{"extension", name}, {"enabled", on}});
        else if (type == "kind") inner("kinds.setEnabled", {{"kind", name}, {"enabled", on}});
        else if (type == "module") setModuleEnabled(name, on);
        return json{{"item", after(p)}};
    });

    api_->on("library.reload", [this, find, inner, after](const json& p, CallContext&) {
        std::vector<std::string> errors;
        if (!p.contains("item")) {
            // Every folder: kinds now; themes, layouts and modules are read
            // again on every look anyway.
            errors = reloadKinds();
            return json{{"item", nullptr}, {"errors", errors}};
        }
        const json it = find(p);
        const std::string type = it["type"], name = it["id"].get<std::string>().substr(type.size() + 1);
        if (!it["can"]["reload"].get<bool>())
            throw ApiError(errc::InvalidValue, it["name"].get<std::string>() + " has nothing to reload");
        if (type == "extension") inner("extensions.restart", {{"extension", name}});
        else if (type == "kind") errors = reloadKinds();
        return json{{"item", after(p)}, {"errors", errors}};
    });

    api_->on("library.remove", [this, find, inner](const json& p, CallContext&) {
        const json it = find(p);
        const std::string type = it["type"], name = it["id"].get<std::string>().substr(type.size() + 1);
        if (!it["can"]["remove"].get<bool>()) {
            std::string why = it["source"] == "built-in" ? " comes with Signalbox; turn it off instead"
                              : it["from"] != ""         ? " comes with " + it["fromName"].get<std::string>() +
                                                       "; remove or turn off that extension instead"
                              : it["active"].get<bool>() ? " is in use; switch to another first"
                                                         : " can't be removed here";
            throw ApiError(errc::InvalidValue, it["name"].get<std::string>() + why);
        }
        std::string movedTo;
        if (type == "extension") inner("extensions.uninstall", {{"extension", name}});
        else if (type == "theme") inner("theme.remove", {{"id", name}});
        else if (type == "layout") inner("layout.remove", {{"id", name}});
        else if (type == "kind") {
            movedTo = removeToTrash(it["path"].get<std::string>());
            reloadKinds();
        } else if (type == "module") {
            movedTo = removeToTrash(it["path"].get<std::string>());
            setModuleEnabled(name, true);  // forget it was off
        }
        return json{{"removed", it["id"]}, {"movedTo", movedTo}};
    });
}

}  // namespace signalbox::api
