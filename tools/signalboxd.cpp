// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// signalboxd: the Signalbox engine and public API with no window and no
// audio device. It runs a scene in real time against a silent output, so
// API clients, the phone page and the contract tests can be developed and
// tested on any machine, including CI. The desktop app serves the same API.
//
//   signalboxd [PROJECT or SCENE, default examples/api-demo.json; - for a new project] [--port 7400] [--osc-port 7401] [--allow-remote]
//               [--token TOKEN] [--www DIR] [--ready-json] [--extensions-file FILE | --no-extensions]
//               [--osc-state FILE]

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include <sys/stat.h>

#if SIGNALBOX_WITH_FAUST
#include <sstream>
#include "signalbox/FaustModule.h"
#endif

#if SIGNALBOX_WITH_WASM
#include "signalbox/WasmModule.h"
#endif
#if SIGNALBOX_WITH_CLAP
#include "signalbox/ClapModule.h"
#endif
#include "signalbox/Session.h"
#include "signalbox/api/ApiHost.h"
#include "signalbox/api/Protocol.h"
#include "signalbox/api/Server.h"

using namespace signalbox;
namespace fs = std::filesystem;

namespace {

std::atomic<bool> quit{false};
void onSignal(int) { quit = true; }

}  // namespace

int main(int argc, char** argv) {
    std::string oscState;  // --osc-state FILE: where OSC controllers' reply ports are kept
    std::string scenePath, token, www, extensionsFile, themesDir, kindsDir, modulesDir, samplesDir;
    bool extensions = true;
    int port = 7400, oscPort = 7401;
    bool allowRemote = false, readyJson = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) { std::fprintf(stderr, "missing value after %s\n", a.c_str()); std::exit(2); }
            return argv[++i];
        };
        if (a == "--port") port = std::atoi(next().c_str());
        else if (a == "--osc-port") oscPort = std::atoi(next().c_str());
        else if (a == "--allow-remote") allowRemote = true;
        else if (a == "--token") token = next();
        else if (a == "--osc-state") oscState = next();
        else if (a == "--www") www = next();
        else if (a == "--ready-json") readyJson = true;
        else if (a == "--extensions-file") extensionsFile = next();
        else if (a == "--no-extensions") extensions = false;
        else if (a == "--themes-dir") themesDir = next();
        else if (a == "--kinds-dir") kindsDir = next();
        else if (a == "--modules-dir") modulesDir = next();
        else if (a == "--samples-dir") samplesDir = next();
        else if (a == "--help" || a == "-h") {
            std::printf("usage: signalboxd [SCENE.json] [--port 7400] [--osc-port 7401 (-1 for none)] [--allow-remote]\n"
                        "                   [--token TOKEN] [--www DIR] [--ready-json]\n"
                        "                   [--osc-state FILE (keeps OSC controllers' reply ports between runs)]\n"
                        "                   [--extensions-file FILE (default ~/.signalbox/extensions.json) | --no-extensions]\n"
                        "                   [--themes-dir DIR (default ~/.signalbox/themes; - for none)]\n"
                        "                   [--kinds-dir DIR (default ~/.signalbox/kinds; - for none)]\n"
                        "                   [--modules-dir DIR (default ~/.signalbox/modules; - for none)]\n"
                        "                   [--samples-dir DIR (default ~/.signalbox/samples; - for none)]\n");
            return 0;
        } else if (a.size() > 1 && a[0] == '-') {
            std::fprintf(stderr, "unknown option %s\n", a.c_str());
            return 2;
        } else scenePath = a;
    }
    if (www.empty()) {
        // A packaged build keeps the pages next to the binary in www/; a
        // build from source uses the checkout it was built from.
        const fs::path packaged = fs::absolute(argv[0]).parent_path() / "www";
        www = fs::exists(packaged / "web" / "remote" / "index.html") ? packaged.string() : std::string(SIGNALBOX_SOURCE_DIR);
    }

    constexpr int kBlock = 256;
    constexpr double kSampleRate = 48000.0;
    Session session;
    std::vector<std::string> capabilities;
#if SIGNALBOX_WITH_FAUST
    session.registerSlotLoader("faust", [](const SlotSpec& spec, double sampleRate, int) {
        SlotLoadResult r;
        std::string code = spec.code;
        if (code.empty() && !spec.path.empty()) {
            std::ifstream f(spec.path);
            if (!f) {
                r.error = "cannot read " + spec.path;
                return r;
            }
            std::stringstream ss;
            ss << f.rdbuf();
            code = ss.str();
        }
        auto c = compileFaust(code, spec.name.empty() ? "faust" : spec.name, sampleRate);
        r.processor = std::move(c.processor);
        r.error = c.error;
        return r;
    });
    capabilities.push_back("faust");
#endif
#if SIGNALBOX_WITH_WASM
    session.registerSlotLoader("wasm", [](const SlotSpec& spec, double sampleRate, int maxBlock) {
        auto w = loadWasmSlot(spec.path, spec.code, spec.name, sampleRate, maxBlock);
        return SlotLoadResult{std::move(w.processor), w.error};
    });
    capabilities.push_back("wasm");
#endif
#if SIGNALBOX_WITH_CLAP
    session.registerSlotLoader("clap", [](const SlotSpec& spec, double sampleRate, int maxBlock) {
        auto c = loadClapPlugin(spec.path, spec.pluginId, sampleRate, maxBlock);
        return SlotLoadResult{std::move(c.processor), c.error};
    });
    capabilities.push_back("clap");
#endif
    session.prepare(kSampleRate, kBlock, 0, 2);
    if (scenePath.empty()) scenePath = (fs::path(www) / "examples" / "api-demo.json").string();
    if (scenePath != "-") {
        std::string error;
        if (!session.open(scenePath, error)) {
            std::fprintf(stderr, "Cannot open %s: %s\n", scenePath.c_str(), error.c_str());
            return 1;
        }
    }

    api::ApiHost::Options opt;
    opt.httpPort = port;
    opt.oscPort = oscPort;
    opt.oscStateFile = oscState;
    opt.allowRemote = allowRemote;
    opt.token = token;
    opt.mounts = api::ApiHost::mountsUnder(www);
    opt.appVersion = "0.1.0-headless";
    opt.capabilities = capabilities;
    opt.log = [](const std::string& line) { std::fprintf(stderr, "%s\n", line.c_str()); };
    opt.extensions = extensions;
    opt.extensionsFile = extensionsFile;
    opt.themesDir = themesDir;
    opt.kindsDir = kindsDir;
    opt.modulesDir = modulesDir;
    opt.samplesDir = samplesDir;
    if (std::error_code ec; fs::is_directory(fs::path(www) / "modules", ec))
        opt.bundledModulesDir = (fs::path(www) / "modules").string();
    api::ApiHost host(session, opt);
    std::string err;
    if (!host.start(&err)) {
        std::fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }
    token = host.token();

    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);
    std::signal(SIGPIPE, SIG_IGN);

    // A stand-in audio thread: process one block per block duration.
    std::atomic<bool> audioRun{true};
    std::thread audio([&] {
        std::vector<float> l(kBlock), r(kBlock);
        float* out[2] = {l.data(), r.data()};
        const auto blockTime = std::chrono::duration<double>(kBlock / kSampleRate);
        auto due = std::chrono::steady_clock::now();
        while (audioRun) {
            session.process(nullptr, 0, out, 2, kBlock);
            due += std::chrono::duration_cast<std::chrono::steady_clock::duration>(blockTime);
            std::this_thread::sleep_until(due);
        }
    });

    if (readyJson) {
        std::printf("{\"httpPort\":%d,\"oscPort\":%d,\"token\":\"%s\"}\n", host.httpPort(), host.oscPort(), token.c_str());
    } else {
        std::printf("Signalbox API (headless) running.\n");
        std::printf("  This computer: http://127.0.0.1:%d/\n", host.httpPort());
        if (allowRemote)
            for (const auto& link : host.pairingLinks()) std::printf("  Phone (same Wi-Fi): %s\n", link.c_str());
        else
            std::printf("  Other devices: off. Restart with --allow-remote to use your phone.\n");
        if (host.oscPort() > 0)
            std::printf("  Docs: http://127.0.0.1:%d/docs/   OSC: UDP %d\n", host.httpPort(), host.oscPort());
        else
            std::printf("  Docs: http://127.0.0.1:%d/docs/   OSC: off\n", host.httpPort());
        std::printf("Press Ctrl-C to quit.\n");
    }
    std::fflush(stdout);

    auto lastIdle = std::chrono::steady_clock::now();
    while (!quit) {
        host.tick();
        const auto now = std::chrono::steady_clock::now();
        if (now - lastIdle >= std::chrono::milliseconds(25)) {
            session.idle();
#if SIGNALBOX_WITH_CLAP
            clapIdle();
#endif
            lastIdle = now;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    host.stop();
    audioRun = false;
    audio.join();
    return 0;
}
