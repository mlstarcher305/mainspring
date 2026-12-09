// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Tests for the public API server: schema validation, dispatch, the wire
// formats and the connection policy, plus a socket-level round trip.
// The per-method contract tests live in tests/contract and run against
// mainspringd from Node.

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <cstring>
#include <doctest/doctest.h>
#include <thread>

#include "mainspring/Session.h"
#include "mainspring/api/Api.h"
#include "mainspring/api/SessionApi.h"
#include "mainspring/api/Protocol.h"
#include "mainspring/api/Server.h"

using namespace mainspring;
using namespace mainspring::api;

TEST_SUITE("api") {

TEST_CASE("the embedded schema parses and every method has params, a result and an example") {
    const Schema& s = Schema::embedded();
    CHECK(s.methods().size() >= 10);
    for (const auto& m : s.document()["methods"]) {
        INFO(m["name"].get<std::string>());
        CHECK(m.contains("result"));
        CHECK(m.contains("examples"));
        CHECK(!m["examples"].empty());
    }
}

TEST_CASE("schema examples validate against their own schemas") {
    const Schema& s = Schema::embedded();
    for (const auto& m : s.document()["methods"]) {
        const auto* info = s.method(m["name"].get<std::string>());
        REQUIRE(info);
        for (const auto& ex : m["examples"]) {
            json params = json::object();
            for (const auto& p : ex["params"]) params[p["name"].get<std::string>()] = p["value"];
            INFO(info->name, " / ", ex["name"].get<std::string>());
            CHECK_FALSE(s.validate(params, info->paramsSchema).has_value());
            if (ex.contains("result")) CHECK_FALSE(s.validate(ex["result"]["value"], info->resultSchema).has_value());
        }
    }
    for (const auto& e : s.document()["x-events"]) {
        INFO(e["name"].get<std::string>());
        CHECK_FALSE(s.validate(e["example"], e["schema"]).has_value());
    }
}

TEST_CASE("the validator reports the offending path") {
    const Schema& s = Schema::embedded();
    const auto* m = s.method("clocks.setMeter");
    REQUIRE(m);
    auto e = s.validate(json{{"clock", "a"}, {"numerator", 7}, {"denominator", 7}}, m->paramsSchema);
    REQUIRE(e);
    CHECK(e->path == "/denominator");
    e = s.validate(json{{"clock", "a"}, {"numerator", 7}}, m->paramsSchema);
    REQUIRE(e);
    CHECK(e->path == "/denominator");
    e = s.validate(json{{"clock", "a"}, {"numerator", 7}, {"denominator", 8}, {"extra", 1}}, m->paramsSchema);
    REQUIRE(e);
    CHECK(e->path == "/extra");
    CHECK_FALSE(s.validate(json{{"clock", "a"}, {"numerator", 7.0}, {"denominator", 8}}, m->paramsSchema));
    CHECK(s.validate(json{{"clock", "a"}, {"numerator", 7.5}, {"denominator", 8}}, m->paramsSchema));
}

TEST_CASE("JSON-RPC dispatch: positional params, notifications, batches and errors") {
    Api api;
    api.on("clocks.get", [](const json& p, CallContext&) {
        if (p["clock"] != "a") throw ApiError(errc::NotFound, "no such clock");
        return json{{"id", "a"}, {"bpm", 120}, {"meter", {{"numerator", 4}, {"denominator", 4}}}, {"link", nullptr},
                    {"quarter", 0}, {"bar", 1}, {"beat", 1}};
    });
    CallContext ctx;
    auto r = api.handleMessage(json::parse(R"({"jsonrpc":"2.0","id":7,"method":"clocks.get","params":["a"]})"), ctx);
    CHECK(r["id"] == 7);
    CHECK(r["result"]["id"] == "a");

    r = api.handleMessage(json::parse(R"({"jsonrpc":"2.0","id":8,"method":"clocks.get","params":{"clock":"x"}})"), ctx);
    CHECK(r["error"]["code"] == errc::NotFound);

    r = api.handleMessage(json::parse(R"({"jsonrpc":"2.0","method":"clocks.get","params":{"clock":"a"}})"), ctx);
    CHECK(r.is_null());  // notification

    r = api.handleMessage(json::parse(R"({"id":1,"method":"clocks.get"})"), ctx);
    CHECK(r["error"]["code"] == errc::InvalidRequest);

    r = api.handleMessage(json::parse(R"({"jsonrpc":"2.0","id":1,"method":"transport.play"})"), ctx);
    CHECK(r["error"]["code"] == errc::Unavailable);  // in the schema, no handler here

    r = api.handleMessage(json::parse(R"([{"jsonrpc":"2.0","id":1,"method":"nope"},{"jsonrpc":"2.0","id":2,"method":"clocks.get","params":{"clock":"a"}}])"), ctx);
    REQUIRE(r.is_array());
    CHECK(r.size() == 2);
    CHECK(r[0]["error"]["code"] == errc::MethodNotFound);
    CHECK(r[1]["result"]["bpm"] == 120);

    CHECK_THROWS(api.on("not.in.schema", [](const json&, CallContext&) { return json(); }));
}

TEST_CASE("a handler whose result drifts from the schema is caught") {
    Api api;
    api.on("transport.get", [](const json&, CallContext&) { return json{{"playing", "yes"}}; });
    CallContext ctx;
    auto r = api.handleMessage(json::parse(R"({"jsonrpc":"2.0","id":1,"method":"transport.get"})"), ctx);
    CHECK(r["error"]["code"] == errc::Internal);
}

TEST_CASE("WebSocket handshake key and frames") {
    // The example from RFC 6455 section 1.3.
    CHECK(webSocketAccept("dGhlIHNhbXBsZSBub25jZQ==") == "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=");
    CHECK(base64Encode("f") == "Zg==");
    CHECK(base64Encode("fo") == "Zm8=");
    CHECK(base64Encode("foo") == "Zm9v");

    // A masked client frame, as a browser would send it.
    auto clientFrame = [](const std::string& payload, uint8_t op = 1) {
        std::string f;
        f += static_cast<char>(0x80 | op);
        const uint8_t mask[4] = {0x12, 0x34, 0x56, 0x78};
        if (payload.size() < 126) {
            f += static_cast<char>(0x80 | payload.size());
        } else {
            f += static_cast<char>(0x80 | 126);
            f += static_cast<char>(payload.size() >> 8);
            f += static_cast<char>(payload.size() & 0xFF);
        }
        f.append(reinterpret_cast<const char*>(mask), 4);
        for (size_t i = 0; i < payload.size(); ++i) f += static_cast<char>(payload[i] ^ mask[i % 4]);
        return f;
    };
    std::string buf = clientFrame("hello") + clientFrame(std::string(300, 'x'));
    WsFrame f;
    REQUIRE(decodeWsFrame(buf, f, 1024) == WsDecode::Frame);
    CHECK(f.payload == "hello");
    REQUIRE(decodeWsFrame(buf, f, 1024) == WsDecode::Frame);
    CHECK(f.payload.size() == 300);
    CHECK(buf.empty());
    CHECK(decodeWsFrame(buf, f, 1024) == WsDecode::NeedMore);

    std::string partial = clientFrame("hello").substr(0, 4);
    CHECK(decodeWsFrame(partial, f, 1024) == WsDecode::NeedMore);

    std::string big = clientFrame(std::string(2000, 'x'));
    CHECK(decodeWsFrame(big, f, 1024) == WsDecode::Error);

    std::string unmasked = encodeWsFrame(WsOpcode::Text, "hi");
    CHECK(decodeWsFrame(unmasked, f, 1024) == WsDecode::Error);

    const std::string out = encodeWsFrame(WsOpcode::Text, std::string(70000, 'y'));
    CHECK(static_cast<uint8_t>(out[1]) == 127);
    CHECK(out.size() == 70000 + 10);
}

TEST_CASE("HTTP request heads") {
    auto r = parseHttpRequest("GET /api?token=ab%20c&x HTTP/1.1\r\nHost: 127.0.0.1:7400\r\nUpgrade:  websocket \r\n\r\n");
    REQUIRE(r);
    CHECK(r->path == "/api");
    CHECK(r->query.at("token") == "ab c");
    CHECK(r->query.count("x"));
    CHECK(r->header("host") == "127.0.0.1:7400");
    CHECK(r->header("upgrade") == "websocket");
    CHECK_FALSE(parseHttpRequest("nonsense\r\n\r\n"));
    CHECK_FALSE(parseHttpRequest("GET nopath HTTP/1.1\r\n\r\n"));
}

TEST_CASE("OSC messages and bundles") {
    OscMessage m{"/mainspring/clocks/setTempo", {std::string("a"), 140.5f, int32_t(3), true}};
    const std::string bytes = encodeOscMessage(m);
    CHECK(bytes.size() % 4 == 0);
    std::vector<OscMessage> out;
    REQUIRE(parseOscPacket(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), out));
    REQUIRE(out.size() == 1);
    CHECK(out[0].address == m.address);
    CHECK(std::get<std::string>(out[0].args[0]) == "a");
    CHECK(std::get<float>(out[0].args[1]) == doctest::Approx(140.5));
    CHECK(std::get<int32_t>(out[0].args[2]) == 3);
    CHECK(std::get<bool>(out[0].args[3]));

    std::string bundle("#bundle\0", 8);
    bundle += std::string(8, '\0');
    for (int i = 0; i < 2; ++i) {
        const uint32_t n = static_cast<uint32_t>(bytes.size());
        bundle += static_cast<char>(n >> 24); bundle += static_cast<char>(n >> 16);
        bundle += static_cast<char>(n >> 8); bundle += static_cast<char>(n);
        bundle += bytes;
    }
    out.clear();
    REQUIRE(parseOscPacket(reinterpret_cast<const uint8_t*>(bundle.data()), bundle.size(), out));
    CHECK(out.size() == 2);

    // Truncated and garbage packets are refused, never read past the end.
    for (size_t cut = 0; cut < bytes.size(); cut += 4) {
        out.clear();
        if (cut == 0) continue;
        parseOscPacket(reinterpret_cast<const uint8_t*>(bytes.data()), cut, out);  // must not crash
    }
    const uint8_t junk[8] = {'/', 'a', 0, 0, ',', 'x', 0, 0};
    out.clear();
    CHECK_FALSE(parseOscPacket(junk, 8, out));
}

TEST_CASE("connection policy") {
    const std::string tok = "0123456789abcdef";
    // Programs on this computer need nothing.
    CHECK(admitApiConnection({true, "127.0.0.1:7400", "", ""}, tok) == Admission::Allowed);
    CHECK(admitApiConnection({true, "localhost:7400", "", ""}, tok) == Admission::Allowed);
    // Mainspring's own page, opened on this computer.
    CHECK(admitApiConnection({true, "127.0.0.1:7400", "http://127.0.0.1:7400", ""}, tok) == Admission::Allowed);
    // Some other web page in the user's browser must not drive the app...
    CHECK(admitApiConnection({true, "127.0.0.1:7400", "https://evil.example", ""}, tok) == Admission::BadOrigin);
    // ...unless the user gave it the token.
    CHECK(admitApiConnection({true, "127.0.0.1:7400", "https://my-tool.example", tok}, tok) == Admission::Allowed);
    // DNS rebinding: a hostile name that resolves to 127.0.0.1.
    CHECK(admitApiConnection({true, "evil.example:7400", "http://evil.example:7400", ""}, tok) == Admission::BadHost);
    // Another device needs the token, even on Mainspring's own page.
    CHECK(admitApiConnection({false, "192.168.1.5:7400", "http://192.168.1.5:7400", ""}, tok) == Admission::NeedsToken);
    CHECK(admitApiConnection({false, "192.168.1.5:7400", "http://192.168.1.5:7400", tok}, tok) == Admission::Allowed);
    CHECK(admitApiConnection({false, "192.168.1.5:7400", "", "wrong-token-xxxxx"}, tok) == Admission::NeedsToken);
    CHECK(admitApiConnection({false, "matthews-mac.local:7400", "", tok}, tok) == Admission::Allowed);

    CHECK(isAcceptableHost("[::1]:7400"));
    CHECK(isAcceptableHost("10.0.0.2"));
    CHECK_FALSE(isAcceptableHost("10.0.0.256"));
    CHECK_FALSE(isAcceptableHost("1.2.3"));
    CHECK_FALSE(isAcceptableHost("example.com"));
    CHECK_FALSE(isAcceptableHost(""));
    CHECK(constantTimeEquals("abc", "abc"));
    CHECK_FALSE(constantTimeEquals("abc", "abd"));
    CHECK_FALSE(constantTimeEquals("", ""));
    CHECK(randomToken().size() == 32);
}

TEST_CASE("bar and beat") {
    CHECK(SessionApi::barAndBeat(0.0, 4, 4) == std::pair{1, 1});
    CHECK(SessionApi::barAndBeat(3.999, 4, 4) == std::pair{1, 4});
    CHECK(SessionApi::barAndBeat(4.0, 4, 4) == std::pair{2, 1});
    CHECK(SessionApi::barAndBeat(3.5, 7, 8) == std::pair{2, 1});
    CHECK(SessionApi::barAndBeat(3.0, 7, 8) == std::pair{1, 7});
}

TEST_CASE("file methods refuse callers on other devices") {
    Session session;
    Api api;
    SessionApi sessionApi(api, session, "test");
    CallContext remote{1, false, false, "192.168.1.9"};
    for (const auto& [method, params] : std::vector<std::pair<std::string, json>>{
             {"project.save", {{"folder", "/tmp/x"}}},
             {"project.open", {{"path", "/tmp/x"}}},
             {"clips.addAudio", {{"track", "t1"}, {"file", "/tmp/x.wav"}, {"start", 0}}}}) {
        INFO(method);
        try {
            api.call(method, params, remote);
            FAIL("should have been refused");
        } catch (const ApiError& e) {
            CHECK(e.code == errc::LocalOnly);
        }
    }
    CallContext local{1, false, true, "127.0.0.1"};
    CHECK(api.call("session.hello", json::object(), local)["local"] == true);
    CHECK(api.call("session.hello", json::object(), remote)["local"] == false);
}

// ------------------------------------------------------------------ socket round trip

namespace {

int connectTo(int port) {
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(static_cast<uint16_t>(port));
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    REQUIRE(::connect(fd, reinterpret_cast<sockaddr*>(&a), sizeof a) == 0);
    timeval tv{5, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    return fd;
}

std::string readUntil(int fd, const std::string& marker, Server& server) {
    std::string got;
    char buf[4096];
    for (int i = 0; i < 200 && got.find(marker) == std::string::npos; ++i) {
        server.pump();
        timeval tv{0, 20000};
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
        const ssize_t n = ::recv(fd, buf, sizeof buf, 0);
        if (n > 0) got.append(buf, static_cast<size_t>(n));
        if (n == 0) break;
    }
    return got;
}

std::string masked(const std::string& payload) {
    std::string f;
    f += static_cast<char>(0x81);
    f += static_cast<char>(0x80 | payload.size());
    f += std::string("\0\0\0\0", 4);  // a zero mask is still a mask
    f += payload;
    return f;
}

}  // namespace

TEST_CASE("a WebSocket client can call the engine through a real socket") {
    Session session;
    session.prepare(48000.0, 256, 0, 2);
    std::string error;
    REQUIRE_MESSAGE(session.open(std::string(MAINSPRING_EXAMPLES_DIR) + "/api-demo.json", error), error);
    Api api;
    SessionApi sessionApi(api, session, "test");
    ServerOptions opt;
    opt.httpPort = 0;
    opt.oscPort = -1;
    opt.pairingToken = "0123456789abcdef0123";
    Server server(api, opt);
    REQUIRE(api.unimplemented().empty());
    std::string err;
    REQUIRE_MESSAGE(server.start(&err), err);

    const int fd = connectTo(server.httpPort());
    const std::string req = "GET /api HTTP/1.1\r\nHost: 127.0.0.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                            "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n";
    ::send(fd, req.data(), req.size(), 0);
    const std::string hs = readUntil(fd, "\r\n\r\n", server);
    CHECK(hs.find("101 Switching Protocols") != std::string::npos);
    CHECK(hs.find("s3pPLMBiTxaQ9kYGzzhZRbK+xOo=") != std::string::npos);

    const std::string call = masked(R"({"jsonrpc":"2.0","id":1,"method":"clocks.list"})");
    ::send(fd, call.data(), call.size(), 0);
    const std::string reply = readUntil(fd, "\"bells\"", server) + readUntil(fd, "}]}", server);
    // The reply frame is unmasked text; find the JSON inside it.
    const size_t start = reply.find('{');
    REQUIRE(start != std::string::npos);
    const json r = json::parse(reply.substr(start), nullptr, false);
    REQUIRE_FALSE(r.is_discarded());
    CHECK(r["result"]["clocks"].size() == 2);
    CHECK(r["result"]["clocks"][1]["meter"]["numerator"] == 7);
    ::close(fd);

    // A plain HTTP client from a foreign Host name is refused.
    const int fd2 = connectTo(server.httpPort());
    const std::string bad = "GET /api/schema HTTP/1.1\r\nHost: evil.example\r\n\r\n";
    ::send(fd2, bad.data(), bad.size(), 0);
    CHECK(readUntil(fd2, "\r\n", server).find("421") != std::string::npos);
    ::close(fd2);
    server.stop();
}

}  // TEST_SUITE
