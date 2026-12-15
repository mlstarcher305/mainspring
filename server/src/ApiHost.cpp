// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "SignalboxRacks.h"      // generated: kBuiltinRackPresets
#include "SignalboxTemplates.h"  // generated: kBuiltinTemplates
#include "signalbox/api/ApiHost.h"

#include <sys/stat.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>

#include <nlohmann/json.hpp>

#include "signalbox/api/Protocol.h"

namespace signalbox::api {

namespace fs = std::filesystem;

namespace {
int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

std::string defaultKindsDir() {
    const char* home = std::getenv("HOME");
    return home ? (fs::path(home) / ".signalbox" / "kinds").string() : std::string();
}

std::string defaultModulesDir() {
    const char* home = std::getenv("HOME");
    return home ? (fs::path(home) / ".signalbox" / "modules").string() : std::string();
}

std::string defaultSamplesDir() {
    const char* home = std::getenv("HOME");
    return home ? (fs::path(home) / ".signalbox" / "samples").string() : std::string();
}

std::string defaultTokenFile() {
    const char* home = std::getenv("HOME");
    if (!home) return std::string();
    // Settings lived in ~/.mainspring before the rename; move them over once.
    const fs::path dir = fs::path(home) / ".signalbox", old = fs::path(home) / ".mainspring";
    std::error_code ec;
    if (!fs::exists(dir, ec) && fs::is_directory(old, ec)) fs::rename(old, dir, ec);
    return (dir / "api-token").string();
}
}  // namespace

std::string ApiHost::loadOrCreateToken(const std::string& file) {
    if (file.empty()) return randomToken();
    {
        std::ifstream in(file);
        std::string token;
        if (in && std::getline(in, token) && token.size() >= 16) return token;
    }
    const std::string token = randomToken();
    std::error_code ec;
    fs::create_directories(fs::path(file).parent_path(), ec);
    {
        std::ofstream out(file, std::ios::trunc);
        out << token << "\n";
    }
    ::chmod(file.c_str(), 0600);
    return token;
}

std::vector<std::pair<std::string, std::string>> ApiHost::mountsUnder(const std::string& root) {
    const fs::path r(root);
    return {{"/", (r / "web" / "remote").string()},
            {"/sdk/", (r / "sdk" / "dist").string()},
            {"/docs/", (r / "docs" / "api").string()}};
}

std::string builtinTemplateText(const std::string& text, const std::string& bundledModulesDir) {
    using nlohmann::json;
    json j = json::parse(text, nullptr, false);
    if (!j.is_object()) return text;
    // The slots of one track or group: paths made whole, missing sounds dropped.
    // A group's slots go by their place in the list, so there an empty slot
    // stands in for a dropped one.
    auto resolve = [&](json& slots, bool byPlace) {
        if (!slots.is_array()) return;
        json kept = json::array();
        for (auto& s : slots) {
            const fs::path path = s.is_object() ? fs::path(s.value("path", std::string())) : fs::path();
            if (path.empty() || path.is_absolute()) {
                kept.push_back(s);
                continue;
            }
            std::error_code ec;
            const fs::path whole = (fs::path(bundledModulesDir) / path).lexically_normal();
            if (!bundledModulesDir.empty() && fs::is_regular_file(whole, ec)) {
                s["path"] = whole.string();
                kept.push_back(s);
            } else if (byPlace) {
                kept.push_back(json{{"kind", ""}});
            }
        }
        slots = std::move(kept);
    };
    if (j.contains("tracks") && j["tracks"].is_array())
        for (auto& t : j["tracks"])
            if (t.is_object() && t.contains("slots")) resolve(t["slots"], false);
    if (j.contains("mixer") && j["mixer"].is_object() && j["mixer"].contains("groups") && j["mixer"]["groups"].is_array())
        for (auto& g : j["mixer"]["groups"])
            if (g.is_object() && g.contains("slots")) resolve(g["slots"], true);
    return j.dump();
}

ApiHost::ApiHost(Session& session, Options options) : session_(session), options_(std::move(options)) {
    themes_ = std::make_unique<ThemeStore>(ThemeStore::Options{options_.themesDir});
    // Layouts sit beside the themes: <themes>/../layouts.
    std::string layoutsDir;
    if (options_.themesDir == "-") layoutsDir = "-";
    else if (!options_.themesDir.empty())
        layoutsDir = (std::filesystem::path(options_.themesDir).parent_path() / "layouts").string();
    layouts_ = std::make_unique<LayoutStore>(LayoutStore::Options{layoutsDir});
    // Project templates: the built-in ones, and the person's own beside the themes: <themes>/../templates.
    for (const auto& t : kBuiltinTemplates) {
        const std::string id = std::filesystem::path(t.file).stem().string();
        session_.addBuiltinTemplate(id, builtinTemplateText(t.text, options_.bundledModulesDir));
    }
    // Rack presets: a device that names a bundled module gets its whole path; a preset whose module is
    // not there is left out.
    for (const auto& r : kBuiltinRackPresets) {
        nlohmann::json j = nlohmann::json::parse(r.text, nullptr, false);
        if (!j.is_object() || !j.contains("rack") || !j["rack"].is_object()) continue;
        bool whole = true;
        if (j["rack"].contains("chains") && j["rack"]["chains"].is_array())
            for (auto& chain : j["rack"]["chains"]) {
                if (!chain.is_object() || !chain.contains("devices") || !chain["devices"].is_array()) continue;
                for (auto& device : chain["devices"]) {
                    if (!device.is_object() || !device.contains("spec") || !device["spec"].is_object()) continue;
                    const std::filesystem::path path(device["spec"].value("path", std::string()));
                    if (path.empty() || path.is_absolute()) continue;
                    std::error_code ec;
                    const auto full = (std::filesystem::path(options_.bundledModulesDir) / path).lexically_normal();
                    if (options_.bundledModulesDir.empty() || !std::filesystem::is_regular_file(full, ec)) whole = false;
                    else device["spec"]["path"] = full.string();
                }
            }
        if (!whole) continue;
        Session::RackPreset preset;
        preset.name = j.value("name", std::filesystem::path(r.file).stem().string());
        preset.description = j.value("description", std::string());
        preset.type = j["rack"].value("type", std::string("audio"));
        preset.rack = j["rack"].dump();
        session_.addRackPreset(preset);
    }
    if (options_.themesDir == "-") {
        session_.setTemplateFolder({});
    } else if (!options_.themesDir.empty()) {
        session_.setTemplateFolder((std::filesystem::path(options_.themesDir).parent_path() / "templates").string());
    } else if (const char* home = std::getenv("HOME")) {
        session_.setTemplateFolder((std::filesystem::path(home) / ".signalbox" / "templates").string());
    }
    if (options_.tokenFile.empty()) options_.tokenFile = defaultTokenFile();
    if (options_.kindsDir.empty()) options_.kindsDir = defaultKindsDir();
    if (options_.kindsDir == "-") options_.kindsDir.clear();
    if (options_.modulesDir.empty()) options_.modulesDir = defaultModulesDir();
    if (options_.modulesDir == "-") options_.modulesDir.clear();
    if (options_.samplesDir.empty()) options_.samplesDir = defaultSamplesDir();
    if (options_.samplesDir == "-") options_.samplesDir.clear();
    samples_ = std::make_unique<SampleLibrary>(options_.samplesDir);
    // Files may have changed while Signalbox was closed.
    if (!samples_->roots().empty()) samples_->scan();
    // New downloads (from a sample app, or a library mirrored from a store)
    // show up without anyone asking for a scan.
    samples_->setWatch(3.0);
    reloadKinds();
    if (options_.token.empty()) options_.token = loadOrCreateToken(options_.tokenFile);
    if (options_.extensions) {
        ExtensionHost::Options eo;
        eo.registryFile = options_.extensionsFile;
        eo.node = options_.node;
        eo.log = options_.log;
        for (const auto& [prefix, dir] : options_.mounts)
            if (prefix == "/sdk/") eo.sdkEntry = (fs::absolute(dir) / "index.js").string();
        extensions_ = std::make_unique<ExtensionHost>(eo);
    }
}

ApiHost::~ApiHost() { stop(); }

bool ApiHost::start(std::string* error) {
    stopServer();
    api_ = std::make_unique<Api>();
    sessionApi_ = std::make_unique<SessionApi>(*api_, session_, options_.appVersion, options_.capabilities);
    sessionApi_->setKindsFolder(options_.kindsDir);
    if (extensions_) {
        extensions_->bind(*api_);
    } else {
        // Extensions turned off (signalboxd --no-extensions): none listed, none installable.
        api_->on("extensions.list", [](const json&, CallContext&) { return json{{"extensions", json::array()}}; });
        for (const char* m : {"extensions.install", "extensions.uninstall", "extensions.setEnabled", "extensions.restart", "extensions.logs", "extensions.grant"})
            api_->on(m, [](const json&, CallContext&) -> json {
                throw ApiError(errc::Unavailable, "Extensions are turned off in this Signalbox");
            });
    }
    themes_->bind(*api_);
    layouts_->bind(*api_);
    bindLibrary();
    bindPresets();
    bindSamples();
    ServerOptions so;
    so.httpPort = options_.httpPort;
    so.oscPort = options_.oscPort;
    so.allowRemote = options_.allowRemote;
    so.pairingToken = options_.token;
    so.oscStateFile = options_.oscStateFile;
    so.mounts = options_.mounts;
    so.log = options_.log;
    server_ = std::make_unique<Server>(*api_, so);
    server_->setOnClosed([this](uint64_t c) {
        if (sessionApi_) sessionApi_->connectionClosed(c);
    });
    sessionApi_->attachServer(server_.get());
    if (auto missing = api_->unimplemented(); !missing.empty()) {
        if (error) *error = "the API has methods without handlers, starting with " + missing.front();
        return false;
    }
    if (!server_->start(error)) return false;
    if (extensions_) {
        extensions_->attach(server_.get());
        extensions_->startAll();
    }
    return true;
}

void ApiHost::stop() {
    if (extensions_) extensions_->stopAll();
    stopServer();
}

void ApiHost::stopServer() {
    if (extensions_) extensions_->attach(nullptr);
    if (server_) server_->stop();
    server_.reset();
    sessionApi_.reset();
    api_.reset();
}

void ApiHost::tick() {
    themes_->poll();
    if (!server_) return;
    server_->pump();
    sessionApi_->flushPorts(*server_);
    if (extensions_) {
        extensions_->poll();
        themes_->setExtensionThemes(extensions_->themeFiles());
        if (const auto files = extensions_->layoutFiles(); files != lastLayoutFiles_) {
            lastLayoutFiles_ = files;
            layouts_->setExtensionLayouts(files);
        }
    }
    const int64_t now = nowMs();
    if (now - lastPublishMs_ >= 45) {
        lastPublishMs_ = now;
        sessionApi_->publish(*server_);
        if (themes_->takeChanged()) server_->publish("theme.changed", {{"active", themes_->activeId()}});
        if (layouts_->takeChanged()) server_->publish("layout.changed", {{"active", layouts_->baseId()}});
        if (previewBpm_ > 0.0) {
            const auto st = session_.state();
            if (!session_.preview().state().playing || st.clocks.empty()) previewBpm_ = 0.0;
            else session_.preview().setSpeed(st.clocks.front().bpm / previewBpm_);
        }
        if (const auto g = samples_->generation(); g != samplesSeen_ && now - samplesPublishMs_ >= 250) {
            samplesSeen_ = g;
            samplesPublishMs_ = now;
            const auto st = samples_->status();
            server_->publish("samples.changed", {{"scanning", st.scanning}, {"folder", st.folder}, {"seen", st.seen},
                                                 {"analysed", st.analysed}, {"samples", st.samples}});
        }
    }
}

bool ApiHost::setAllowRemote(bool allow, std::string* error) {
    if (allow == options_.allowRemote && running()) return true;
    options_.allowRemote = allow;
    return start(error);
}

void ApiHost::resetToken() {
    options_.token = randomToken();
    if (!options_.tokenFile.empty()) {
        std::error_code ec;
        fs::remove(options_.tokenFile, ec);
        options_.token = loadOrCreateToken(options_.tokenFile);
    }
    if (running()) start();
}

std::vector<std::string> ApiHost::pairingLinks() const {
    std::vector<std::string> out;
    if (!options_.allowRemote || !running()) return out;
    for (const auto& ip : Server::lanAddresses())
        out.push_back("http://" + ip + ":" + std::to_string(httpPort()) + "/?token=" + options_.token);
    return out;
}

std::vector<std::string> ApiHost::reloadKinds() {
    std::vector<std::string> errors;
    loadKindsFolder(session_, options_.kindsDir, errors);
    if (options_.log)
        for (const auto& e : errors) options_.log("track kind: " + e);
    return errors;
}

bool ApiHost::setKindEnabled(const std::string& id, bool on) {
    if (!session_.setKindEnabled(id, on)) return false;
    saveKindSettings(session_, options_.kindsDir);
    return true;
}

std::string ApiHost::localLink() const { return "http://127.0.0.1:" + std::to_string(httpPort()) + "/"; }

}  // namespace signalbox::api
