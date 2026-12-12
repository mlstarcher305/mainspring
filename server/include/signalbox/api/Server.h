// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

struct sockaddr_storage;

#include "signalbox/api/Api.h"

namespace signalbox::api {

struct ServerOptions {
    int httpPort = 7400;  // HTTP pages and the WebSocket at /api; 0 picks a free port
    int oscPort = 7401;   // OSC over UDP; 0 picks a free port, -1 turns OSC off
    // false: listen on 127.0.0.1 only. true: listen on every network
    // interface; other devices need the pairing token.
    bool allowRemote = false;
    std::string pairingToken;  // required; see randomToken()
    // Static files: URL prefix -> directory, e.g. {"/", "web/remote"}, {"/sdk/", "sdk/dist"}.
    std::vector<std::pair<std::string, std::string>> mounts;
    std::function<void(const std::string&)> log;
    // Where the reply ports OSC controllers gave with /signalbox/reply are kept between runs (JSON).
    // Empty: they last until the server stops.
    std::string oscStateFile;
    size_t maxMessageBytes = 1 << 20;
    int maxConnections = 64;
};

// The network side of the API: an HTTP server for static pages, a WebSocket
// endpoint for JSON-RPC, and an OSC endpoint.
//
// Sockets live on the server's own thread. Calls are never run there: they
// queue up until the owner calls pump(), so every handler runs on the
// owner's thread (the app's message thread), the only thread allowed to
// command the engine.
// What an extension's own token lets it do. Extensions get a token each
// from the extension host; a connection made with one is limited to the
// permissions the extension's manifest asked for.
struct TokenScope {
    std::string extension;
    std::set<std::string> permissions;
};

class Server {
public:
    Server(Api& api, ServerOptions options);
    ~Server();
    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;

    // Binds the sockets and starts the network thread.
    bool start(std::string* error = nullptr);
    void stop();
    bool running() const { return running_.load(); }

    // Owner thread: runs queued calls and sends their replies. Returns the
    // number of calls run.
    int pump();

    // Owner thread: sends an event to every connection subscribed to it.
    // Returns how many connections it went to.
    int publish(const std::string& event, const json& data);
    // Owner thread: sends an event to one connection, subscribed or not.
    void sendEvent(uint64_t connection, const std::string& event, const json& data);
    // Owner thread: called from pump() when a connection has closed.
    void setOnClosed(std::function<void(uint64_t)> f) { onClosed_ = std::move(f); }
    bool hasSubscribers(const std::string& event) const;
    // Any thread: sends one OSC message with a float to every controller that has sent a fader or button of
    // its own (an address outside /signalbox/) since the server started. Returns how many it went to.
    int sendOscToControllers(const std::string& address, float value);

    int httpPort() const { return boundHttpPort_; }
    int oscPort() const { return boundOscPort_; }
    const ServerOptions& options() const { return options_; }
    int connectionCount() const { return connectionCount_.load(); }

    // Any thread: tokens for extensions. Only accepted from this computer.
    void addScopedToken(const std::string& token, TokenScope scope);
    void removeScopedToken(const std::string& token);
    // Any thread: more static mounts on top of the options' (extension panels).
    void setExtraMounts(std::vector<std::pair<std::string, std::string>> mounts);
    // Owner thread: closes every connection made with this extension's tokens.
    void disconnectExtension(const std::string& extension);
    // Owner thread: the extension a connection belongs to, or "" for other
    // clients (and for connections that have not called anything yet).
    std::string extensionOf(uint64_t connection) const {
        auto it = connectionExtension_.find(connection);
        return it == connectionExtension_.end() ? std::string() : it->second;
    }

    // Addresses other devices can reach this computer at (IPv4, no loopback).
    static std::vector<std::string> lanAddresses();

private:
    struct Connection;
    struct Inbound {
        enum Kind { Message, Osc, Closed } kind = Message;
        uint64_t connection = 0;
        bool local = false;
        std::string text;
        std::string peer;
        json oscParams;
        std::string oscMethod;
        std::shared_ptr<const TokenScope> scope;
    };

    void run();
    void acceptClients();
    void readClient(Connection& c);
    void handleHttp(Connection& c);
    void handleWsFrames(Connection& c);
    void serveFile(Connection& c, const std::string& path, bool headOnly);
    void respond(Connection& c, int status, const std::string& reason, const std::string& type,
                 const std::string& body, bool headOnly = false);
    void readOsc();
    void loadOscState();
    void saveOscState() const;
    void rememberOscController(::sockaddr_storage addr, unsigned len, const std::string& peer);
    void flushOutgoing();
    void closeConnection(Connection& c);
    void sendText(uint64_t connection, const std::string& text);
    void wake();
    void log(const std::string& line) const;

    Api& api_;
    ServerOptions options_;
    std::atomic<bool> running_{false};
    std::thread thread_;
    int listenFd_ = -1;
    int oscFd_ = -1;
    int wakeRead_ = -1, wakeWrite_ = -1;
    int boundHttpPort_ = 0, boundOscPort_ = 0;

    // Network thread only.
    std::map<uint64_t, std::unique_ptr<Connection>> connections_;
    uint64_t nextId_ = 1;
    std::set<std::string> pairedOscPeers_;
    std::map<std::string, int> oscReplyPorts_;  // by address: the port a controller listens on (/signalbox/reply)

    // Shared, guarded by mutex_.
    mutable std::mutex mutex_;
    std::vector<Inbound> inbound_;
    std::map<uint64_t, std::string> outbound_;  // connection -> text frames to send, already encoded
    std::set<uint64_t> toClose_;
    std::map<std::string, std::shared_ptr<const TokenScope>> scopedTokens_;
    std::vector<std::pair<std::string, std::string>> extraMounts_;
    struct OscController {
        std::string peer;
        std::vector<uint8_t> addr;  // the sockaddr it sent from
    };
    std::vector<OscController> oscControllers_;  // the latest 8

    // Owner thread only.
    std::map<uint64_t, std::set<std::string>> subscriptions_;
    std::map<uint64_t, std::string> connectionExtension_;
    std::function<void(uint64_t)> onClosed_;

    std::atomic<int> connectionCount_{0};
};

}  // namespace signalbox::api
