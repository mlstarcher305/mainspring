// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "mainspring/api/ApiHost.h"

#include <sys/stat.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>

#include "mainspring/api/Protocol.h"

namespace mainspring::api {

namespace fs = std::filesystem;

namespace {
int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

std::string defaultTokenFile() {
    const char* home = std::getenv("HOME");
    return home ? (fs::path(home) / ".mainspring" / "api-token").string() : std::string();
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

ApiHost::ApiHost(Session& session, Options options) : session_(session), options_(std::move(options)) {
    if (options_.tokenFile.empty()) options_.tokenFile = defaultTokenFile();
    if (options_.token.empty()) options_.token = loadOrCreateToken(options_.tokenFile);
}

ApiHost::~ApiHost() { stop(); }

bool ApiHost::start(std::string* error) {
    stop();
    api_ = std::make_unique<Api>();
    sessionApi_ = std::make_unique<SessionApi>(*api_, session_, options_.appVersion, options_.capabilities);
    ServerOptions so;
    so.httpPort = options_.httpPort;
    so.oscPort = options_.oscPort;
    so.allowRemote = options_.allowRemote;
    so.pairingToken = options_.token;
    so.mounts = options_.mounts;
    so.log = options_.log;
    server_ = std::make_unique<Server>(*api_, so);
    if (auto missing = api_->unimplemented(); !missing.empty()) {
        if (error) *error = "the API has methods without handlers, starting with " + missing.front();
        return false;
    }
    return server_->start(error);
}

void ApiHost::stop() {
    if (server_) server_->stop();
    server_.reset();
    sessionApi_.reset();
    api_.reset();
}

void ApiHost::tick() {
    if (!server_) return;
    server_->pump();
    const int64_t now = nowMs();
    if (now - lastPublishMs_ >= 45) {
        lastPublishMs_ = now;
        sessionApi_->publish(*server_);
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

std::string ApiHost::localLink() const { return "http://127.0.0.1:" + std::to_string(httpPort()) + "/"; }

}  // namespace mainspring::api
