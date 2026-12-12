// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/api/ExtensionHost.h"

#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <thread>

#include "signalbox/api/Api.h"
#include "signalbox/api/Protocol.h"
#include "signalbox/api/Server.h"

extern char** environ;

namespace signalbox::api {

namespace fs = std::filesystem;

namespace {

int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

[[noreturn]] void invalid(const std::string& why) { throw ApiError(errc::InvalidExtension, why); }

std::string readFile(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    std::ostringstream s;
    s << f.rdbuf();
    return s.str();
}

// A relative path that stays inside `folder` (no .., no absolute paths).
fs::path inside(const fs::path& folder, const std::string& rel, const std::string& what) {
    if (rel.empty() || fs::path(rel).is_absolute() || rel.find("..") != std::string::npos)
        invalid(what + " must be a path inside the extension's folder: " + rel);
    return folder / rel;
}

std::vector<int> versionParts(const std::string& v) {
    std::vector<int> out;
    std::stringstream ss(v);
    std::string part;
    while (std::getline(ss, part, '.') && out.size() < 3) {
        if (part.empty() || !std::all_of(part.begin(), part.end(), ::isdigit)) return {};
        out.push_back(std::atoi(part.c_str()));
    }
    while (!out.empty() && out.size() < 3) out.push_back(0);
    return out;
}

std::set<std::string> knownPermissions() {
    std::set<std::string> out;
    const auto& doc = Schema::embedded().document();
    for (const auto& p : doc["components"]["schemas"]["Permission"]["enum"]) out.insert(p.get<std::string>());
    return out;
}

std::string defaultRegistry() {
    const char* home = std::getenv("HOME");
    if (!home) return std::string();
    // Settings lived in ~/.mainspring before the rename; move them over once.
    const fs::path dir = fs::path(home) / ".signalbox", old = fs::path(home) / ".mainspring";
    std::error_code ec;
    if (!fs::exists(dir, ec) && fs::is_directory(old, ec)) fs::rename(old, dir, ec);
    return (dir / "extensions.json").string();
}

void setNonBlocking(int fd) {
    ::fcntl(fd, F_SETFL, ::fcntl(fd, F_GETFL) | O_NONBLOCK);
    ::fcntl(fd, F_SETFD, FD_CLOEXEC);
}

// Node exits when Signalbox goes away (its stdin pipe closes), so an
// extension never outlives the app, even after a crash.
const char* kParentWatch =
    "data:text/javascript,process.stdin.on('end',()=>process.exit(0));process.stdin.on('error',()=>process.exit(0));"
    "process.stdin.resume();process.stdin.unref?.();";

}  // namespace

// ------------------------------------------------------------------ manifest

bool apiVersionMatches(const std::string& rangeIn, const std::string& version) {
    std::string range = rangeIn;
    range.erase(std::remove(range.begin(), range.end(), ' '), range.end());
    if (range == "*" || range.empty()) return true;
    const auto have = versionParts(version);
    if (have.empty()) return false;
    if (range.rfind(">=", 0) == 0) {
        const auto want = versionParts(range.substr(2));
        return !want.empty() && have >= want;
    }
    const bool caret = range[0] == '^';
    const auto want = versionParts(caret ? range.substr(1) : range);
    if (want.empty()) return false;
    if (have < want) return false;
    // Before 1.0 a minor version may break things; after it, a major version.
    if (want[0] == 0) return have[0] == 0 && have[1] == want[1];
    return have[0] == want[0];
}

ExtensionManifest ExtensionManifest::load(const fs::path& folder, const std::string& apiVersion) {
    fs::path file = folder / "signalbox-extension.json";
    std::error_code legacyEc;
    // Manifests written before the rename are still read.
    if (!fs::exists(file, legacyEc) && fs::is_regular_file(folder / "mainspring-extension.json", legacyEc))
        file = folder / "mainspring-extension.json";
    std::error_code ec;
    if (!fs::is_regular_file(file, ec)) invalid("No signalbox-extension.json in " + folder.string());
    const json j = json::parse(readFile(file), nullptr, false);
    if (!j.is_object()) invalid("signalbox-extension.json is not a JSON object");
    auto str = [&](const char* key, bool required) {
        if (!j.contains(key)) {
            if (required) invalid(std::string("The manifest needs \"") + key + "\"");
            return std::string();
        }
        if (!j[key].is_string()) invalid(std::string("\"") + key + "\" must be a string");
        return j[key].get<std::string>();
    };
    ExtensionManifest m;
    m.id = str("id", true);
    static const std::regex idPattern("^[a-z0-9-]+(\\.[a-z0-9-]+)+$");
    if (m.id.size() < 3 || m.id.size() > 128 || !std::regex_match(m.id, idPattern))
        invalid("\"id\" must be a reverse-domain name such as org.example.my-extension, not " + m.id);
    m.name = str("name", true);
    m.version = str("version", true);
    if (versionParts(m.version).empty()) invalid("\"version\" must look like 1.2.3, not " + m.version);
    m.description = str("description", false);
    m.licence = j.contains("licence") ? str("licence", true) : str("license", true);
    m.api = str("api", true);
    if (!apiVersionMatches(m.api, apiVersion))
        invalid(m.id + " needs API " + m.api + ", and this Signalbox has API " + apiVersion);
    const bool bringsFiles = j.contains("themes") || j.contains("layouts") || j.contains("modules");
    m.entry = str("entry", !bringsFiles);
    if (!m.entry.empty() && !fs::is_regular_file(inside(folder, m.entry, "\"entry\""), ec))
        invalid("Entry file not found: " + m.entry);
    m.panel = str("panel", false);
    if (!m.panel.empty() && !fs::is_regular_file(inside(folder, m.panel, "\"panel\"") / "index.html", ec))
        invalid("The panel folder needs an index.html: " + m.panel);
    const auto known = knownPermissions();
    if (j.contains("permissions")) {
        if (!j["permissions"].is_array()) invalid("\"permissions\" must be a list");
        for (const auto& p : j["permissions"]) {
            if (!p.is_string() || !known.count(p.get<std::string>()))
                invalid("Unknown permission " + p.dump() + "; see the Permission type in the API reference");
            m.permissions.push_back(p.get<std::string>());
        }
    }
    if (j.contains("hardware")) {
        if (!j["hardware"].is_array()) invalid("\"hardware\" must be a list of device names");
        for (const auto& h : j["hardware"]) {
            if (!h.is_string() || h.get<std::string>().empty() || h.get<std::string>().size() > 80)
                invalid("\"hardware\" must be a list of device names (1 to 80 characters each)");
            m.hardware.push_back(h.get<std::string>());
        }
    }
    m.usage = str("usage", false);
    if (m.usage.size() > 2000) invalid("\"usage\" must be at most 2000 characters");
    if (j.contains("themes")) {
        if (!j["themes"].is_array()) invalid("\"themes\" must be a list of theme files");
        for (const auto& t : j["themes"]) {
            if (!t.is_string()) invalid("\"themes\" must be a list of theme files");
            if (!fs::is_regular_file(inside(folder, t.get<std::string>(), "A theme"), ec))
                invalid("Theme file not found: " + t.get<std::string>());
            m.themes.push_back(t.get<std::string>());
        }
    }
    if (j.contains("modules")) {
        if (!j["modules"].is_array()) invalid("\"modules\" must be a list of .dsp or .wasm files");
        for (const auto& t : j["modules"]) {
            if (!t.is_string()) invalid("\"modules\" must be a list of .dsp or .wasm files");
            const fs::path f = inside(folder, t.get<std::string>(), "A module");
            if (f.extension() != ".dsp" && f.extension() != ".wasm")
                invalid("A module is a .dsp or .wasm file, not " + t.get<std::string>());
            if (!fs::is_regular_file(f, ec)) invalid("Module file not found: " + t.get<std::string>());
            m.modules.push_back(t.get<std::string>());
        }
    }
    if (j.contains("layouts")) {
        if (!j["layouts"].is_array()) invalid("\"layouts\" must be a list of layout files");
        for (const auto& t : j["layouts"]) {
            if (!t.is_string()) invalid("\"layouts\" must be a list of layout files");
            if (!fs::is_regular_file(inside(folder, t.get<std::string>(), "A layout"), ec))
                invalid("Layout file not found: " + t.get<std::string>());
            m.layouts.push_back(t.get<std::string>());
        }
    }
    if (j.contains("views")) {
        if (!j["views"].is_array()) invalid("\"views\" must be a list of {id, title, region, page}");
        if (m.panel.empty()) invalid("\"views\" show pages of the panel, so the manifest needs \"panel\"");
        static const std::regex viewPattern("^[a-z0-9-]{1,64}$");
        std::set<std::string> seen;
        for (const auto& v : j["views"]) {
            if (!v.is_object()) invalid("Each view must be an object {id, title, region, page}");
            ExtensionManifest::View view;
            const auto field = [&](const char* key, const std::string& fallback) {
                if (!v.contains(key)) return fallback;
                if (!v[key].is_string()) invalid(std::string("A view's \"") + key + "\" must be a string");
                return v[key].get<std::string>();
            };
            view.id = field("id", "");
            if (!std::regex_match(view.id, viewPattern))
                invalid("A view's \"id\" must be lower-case letters, digits and dashes, not \"" + view.id + "\"");
            if (!seen.insert(view.id).second) invalid("Two views have the id " + view.id);
            view.title = field("title", "");
            if (view.title.empty()) invalid("The view " + view.id + " needs a \"title\"");
            view.region = field("region", "right");
            if (view.region != "left" && view.region != "right" && view.region != "bottom" && view.region != "floating")
                invalid("The view " + view.id + " has region \"" + view.region + "\"; use left, right, bottom or floating");
            view.page = field("page", "index.html");
            view.icon = field("icon", "");
            if (!std::regex_match(view.icon, std::regex("[a-z0-9-]{0,32}")))
                invalid("The view " + view.id + " has icon \"" + view.icon + "\"; use a built-in icon name such as mixer");
            if (!fs::is_regular_file(inside(folder / m.panel, view.page, "A view's page"), ec))
                invalid("The view " + view.id + " shows " + view.page + ", which is not in the panel folder");
            m.views.push_back(view);
        }
    }
    if (j.contains("hashes")) {
        if (!j["hashes"].is_object()) invalid("\"hashes\" must be an object of file -> sha256-<hex>");
        for (const auto& [rel, want] : j["hashes"].items()) {
            const fs::path p = inside(folder, rel, "A hashed file");
            if (!want.is_string() || !fs::is_regular_file(p, ec)) invalid("Hashed file missing: " + rel);
            if ("sha256-" + sha256Hex(readFile(p)) != want.get<std::string>())
                invalid("The file " + rel + " does not match its hash in the manifest");
        }
        m.hashes = j["hashes"];
    }
    if (j.contains("signature") && !j["signature"].is_null())
        invalid("\"signature\" is reserved for signed packages and must be null for now");
    return m;
}

// ------------------------------------------------------------------ host

struct ExtensionHost::Ext {
    ExtensionManifest m;
    fs::path path;
    bool enabled = true;
    std::string state = "stopped";
    int restarts = 0;
    int crashesInRow = 0;
    std::string error;
    std::string lastStderr;
    mutable std::deque<json> recent;  // the last kRecentLines log lines, for extensions.logs

    pid_t pid = -1;
    int outFd = -1, errFd = -1, inFd = -1;
    std::string outBuf, errBuf;
    std::string token;
    int64_t startedMs = 0;
    int64_t restartAtMs = 0;  // when waiting after a crash
    int64_t killAtMs = 0;     // when stopping: SIGKILL after this
    bool stopping = false;
    bool restartAfterStop = false;
    int64_t nextScanMs = 0;
    int64_t stamp = 0;

    // The permissions a person has agreed to. Installing agrees to what the
    // manifest asks then; what a later manifest adds waits in pending() until
    // extensions.grant, and the process runs with allowed() meanwhile.
    std::set<std::string> granted;
    std::vector<std::string> allowed() const {
        std::vector<std::string> out;
        for (const auto& p : m.permissions)
            if (granted.count(p)) out.push_back(p);
        return out;
    }
    std::vector<std::string> pending() const {
        std::vector<std::string> out;
        for (const auto& p : m.permissions)
            if (!granted.count(p)) out.push_back(p);
        return out;
    }
    // What it has done with them: the permissions it has called on at least
    // once (kept in the extensions file), and the calls refused since it was
    // last allowed something, by permission and method.
    std::set<std::string> used;
    struct Refused {
        std::string permission, method;
        int calls = 0;
    };
    std::vector<Refused> refused;
    static constexpr size_t kMaxRefused = 24;
    json refusedJson() const {
        json out = json::array();
        for (const auto& r : refused) out.push_back({{"permission", r.permission}, {"method", r.method}, {"calls", r.calls}});
        return out;
    }
    std::vector<std::string> usedInOrder() const {
        std::vector<std::string> out;
        for (const auto& p : m.permissions)
            if (used.count(p)) out.push_back(p);
        return out;
    }
    TokenScope scope() const {
        const auto a = allowed();
        return {m.id, {a.begin(), a.end()}};
    }
    // After the manifest was read again: a permission it no longer asks for
    // is forgotten, so asking for it again later needs a yes again.
    // Returns what it newly asks for.
    std::vector<std::string> reviewManifest(const std::vector<std::string>& pendingBefore) {
        std::set<std::string> asked(m.permissions.begin(), m.permissions.end());
        for (auto it = granted.begin(); it != granted.end();) it = asked.count(*it) ? std::next(it) : granted.erase(it);
        for (auto it = used.begin(); it != used.end();) it = asked.count(*it) ? std::next(it) : used.erase(it);
        std::vector<std::string> fresh;
        for (const auto& p : pending())
            if (std::find(pendingBefore.begin(), pendingBefore.end(), p) == pendingBefore.end()) fresh.push_back(p);
        return fresh;
    }
};

ExtensionHost::ExtensionHost(Options options) : options_(std::move(options)) {
    if (options_.registryFile.empty()) options_.registryFile = defaultRegistry();
    apiVersion_ = Schema::embedded().version();
}

ExtensionHost::~ExtensionHost() { stopAll(); }

void ExtensionHost::log(const std::string& line) const {
    if (options_.log) options_.log(line);
}

std::string ExtensionHost::findNode() const {
    if (!options_.node.empty()) return options_.node;
    std::vector<std::string> dirs;
    if (const char* path = std::getenv("PATH")) {
        std::stringstream ss(path);
        std::string d;
        while (std::getline(ss, d, ':'))
            if (!d.empty()) dirs.push_back(d);
    }
    // Apps started from the Finder get a bare PATH; look where installers put Node.
    for (const char* d : {"/opt/homebrew/bin", "/usr/local/bin", "/usr/bin"}) dirs.push_back(d);
    if (const char* home = std::getenv("HOME")) {
        const fs::path nvm = fs::path(home) / ".nvm" / "versions" / "node";
        std::error_code ec;
        std::vector<fs::path> versions;
        for (const auto& v : fs::directory_iterator(nvm, ec)) versions.push_back(v.path() / "bin");
        std::sort(versions.rbegin(), versions.rend());
        for (const auto& v : versions) dirs.push_back(v.string());
    }
    for (const auto& d : dirs) {
        const fs::path p = fs::path(d) / "node";
        if (::access(p.c_str(), X_OK) == 0) return p.string();
    }
    return {};
}

namespace {
json viewsJson(const std::string& extId, const ExtensionManifest& m) {
    json out = json::array();
    for (const auto& v : m.views)
        out.push_back({{"id", extId + "/" + v.id},
                       {"title", v.title},
                       {"region", v.region},
                       {"url", "/extensions/" + extId + "/" + v.page},
                       {"icon", v.icon}});
    return out;
}
std::string joined(const std::vector<std::string>& words) {
    std::string out;
    for (const auto& w : words) out += (out.empty() ? "" : ", ") + w;
    return out;
}
}  // namespace

void ExtensionHost::permissionUse(const std::string& id, const std::string& permission, const std::string& method, bool allowed) {
    auto it = exts_.find(id);
    if (it == exts_.end()) return;
    Ext& e = *it->second;
    if (allowed) {
        // Only the first use is news: it is written down and the lists are sent again.
        if (!e.used.insert(permission).second) return;
        save();
        changed(e);
        return;
    }
    for (auto& r : e.refused)
        if (r.permission == permission && r.method == method) {
            ++r.calls;
            return;
        }
    if (e.refused.size() >= Ext::kMaxRefused) return;
    e.refused.push_back({permission, method, 1});
    changed(e);
}

json ExtensionHost::toJson(const Ext& e) const {
    return {{"id", e.m.id},
            {"name", e.m.name},
            {"version", e.m.version},
            {"description", e.m.description},
            {"path", e.path.string()},
            {"enabled", e.enabled},
            {"state", e.state},
            {"restarts", e.restarts},
            {"permissions", e.m.permissions},
            {"pendingPermissions", e.pending()},
            {"usedPermissions", e.usedInOrder()},
            {"refusedCalls", e.refusedJson()},
            {"panel", e.m.panel.empty() ? std::string() : "/extensions/" + e.m.id + "/"},
            {"views", viewsJson(e.m.id, e.m)},
            {"hardware", e.m.hardware},
            {"usage", e.m.usage},
            {"lastLine", lastLine(e)},
            {"error", e.error}};
}

json ExtensionHost::list() const {
    json out = json::array();
    for (const auto& [id, e] : exts_) out.push_back(toJson(*e));
    return out;
}

std::vector<std::pair<std::string, std::string>> ExtensionHost::themeFiles() const {
    std::vector<std::pair<std::string, std::string>> out;
    for (const auto& [id, e] : exts_)
        if (e->enabled)
            for (const auto& t : e->m.themes) out.emplace_back(id, (e->path / t).lexically_normal().string());
    return out;
}

std::vector<std::pair<std::string, std::string>> ExtensionHost::moduleFiles() const {
    std::vector<std::pair<std::string, std::string>> out;
    for (const auto& [id, e] : exts_)
        if (e->enabled)
            for (const auto& t : e->m.modules) out.emplace_back(id, (e->path / t).lexically_normal().string());
    return out;
}

std::vector<std::pair<std::string, std::string>> ExtensionHost::layoutFiles() const {
    std::vector<std::pair<std::string, std::string>> out;
    for (const auto& [id, e] : exts_)
        if (e->enabled)
            for (const auto& t : e->m.layouts) out.emplace_back(id, (e->path / t).lexically_normal().string());
    return out;
}

ExtensionHost::Ext& ExtensionHost::get(const std::string& id) {
    auto it = exts_.find(id);
    if (it == exts_.end()) throw ApiError(errc::NotFound, "No extension " + id + " is installed");
    return *it->second;
}

namespace {
constexpr size_t kRecentLines = 500;
int64_t epochMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}
}  // namespace

void ExtensionHost::remember(const Ext& e, const char* stream, const std::string& line) {
    e.recent.push_back(json{{"stream", stream}, {"line", line}, {"atMs", epochMs()}});
    while (e.recent.size() > kRecentLines) e.recent.pop_front();
}

// What it said last: its own latest output since it last started, else the
// host's latest line about it ("started", "crashed ..."), else null.
json ExtensionHost::lastLine(const Ext& e) const {
    json host = nullptr;
    for (auto it = e.recent.rbegin(); it != e.recent.rend(); ++it) {
        const std::string line = it->value("line", "");
        if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
        if (it->value("stream", "") != "host") return *it;
        if (host.is_null()) host = *it;
        if (line.rfind("started", 0) == 0) break;
    }
    return host;
}

json ExtensionHost::recentLog(const std::string& id, size_t lines) {
    Ext& e = get(id);
    json out = json::array();
    const size_t from = e.recent.size() > lines ? e.recent.size() - lines : 0;
    for (size_t i = from; i < e.recent.size(); ++i) out.push_back(e.recent[i]);
    return out;
}

void ExtensionHost::changed(const Ext& e) { pending_.emplace_back("extensions.changed", toJson(e)); }

void ExtensionHost::hostLine(const Ext& e, const std::string& line) {
    remember(e, "host", line);
    pending_.emplace_back("extensions.log", json{{"extension", e.m.id}, {"stream", "host"}, {"line", line}});
    log("Extension " + e.m.id + ": " + line);
}

void ExtensionHost::bind(Api& api) {
    api.setPermissionUse([this](const std::string& id, const std::string& permission, const std::string& method, bool allowed) {
        permissionUse(id, permission, method, allowed);
    });

    api.on("extensions.list", [this](const json&, CallContext&) { return json{{"extensions", list()}}; });

    api.on("extensions.install", [this](const json& p, CallContext&) {
        std::string raw = p.at("path").get<std::string>();
        if (raw.rfind("~/", 0) == 0)
            if (const char* home = std::getenv("HOME")) raw = std::string(home) + raw.substr(1);
        std::error_code ec;
        fs::path folder = fs::path(raw);
        if (!folder.is_absolute()) invalid("Give the extension's folder as a full path");
        folder = fs::weakly_canonical(folder, ec);
        auto manifest = ExtensionManifest::load(folder, apiVersion_);
        if (auto it = exts_.find(manifest.id); it != exts_.end()) {
            requestStop(*it->second, false);
            dropToken(*it->second);
            // Let the old process finish exiting in the background.
            auto old = std::move(it->second);
            exts_.erase(it);
            if (old->pid > 0) {
                ::kill(-old->pid, SIGKILL);
                ::waitpid(old->pid, nullptr, 0);
            }
            for (int fd : {old->outFd, old->errFd, old->inFd})
                if (fd >= 0) ::close(fd);
        }
        auto e = std::make_unique<Ext>();
        e->m = std::move(manifest);
        // Installing is the yes to everything the manifest asks for now.
        e->granted = {e->m.permissions.begin(), e->m.permissions.end()};
        e->path = folder;
        e->stamp = 0;
        Ext& ref = *e;
        exts_[ref.m.id] = std::move(e);
        ref.stamp = folderStamp(ref);
        ref.nextScanMs = nowMs() + 1000;
        updateMounts();
        spawn(ref);
        save();
        changed(ref);
        return toJson(ref);
    });

    api.on("extensions.uninstall", [this](const json& p, CallContext&) {
        Ext& e = get(p.at("extension").get<std::string>());
        const std::string id = e.m.id;
        requestStop(e, false);
        e.enabled = false;
        e.state = "stopped";
        changed(e);
        dropToken(e);
        if (e.pid > 0) {
            ::kill(-e.pid, SIGKILL);
            ::waitpid(e.pid, nullptr, 0);
        }
        for (int fd : {e.outFd, e.errFd, e.inFd})
            if (fd >= 0) ::close(fd);
        exts_.erase(id);
        updateMounts();
        save();
        return json{{"removed", id}};
    });

    api.on("extensions.setEnabled", [this](const json& p, CallContext&) {
        Ext& e = get(p.at("extension").get<std::string>());
        const bool on = p.at("enabled").get<bool>();
        if (on != e.enabled) {
            e.enabled = on;
            e.restarts = 0;
            e.crashesInRow = 0;
            e.error.clear();
            if (on) {
                if (e.pid > 0) requestStop(e, true);
                else spawn(e);
            } else {
                requestStop(e, false);
                e.state = "stopped";
                hostLine(e, "disabled");
            }
            save();
            changed(e);
        }
        return toJson(e);
    });

    api.on("extensions.logs", [this](const json& p, CallContext&) {
        const std::string id = p.at("extension").get<std::string>();
        return json{{"extension", id}, {"lines", recentLog(id, p.value("lines", 100))}};
    });

    api.on("extensions.restart", [this](const json& p, CallContext&) {
        Ext& e = get(p.at("extension").get<std::string>());
        e.enabled = true;
        e.crashesInRow = 0;
        e.error.clear();
        // Pick up a changed manifest too.
        try {
            reloadManifest(e);
            updateMounts();
        } catch (const ApiError& err) {
            e.error = err.what();
        }
        if (e.pid > 0) {
            requestStop(e, true);
            e.state = "starting";
        } else {
            spawn(e);
        }
        save();
        changed(e);
        return toJson(e);
    });

    api.on("extensions.grant", [this](const json& p, CallContext& ctx) {
        // A person's decision: an extension cannot give permissions, to itself or to another.
        if (!ctx.extension.empty())
            throw ApiError(errc::Forbidden, "Extensions cannot grant permissions; that takes a person, in Settings > Extensions",
                           json{{"permission", "extensions"}});
        Ext& e = get(p.at("extension").get<std::string>());
        const auto waiting = e.pending();
        std::vector<std::string> wanted = waiting;
        if (p.contains("permissions")) {
            wanted = p["permissions"].get<std::vector<std::string>>();
            for (const auto& w : wanted)
                if (std::find(waiting.begin(), waiting.end(), w) == waiting.end() && !e.granted.count(w))
                    throw ApiError(errc::InvalidValue, e.m.name + " does not ask for \"" + w + "\"", json{{"permission", w}});
        }
        bool any = false;
        for (const auto& w : wanted) any = e.granted.insert(w).second || any;
        if (any) {
            e.refused.clear();
            hostLine(e, "allowed: " + joined(wanted));
            save();
            if (e.pid > 0) {
                requestStop(e, true);
                e.state = "starting";
            } else if (e.enabled) {
                spawn(e);
            }
        }
        changed(e);
        return toJson(e);
    });
}

void ExtensionHost::reloadManifest(Ext& e) {
    const auto before = e.pending();
    e.m = ExtensionManifest::load(e.path, apiVersion_);
    const auto fresh = e.reviewManifest(before);
    if (!fresh.empty()) {
        hostLine(e, "now asks for more: " + joined(fresh) + ". It runs without until allowed in Settings > Extensions.");
        save();
    }
}

void ExtensionHost::attach(Server* server) {
    server_ = server;
    if (!server_) return;
    for (auto& [id, e] : exts_)
        if (!e->token.empty()) server_->addScopedToken(e->token, e->scope());
    updateMounts();
}

void ExtensionHost::updateMounts() {
    if (!server_) return;
    std::vector<std::pair<std::string, std::string>> mounts;
    for (const auto& [id, e] : exts_)
        if (!e->m.panel.empty()) mounts.emplace_back("/extensions/" + id + "/", (e->path / e->m.panel).string());
    server_->setExtraMounts(std::move(mounts));
}

void ExtensionHost::dropToken(Ext& e) {
    if (e.token.empty()) return;
    if (server_) {
        server_->removeScopedToken(e.token);
        server_->disconnectExtension(e.m.id);
    }
    e.token.clear();
}

void ExtensionHost::startAll() {
    if (started_) return;
    started_ = true;
    load();
    for (auto& [id, e] : exts_)
        if (e->enabled) spawn(*e);
}

void ExtensionHost::spawn(Ext& e) {
    e.stopping = false;
    e.restartAfterStop = false;
    e.restartAtMs = 0;
    if (!e.error.empty() && e.state != "waiting") e.error.clear();
    if (e.m.entry.empty()) {
        // Nothing to run: it only brings files (themes, layouts, sound modules).
        e.state = "stopped";
        hostLine(e, "adds files only; there is no program to run");
        return;
    }
    const std::string node = findNode();
    if (node.empty()) {
        e.state = "crashed";
        e.error = "Node.js was not found. Install it (brew install node, or nodejs.org) and restart the extension.";
        hostLine(e, e.error);
        return;
    }
    if (!server_) {
        e.state = "waiting";
        e.restartAtMs = nowMs() + 500;
        return;
    }
    dropToken(e);
    e.token = randomToken(24);
    server_->addScopedToken(e.token, e.scope());

    int out[2], err[2], in[2];
    if (::pipe(out) != 0) return;
    if (::pipe(err) != 0) {
        ::close(out[0]); ::close(out[1]);
        return;
    }
    if (::pipe(in) != 0) {
        ::close(out[0]); ::close(out[1]); ::close(err[0]); ::close(err[1]);
        return;
    }

    const std::string entry = (e.path / e.m.entry).string();
    const std::string url = "ws://127.0.0.1:" + std::to_string(server_->httpPort()) + "/api";
    std::vector<std::string> env;
    static const std::set<std::string> ours = {"SIGNALBOX_URL", "SIGNALBOX_TOKEN", "SIGNALBOX_EXTENSION_ID",
                                               "SIGNALBOX_EXTENSION_DIR", "SIGNALBOX_SDK"};
    for (char** v = environ; v && *v; ++v) {
        const std::string kv = *v;
        if (!ours.count(kv.substr(0, kv.find('=')))) env.push_back(kv);
    }
    env.push_back("SIGNALBOX_URL=" + url);
    env.push_back("SIGNALBOX_TOKEN=" + e.token);
    env.push_back("SIGNALBOX_EXTENSION_ID=" + e.m.id);
    env.push_back("SIGNALBOX_EXTENSION_DIR=" + e.path.string());
    if (!options_.sdkEntry.empty()) env.push_back("SIGNALBOX_SDK=file://" + options_.sdkEntry);
    std::vector<std::string> args = {node, "--import", kParentWatch, entry};
    std::vector<char*> argv, envp;
    for (auto& a : args) argv.push_back(a.data());
    argv.push_back(nullptr);
    for (auto& v : env) envp.push_back(v.data());
    envp.push_back(nullptr);

    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_adddup2(&fa, in[0], 0);
    posix_spawn_file_actions_adddup2(&fa, out[1], 1);
    posix_spawn_file_actions_adddup2(&fa, err[1], 2);
    posix_spawn_file_actions_addchdir_np(&fa, e.path.c_str());
#if defined(__GLIBC__) && (__GLIBC__ > 2 || (__GLIBC__ == 2 && __GLIBC_MINOR__ >= 34))
    posix_spawn_file_actions_addclosefrom_np(&fa, 3);  // keep the server's sockets out of the child
#endif
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
    short flags = POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF;
#ifdef POSIX_SPAWN_CLOEXEC_DEFAULT
    flags |= POSIX_SPAWN_CLOEXEC_DEFAULT;  // macOS: keep the server's sockets out of the child
#endif
    posix_spawnattr_setflags(&attr, flags);
    posix_spawnattr_setpgroup(&attr, 0);
    sigset_t none, defaults;
    sigemptyset(&none);
    posix_spawnattr_setsigmask(&attr, &none);
    sigemptyset(&defaults);
    sigaddset(&defaults, SIGPIPE);
    sigaddset(&defaults, SIGINT);
    sigaddset(&defaults, SIGTERM);
    posix_spawnattr_setsigdefault(&attr, &defaults);

    pid_t pid = -1;
    const int rc = ::posix_spawn(&pid, node.c_str(), &fa, &attr, argv.data(), envp.data());
    posix_spawn_file_actions_destroy(&fa);
    posix_spawnattr_destroy(&attr);
    ::close(out[1]);
    ::close(err[1]);
    ::close(in[0]);
    if (rc != 0) {
        ::close(out[0]); ::close(err[0]); ::close(in[1]);
        e.state = "crashed";
        e.error = std::string("Could not start Node.js: ") + std::strerror(rc);
        hostLine(e, e.error);
        dropToken(e);
        return;
    }
    setNonBlocking(out[0]);
    setNonBlocking(err[0]);
    ::fcntl(in[1], F_SETFD, FD_CLOEXEC);
    e.pid = pid;
    e.outFd = out[0];
    e.errFd = err[0];
    e.inFd = in[1];
    e.outBuf.clear();
    e.errBuf.clear();
    e.lastStderr.clear();
    e.startedMs = nowMs();
    e.state = "running";
    hostLine(e, "started (" + e.m.name + " " + e.m.version + ", pid " + std::to_string(pid) + ")");
}

void ExtensionHost::requestStop(Ext& e, bool restartAfter) {
    e.restartAtMs = 0;
    if (e.pid <= 0) {
        if (restartAfter) spawn(e);
        return;
    }
    e.restartAfterStop = restartAfter;
    if (e.stopping) return;
    e.stopping = true;
    e.killAtMs = nowMs() + 2000;
    ::kill(-e.pid, SIGTERM);
    if (e.inFd >= 0) {
        ::close(e.inFd);
        e.inFd = -1;
    }
}

void ExtensionHost::readOutput(Ext& e, bool drain) {
    auto pump = [&](int& fd, std::string& buf, const char* stream) {
        if (fd < 0) return;
        char chunk[4096];
        int reads = 0;
        for (;;) {
            const ssize_t n = ::read(fd, chunk, sizeof chunk);
            if (n > 0) {
                buf.append(chunk, static_cast<size_t>(n));
                if (!drain && ++reads > 16) break;  // come back next tick
                continue;
            }
            if (n == 0) {  // the process closed it
                ::close(fd);
                fd = -1;
                if (!buf.empty()) buf += '\n';
            }
            break;
        }
        size_t nl;
        int lines = 0;
        while ((nl = buf.find('\n')) != std::string::npos) {
            std::string line = buf.substr(0, nl);
            buf.erase(0, nl + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.size() > 4000) line = line.substr(0, 4000) + "…";
            if (std::strcmp(stream, "stderr") == 0 && !line.empty()) e.lastStderr = line;
            remember(e, stream, line);
            if (++lines <= 200)
                pending_.emplace_back("extensions.log", json{{"extension", e.m.id}, {"stream", stream}, {"line", line}});
            if (std::strcmp(stream, "stderr") == 0) log("[" + e.m.id + "] " + line);
        }
        if (buf.size() > 65536) buf.clear();  // a very long line without a newline
    };
    pump(e.outFd, e.outBuf, "stdout");
    pump(e.errFd, e.errBuf, "stderr");
}

void ExtensionHost::reaped(Ext& e, int status) {
    readOutput(e, true);
    for (int* fd : {&e.outFd, &e.errFd, &e.inFd})
        if (*fd >= 0) {
            ::close(*fd);
            *fd = -1;
        }
    e.pid = -1;
    dropToken(e);
    const bool wasStopping = e.stopping;
    e.stopping = false;
    if (wasStopping) {
        if (e.restartAfterStop && e.enabled) {
            ++e.restarts;
            spawn(e);
        } else {
            e.state = "stopped";
            hostLine(e, "stopped");
        }
        changed(e);
        return;
    }
    std::string how;
    if (WIFEXITED(status)) how = "exited with code " + std::to_string(WEXITSTATUS(status));
    else if (WIFSIGNALED(status)) how = "was killed by signal " + std::to_string(WTERMSIG(status));
    else how = "exited";
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
        e.state = "stopped";
        e.error.clear();
        hostLine(e, "finished (exited with code 0)");
        changed(e);
        return;
    }
    const int64_t now = nowMs();
    e.crashesInRow = (now - e.startedMs > 30000) ? 1 : e.crashesInRow + 1;
    e.error = "It " + how + (e.lastStderr.empty() ? "" : ": " + e.lastStderr);
    if (e.crashesInRow > 5) {
        e.state = "crashed";
        hostLine(e, how + "; it crashed 5 times in a row, so it stays stopped until its files change or it is restarted");
    } else {
        const int64_t delay = std::min<int64_t>(30000, int64_t(500) << (e.crashesInRow - 1));
        e.state = "waiting";
        e.restartAtMs = now + delay;
        hostLine(e, how + "; restarting in " + std::to_string(delay) + " ms");
    }
    changed(e);
}

int64_t ExtensionHost::folderStamp(const Ext& e) const {
    // A cheap fingerprint of the folder: newest modification time, file count
    // and total size. node_modules and hidden folders are skipped.
    std::error_code ec;
    int64_t newest = 0, count = 0, bytes = 0;
    fs::recursive_directory_iterator it(e.path, fs::directory_options::skip_permission_denied, ec), end;
    for (; it != end && count < 5000; it.increment(ec)) {
        if (ec) break;
        const auto name = it->path().filename().string();
        if (it->is_directory(ec)) {
            if (name == "node_modules" || (!name.empty() && name[0] == '.')) it.disable_recursion_pending();
            continue;
        }
        if (!name.empty() && name[0] == '.') continue;
        ++count;
        bytes += static_cast<int64_t>(it->file_size(ec));
        const auto t = it->last_write_time(ec).time_since_epoch();
        newest = std::max<int64_t>(newest, std::chrono::duration_cast<std::chrono::milliseconds>(t).count());
    }
    return newest * 31 + count * 1000003 + bytes;
}

void ExtensionHost::poll() {
    const int64_t now = nowMs();
    for (auto& [id, ep] : exts_) {
        Ext& e = *ep;
        if (e.pid > 0) {
            readOutput(e, false);
            int status = 0;
            const pid_t r = ::waitpid(e.pid, &status, WNOHANG);
            if (r == e.pid) reaped(e, status);
            else if (e.stopping && now > e.killAtMs) ::kill(-e.pid, SIGKILL);
        }
        if (e.state == "waiting" && e.enabled && e.restartAtMs && now >= e.restartAtMs) {
            ++e.restarts;
            spawn(e);
            changed(e);
        }
        // Hot reload.
        if (now >= e.nextScanMs) {
            e.nextScanMs = now + 1000;
            const int64_t stamp = folderStamp(e);
            if (stamp != e.stamp) {
                e.stamp = stamp;
                if (!e.enabled) continue;
                try {
                    reloadManifest(e);
                } catch (const ApiError& err) {
                    e.error = err.what();
                    hostLine(e, std::string("files changed, but the manifest is not valid: ") + err.what());
                    continue;
                }
                updateMounts();
                e.crashesInRow = 0;
                e.error.clear();
                hostLine(e, "files changed, reloading");
                if (e.pid > 0) requestStop(e, true);
                else spawn(e);
                changed(e);
            }
        }
    }
    if (server_) {
        for (const auto& [event, data] : pending_) server_->publish(event, data);
    }
    pending_.clear();
}

void ExtensionHost::stopAll() {
    for (auto& [id, e] : exts_) {
        if (e->pid > 0) {
            ::kill(-e->pid, SIGTERM);
            if (e->inFd >= 0) {
                ::close(e->inFd);
                e->inFd = -1;
            }
        }
    }
    const int64_t deadline = nowMs() + 1000;
    for (;;) {
        bool any = false;
        for (auto& [id, e] : exts_) {
            if (e->pid <= 0) continue;
            if (::waitpid(e->pid, nullptr, WNOHANG) == e->pid) {
                e->pid = -1;
            } else if (nowMs() > deadline) {
                ::kill(-e->pid, SIGKILL);
                ::waitpid(e->pid, nullptr, 0);
                e->pid = -1;
            } else {
                any = true;
            }
        }
        if (!any) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    for (auto& [id, e] : exts_) {
        for (int* fd : {&e->outFd, &e->errFd, &e->inFd})
            if (*fd >= 0) {
                ::close(*fd);
                *fd = -1;
            }
        dropToken(*e);
        if (e->state == "running" || e->state == "starting") e->state = "stopped";
    }
}

void ExtensionHost::save() const {
    if (options_.registryFile.empty() || options_.registryFile == "-") return;
    json j = {{"extensions", json::array()}};
    for (const auto& [id, e] : exts_) j["extensions"].push_back({{"path", e->path.string()}, {"enabled", e->enabled}, {"granted", e->granted}, {"used", e->used}});
    std::error_code ec;
    fs::create_directories(fs::path(options_.registryFile).parent_path(), ec);
    const std::string tmp = options_.registryFile + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        out << j.dump(2) << "\n";
    }
    fs::rename(tmp, options_.registryFile, ec);
}

void ExtensionHost::load() {
    if (options_.registryFile.empty() || options_.registryFile == "-") return;
    std::error_code ec;
    if (!fs::exists(options_.registryFile, ec)) return;
    const json j = json::parse(readFile(options_.registryFile), nullptr, false);
    if (!j.is_object() || !j.contains("extensions") || !j["extensions"].is_array()) {
        log("Ignoring " + options_.registryFile + ": not a list of extensions");
        return;
    }
    for (const auto& item : j["extensions"]) {
        if (!item.is_object() || !item.contains("path") || !item["path"].is_string()) continue;
        const fs::path folder = item["path"].get<std::string>();
        try {
            auto e = std::make_unique<Ext>();
            e->m = ExtensionManifest::load(folder, apiVersion_);
            e->path = folder;
            e->enabled = item.value("enabled", true);
            // Lists written before permissions were reviewed have no "granted": what was installed stays allowed.
            if (item.contains("granted") && item["granted"].is_array()) {
                for (const auto& g : item["granted"])
                    if (g.is_string()) e->granted.insert(g.get<std::string>());
                e->reviewManifest({});
            } else {
                e->granted = {e->m.permissions.begin(), e->m.permissions.end()};
            }
            if (item.contains("used") && item["used"].is_array())
                for (const auto& u : item["used"])
                    if (u.is_string() && std::find(e->m.permissions.begin(), e->m.permissions.end(), u.get<std::string>()) != e->m.permissions.end())
                        e->used.insert(u.get<std::string>());
            e->stamp = folderStamp(*e);
            e->nextScanMs = nowMs() + 1000;
            const std::string id = e->m.id;
            exts_[id] = std::move(e);
        } catch (const std::exception& err) {
            log("Skipping the extension in " + folder.string() + ": " + err.what());
        }
    }
    updateMounts();
}

}  // namespace signalbox::api
