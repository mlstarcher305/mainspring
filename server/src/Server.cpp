// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "signalbox/api/Server.h"

#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cctype>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "signalbox/api/Protocol.h"

namespace signalbox::api {

namespace fs = std::filesystem;

struct Server::Connection {
    uint64_t id = 0;
    int fd = -1;
    std::string peer;
    bool loopback = false;
    bool websocket = false;
    bool closeAfterWrite = false;
    std::string in;
    std::string out;
    // Fragmented WebSocket message being assembled.
    std::string partial;
    bool inMessage = false;
    std::shared_ptr<const TokenScope> scope;  // set for an extension's connection
};

namespace {

std::string lower(std::string s) {
    for (auto& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

void setNonBlocking(int fd) { fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK); }

std::string addressText(const sockaddr_storage& a) {
    char buf[INET6_ADDRSTRLEN] = {};
    if (a.ss_family == AF_INET)
        inet_ntop(AF_INET, &reinterpret_cast<const sockaddr_in&>(a).sin_addr, buf, sizeof buf);
    else if (a.ss_family == AF_INET6)
        inet_ntop(AF_INET6, &reinterpret_cast<const sockaddr_in6&>(a).sin6_addr, buf, sizeof buf);
    return buf;
}

bool isLoopback(const sockaddr_storage& a) {
    if (a.ss_family == AF_INET)
        return (ntohl(reinterpret_cast<const sockaddr_in&>(a).sin_addr.s_addr) >> 24) == 127;
    if (a.ss_family == AF_INET6) {
        const auto& in6 = reinterpret_cast<const sockaddr_in6&>(a).sin6_addr;
        if (IN6_IS_ADDR_LOOPBACK(&in6)) return true;
        if (IN6_IS_ADDR_V4MAPPED(&in6)) return in6.s6_addr[12] == 127;
    }
    return false;
}

int bindSocket(int type, bool anyInterface, int port, int& boundPort, std::string& error) {
    const int fd = ::socket(AF_INET, type, 0);
    if (fd < 0) {
        error = std::string("socket: ") + std::strerror(errno);
        return -1;
    }
    int yes = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    addr.sin_addr.s_addr = htonl(anyInterface ? INADDR_ANY : INADDR_LOOPBACK);
    if (::bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) < 0) {
        error = "port " + std::to_string(port) + " is not available (" + std::strerror(errno) + ")";
        ::close(fd);
        return -1;
    }
    if (type == SOCK_STREAM && ::listen(fd, 16) < 0) {
        error = std::string("listen: ") + std::strerror(errno);
        ::close(fd);
        return -1;
    }
    socklen_t len = sizeof addr;
    getsockname(fd, reinterpret_cast<sockaddr*>(&addr), &len);
    boundPort = ntohs(addr.sin_port);
    setNonBlocking(fd);
    return fd;
}

std::string contentType(const fs::path& p) {
    const std::string ext = p.extension().string();
    if (ext == ".html") return "text/html; charset=utf-8";
    if (ext == ".js" || ext == ".mjs") return "text/javascript; charset=utf-8";
    if (ext == ".css") return "text/css; charset=utf-8";
    if (ext == ".json") return "application/json";
    if (ext == ".svg") return "image/svg+xml";
    if (ext == ".png") return "image/png";
    if (ext == ".md" || ext == ".txt") return "text/plain; charset=utf-8";
    if (ext == ".map") return "application/json";
    if (ext == ".ts") return "text/plain; charset=utf-8";
    return "application/octet-stream";
}

// OSC arguments to JSON params, in the order the schema lists them.
bool oscToParams(const MethodInfo& m, const OscMessage& msg, json& params, std::string& error) {
    params = json::object();
    std::vector<OscArg> args = msg.args;
    // A button that sends 1 on press and 0 on release triggers once.
    if (m.oscArgs.empty()) {
        if (args.size() == 1) {
            const auto& a = args[0];
            const bool zero = (std::holds_alternative<int32_t>(a) && std::get<int32_t>(a) == 0) ||
                              (std::holds_alternative<float>(a) && std::get<float>(a) == 0.0f) ||
                              (std::holds_alternative<bool>(a) && !std::get<bool>(a));
            if (zero) return false;
            return true;
        }
        if (args.size() > 1) {
            error = "takes no arguments";
            return false;
        }
        return true;
    }
    if (args.size() > m.oscArgs.size()) {
        error = "takes at most " + std::to_string(m.oscArgs.size()) + " arguments";
        return false;
    }
    for (size_t i = 0; i < args.size(); ++i) {
        const std::string& name = m.oscArgs[i];
        const json& s = m.paramsSchema["properties"][name];
        const std::string type = s.is_object() ? s.value("type", "") : "";
        const auto& a = args[i];
        if (std::holds_alternative<std::monostate>(a)) continue;  // OSC nil: leave the parameter out
        if (auto* str = std::get_if<std::string>(&a)) {
            params[name] = *str;
        } else if (auto* b = std::get_if<bool>(&a)) {
            params[name] = *b;
        } else {
            const double v = std::holds_alternative<int32_t>(a) ? std::get<int32_t>(a) : std::get<float>(a);
            if (type == "boolean") params[name] = v != 0.0;
            else if (type == "integer" && v == static_cast<double>(static_cast<int64_t>(v))) params[name] = static_cast<int64_t>(v);
            else params[name] = v;
        }
    }
    return true;
}

}  // namespace

Server::Server(Api& api, ServerOptions options) : api_(api), options_(std::move(options)) {
    api_.on("events.subscribe", [this](const json& p, CallContext& ctx) {
        if (ctx.connection == 0 || ctx.viaOsc)
            throw ApiError(errc::Unavailable, "Events need a WebSocket connection");
        auto& subs = subscriptions_[ctx.connection];
        for (const auto& e : p["events"]) subs.insert(e.get<std::string>());
        return json{{"events", json(std::vector<std::string>(subs.begin(), subs.end()))}};
    });
    api_.on("events.unsubscribe", [this](const json& p, CallContext& ctx) {
        auto& subs = subscriptions_[ctx.connection];
        for (const auto& e : p["events"]) subs.erase(e.get<std::string>());
        return json{{"events", json(std::vector<std::string>(subs.begin(), subs.end()))}};
    });
}

Server::~Server() { stop(); }

void Server::log(const std::string& line) const {
    if (options_.log) options_.log(line);
}

bool Server::start(std::string* error) {
    if (running_) return true;
    std::string err;
    if (options_.pairingToken.size() < 16) {
        if (error) *error = "a pairing token of at least 16 characters is required";
        return false;
    }
    listenFd_ = bindSocket(SOCK_STREAM, options_.allowRemote, options_.httpPort, boundHttpPort_, err);
    if (listenFd_ < 0) {
        if (error) *error = "API server: " + err;
        return false;
    }
    loadOscState();
    if (options_.oscPort >= 0) {
        oscFd_ = bindSocket(SOCK_DGRAM, options_.allowRemote, options_.oscPort, boundOscPort_, err);
        if (oscFd_ < 0) {
            ::close(listenFd_);
            listenFd_ = -1;
            if (error) *error = "OSC: " + err;
            return false;
        }
    }
    int fds[2];
    if (::pipe(fds) != 0) {
        if (error) *error = "pipe failed";
        return false;
    }
    wakeRead_ = fds[0];
    wakeWrite_ = fds[1];
    setNonBlocking(wakeRead_);
    setNonBlocking(wakeWrite_);
    running_ = true;
    thread_ = std::thread([this] { run(); });
    log("API listening on " + std::string(options_.allowRemote ? "all interfaces" : "127.0.0.1") + " port " +
        std::to_string(boundHttpPort_) + (oscFd_ >= 0 ? ", OSC on UDP " + std::to_string(boundOscPort_) : ""));
    return true;
}

void Server::stop() {
    if (!running_) return;
    running_ = false;
    wake();
    if (thread_.joinable()) thread_.join();
    for (auto& [id, c] : connections_) ::close(c->fd);
    connections_.clear();
    connectionCount_ = 0;
    for (int* fd : {&listenFd_, &oscFd_, &wakeRead_, &wakeWrite_}) {
        if (*fd >= 0) ::close(*fd);
        *fd = -1;
    }
    std::lock_guard lock(mutex_);
    inbound_.clear();
    outbound_.clear();
    toClose_.clear();
    subscriptions_.clear();
}

void Server::wake() {
    if (wakeWrite_ >= 0) {
        const char b = 1;
        [[maybe_unused]] auto n = ::write(wakeWrite_, &b, 1);
    }
}

// ------------------------------------------------------------------ owner thread

int Server::pump() {
    std::vector<Inbound> work;
    {
        std::lock_guard lock(mutex_);
        work.swap(inbound_);
    }
    int calls = 0;
    for (auto& item : work) {
        if (item.kind == Inbound::Closed) {
            subscriptions_.erase(item.connection);
            connectionExtension_.erase(item.connection);
            if (onClosed_) onClosed_(item.connection);
            continue;
        }
        CallContext ctx{item.connection, item.kind == Inbound::Osc, item.local, item.peer, {}, std::nullopt};
        if (item.scope) {
            ctx.extension = item.scope->extension;
            ctx.permissions = item.scope->permissions;
            connectionExtension_[item.connection] = item.scope->extension;
        }
        if (item.kind == Inbound::Osc) {
            ++calls;
            try {
                api_.call(item.oscMethod, item.oscParams, ctx);
            } catch (const std::exception& e) {
                log("OSC " + Schema::oscAddressFor(item.oscMethod) + " from " + item.peer + ": " + e.what());
            }
            continue;
        }
        json reply;
        json msg = json::parse(item.text, nullptr, false);
        if (msg.is_discarded()) {
            reply = Api::errorResponse(nullptr, errc::ParseError, "Parse error: the message is not valid JSON");
        } else {
            ++calls;
            reply = api_.handleMessage(msg, ctx);
        }
        if (!reply.is_null()) sendText(item.connection, reply.dump(-1, ' ', false, json::error_handler_t::replace));
    }
    return calls;
}

void Server::sendText(uint64_t connection, const std::string& text) {
    {
        std::lock_guard lock(mutex_);
        auto& out = outbound_[connection];
        if (out.size() > 8u * 1024 * 1024) {
            toClose_.insert(connection);  // a client that stopped reading
            out.clear();
        } else {
            out += encodeWsFrame(WsOpcode::Text, text);
        }
    }
    wake();
}

int Server::publish(const std::string& event, const json& data) {
    std::string text;
    int sent = 0;
    for (const auto& [id, subs] : subscriptions_) {
        if (!subs.count(event)) continue;
        if (text.empty())
            text = json{{"jsonrpc", "2.0"}, {"method", event}, {"params", data}}.dump(
                -1, ' ', false, json::error_handler_t::replace);
        sendText(id, text);
        ++sent;
    }
    return sent;
}

void Server::sendEvent(uint64_t connection, const std::string& event, const json& data) {
    sendText(connection, json{{"jsonrpc", "2.0"}, {"method", event}, {"params", data}}.dump(
                             -1, ' ', false, json::error_handler_t::replace));
}

bool Server::hasSubscribers(const std::string& event) const {
    for (const auto& [id, subs] : subscriptions_)
        if (subs.count(event)) return true;
    return false;
}

// ------------------------------------------------------------------ network thread

void Server::run() {
    while (running_) {
        std::vector<pollfd> fds;
        fds.push_back({wakeRead_, POLLIN, 0});
        fds.push_back({listenFd_, POLLIN, 0});
        if (oscFd_ >= 0) fds.push_back({oscFd_, POLLIN, 0});
        const size_t first = fds.size();
        std::vector<uint64_t> ids;
        for (auto& [id, c] : connections_) {
            short ev = POLLIN;
            if (!c->out.empty()) ev |= POLLOUT;
            fds.push_back({c->fd, ev, 0});
            ids.push_back(id);
        }
        const int n = ::poll(fds.data(), fds.size(), 500);
        if (!running_) break;
        if (n < 0 && errno != EINTR) break;

        if (fds[0].revents & POLLIN) {
            char buf[256];
            while (::read(wakeRead_, buf, sizeof buf) > 0) {}
        }
        if (fds[1].revents & POLLIN) acceptClients();
        if (oscFd_ >= 0 && (fds[2].revents & POLLIN)) readOsc();

        for (size_t i = first; i < fds.size(); ++i) {
            auto it = connections_.find(ids[i - first]);
            if (it == connections_.end()) continue;
            Connection& c = *it->second;
            if (fds[i].revents & (POLLIN | POLLHUP | POLLERR)) readClient(c);
        }
        flushOutgoing();
    }
}

void Server::acceptClients() {
    for (;;) {
        sockaddr_storage addr{};
        socklen_t len = sizeof addr;
        const int fd = ::accept(listenFd_, reinterpret_cast<sockaddr*>(&addr), &len);
        if (fd < 0) return;
        if (static_cast<int>(connections_.size()) >= options_.maxConnections) {
            ::close(fd);
            continue;
        }
        setNonBlocking(fd);
        int yes = 1;
        setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof yes);
#ifdef SO_NOSIGPIPE
        setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof yes);
#endif
        auto c = std::make_unique<Connection>();
        c->id = nextId_++;
        c->fd = fd;
        c->peer = addressText(addr);
        c->loopback = isLoopback(addr);
        connections_[c->id] = std::move(c);
        connectionCount_ = static_cast<int>(connections_.size());
    }
}

void Server::readClient(Connection& c) {
    char buf[16384];
    for (;;) {
        const ssize_t n = ::recv(c.fd, buf, sizeof buf, 0);
        if (n > 0) {
            c.in.append(buf, static_cast<size_t>(n));
            if (c.in.size() > options_.maxMessageBytes + 64 * 1024) {
                closeConnection(c);
                return;
            }
            continue;
        }
        if (n == 0) {
            closeConnection(c);
            return;
        }
        if (errno == EAGAIN || errno == EWOULDBLOCK) break;
        if (errno == EINTR) continue;
        closeConnection(c);
        return;
    }
    if (c.websocket) handleWsFrames(c);
    else handleHttp(c);
}

void Server::respond(Connection& c, int status, const std::string& reason, const std::string& type,
                     const std::string& body, bool headOnly) {
    std::ostringstream r;
    r << "HTTP/1.1 " << status << ' ' << reason << "\r\n"
      << "Content-Type: " << type << "\r\n"
      << "Content-Length: " << body.size() << "\r\n"
      << "Cache-Control: no-cache\r\n"
      << "X-Content-Type-Options: nosniff\r\n"
      << "Connection: close\r\n\r\n";
    c.out += r.str();
    if (!headOnly) c.out += body;
    c.closeAfterWrite = true;
}

void Server::handleHttp(Connection& c) {
    const size_t end = c.in.find("\r\n\r\n");
    if (end == std::string::npos) {
        if (c.in.size() > 16384) closeConnection(c);
        return;
    }
    const auto req = parseHttpRequest(c.in.substr(0, end + 4));
    c.in.erase(0, end + 4);
    if (!req) {
        respond(c, 400, "Bad Request", "text/plain", "Bad request\n");
        return;
    }
    if (!isAcceptableHost(req->header("host"))) {
        respond(c, 421, "Misdirected Request", "text/plain",
                "Signalbox only answers to IP addresses, localhost and .local names.\n");
        return;
    }
    const bool head = req->method == "HEAD";
    if (req->method != "GET" && !head) {
        respond(c, 405, "Method Not Allowed", "text/plain", "Only GET is supported\n");
        return;
    }

    if (req->path == "/api" && !head) {
        if (lower(req->header("upgrade")) != "websocket" || req->header("sec-websocket-key").empty()) {
            respond(c, 426, "Upgrade Required", "text/plain", "Connect with a WebSocket client.\n");
            return;
        }
        ConnectionInfo info{c.loopback, req->header("host"), req->header("origin"),
                            req->query.count("token") ? req->query.at("token") : ""};
        std::shared_ptr<const TokenScope> scope;
        if (!info.token.empty()) {
            std::lock_guard lock(mutex_);
            for (const auto& [tok, sc] : scopedTokens_)
                if (constantTimeEquals(tok, info.token)) scope = sc;
        }
        if (scope && !c.loopback) {
            log("Refused extension token from " + c.peer + ": extensions connect from this computer only");
            respond(c, 401, "Unauthorized", "text/plain", "Extension tokens only work from this computer.\n");
            return;
        }
        switch (scope ? Admission::Allowed : admitApiConnection(info, options_.pairingToken)) {
            case Admission::Allowed: break;
            case Admission::NeedsToken:
                log("Refused API connection from " + c.peer + ": no valid pairing token");
                respond(c, 401, "Unauthorized", "text/plain",
                        "This device needs the pairing token: ws://<host>:<port>/api?token=<token>\n");
                return;
            case Admission::BadOrigin:
                log("Refused API connection from a web page at " + info.origin + ": no valid pairing token");
                respond(c, 403, "Forbidden", "text/plain", "Web pages from other sites need the pairing token.\n");
                return;
            case Admission::BadHost: respond(c, 421, "Misdirected Request", "text/plain", "Bad host\n"); return;
        }
        c.out += "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                 "Sec-WebSocket-Accept: " +
                 webSocketAccept(req->header("sec-websocket-key")) + "\r\n\r\n";
        c.websocket = true;
        c.scope = scope;
        log(scope ? "Extension " + scope->extension + " connected" : "API client connected from " + c.peer);
        if (!c.in.empty()) handleWsFrames(c);
        return;
    }
    if (req->path == "/api/schema" || req->path == "/api/schema.json") {
        respond(c, 200, "OK", "application/json", embeddedSchemaText(), head);
        return;
    }
    serveFile(c, req->path, head);
}

void Server::serveFile(Connection& c, const std::string& path, bool headOnly) {
    // Longest matching mount wins.
    auto mounts = options_.mounts;
    {
        std::lock_guard lock(mutex_);
        mounts.insert(mounts.end(), extraMounts_.begin(), extraMounts_.end());
    }
    const std::pair<std::string, std::string>* best = nullptr;
    for (const auto& m : mounts) {
        if (path.rfind(m.first, 0) == 0 && (!best || m.first.size() > best->first.size())) best = &m;
    }
    if (!best || path.find("..") != std::string::npos || path.find('\0') != std::string::npos) {
        respond(c, 404, "Not Found", "text/plain", "Not found\n", headOnly);
        return;
    }
    std::string rel = path.substr(best->first.size());
    while (!rel.empty() && rel[0] == '/') rel.erase(0, 1);
    fs::path file = fs::path(best->second) / rel;
    std::error_code ec;
    if (fs::is_directory(file, ec)) file /= "index.html";
    // Refuse anything that resolves outside the mount (symlinks included).
    const fs::path root = fs::weakly_canonical(best->second, ec);
    const fs::path real = fs::weakly_canonical(file, ec);
    const auto rootText = root.string();
    if (ec || real.string().compare(0, rootText.size(), rootText) != 0 || !fs::is_regular_file(real, ec)) {
        respond(c, 404, "Not Found", "text/plain", "Not found\n", headOnly);
        return;
    }
    std::ifstream f(real, std::ios::binary);
    std::ostringstream body;
    body << f.rdbuf();
    respond(c, 200, "OK", contentType(real), body.str(), headOnly);
}

void Server::handleWsFrames(Connection& c) {
    for (;;) {
        WsFrame frame;
        std::string err;
        const auto r = decodeWsFrame(c.in, frame, options_.maxMessageBytes, &err);
        if (r == WsDecode::NeedMore) return;
        if (r == WsDecode::Error) {
            log("Closing API client " + c.peer + ": " + err);
            c.out += encodeWsFrame(WsOpcode::Close, std::string("\x03\xea", 2));  // 1002 protocol error
            c.closeAfterWrite = true;
            return;
        }
        switch (frame.opcode) {
            case WsOpcode::Ping: c.out += encodeWsFrame(WsOpcode::Pong, frame.payload); break;
            case WsOpcode::Pong: break;
            case WsOpcode::Close:
                c.out += encodeWsFrame(WsOpcode::Close, frame.payload.substr(0, 2));
                c.closeAfterWrite = true;
                return;
            case WsOpcode::Text:
            case WsOpcode::Binary:
            case WsOpcode::Continuation: {
                if (frame.opcode != WsOpcode::Continuation) {
                    c.partial = std::move(frame.payload);
                    c.inMessage = true;
                } else if (c.inMessage) {
                    c.partial += frame.payload;
                } else {
                    break;
                }
                if (c.partial.size() > options_.maxMessageBytes) {
                    c.out += encodeWsFrame(WsOpcode::Close, std::string("\x03\xf1", 2));  // 1009 too big
                    c.closeAfterWrite = true;
                    return;
                }
                if (frame.fin) {
                    c.inMessage = false;
                    std::lock_guard lock(mutex_);
                    inbound_.push_back({Inbound::Message, c.id, c.loopback, std::move(c.partial), c.peer, {}, {}, c.scope});
                    c.partial.clear();
                }
                break;
            }
        }
    }
}

void Server::loadOscState() {
    if (options_.oscStateFile.empty()) return;
    std::ifstream in(options_.oscStateFile);
    if (!in) return;
    const json j = json::parse(in, nullptr, false);
    if (!j.is_object() || !j.contains("replyPorts") || !j["replyPorts"].is_object()) return;
    for (const auto& [peer, port] : j["replyPorts"].items()) {
        if (!port.is_number_integer() || peer.empty() || peer.size() > 64 || oscReplyPorts_.size() >= 64) continue;
        const int p = port.get<int>();
        if (p > 0 && p <= 65535) oscReplyPorts_[peer] = p;
    }
}

void Server::saveOscState() const {
    if (options_.oscStateFile.empty()) return;
    json ports = json::object();
    for (const auto& [peer, port] : oscReplyPorts_) ports[peer] = port;
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(options_.oscStateFile).parent_path(), ec);
    std::ofstream out(options_.oscStateFile, std::ios::trunc);
    if (out) out << json{{"replyPorts", ports}}.dump(2) << "\n";
    else log("Could not write " + options_.oscStateFile);
}

void Server::rememberOscController(::sockaddr_storage addr, unsigned len, const std::string& peer) {
    if (auto reply = oscReplyPorts_.find(peer); reply != oscReplyPorts_.end()) {
        if (addr.ss_family == AF_INET) reinterpret_cast<sockaddr_in&>(addr).sin_port = htons(static_cast<uint16_t>(reply->second));
        else if (addr.ss_family == AF_INET6) reinterpret_cast<sockaddr_in6&>(addr).sin6_port = htons(static_cast<uint16_t>(reply->second));
    }
    const auto* bytes = reinterpret_cast<const uint8_t*>(&addr);
    OscController mine{peer, std::vector<uint8_t>(bytes, bytes + len)};
    std::lock_guard lock(mutex_);
    // The one heard from last goes to the back; the ninth pushes out the one silent longest.
    std::erase_if(oscControllers_, [&](const auto& c) { return c.addr == mine.addr; });
    if (oscControllers_.size() >= 8) oscControllers_.erase(oscControllers_.begin());
    oscControllers_.push_back(std::move(mine));
}

int Server::sendOscToControllers(const std::string& address, float value) {
    if (oscFd_ < 0) return 0;
    OscMessage m;
    m.address = address;
    m.args.emplace_back(value);
    const std::string packet = encodeOscMessage(m);
    std::vector<OscController> to;
    {
        std::lock_guard lock(mutex_);
        to = oscControllers_;
    }
    int sent = 0;
    for (const auto& c : to)
        if (::sendto(oscFd_, packet.data(), packet.size(), 0, reinterpret_cast<const sockaddr*>(c.addr.data()),
                     static_cast<socklen_t>(c.addr.size())) == static_cast<ssize_t>(packet.size()))
            ++sent;
    return sent;
}

void Server::readOsc() {
    uint8_t buf[65536];
    for (;;) {
        sockaddr_storage addr{};
        socklen_t len = sizeof addr;
        const ssize_t n = ::recvfrom(oscFd_, buf, sizeof buf, 0, reinterpret_cast<sockaddr*>(&addr), &len);
        if (n <= 0) return;
        const std::string peer = addressText(addr);
        std::vector<OscMessage> msgs;
        if (!parseOscPacket(buf, static_cast<size_t>(n), msgs)) {
            log("Ignored a malformed OSC packet from " + peer);
            continue;
        }
        const bool trusted = isLoopback(addr) || pairedOscPeers_.count(peer);
        for (const auto& m : msgs) {
            if (m.address == "/signalbox/pair") {
                const auto* tok = m.args.empty() ? nullptr : std::get_if<std::string>(&m.args[0]);
                if (tok && constantTimeEquals(*tok, options_.pairingToken)) {
                    pairedOscPeers_.insert(peer);
                    log("OSC device " + peer + " paired");
                } else {
                    log("OSC pairing from " + peer + " refused: wrong token");
                }
                continue;
            }
            if (!trusted) {
                log("Ignored OSC from " + peer + ": send /signalbox/pair <token> first");
                continue;
            }
            if (m.address == "/signalbox/reply") {
                // Where this controller listens, when that is not the port it sends from (0: the sending port).
                int port = -1;
                if (!m.args.empty()) {
                    if (const auto* i = std::get_if<int32_t>(&m.args[0])) port = *i;
                    else if (const auto* f = std::get_if<float>(&m.args[0])) port = static_cast<int>(*f);
                }
                if (port < 0 || port > 65535) {
                    log("OSC /signalbox/reply from " + peer + " needs a port from 0 to 65535");
                    continue;
                }
                {
                    std::lock_guard lock(mutex_);
                    std::erase_if(oscControllers_, [&](const auto& c) { return c.peer == peer; });
                }
                if (port == 0) oscReplyPorts_.erase(peer);
                else oscReplyPorts_[peer] = port;
                saveOscState();
                rememberOscController(addr, len, peer);
                log("OSC replies to " + peer + " go to " + (port == 0 ? std::string("the port it sends from") : "port " + std::to_string(port)));
                continue;
            }
            const MethodInfo* method = api_.schema().methodForOscAddress(m.address);
            json params;
            std::string err;
            if (!method) {
                // Not one of the API's own addresses: a controller's fader or button, for OSC learn.
                // Its first number is the value (a button with no argument counts as pressed).
                float value = 1.0f;
                bool usable = m.address.rfind("/signalbox/", 0) != 0;
                if (!m.args.empty()) {
                    if (const auto* f = std::get_if<float>(&m.args[0])) value = *f;
                    else if (const auto* i = std::get_if<int32_t>(&m.args[0])) value = static_cast<float>(*i);
                    else if (const auto* b = std::get_if<bool>(&m.args[0])) value = *b ? 1.0f : 0.0f;
                    else usable = false;
                }
                method = usable ? api_.schema().method("mixer.oscControl") : nullptr;
                if (!method) {
                    log("Unknown OSC address " + m.address + " from " + peer);
                    continue;
                }
                params = {{"address", m.address}, {"value", value}};
                // Remembered so values can be sent back to it (see sendOscToControllers).
                rememberOscController(addr, len, peer);
            } else if (!oscToParams(*method, m, params, err)) {
                if (!err.empty()) log("OSC " + m.address + " " + err);
                continue;
            }
            std::lock_guard lock(mutex_);
            Inbound in;
            in.kind = Inbound::Osc;
            in.local = isLoopback(addr);
            in.peer = peer;
            in.oscMethod = method->name;
            in.oscParams = std::move(params);
            inbound_.push_back(std::move(in));
        }
    }
}

void Server::flushOutgoing() {
    {
        std::lock_guard lock(mutex_);
        for (auto& [id, text] : outbound_) {
            auto it = connections_.find(id);
            if (it != connections_.end() && it->second->websocket) it->second->out += text;
        }
        outbound_.clear();
        for (auto id : toClose_) {
            auto it = connections_.find(id);
            if (it != connections_.end()) it->second->closeAfterWrite = true, it->second->out.clear();
        }
        toClose_.clear();
    }
    std::vector<uint64_t> done;
    for (auto& [id, c] : connections_) {
        while (!c->out.empty()) {
#ifdef MSG_NOSIGNAL
            const ssize_t n = ::send(c->fd, c->out.data(), c->out.size(), MSG_NOSIGNAL);
#else
            const ssize_t n = ::send(c->fd, c->out.data(), c->out.size(), 0);
#endif
            if (n > 0) {
                c->out.erase(0, static_cast<size_t>(n));
                continue;
            }
            if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
            if (n < 0 && errno == EINTR) continue;
            c->closeAfterWrite = true;
            c->out.clear();
            break;
        }
        if (c->out.empty() && c->closeAfterWrite) done.push_back(id);
    }
    for (auto id : done) {
        auto it = connections_.find(id);
        if (it != connections_.end()) closeConnection(*it->second);
    }
}

void Server::addScopedToken(const std::string& token, TokenScope scope) {
    std::lock_guard lock(mutex_);
    scopedTokens_[token] = std::make_shared<const TokenScope>(std::move(scope));
}

void Server::setExtraMounts(std::vector<std::pair<std::string, std::string>> mounts) {
    std::lock_guard lock(mutex_);
    extraMounts_ = std::move(mounts);
}

void Server::removeScopedToken(const std::string& token) {
    std::lock_guard lock(mutex_);
    scopedTokens_.erase(token);
}

void Server::disconnectExtension(const std::string& extension) {
    {
        std::lock_guard lock(mutex_);
        for (const auto& [conn, ext] : connectionExtension_)
            if (ext == extension) toClose_.insert(conn);
    }
    wake();
}

void Server::closeConnection(Connection& c) {
    const uint64_t id = c.id;
    if (c.websocket) log("API client " + c.peer + " disconnected");
    ::close(c.fd);
    {
        std::lock_guard lock(mutex_);
        inbound_.push_back({Inbound::Closed, id, false, {}, {}, {}, {}, nullptr});
        outbound_.erase(id);
    }
    connections_.erase(id);  // destroys c
    connectionCount_ = static_cast<int>(connections_.size());
}

std::vector<std::string> Server::lanAddresses() {
    std::vector<std::string> out;
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) != 0) return out;
    for (ifaddrs* a = list; a; a = a->ifa_next) {
        if (!a->ifa_addr || a->ifa_addr->sa_family != AF_INET) continue;
        if (a->ifa_flags & IFF_LOOPBACK || !(a->ifa_flags & IFF_UP)) continue;
        char buf[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(a->ifa_addr)->sin_addr, buf, sizeof buf);
        out.emplace_back(buf);
    }
    freeifaddrs(list);
    return out;
}

}  // namespace signalbox::api
