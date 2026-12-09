// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "mainspring/api/Protocol.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <random>

namespace mainspring::api {

namespace {

std::string lower(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) --b;
    return s.substr(a, b - a);
}

int hexValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

uint32_t rol(uint32_t v, int n) { return (v << n) | (v >> (32 - n)); }

}  // namespace

// ------------------------------------------------------------------ HTTP

std::string percentDecode(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size() && hexValue(s[i + 1]) >= 0 && hexValue(s[i + 2]) >= 0) {
            out += static_cast<char>(hexValue(s[i + 1]) * 16 + hexValue(s[i + 2]));
            i += 2;
        } else if (s[i] == '+') {
            out += ' ';
        } else {
            out += s[i];
        }
    }
    return out;
}

std::optional<HttpRequest> parseHttpRequest(const std::string& head) {
    HttpRequest r;
    size_t lineEnd = head.find("\r\n");
    if (lineEnd == std::string::npos) return std::nullopt;
    const std::string first = head.substr(0, lineEnd);
    const size_t sp1 = first.find(' ');
    const size_t sp2 = first.find(' ', sp1 + 1);
    if (sp1 == std::string::npos || sp2 == std::string::npos) return std::nullopt;
    r.method = first.substr(0, sp1);
    r.target = first.substr(sp1 + 1, sp2 - sp1 - 1);
    if (first.compare(sp2 + 1, 5, "HTTP/") != 0 || r.target.empty() || r.target[0] != '/') return std::nullopt;

    const size_t q = r.target.find('?');
    r.path = percentDecode(r.target.substr(0, q));
    if (q != std::string::npos) {
        const std::string qs = r.target.substr(q + 1);
        size_t pos = 0;
        while (pos <= qs.size()) {
            size_t amp = qs.find('&', pos);
            if (amp == std::string::npos) amp = qs.size();
            const std::string part = qs.substr(pos, amp - pos);
            if (!part.empty()) {
                const size_t eq = part.find('=');
                r.query[percentDecode(part.substr(0, eq))] = eq == std::string::npos ? "" : percentDecode(part.substr(eq + 1));
            }
            pos = amp + 1;
        }
    }

    size_t pos = lineEnd + 2;
    while (pos < head.size()) {
        size_t end = head.find("\r\n", pos);
        if (end == std::string::npos) end = head.size();
        const std::string line = head.substr(pos, end - pos);
        pos = end + 2;
        if (line.empty()) break;
        const size_t colon = line.find(':');
        if (colon == std::string::npos || colon == 0) return std::nullopt;
        r.headers[lower(trim(line.substr(0, colon)))] = trim(line.substr(colon + 1));
    }
    return r;
}

// ------------------------------------------------------------------ SHA-1, base64

std::string sha1(const std::string& data) {
    uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    std::string msg = data;
    const uint64_t bitLen = static_cast<uint64_t>(data.size()) * 8;
    msg += static_cast<char>(0x80);
    while (msg.size() % 64 != 56) msg += '\0';
    for (int i = 7; i >= 0; --i) msg += static_cast<char>((bitLen >> (i * 8)) & 0xFF);

    for (size_t chunk = 0; chunk < msg.size(); chunk += 64) {
        uint32_t w[80];
        for (int i = 0; i < 16; ++i) {
            const auto* p = reinterpret_cast<const unsigned char*>(msg.data() + chunk + i * 4);
            w[i] = (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
        }
        for (int i = 16; i < 80; ++i) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; ++i) {
            uint32_t f, k;
            if (i < 20) { f = (b & c) | (~b & d); k = 0x5A827999; }
            else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
            else { f = b ^ c ^ d; k = 0xCA62C1D6; }
            const uint32_t t = rol(a, 5) + f + e + k + w[i];
            e = d; d = c; c = rol(b, 30); b = a; a = t;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
    }
    std::string out;
    for (uint32_t v : h)
        for (int i = 3; i >= 0; --i) out += static_cast<char>((v >> (i * 8)) & 0xFF);
    return out;
}

std::string sha256Hex(const std::string& data) {
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    auto ror = [](uint32_t v, int n) { return (v >> n) | (v << (32 - n)); };
    std::string msg = data;
    const uint64_t bitLen = static_cast<uint64_t>(data.size()) * 8;
    msg += static_cast<char>(0x80);
    while (msg.size() % 64 != 56) msg += '\0';
    for (int i = 7; i >= 0; --i) msg += static_cast<char>((bitLen >> (i * 8)) & 0xFF);
    for (size_t chunk = 0; chunk < msg.size(); chunk += 64) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            const auto* p = reinterpret_cast<const unsigned char*>(msg.data() + chunk + i * 4);
            w[i] = (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
        }
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const uint32_t S1 = ror(e, 6) ^ ror(e, 11) ^ ror(e, 25);
            const uint32_t ch = (e & f) ^ (~e & g);
            const uint32_t t1 = hh + S1 + ch + k[i] + w[i];
            const uint32_t S0 = ror(a, 2) ^ ror(a, 13) ^ ror(a, 22);
            const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const uint32_t t2 = S0 + maj;
            hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    static const char* hex = "0123456789abcdef";
    std::string out;
    for (uint32_t v : h)
        for (int i = 7; i >= 0; --i) out += hex[(v >> (i * 4)) & 0xF];
    return out;
}

std::string base64Encode(const std::string& in) {
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    size_t i = 0;
    for (; i + 2 < in.size(); i += 3) {
        const uint32_t n = (uint8_t(in[i]) << 16) | (uint8_t(in[i + 1]) << 8) | uint8_t(in[i + 2]);
        out += t[(n >> 18) & 63]; out += t[(n >> 12) & 63]; out += t[(n >> 6) & 63]; out += t[n & 63];
    }
    if (i + 1 == in.size()) {
        const uint32_t n = uint8_t(in[i]) << 16;
        out += t[(n >> 18) & 63]; out += t[(n >> 12) & 63]; out += "==";
    } else if (i + 2 == in.size()) {
        const uint32_t n = (uint8_t(in[i]) << 16) | (uint8_t(in[i + 1]) << 8);
        out += t[(n >> 18) & 63]; out += t[(n >> 12) & 63]; out += t[(n >> 6) & 63]; out += '=';
    }
    return out;
}

std::string webSocketAccept(const std::string& clientKey) {
    return base64Encode(sha1(clientKey + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"));
}

// ------------------------------------------------------------------ WebSocket frames

std::string encodeWsFrame(WsOpcode opcode, const std::string& payload, bool fin) {
    std::string f;
    f += static_cast<char>((fin ? 0x80 : 0x00) | static_cast<uint8_t>(opcode));
    const uint64_t n = payload.size();
    if (n < 126) {
        f += static_cast<char>(n);
    } else if (n <= 0xFFFF) {
        f += static_cast<char>(126);
        f += static_cast<char>((n >> 8) & 0xFF);
        f += static_cast<char>(n & 0xFF);
    } else {
        f += static_cast<char>(127);
        for (int i = 7; i >= 0; --i) f += static_cast<char>((n >> (i * 8)) & 0xFF);
    }
    f += payload;
    return f;
}

WsDecode decodeWsFrame(std::string& buf, WsFrame& out, size_t maxPayload, std::string* error) {
    auto fail = [&](const char* why) {
        if (error) *error = why;
        return WsDecode::Error;
    };
    if (buf.size() < 2) return WsDecode::NeedMore;
    const auto b0 = static_cast<uint8_t>(buf[0]);
    const auto b1 = static_cast<uint8_t>(buf[1]);
    if (b0 & 0x70) return fail("reserved bits set");
    const uint8_t op = b0 & 0x0F;
    if (op != 0 && op != 1 && op != 2 && op != 8 && op != 9 && op != 10) return fail("unknown opcode");
    if (!(b1 & 0x80)) return fail("client frames must be masked");
    uint64_t len = b1 & 0x7F;
    size_t pos = 2;
    if (len == 126) {
        if (buf.size() < 4) return WsDecode::NeedMore;
        len = (uint64_t(uint8_t(buf[2])) << 8) | uint8_t(buf[3]);
        pos = 4;
    } else if (len == 127) {
        if (buf.size() < 10) return WsDecode::NeedMore;
        len = 0;
        for (int i = 0; i < 8; ++i) len = (len << 8) | uint8_t(buf[2 + i]);
        pos = 10;
    }
    const bool control = op >= 8;
    if (control && (len > 125 || !(b0 & 0x80))) return fail("bad control frame");
    if (len > maxPayload) return fail("message too large");
    if (buf.size() < pos + 4 + len) return WsDecode::NeedMore;
    const char* mask = buf.data() + pos;
    pos += 4;
    out.fin = (b0 & 0x80) != 0;
    out.opcode = static_cast<WsOpcode>(op);
    out.payload.assign(buf.data() + pos, static_cast<size_t>(len));
    for (size_t i = 0; i < out.payload.size(); ++i) out.payload[i] ^= mask[i % 4];
    buf.erase(0, pos + static_cast<size_t>(len));
    return WsDecode::Frame;
}

// ------------------------------------------------------------------ OSC

namespace {

bool readPaddedString(const uint8_t* d, size_t size, size_t& pos, std::string& out) {
    const size_t start = pos;
    while (pos < size && d[pos] != 0) ++pos;
    if (pos >= size) return false;
    out.assign(reinterpret_cast<const char*>(d + start), pos - start);
    pos = (pos + 4) & ~size_t(3);  // skip the terminator and padding
    return pos <= size;
}

uint32_t readU32(const uint8_t* d) {
    return (uint32_t(d[0]) << 24) | (uint32_t(d[1]) << 16) | (uint32_t(d[2]) << 8) | uint32_t(d[3]);
}

void writePaddedString(std::string& out, const std::string& s) {
    out += s;
    out += '\0';
    while (out.size() % 4) out += '\0';
}

void writeU32(std::string& out, uint32_t v) {
    for (int i = 3; i >= 0; --i) out += static_cast<char>((v >> (i * 8)) & 0xFF);
}

}  // namespace

bool parseOscPacket(const uint8_t* d, size_t size, std::vector<OscMessage>& out, int depth) {
    if (size < 4 || size % 4 != 0 || depth > 8) return false;
    if (size >= 8 && std::memcmp(d, "#bundle", 8) == 0) {
        size_t pos = 16;  // "#bundle\0" + 8-byte time tag
        if (size < pos) return false;
        while (pos < size) {
            if (pos + 4 > size) return false;
            const uint32_t n = readU32(d + pos);
            pos += 4;
            if (n > size - pos) return false;
            if (!parseOscPacket(d + pos, n, out, depth + 1)) return false;
            pos += n;
        }
        return true;
    }
    OscMessage m;
    size_t pos = 0;
    if (!readPaddedString(d, size, pos, m.address) || m.address.empty() || m.address[0] != '/') return false;
    std::string tags;
    if (pos < size) {
        if (!readPaddedString(d, size, pos, tags)) return false;
        if (tags.empty() || tags[0] != ',') return false;
    }
    for (size_t i = 1; i < tags.size(); ++i) {
        switch (tags[i]) {
            case 'i':
                if (pos + 4 > size) return false;
                m.args.emplace_back(static_cast<int32_t>(readU32(d + pos)));
                pos += 4;
                break;
            case 'f': {
                if (pos + 4 > size) return false;
                const uint32_t bits = readU32(d + pos);
                float f;
                std::memcpy(&f, &bits, 4);
                m.args.emplace_back(f);
                pos += 4;
                break;
            }
            case 'd': {
                if (pos + 8 > size) return false;
                const uint64_t bits = (uint64_t(readU32(d + pos)) << 32) | readU32(d + pos + 4);
                double v;
                std::memcpy(&v, &bits, 8);
                m.args.emplace_back(static_cast<float>(v));
                pos += 8;
                break;
            }
            case 'h': {
                if (pos + 8 > size) return false;
                const auto v = static_cast<int64_t>((uint64_t(readU32(d + pos)) << 32) | readU32(d + pos + 4));
                m.args.emplace_back(static_cast<int32_t>(std::clamp<int64_t>(v, INT32_MIN, INT32_MAX)));
                pos += 8;
                break;
            }
            case 's':
            case 'S': {
                std::string s;
                if (!readPaddedString(d, size, pos, s)) return false;
                m.args.emplace_back(std::move(s));
                break;
            }
            case 'b': {
                if (pos + 4 > size) return false;
                const uint32_t n = readU32(d + pos);
                pos += 4;
                if (n > size - pos) return false;
                pos += (n + 3) & ~uint32_t(3);
                if (pos > size) return false;
                break;  // blobs are not used by the API; skip
            }
            case 'T': m.args.emplace_back(true); break;
            case 'F': m.args.emplace_back(false); break;
            case 'N':
            case 'I': m.args.emplace_back(std::monostate{}); break;
            default: return false;
        }
    }
    out.push_back(std::move(m));
    return true;
}

std::string encodeOscMessage(const OscMessage& m) {
    std::string out;
    writePaddedString(out, m.address);
    std::string tags = ",";
    std::string body;
    for (const auto& a : m.args) {
        if (auto* i = std::get_if<int32_t>(&a)) {
            tags += 'i';
            writeU32(body, static_cast<uint32_t>(*i));
        } else if (auto* f = std::get_if<float>(&a)) {
            tags += 'f';
            uint32_t bits;
            std::memcpy(&bits, f, 4);
            writeU32(body, bits);
        } else if (auto* s = std::get_if<std::string>(&a)) {
            tags += 's';
            writePaddedString(body, *s);
        } else if (auto* b = std::get_if<bool>(&a)) {
            tags += *b ? 'T' : 'F';
        } else {
            tags += 'N';
        }
    }
    writePaddedString(out, tags);
    return out + body;
}

// ------------------------------------------------------------------ policy

bool isAcceptableHost(const std::string& hostHeader) {
    if (hostHeader.empty()) return false;
    std::string host = lower(hostHeader);
    if (host[0] == '[') {  // IPv6 literal, optionally with a port
        const size_t close = host.find(']');
        if (close == std::string::npos) return false;
        const std::string addr = host.substr(1, close - 1);
        return !addr.empty() && addr.find_first_not_of("0123456789abcdef:.") == std::string::npos;
    }
    const size_t colon = host.rfind(':');
    if (colon != std::string::npos) {
        const std::string port = host.substr(colon + 1);
        if (port.empty() || port.find_first_not_of("0123456789") != std::string::npos) return false;
        host = host.substr(0, colon);
    }
    if (host.empty()) return false;
    if (host == "localhost") return true;
    // IPv4 literal.
    if (host.find_first_not_of("0123456789.") == std::string::npos) {
        int parts = 0;
        size_t pos = 0;
        while (pos <= host.size()) {
            size_t dot = host.find('.', pos);
            if (dot == std::string::npos) dot = host.size();
            const std::string p = host.substr(pos, dot - pos);
            if (p.empty() || p.size() > 3 || std::stoi(p) > 255) return false;
            ++parts;
            pos = dot + 1;
        }
        return parts == 4;
    }
    // Bonjour names such as matthews-mac.local.
    const std::string suffix = ".local";
    return host.size() > suffix.size() && host.compare(host.size() - suffix.size(), suffix.size(), suffix) == 0 &&
           host.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-.") == std::string::npos;
}

bool constantTimeEquals(const std::string& a, const std::string& b) {
    if (a.empty() || a.size() != b.size()) return false;
    unsigned diff = 0;
    for (size_t i = 0; i < a.size(); ++i) diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    return diff == 0;
}

Admission admitApiConnection(const ConnectionInfo& c, const std::string& pairingToken) {
    if (!isAcceptableHost(c.host)) return Admission::BadHost;
    const bool tokenOk = !pairingToken.empty() && constantTimeEquals(c.token, pairingToken);
    if (!c.origin.empty()) {
        // A browser page. Pages Mainspring serves itself have the same origin
        // as the Host they connect to; any other page must hold the token.
        const std::string own = "http://" + lower(c.host);
        if (lower(c.origin) != own && !tokenOk) return Admission::BadOrigin;
    }
    if (!c.peerIsLoopback && !tokenOk) return Admission::NeedsToken;
    return Admission::Allowed;
}

std::string randomToken(size_t bytes) {
    std::random_device rd;
    static const char* hex = "0123456789abcdef";
    std::string out;
    for (size_t i = 0; i < bytes; ++i) {
        const auto b = static_cast<uint8_t>(rd() & 0xFF);
        out += hex[b >> 4];
        out += hex[b & 15];
    }
    return out;
}

}  // namespace mainspring::api
