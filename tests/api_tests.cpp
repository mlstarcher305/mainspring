// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Tests for the public API server: schema validation, dispatch, the wire
// formats and the connection policy, plus a socket-level round trip.
// The per-method contract tests live in tests/contract and run against
// signalboxd from Node.

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <signal.h>

#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <doctest/doctest.h>
#include <thread>

#include "signalbox/Session.h"
#include <nlohmann/json.hpp>

#include "signalbox/api/Api.h"
#include "signalbox/api/ApiHost.h"
#include "signalbox/api/ExtensionHost.h"
#include "signalbox/api/Themes.h"
#include "signalbox/api/Layouts.h"
#include "signalbox/api/SessionApi.h"
#include "signalbox/api/Protocol.h"
#include "signalbox/api/Server.h"

using namespace signalbox;
using namespace signalbox::api;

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
    OscMessage m{"/signalbox/clocks/setTempo", {std::string("a"), 140.5f, int32_t(3), true}};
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
    // Signalbox's own page, opened on this computer.
    CHECK(admitApiConnection({true, "127.0.0.1:7400", "http://127.0.0.1:7400", ""}, tok) == Admission::Allowed);
    // Some other web page in the user's browser must not drive the app...
    CHECK(admitApiConnection({true, "127.0.0.1:7400", "https://evil.example", ""}, tok) == Admission::BadOrigin);
    // ...unless the user gave it the token.
    CHECK(admitApiConnection({true, "127.0.0.1:7400", "https://my-tool.example", tok}, tok) == Admission::Allowed);
    // DNS rebinding: a hostile name that resolves to 127.0.0.1.
    CHECK(admitApiConnection({true, "evil.example:7400", "http://evil.example:7400", ""}, tok) == Admission::BadHost);
    // Another device needs the token, even on Signalbox's own page.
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
    REQUIRE_MESSAGE(session.open(std::string(SIGNALBOX_EXAMPLES_DIR) + "/api-demo.json", error), error);
    Api api;
    SessionApi sessionApi(api, session, "test");
    ExtensionHost extensions({"-", "", "", nullptr});
    extensions.bind(api);
    ThemeStore themes({"-"});
    themes.bind(api);
    LayoutStore layouts({"-"});
    layouts.bind(api);
    // library.*, midifx.catalog, the module presets, tracks.instrumentsByName, tracks.effectsByName and samples.* belong to ApiHost, which this test does without.
    for (const char* m : {"library.list", "library.setEnabled", "library.reload", "library.remove", "midifx.catalog",
                          "mixer.presets", "mixer.applyPreset", "mixer.stepPreset", "mixer.savePreset", "mixer.removePreset",
                          "midifx.presets", "midifx.applyPreset", "midifx.savePreset", "midifx.removePreset", "tracks.instrumentsByName", "tracks.effectsByName"})
        api.on(m, [](const json&, CallContext&) -> json { return json::object(); });
    for (const auto& m : api.unimplemented())
        if (m.rfind("samples.", 0) == 0) api.on(m, [](const json&, CallContext&) -> json { return json::object(); });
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

// ------------------------------------------------------------------ extensions

TEST_CASE("SHA-256 test vectors") {
    CHECK(sha256Hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(sha256Hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(sha256Hex(std::string(1000, 'a')) == "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3");
}

TEST_CASE("API version ranges in extension manifests") {
    CHECK(apiVersionMatches("^0.1", "0.1.0"));
    CHECK(apiVersionMatches("^0.1.0", "0.1.7"));
    CHECK_FALSE(apiVersionMatches("^0.1", "0.2.0"));
    CHECK_FALSE(apiVersionMatches("^0.2", "0.1.0"));
    CHECK(apiVersionMatches("^1.2", "1.9.0"));
    CHECK_FALSE(apiVersionMatches("^1.2", "2.0.0"));
    CHECK(apiVersionMatches(">=0.1", "3.0.0"));
    CHECK(apiVersionMatches("*", "0.1.0"));
    CHECK_FALSE(apiVersionMatches("banana", "0.1.0"));
}

namespace {
namespace fs = std::filesystem;

fs::path makeExtension(const std::string& name, const json& manifest, const std::string& mainJs) {
    const fs::path dir = fs::temp_directory_path() / ("signalbox-ext-test-" + name + "-" + std::to_string(::getpid()));
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::ofstream(dir / "signalbox-extension.json") << manifest.dump(2);
    std::ofstream(dir / "main.js") << mainJs;
    return dir;
}

json manifestFor(const std::string& id) {
    return {{"id", id}, {"name", "Test"}, {"version", "1.0.0"}, {"licence", "MIT"}, {"api", "^0.1"},
            {"entry", "main.js"}, {"permissions", {"clocks"}}};
}

int invalidCode(const fs::path& dir) {
    try {
        ExtensionManifest::load(dir, "0.1.0");
    } catch (const ApiError& e) {
        return e.code;
    }
    return 0;
}
}  // namespace

TEST_CASE("extension manifests are checked") {
    const fs::path dir = makeExtension("manifest", manifestFor("org.example.test"), "console.log('hi')\n");
    const auto m = ExtensionManifest::load(dir, "0.1.0");
    CHECK(m.id == "org.example.test");
    CHECK(m.permissions == std::vector<std::string>{"clocks"});

    auto write = [&](json j) { std::ofstream(dir / "signalbox-extension.json", std::ios::trunc) << j.dump(); };
    json bad = manifestFor("Not An Id");
    write(bad);
    CHECK(invalidCode(dir) == errc::InvalidExtension);
    bad = manifestFor("org.example.test");
    bad["permissions"] = {"root"};
    write(bad);
    CHECK(invalidCode(dir) == errc::InvalidExtension);
    bad = manifestFor("org.example.test");
    bad["entry"] = "../escape.js";
    write(bad);
    CHECK(invalidCode(dir) == errc::InvalidExtension);
    bad = manifestFor("org.example.test");
    bad["api"] = "^9.0";
    write(bad);
    CHECK(invalidCode(dir) == errc::InvalidExtension);
    bad = manifestFor("org.example.test");
    bad["hashes"] = {{"main.js", "sha256-" + std::string(64, '0')}};
    write(bad);
    CHECK(invalidCode(dir) == errc::InvalidExtension);
    json good = manifestFor("org.example.test");
    good["hashes"] = {{"main.js", "sha256-" + sha256Hex("console.log('hi')\n")}};
    write(good);
    CHECK(invalidCode(dir) == 0);

    // Views: pages of the panel shown inside the app's regions.
    fs::create_directories(dir / "panel");
    std::ofstream(dir / "panel" / "index.html") << "<p>hi</p>";
    std::ofstream(dir / "panel" / "side.html") << "<p>side</p>";
    json views = manifestFor("org.example.test");
    views["views"] = {{{"id", "side"}, {"title", "Side"}, {"page", "side.html"}}};
    write(views);
    CHECK(invalidCode(dir) == errc::InvalidExtension);  // views need a panel
    views["panel"] = "panel";
    write(views);
    REQUIRE(invalidCode(dir) == 0);
    {
        const auto vm = ExtensionManifest::load(dir, "0.1.0");
        REQUIRE(vm.views.size() == 1);
        CHECK(vm.views[0].region == "right");  // the default
        CHECK(vm.views[0].page == "side.html");
    }
    views["views"] = {{{"id", "main"}, {"title", "Main"}, {"region", "bottom"}}};
    write(views);
    CHECK(invalidCode(dir) == 0);
    CHECK(ExtensionManifest::load(dir, "0.1.0").views[0].page == "index.html");
    for (const json& badView : {json{{"id", "Side"}, {"title", "x"}}, json{{"id", "a"}},
                                json{{"id", "a"}, {"title", "x"}, {"region", "top"}},
                                json{{"id", "a"}, {"title", "x"}, {"page", "missing.html"}},
                                json{{"id", "a"}, {"title", "x"}, {"page", "../signalbox-extension.json"}}}) {
        views["views"] = json::array({badView});
        write(views);
        CHECK_MESSAGE(invalidCode(dir) == errc::InvalidExtension, badView.dump());
    }
    views["views"] = {{{"id", "a"}, {"title", "x"}}, {{"id", "a"}, {"title", "y"}}};
    write(views);
    CHECK(invalidCode(dir) == errc::InvalidExtension);  // two views with one id

    fs::remove(dir / "signalbox-extension.json");
    CHECK(invalidCode(dir) == errc::InvalidExtension);
    fs::remove_all(dir);
}

TEST_CASE("an extension's token only allows the permissions its manifest asks for") {
    Session session;
    session.prepare(48000.0, 256, 0, 2);
    Api api;
    SessionApi sessionApi(api, session, "test");
    CallContext ext;
    ext.extension = "org.example.test";
    ext.permissions = std::set<std::string>{"clocks"};
    CHECK_NOTHROW(api.call("clocks.list", json::object(), ext));
    const json hello = api.call("session.hello", json::object(), ext);
    CHECK(hello["extension"] == "org.example.test");
    CHECK(hello["permissions"] == json{"clocks"});
    try {
        api.call("transport.play", json::object(), ext);
        FAIL("transport.play should be refused");
    } catch (const ApiError& e) {
        CHECK(e.code == errc::Forbidden);
    }
    CallContext full;
    CHECK(api.call("session.hello", json::object(), full)["permissions"].is_null());
}

TEST_CASE("an extension token works over a socket from this computer") {
    Session session;
    session.prepare(48000.0, 256, 0, 2);
    Api api;
    SessionApi sessionApi(api, session, "test");
    ServerOptions opt;
    opt.httpPort = 0;
    opt.oscPort = -1;
    opt.pairingToken = "0123456789abcdef0123";
    Server server(api, opt);
    std::string err;
    REQUIRE_MESSAGE(server.start(&err), err);
    server.addScopedToken("ext-token-0123456789", {"org.example.test", {"clocks"}});
    const int fd = connectTo(server.httpPort());
    // A foreign Origin would be refused without a token; the extension token admits it.
    const std::string req = "GET /api?token=ext-token-0123456789 HTTP/1.1\r\nHost: 127.0.0.1\r\nOrigin: http://evil.example\r\n"
                            "Upgrade: websocket\r\nConnection: Upgrade\r\n"
                            "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n";
    ::send(fd, req.data(), req.size(), 0);
    CHECK(readUntil(fd, "\r\n\r\n", server).find("101 Switching Protocols") != std::string::npos);
    const std::string call = masked(R"({"jsonrpc":"2.0","id":1,"method":"transport.play"})");
    ::send(fd, call.data(), call.size(), 0);
    CHECK(readUntil(fd, "}}", server).find("1009") != std::string::npos);
    ::close(fd);
    server.stop();
}

TEST_CASE("the extension host restarts a crashed extension and reloads changed files") {
    ExtensionHost probe({"-", "", "", nullptr});
    if (probe.findNode().empty()) {
        MESSAGE("Node.js not found; skipping");
        return;
    }
    Session session;
    session.prepare(48000.0, 256, 0, 2);
    Api api;
    SessionApi sessionApi(api, session, "test");
    std::vector<std::string> lines;
    ExtensionHost host({"-", "", "", [&](const std::string& l) { lines.push_back(l); }});
    host.bind(api);
    ServerOptions opt;
    opt.httpPort = 0;
    opt.oscPort = -1;
    opt.pairingToken = "0123456789abcdef0123";
    Server server(api, opt);
    std::string err;
    REQUIRE_MESSAGE(server.start(&err), err);
    host.attach(&server);
    host.startAll();

    const fs::path dir = makeExtension("life", manifestFor("org.example.life"),
                                       "console.log('alive ' + process.env.SIGNALBOX_EXTENSION_ID);\n"
                                       "setInterval(() => {}, 1000);\n");
    CallContext ctx;
    json e = api.call("extensions.install", json{{"path", dir.string()}}, ctx);
    CHECK(e["state"] == "running");
    auto waitFor = [&](auto pred, int ms) {
        for (int i = 0; i < ms / 10; ++i) {
            server.pump();
            host.poll();
            if (pred()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return false;
    };
    auto current = [&] { return host.list()[0]; };
    CHECK(waitFor([&] {
        for (const auto& l : lines)
            if (l.find("started") != std::string::npos) return true;
        return false;
    }, 3000));

    // Kill it: it is restarted after a short delay.
    session.play();
    const int pid = [&] {
        // The pid is in the "started" line: "... pid 1234)".
        for (const auto& l : lines)
            if (auto at = l.find("pid "); at != std::string::npos) return std::atoi(l.c_str() + at + 4);
        return 0;
    }();
    REQUIRE(pid > 0);
    ::kill(pid, SIGKILL);
    CHECK(waitFor([&] { return current()["state"] == "waiting"; }, 3000));
    CHECK(current()["error"].get<std::string>().find("signal 9") != std::string::npos);
    CHECK(waitFor([&] { return current()["state"] == "running" && current()["restarts"] == 1; }, 3000));

    // Change a file: it reloads.
    lines.clear();
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    std::ofstream(dir / "main.js", std::ios::app) << "// edited\n";
    CHECK(waitFor([&] {
        for (const auto& l : lines)
            if (l.find("files changed") != std::string::npos) return true;
        return false;
    }, 4000));
    CHECK(waitFor([&] { return current()["state"] == "running" && current()["restarts"] == 2; }, 4000));

    // Disable and uninstall.
    CHECK(api.call("extensions.setEnabled", json{{"extension", "org.example.life"}, {"enabled", false}}, ctx)["state"] ==
          "stopped");
    CHECK(api.call("extensions.uninstall", json{{"extension", "org.example.life"}}, ctx)["removed"] == "org.example.life");
    CHECK(host.list().empty());
    host.stopAll();
    host.attach(nullptr);
    server.stop();
    fs::remove_all(dir);
}

}  // TEST_SUITE

TEST_CASE("themes: built-ins, inheritance, live edits, extension themes") {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / ("signalbox-themes-" + std::to_string(::getpid()));
    fs::remove_all(dir);
    fs::create_directories(dir / "themes");
    ThemeStore store({(dir / "themes").string()});

    const auto list = store.list();
    REQUIRE(list.size() == 3);
    CHECK(list[0]["id"] == "dark");
    CHECK(store.activeId() == "dark");
    // Every token is filled in; colours come back as #RRGGBBAA.
    const auto dark = store.resolved("dark");
    CHECK(dark["colors"]["window"] == "#16171aff");
    CHECK(dark["colors"].size() == ThemeStore::tokens().size() - dark["fonts"].size() - dark["metrics"].size());
    const auto light = store.resolved("light");
    CHECK(light["dark"] == false);
    CHECK(light["metrics"]["radius"] == 4.0);  // from dark, the default base

    // Saving and switching tell listeners once each.
    std::vector<std::string> seen;
    store.addListener([&](const json& t) { seen.push_back(t["colors"]["accent"].get<std::string>()); });
    store.save({{"id", "ember"}, {"base", "light"}, {"colors", {{"accent", "#ff7a1a"}}}});
    CHECK(seen.empty());  // not in use yet
    store.setActive("ember");
    REQUIRE(seen.size() == 1);
    CHECK(seen[0] == "#ff7a1aff");
    CHECK(store.active()["colors"]["panel"] == light["colors"]["panel"]);  // inherited from light

    // The choice is remembered.
    CHECK(ThemeStore({(dir / "themes").string()}).activeId() == "ember");

    // Editing the file on disk redraws: poll() notices within a second.
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    {
        std::ofstream f(dir / "themes" / "ember.json", std::ios::trunc);
        f << R"({"id": "ember", "base": "light", "colors": {"accent": "#00ff00"}})";
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    store.poll();
    REQUIRE(seen.size() == 2);
    CHECK(seen[1] == "#00ff00ff");

    // A typo while editing keeps the last good version in use.
    {
        std::ofstream f(dir / "themes" / "ember.json", std::ios::trunc);
        f << R"({"id": "ember", "colors": {"accent": "#00ff0)";
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    store.poll();
    CHECK(seen.size() == 2);
    bool broken = false;
    for (const auto& t : store.list())
        if (t["id"] == "ember") broken = t.contains("error");
    CHECK(broken);

    // Checks name the problem.
    const auto problems = ThemeStore::check({{"id", "x"}, {"colors", {{"acent", "#fff"}, {"text", "red"}}}});
    REQUIRE(problems.size() == 2);
    CHECK_THROWS_AS(store.save({{"id", "dark"}}), ApiError);  // built-ins stay

    // Extension themes get the extension's id in front and can base on siblings.
    fs::create_directories(dir / "ext");
    std::ofstream(dir / "ext" / "a.json") << R"({"id": "a", "colors": {"accent": "#123456"}})";
    std::ofstream(dir / "ext" / "b.json") << R"({"id": "b", "base": "a", "colors": {"text": "#ffffff"}})";
    store.setExtensionThemes({{"org.example.neon", (dir / "ext" / "a.json").string()},
                              {"org.example.neon", (dir / "ext" / "b.json").string()}});
    const auto b = store.resolved("org.example.neon/b");
    CHECK(b["colors"]["accent"] == "#123456ff");
    CHECK(b["source"] == "extension:org.example.neon");
    fs::remove_all(dir);
}

TEST_CASE("layouts: presets, the layout in use, saving, checks") {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / ("signalbox-layouts-" + std::to_string(::getpid()));
    fs::remove_all(dir);
    fs::create_directories(dir / "layouts");
    {
        LayoutStore store({(dir / "layouts").string()});
        const auto list = store.list();
        REQUIRE(list.size() >= 3);
        for (const auto& l : list) CHECK_MESSAGE(!l.contains("error"), l.dump());
        CHECK(store.baseId() == "default");
        CHECK_FALSE(store.modified());
        // Every region is filled in, and the default keeps the mixer in the bottom dock.
        const auto& cur = store.current();
        for (const auto& r : LayoutStore::regions()) CHECK(cur["regions"].contains(r));
        CHECK(cur["regions"]["bottom"]["views"][0] == "mix");

        // Moving the mixer to the right rail is a change to the layout in use.
        json moved = cur;
        moved["regions"]["bottom"]["views"] = json::array({"devices", "editor"});
        moved["regions"]["right"]["views"] = json::array({"mix"});
        moved["regions"]["right"]["open"] = true;
        store.setCurrent(moved);
        CHECK(store.modified());
        CHECK(store.current()["regions"]["right"]["active"] == "mix");
        // Saved as a preset, it becomes the base and is listed as the user's.
        CHECK(store.saveCurrentAs("My Mix!") == "my-mix");
        CHECK(store.baseId() == "my-mix");
        CHECK_FALSE(store.modified());
        CHECK(fs::exists(dir / "layouts" / "my-mix.json"));
        // A name that clashes with a built-in gets a free id instead.
        CHECK(store.saveCurrentAs("Default") == "default-2");
        CHECK_THROWS_AS(store.remove("default"), ApiError);
        store.remove("default-2");
        CHECK(store.baseId() == "default");
        store.apply("my-mix");
    }
    // The layout in use and its base come back after a restart.
    {
        LayoutStore again({(dir / "layouts").string()});
        CHECK(again.baseId() == "my-mix");
        CHECK(again.current()["regions"]["right"]["views"][0] == "mix");
        again.apply("stage");
        CHECK(again.current()["regions"]["right"]["views"] == json::array({"browser"}));  // the Library lives on the right
    }
    // A view listed twice keeps its first place.
    const auto n = LayoutStore::normalized(
        {{"id", "x"}, {"regions", {{"left", {{"views", {"mix"}}}}, {"bottom", {{"views", {"mix", "devices"}}}}}},
         {"floating", json::array({{{"view", "devices"}}})}});
    CHECK(n["regions"]["bottom"]["views"] == json::array({"devices"}));
    CHECK(n["floating"].empty());
    // Checks name the problem.
    const auto problems = LayoutStore::check({{"id", "x"}, {"regions", {{"top", json::object()}, {"left", {{"size", 2}}}}}});
    REQUIRE(problems.size() == 2);
    const auto all = problems[0] + " | " + problems[1];
    CHECK(all.find("Unknown region \"top\"") != std::string::npos);
    CHECK(all.find("regions.left.size") != std::string::npos);
    CHECK_THROWS_AS(LayoutStore({"-"}).setCurrent({{"regions", 3}}), ApiError);
    CHECK(LayoutStore::idFromName("  Pro  Mix 2 ") == "pro-mix-2");
    // Track headers: defaults fill in what a layout leaves out, and bad values are named.
    const auto t = LayoutStore::normalized({{"id", "x"}, {"tracks", {{"header", "right"}}}})["tracks"];
    CHECK(t["header"] == "right");
    CHECK(t["height"] == 72);
    CHECK(t["elements"].size() == LayoutStore::defaultTracks()["elements"].size());
    const auto bad = LayoutStore::check({{"id", "x"}, {"tracks", {{"header", "top"}, {"elements", {{{"id", "mute"}, {"align", "middle"}}}}}}});
    REQUIRE(bad.size() == 2);
    fs::remove_all(dir);
}

TEST_CASE("built-in templates: bundled sounds are found in the bundled modules folder, missing ones are left out") {
    using nlohmann::json;
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / ("signalbox-template-sounds-" + std::to_string(::getpid()));
    fs::create_directories(dir / "instruments");
    fs::create_directories(dir / "effects");
    { std::ofstream(dir / "instruments" / "piano.dsp") << "process = 0;"; }
    { std::ofstream(dir / "effects" / "room.dsp") << "process = _;"; }
    const std::string text = R"({"format":"signalbox-project","version":1,
        "template":{"name":"T","description":"d"},
        "clocks":[{"id":"A","bpm":100,"meter":[4,4]}],
        "tracks":[
          {"id":"t1","name":"Keys","kind":"midi","clock":"A","instrument":"synth",
           "slots":[{"slot":0,"kind":"faust","path":"instruments/piano.dsp"},
                    {"slot":1,"kind":"faust","path":"effects/gone.dsp"},
                    {"slot":2,"kind":"faust","path":"/somewhere/else.dsp"}]},
          {"id":"t2","name":"Drums","kind":"trigger","clock":"A",
           "slots":[{"slot":0,"kind":"drums","name":"Drum Machine","code":"boom"}]}],
        "mixer":{"routing":2,"groups":[
          {"id":"main","name":"Main","mode":"sum","output":"out:1-2",
           "slots":[{"kind":"faust","path":"effects/gone.dsp"},{"kind":"faust","path":"effects/room.dsp"}]}]}})";

    const json with = json::parse(builtinTemplateText(text, dir.string()));
    const auto& slots = with["tracks"][0]["slots"];
    REQUIRE(slots.size() == 2);
    CHECK(slots[0]["path"] == (dir / "instruments" / "piano.dsp").string());
    CHECK(slots[0]["slot"] == 0);
    // A full path is left as written, whether or not anything is there.
    CHECK(slots[1]["path"] == "/somewhere/else.dsp");
    CHECK(with["tracks"][1]["slots"].size() == 1);
    // A group's slots go by their place, so a missing sound leaves an empty slot.
    const auto& main = with["mixer"]["groups"][0]["slots"];
    REQUIRE(main.size() == 2);
    CHECK(main[0]["kind"] == "");
    CHECK(main[1]["path"] == (dir / "effects" / "room.dsp").string());
    CHECK(with["template"]["name"] == "T");

    // No bundled modules at all: the sounds go, the tracks stay and the session opens it.
    const std::string bare = builtinTemplateText(text, {});
    const json without = json::parse(bare);
    CHECK(without["tracks"][0]["slots"].size() == 1);
    CHECK(without["mixer"]["groups"][0]["slots"][1]["kind"] == "");
    Session s;
    s.prepare(48000.0, 256, 0, 2);
    s.addBuiltinTemplate("t", bare);
    std::string error;
    REQUIRE_MESSAGE(s.newFromTemplate("t", error), error);
    REQUIRE(s.state().tracks.size() == 2);
    CHECK(s.state().tracks[0].slots[0].spec.kind == "builtin");

    // Text that is not a project comes back as it was.
    CHECK(builtinTemplateText("not json", dir.string()) == "not json");
    fs::remove_all(dir);
}

TEST_CASE("the review notices a mix that went over full scale when it played") {
    Session session;
    session.prepare(48000.0, 256, 0, 2);
    Api api;
    SessionApi sessionApi(api, session, "test");
    CallContext local{1, false, true, "127.0.0.1"};
    const auto kinds = [&] {
        std::vector<std::string> out;
        const json review = api.call("project.review", json::object(), local);
        for (const auto& f : review["findings"]) out.push_back(f["kind"].get<std::string>());
        return out;
    };
    const auto has = [&](const char* kind) {
        const auto k = kinds();
        return std::find(k.begin(), k.end(), kind) != k.end();
    };
    // Four tracks, each holding a full chord at full velocity with its fader all the way up.
    std::vector<std::string> ids;
    for (const auto& t : session.state().tracks)
        if (t.holdsType("midi")) ids.push_back(t.id);
    while (ids.size() < 4) ids.push_back(session.addTrack(TrackKind::Midi, "Pad " + std::to_string(ids.size())));
    for (const auto& id : ids) {
        session.addMidiClip(id, 0.0, 16.0, {{0.0, 16.0, 48, 1.0f}, {0.0, 16.0, 55, 1.0f}, {0.0, 16.0, 60, 1.0f}, {0.0, 16.0, 64, 1.0f}});
        session.setGain(id, 2.0f);
    }
    CHECK_FALSE(has("mixOver"));  // nothing has played yet
    std::vector<std::vector<float>> block(2, std::vector<float>(256));
    float* ptrs[2] = {block[0].data(), block[1].data()};
    session.play();
    for (int done = 0; done < 48000 * 2; done += 256) {
        session.process(nullptr, 0, ptrs, 2, 256);
        session.idle();
    }
    session.stop();
    LoudnessInfo loud;
    REQUIRE(session.loudness("mix", loud));
    REQUIRE_MESSAGE(loud.maxTruePeak > 0.05f, loud.maxTruePeak);
    json found;
    const json review = api.call("project.review", json::object(), local);
    for (const auto& f : review["findings"])
        if (f["kind"] == "mixOver") found = f;
    REQUIRE_FALSE(found.is_null());
    CHECK(found["method"] == "tracks.levelByListening");
    CHECK(found["peak"].get<double>() > 0.0);
    CHECK(found["text"].get<std::string>().find("over full scale") != std::string::npos);
    // The reading goes with a reset of the meters.
    for (int done = 0; done < 48000 * 3; done += 256) session.process(nullptr, 0, ptrs, 2, 256);  // the notes ring out
    api.call("mixer.resetMeters", json::object(), local);
    session.process(nullptr, 0, ptrs, 2, 256);  // the meter clears on the audio thread
    session.idle();
    CHECK_FALSE(has("mixOver"));
}
