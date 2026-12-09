// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

// The wire formats the server speaks, as pure functions so they can be tested
// without sockets: HTTP request heads, the WebSocket handshake and frames
// (RFC 6455), OSC 1.0 messages and bundles, and the connection policy.

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace mainspring::api {

// ------------------------------------------------------------------ HTTP

struct HttpRequest {
    std::string method;
    std::string target;                          // as sent, e.g. /api?token=abc
    std::string path;                            // target without the query, percent-decoded
    std::map<std::string, std::string> query;    // decoded
    std::map<std::string, std::string> headers;  // names lower-cased
    std::string header(const std::string& lowerName) const {
        auto it = headers.find(lowerName);
        return it == headers.end() ? std::string() : it->second;
    }
};

// Parses a request head (everything up to and including the blank line).
// Returns nullopt if it is malformed.
std::optional<HttpRequest> parseHttpRequest(const std::string& head);

std::string percentDecode(const std::string& s);

// ------------------------------------------------------------------ WebSocket

std::string sha1(const std::string& data);    // 20 raw bytes
std::string sha256Hex(const std::string& data);  // 64 lowercase hex digits
std::string base64Encode(const std::string& data);
std::string webSocketAccept(const std::string& clientKey);

enum class WsOpcode : uint8_t { Continuation = 0, Text = 1, Binary = 2, Close = 8, Ping = 9, Pong = 10 };

struct WsFrame {
    bool fin = true;
    WsOpcode opcode = WsOpcode::Text;
    std::string payload;
};

// Builds an unmasked server-to-client frame.
std::string encodeWsFrame(WsOpcode opcode, const std::string& payload, bool fin = true);

enum class WsDecode { Frame, NeedMore, Error };

// Takes one client frame off the front of `buffer`. Client frames must be
// masked. `maxPayload` bounds memory use.
WsDecode decodeWsFrame(std::string& buffer, WsFrame& out, size_t maxPayload, std::string* error = nullptr);

// ------------------------------------------------------------------ OSC

using OscArg = std::variant<int32_t, float, std::string, bool, std::monostate>;

struct OscMessage {
    std::string address;
    std::vector<OscArg> args;
};

// Parses a packet (a message or a bundle, bundles flattened in order).
// Returns false if it is malformed. Unsupported argument types (blobs,
// 64-bit values) are read as numbers or skipped where possible.
bool parseOscPacket(const uint8_t* data, size_t size, std::vector<OscMessage>& out, int depth = 0);

std::string encodeOscMessage(const OscMessage& m);

// ------------------------------------------------------------------ policy

// The rules that decide who may use the API. See the "Connecting and pairing"
// section of the schema.
struct ConnectionInfo {
    bool peerIsLoopback = false;
    std::string host;    // Host header
    std::string origin;  // Origin header, empty for non-browser clients
    std::string token;   // ?token= query value
};

enum class Admission { Allowed, NeedsToken, BadHost, BadOrigin };

Admission admitApiConnection(const ConnectionInfo& c, const std::string& pairingToken);

// Host header values Mainspring answers to: IP literals, localhost and
// *.local names. Anything else could be a DNS-rebinding attack from a web page.
bool isAcceptableHost(const std::string& hostHeader);

bool constantTimeEquals(const std::string& a, const std::string& b);

std::string randomToken(size_t bytes = 16);  // hex

}  // namespace mainspring::api
