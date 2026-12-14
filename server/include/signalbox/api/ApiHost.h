// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <mutex>
#include <optional>

#include <functional>
#include <memory>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "signalbox/SampleLibrary.h"
#include "signalbox/Session.h"
#include "signalbox/api/Api.h"
#include "signalbox/api/ExtensionHost.h"
#include "signalbox/api/Server.h"
#include "signalbox/api/SessionApi.h"
#include "signalbox/api/Layouts.h"
#include "signalbox/api/Themes.h"

namespace signalbox::api {

// Everything a front end needs to serve the public API for its Session, in
// one object: the method table, the network server and the Session binding.
//
//   ApiHost host(session, {...});
//   host.start();                // once
//   host.tick();                 // from the message thread, every 20-50 ms
//   host.setAllowRemote(true);   // when the user flips "Allow other devices"
//
// The desktop app and signalboxd both use it.
// A named set of parameter values for a sound module: one that comes with
// the module (NAME.presets.json beside it) or one a person saved
// (~/.signalbox/presets/NAME/PRESET.json). See docs/PRESETS.md.
struct ModulePreset {
    std::string name;
    bool user = false;
    std::map<std::string, float> values;
    std::filesystem::path file;  // a person's own: the file that holds it
};

// The presets of the module file `module`, sorted by name; a person's own
// hides the module's preset of the same name. `modulesDir` is the modules
// folder (ApiHost::modulesFolder()), which the presets folder sits beside.
// A person's own are in presets/NAME there, or in presets/GROUP/NAME when
// `group` is given ("midi-effects" for MIDI effects, whose names would
// otherwise run into those of sounds).
std::vector<ModulePreset> modulePresets(const std::string& modulesDir, const std::filesystem::path& module,
                                        const std::string& group = {});

// The preset a sound is on: the first of `presets` that would leave every
// one of the parameters in `now` where it is (what the preset names at its
// value, the rest at their defaults). Empty when the knobs are somewhere of
// their own.
std::string currentPreset(const std::vector<ModulePreset>& presets, const std::vector<ParameterValueInfo>& now);

// A built-in project template as the session can open it. A template names
// the bundled sounds it loads by where they sit in the bundled modules
// folder ("instruments/piano.dsp"); this puts `bundledModulesDir` in front.
// A slot whose sound is not there (no folder, or no such file) is taken out,
// so the template still opens: a MIDI track that also names an "instrument"
// plays that one. Text that is not a project comes back as it was.
std::string builtinTemplateText(const std::string& text, const std::string& bundledModulesDir);

class ApiHost {
public:
    struct Options {
        int httpPort = 7400;
        int oscPort = 7401;
        bool allowRemote = false;
        // Where the pairing token is kept between runs; created with mode 0600.
        // Empty: ~/.signalbox/api-token.
        std::string tokenFile;
        std::string token;  // set to use a fixed token instead of the file
        // Where OSC controllers' reply ports are kept between runs (see ServerOptions). Empty: not kept.
        std::string oscStateFile;
        std::vector<std::pair<std::string, std::string>> mounts;  // static files, see ServerOptions
        std::string appVersion = "0.1.0";
        std::vector<std::string> capabilities;
        std::function<void(const std::string&)> log;
        // Extensions: on by default. registryFile and node as in
        // ExtensionHost::Options; sdkEntry defaults to the "/sdk/" mount's index.js.
        bool extensions = true;
        std::string extensionsFile;
        std::string node;
        // User themes folder, see ThemeStore::Options ("-": none).
        std::string themesDir;
        // Track kind packages, one folder each, plus settings.json for kinds
        // turned off. Empty: ~/.signalbox/kinds; "-": none.
        std::string kindsDir;
        // Faust (.dsp) and WebAssembly (.wasm) modules: the ones that ship
        // with the app (instruments/, effects/, wasm/ under it; empty: none),
        // and the user's own (empty: ~/.signalbox/modules; "-": none). Which
        // are turned off is kept in the user folder's settings.json.
        std::string bundledModulesDir;
        std::string modulesDir;
        // The sample library's data (index and the user's tags); empty:
        // ~/.signalbox/samples, "-": kept in memory only.
        std::string samplesDir;
    };

    ApiHost(Session& session, Options options);
    ~ApiHost();

    // Starts the server, and the first time also every enabled extension.
    bool start(std::string* error = nullptr);
    // Stops the server and every extension.
    void stop();
    // Message thread: runs queued calls and sends events. Does not call
    // Session::idle(); the front end does that itself.
    void tick();

    // Restarts the server listening on every interface (true) or only on
    // this computer (false).
    bool setAllowRemote(bool allow, std::string* error = nullptr);
    bool allowRemote() const { return options_.allowRemote; }

    // A new pairing token; devices paired with the old one must pair again.
    void resetToken();
    const std::string& token() const { return options_.token; }

    bool running() const { return server_ && server_->running(); }
    int httpPort() const { return server_ ? server_->httpPort() : 0; }
    int oscPort() const { return server_ ? server_->oscPort() : 0; }
    int connectionCount() const { return server_ ? server_->connectionCount() : 0; }

    // Links for a phone on the same network, one per network address
    // (http://192.168.1.20:7400/?token=...). Empty unless remote is allowed.
    std::vector<std::string> pairingLinks() const;
    // The page on this computer: http://127.0.0.1:7400/
    std::string localLink() const;

    // Track kinds: reads the kinds folder again (returns its problems), and
    // turns a kind on or off, remembering the choice in its settings.json.
    std::vector<std::string> reloadKinds();
    bool setKindEnabled(const std::string& id, bool on);
    const std::string& kindsFolder() const { return options_.kindsDir; }

    // Everything installed, in one list (library.list): extensions, track
    // kinds, signal track types, sound modules, themes and layouts. See
    // docs/EXTENSIONS.md, "Managing what's installed".
    json library();
    // Faust and Wasm modules that are turned on, for instrument and effect
    // menus: [{name, path, kind ("faust"|"wasm"), instrument, source}].
    json enabledModules();
    const std::string& modulesFolder() const { return options_.modulesDir; }

    // The sample library (samples.*); lives as long as the host.
    SampleLibrary& samples() { return *samples_; }

    Api& api() { return *api_; }
    ExtensionHost* extensions() { return extensions_.get(); }
    // Themes live as long as the host, across server restarts.
    ThemeStore& themes() { return *themes_; }
    // Window layouts live as long as the host too (the app uses them; see Layouts.h).
    LayoutStore& layouts() { return *layouts_; }

    // Default static mounts for a source checkout or an app bundle's
    // resources folder holding web/remote, sdk/dist and docs/api.
    static std::vector<std::pair<std::string, std::string>> mountsUnder(const std::string& root);
    static std::string loadOrCreateToken(const std::string& file);

private:
    void stopServer();
    void bindLibrary();
    void bindPresets();
    void bindSamples();
    json previewJson() const;
  public:
    // Auditions a file (the app's browser and samples.preview): with sync, a
    // sample with a tempo follows the first clock, in time with the beat
    // when the transport runs. Throws std::runtime_error when unreadable.
    void preview(const std::string& path, bool sync, bool loop, float gain = 0.7f, double start = 0.0);
    // Asks the provider of an away sample for its file (samples.fetch);
    // nullopt when `path` is not an away sample.
    std::optional<SampleInfo> fetchSample(const std::string& path);
  private:
    json moduleItems();
    std::vector<std::string> disabledModules() const;
    void setModuleEnabled(const std::string& id, bool on);
    std::string removeToTrash(const std::string& path);

    Session& session_;
    Options options_;
    std::unique_ptr<Api> api_;
    std::unique_ptr<SessionApi> sessionApi_;
    std::unique_ptr<Server> server_;
    std::unique_ptr<ExtensionHost> extensions_;
    std::unique_ptr<ThemeStore> themes_;
    std::unique_ptr<LayoutStore> layouts_;
    std::unique_ptr<SampleLibrary> samples_;
    uint64_t samplesSeen_ = 0;
    double previewBpm_ = 0.0;  // the sample's tempo while a tempo-synced preview plays
    // A preview of an away sample, waiting for its file.
    struct PendingPreview {
        std::string path;
        bool sync = false, loop = false;
        float gain = 0.7f;
        double start = 0.0;
    };
    PendingPreview pendingPreview_;  // under pendingMutex_: the app's thread and API calls both set it
    mutable std::mutex pendingMutex_;
    void setPendingPreview(PendingPreview p);
    PendingPreview pendingPreview() const;
    int64_t samplesPublishMs_ = 0;
    std::vector<std::pair<std::string, std::string>> lastLayoutFiles_;
    int64_t lastPublishMs_ = 0;
};

}  // namespace signalbox::api
