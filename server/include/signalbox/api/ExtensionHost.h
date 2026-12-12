// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <sys/types.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "signalbox/api/Schema.h"

namespace signalbox::api {

class Api;
class Server;

// signalbox-extension.json, checked. See docs/EXTENSIONS.md.
struct ExtensionManifest {
    std::string id, name, version, description, licence;
    std::string api;    // range of API versions it works with, e.g. "^0.1"
    // JavaScript file run with Node.js, relative to the folder. Optional for
    // an extension that only brings files (themes, layouts, sound modules).
    std::string entry;
    std::string panel;  // folder holding the panel's index.html, or empty
    std::vector<std::string> permissions;
    std::vector<std::string> themes;  // theme JSON files, relative to the folder
    std::vector<std::string> layouts;  // layout JSON files, relative to the folder
    // Sound modules it brings: Faust (.dsp) or WebAssembly (.wasm) files,
    // relative to the folder. They show up with the other sound modules
    // (instruments, effects and MIDI effects) while the extension is on.
    std::vector<std::string> modules;
    // Devices it works with, in words people know ("ENTTEC DMX USB Pro"),
    // shown in Settings > Extensions. Optional.
    std::vector<std::string> hardware;
    // How to use it, in a few plain sentences: what to do in Signalbox to see
    // it work. Shown in Settings > Extensions. Optional.
    std::string usage;
    // Pages of the panel that the app shows as views in its regions.
    struct View {
        std::string id;      // [a-z0-9-]+, unique in the extension; the app's view id is "<ext>/<id>"
        std::string title;
        std::string region;  // left, right, bottom or floating
        std::string page;    // file inside the panel folder
        std::string icon;    // a built-in icon name for the rails' icon strips; "" = first letter
    };
    std::vector<View> views;
    json hashes = json::object();  // file -> "sha256-<hex>", checked when present
    json signature;                // reserved for the marketplace; must be null in v0

    // Reads and checks the manifest in a folder. Throws ApiError(InvalidExtension).
    static ExtensionManifest load(const std::filesystem::path& folder, const std::string& apiVersion);
};

// True when `version` (x.y.z) satisfies `range`: "*", "x.y", "^x.y[.z]", ">=x.y[.z]".
bool apiVersionMatches(const std::string& range, const std::string& version);

// Runs extensions: one Node.js process per extension, each with its own
// token limited to its manifest's permissions. Restarts a crashed
// extension with a growing delay, restarts it when its files change (hot
// reload), forwards its output as extensions.log events and serves its
// panel at /extensions/<id>/.
//
// Everything here runs on the owner's (message) thread. The process never
// touches audio: if an extension dies, the music keeps playing.
class ExtensionHost {
public:
    struct Options {
        // Installed extensions are remembered here. Empty: ~/.signalbox/extensions.json.
        // "-": remember nothing.
        std::string registryFile;
        std::string sdkEntry;  // sdk/dist/index.js, handed to extensions as SIGNALBOX_SDK
        std::string node;      // Node.js binary; empty: look on PATH and the usual Homebrew places
        std::function<void(const std::string&)> log;
    };

    explicit ExtensionHost(Options options);
    ~ExtensionHost();
    ExtensionHost(const ExtensionHost&) = delete;
    ExtensionHost& operator=(const ExtensionHost&) = delete;

    // Registers the extensions.* methods on an Api.
    void bind(Api& api);
    // Hands tokens and panel folders to a (new) server; null detaches.
    void attach(Server* server);
    // Starts every remembered, enabled extension. Call once, after attach().
    void startAll();
    // Owner thread, often (every tick): reaps processes, forwards output,
    // restarts and reloads, sends events.
    void poll();
    // Stops every process (waits up to about a second, then kills).
    void stopAll();

    json list() const;
    // The last `lines` log lines of an installed extension, oldest first:
    // [{stream, line, atMs}]. Throws ApiError(NotFound) for an unknown id.
    json recentLog(const std::string& id, size_t lines = 100);
    std::string findNode() const;
    // Theme files of enabled extensions: (extension id, absolute path).
    std::vector<std::pair<std::string, std::string>> themeFiles() const;
    // (extension id, file) for each sound module of an extension that is on.
    std::vector<std::pair<std::string, std::string>> moduleFiles() const;
    // Layout files of enabled extensions, the same way.
    std::vector<std::pair<std::string, std::string>> layoutFiles() const;

private:
    struct Ext;
    Ext& get(const std::string& id);
    json toJson(const Ext& e) const;
    json lastLine(const Ext& e) const;
    void spawn(Ext& e);
    void reloadManifest(Ext& e);
    void permissionUse(const std::string& id, const std::string& permission, const std::string& method, bool allowed);
    void requestStop(Ext& e, bool restartAfter);
    void reaped(Ext& e, int status);
    void readOutput(Ext& e, bool drain);
    void changed(const Ext& e);
    void hostLine(const Ext& e, const std::string& line);
    void remember(const Ext& e, const char* stream, const std::string& line);
    void save() const;
    void load();
    void updateMounts();
    void dropToken(Ext& e);
    int64_t folderStamp(const Ext& e) const;
    void log(const std::string& line) const;

    Options options_;
    Server* server_ = nullptr;
    std::string apiVersion_;
    std::map<std::string, std::unique_ptr<Ext>> exts_;
    std::vector<std::pair<std::string, json>> pending_;  // events to send at the next poll
    bool started_ = false;
};

}  // namespace signalbox::api
