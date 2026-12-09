// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// mainspringd: the Mainspring engine and public API with no window and no
// audio device. It runs a scene in real time against a silent output, so
// API clients, the phone page and the contract tests can be developed and
// tested on any machine, including CI. The desktop app serves the same API.
//
//   mainspringd [PROJECT or SCENE, default tests/scenes/api-demo.json; - for a new project] [--port 7400] [--osc-port 7401] [--allow-remote]
//               [--token TOKEN] [--www DIR] [--ready-json]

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

#if MAINSPRING_WITH_FAUST
#include <sstream>
#include "mainspring/FaustModule.h"
#endif

#include "mainspring/Session.h"
#include "mainspring/api/SessionApi.h"
#include "mainspring/api/Protocol.h"
#include "mainspring/api/Server.h"

using namespace mainspring;
namespace fs = std::filesystem;

namespace {

std::atomic<bool> quit{false};
void onSignal(int) { quit = true; }

std::string loadOrCreateToken() {
    const char* home = std::getenv("HOME");
    if (!home) return api::randomToken();
    const fs::path dir = fs::path(home) / ".mainspring";
    const fs::path file = dir / "api-token";
    std::ifstream in(file);
    std::string token;
    if (in && std::getline(in, token) && token.size() >= 16) return token;
    token = api::randomToken();
    std::error_code ec;
    fs::create_directories(dir, ec);
    std::ofstream out(file);
    out << token << "\n";
    out.close();
    ::chmod(file.c_str(), 0600);
    return token;
}

}  // namespace

int main(int argc, char** argv) {
    std::string scenePath, token, www;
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
        else if (a == "--www") www = next();
        else if (a == "--ready-json") readyJson = true;
        else if (a == "--help" || a == "-h") {
            std::printf("usage: mainspringd [SCENE.json] [--port 7400] [--osc-port 7401 (-1 for none)] [--allow-remote]\n"
                        "                   [--token TOKEN] [--www DIR] [--ready-json]\n");
            return 0;
        } else if (!a.empty() && a[0] == '-') {
            std::fprintf(stderr, "unknown option %s\n", a.c_str());
            return 2;
        } else scenePath = a;
    }
    if (token.empty()) token = loadOrCreateToken();
    if (www.empty()) www = MAINSPRING_SOURCE_DIR;

    constexpr int kBlock = 256;
    constexpr double kSampleRate = 48000.0;
    Session session;
    std::vector<std::string> capabilities;
#if MAINSPRING_WITH_FAUST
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
    session.prepare(kSampleRate, kBlock, 0, 2);
    if (scenePath.empty()) scenePath = (fs::path(MAINSPRING_SOURCE_DIR) / "tests" / "scenes" / "api-demo.json").string();
    if (scenePath != "-") {
        std::string error;
        if (!session.open(scenePath, error)) {
            std::fprintf(stderr, "Cannot open %s: %s\n", scenePath.c_str(), error.c_str());
            return 1;
        }
    }

    api::Api apiTable;
    api::ServerOptions opt;
    opt.httpPort = port;
    opt.oscPort = oscPort;
    opt.allowRemote = allowRemote;
    opt.pairingToken = token;
    opt.mounts = {{"/", (fs::path(www) / "web" / "remote").string()},
                  {"/sdk/", (fs::path(www) / "sdk" / "dist").string()},
                  {"/docs/", (fs::path(www) / "docs" / "api").string()}};
    opt.log = [](const std::string& line) { std::fprintf(stderr, "%s\n", line.c_str()); };
    api::SessionApi sessionApi(apiTable, session, "0.1.0-headless", capabilities);
    api::Server server(apiTable, opt);
    if (auto missing = apiTable.unimplemented(); !missing.empty()) {
        for (auto& m : missing) std::fprintf(stderr, "No handler for %s\n", m.c_str());
        return 1;
    }
    std::string err;
    if (!server.start(&err)) {
        std::fprintf(stderr, "%s\n", err.c_str());
        return 1;
    }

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
        std::printf("{\"httpPort\":%d,\"oscPort\":%d,\"token\":\"%s\"}\n", server.httpPort(), server.oscPort(), token.c_str());
    } else {
        std::printf("Mainspring API (headless) running.\n");
        std::printf("  This computer: http://127.0.0.1:%d/\n", server.httpPort());
        if (allowRemote)
            for (const auto& ip : api::Server::lanAddresses())
                std::printf("  Phone (same Wi-Fi): http://%s:%d/?token=%s\n", ip.c_str(), server.httpPort(), token.c_str());
        else
            std::printf("  Other devices: off. Restart with --allow-remote to use your phone.\n");
        std::printf("  Docs: http://127.0.0.1:%d/docs/   OSC: UDP %d\n", server.httpPort(), server.oscPort());
        std::printf("Press Ctrl-C to quit.\n");
    }
    std::fflush(stdout);

    auto lastPublish = std::chrono::steady_clock::now();
    while (!quit) {
        server.pump();
        const auto now = std::chrono::steady_clock::now();
        if (now - lastPublish >= std::chrono::milliseconds(50)) {
            session.idle();
            sessionApi.publish(server);
            lastPublish = now;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    server.stop();
    audioRun = false;
    audio.join();
    return 0;
}
