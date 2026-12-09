// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A compact FLAC encoder: STREAMINFO, fixed-blocksize frames, independent
// channels, fixed predictors of order 0..4 and partitioned Rice coding
// (method 1, 5-bit parameters). Format reference: RFC 9639.
#include "mainspring/Flac.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <random>
#include <vector>

namespace mainspring {

namespace {

constexpr int kBlock = 4096;

class BitWriter {
public:
    void bits(uint64_t value, int n) {
        for (int i = n - 1; i >= 0; --i) bit(static_cast<int>((value >> i) & 1u));
    }
    void bit(int b) {
        cur_ = static_cast<uint8_t>((cur_ << 1) | (b & 1));
        if (++used_ == 8) {
            out_.push_back(cur_);
            cur_ = 0;
            used_ = 0;
        }
    }
    void signedBits(int64_t value, int n) { bits(static_cast<uint64_t>(value) & ((n == 64) ? ~0ull : ((1ull << n) - 1)), n); }
    void unary(uint32_t zeros) {
        // Fast path for long runs.
        while (zeros >= 8 && used_ == 0) {
            out_.push_back(0);
            zeros -= 8;
        }
        for (uint32_t i = 0; i < zeros; ++i) bit(0);
        bit(1);
    }
    void alignZero() {
        while (used_ != 0) bit(0);
    }
    std::vector<uint8_t>& bytes() { return out_; }

private:
    std::vector<uint8_t> out_;
    uint8_t cur_ = 0;
    int used_ = 0;
};

uint8_t crc8(const uint8_t* d, size_t n) {
    uint8_t crc = 0;
    for (size_t i = 0; i < n; ++i) {
        crc ^= d[i];
        for (int b = 0; b < 8; ++b) crc = static_cast<uint8_t>((crc & 0x80) ? (crc << 1) ^ 0x07 : crc << 1);
    }
    return crc;
}

uint16_t crc16(const uint8_t* d, size_t n) {
    uint16_t crc = 0;
    for (size_t i = 0; i < n; ++i) {
        crc ^= static_cast<uint16_t>(d[i] << 8);
        for (int b = 0; b < 8; ++b) crc = static_cast<uint16_t>((crc & 0x8000) ? (crc << 1) ^ 0x8005 : crc << 1);
    }
    return crc;
}

// UTF-8 style coding of the frame number (RFC 9639 section 9.1.5).
void writeCodedNumber(std::vector<uint8_t>& out, uint64_t v) {
    if (v < 0x80) {
        out.push_back(static_cast<uint8_t>(v));
        return;
    }
    int n = 2;
    while (n < 7 && v >= (1ull << (5 * n + 1))) ++n;
    const uint8_t lead = static_cast<uint8_t>((0xFF00u >> n) & 0xFF);
    out.push_back(static_cast<uint8_t>(lead | (v >> (6 * (n - 1)))));
    for (int i = n - 2; i >= 0; --i) out.push_back(static_cast<uint8_t>(0x80 | ((v >> (6 * i)) & 0x3F)));
}

uint32_t fold(int64_t r) { return static_cast<uint32_t>(r >= 0 ? r * 2 : -r * 2 - 1); }

void residuals(const int32_t* x, int n, int order, std::vector<int64_t>& r) {
    r.resize(static_cast<size_t>(n - order));
    for (int i = order; i < n; ++i) {
        int64_t e;
        switch (order) {
            case 0: e = x[i]; break;
            case 1: e = int64_t(x[i]) - x[i - 1]; break;
            case 2: e = int64_t(x[i]) - 2 * int64_t(x[i - 1]) + x[i - 2]; break;
            case 3: e = int64_t(x[i]) - 3 * int64_t(x[i - 1]) + 3 * int64_t(x[i - 2]) - x[i - 3]; break;
            default:
                e = int64_t(x[i]) - 4 * int64_t(x[i - 1]) + 6 * int64_t(x[i - 2]) - 4 * int64_t(x[i - 3]) + x[i - 4];
        }
        r[static_cast<size_t>(i - order)] = e;
    }
}

uint64_t riceCost(const std::vector<int64_t>& r, int k) {
    uint64_t bits = 0;
    for (auto e : r) bits += (fold(e) >> k) + 1 + k;
    return bits;
}

int bestRice(const std::vector<int64_t>& r, uint64_t* cost) {
    uint64_t sum = 0;
    for (auto e : r) sum += fold(e);
    const double mean = r.empty() ? 0.0 : double(sum) / double(r.size());
    int guess = mean > 1 ? static_cast<int>(std::log2(mean)) : 0;
    int best = 0;
    uint64_t bestCost = ~0ull;
    for (int k = std::max(0, guess - 2); k <= std::min(30, guess + 2); ++k) {
        const uint64_t c = riceCost(r, k);
        if (c < bestCost) {
            bestCost = c;
            best = k;
        }
    }
    if (cost) *cost = bestCost;
    return best;
}

void writeSubframe(BitWriter& w, const int32_t* x, int n, int bps) {
    bool constant = true;
    for (int i = 1; i < n && constant; ++i) constant = x[i] == x[0];
    if (constant) {
        w.bits(0, 1);
        w.bits(0, 6);  // CONSTANT
        w.bits(0, 1);
        w.signedBits(x[0], bps);
        return;
    }
    std::vector<int64_t> r, bestR;
    int bestOrder = 0, bestK = 0;
    uint64_t bestBits = ~0ull;
    for (int order = 0; order <= 4 && order < n; ++order) {
        residuals(x, n, order, r);
        uint64_t cost = 0;
        const int k = bestRice(r, &cost);
        cost += static_cast<uint64_t>(order) * bps;
        if (cost < bestBits) {
            bestBits = cost;
            bestOrder = order;
            bestK = k;
            bestR = r;
        }
    }
    if (bestBits >= static_cast<uint64_t>(n) * bps) {  // noise: store it verbatim
        w.bits(0, 1);
        w.bits(1, 6);  // VERBATIM
        w.bits(0, 1);
        for (int i = 0; i < n; ++i) w.signedBits(x[i], bps);
        return;
    }
    w.bits(0, 1);
    w.bits(0b001000 | bestOrder, 6);  // FIXED
    w.bits(0, 1);
    for (int i = 0; i < bestOrder; ++i) w.signedBits(x[i], bps);
    w.bits(1, 2);  // Rice coding, 5-bit parameters
    w.bits(0, 4);  // partition order 0
    w.bits(static_cast<uint64_t>(bestK), 5);
    for (auto e : bestR) {
        const uint32_t u = fold(e);
        w.unary(u >> bestK);
        if (bestK) w.bits(u & ((1u << bestK) - 1), bestK);
    }
}

}  // namespace

int32_t floatToPcm(float sample, int bits, float dither) {
    const double scale = double(1 << (bits - 1));
    double v = std::clamp(double(sample), -1.0, 1.0) * scale + dither;
    v = std::round(v);
    return static_cast<int32_t>(std::clamp(v, -scale, scale - 1));
}

bool writeFlac(const std::string& path, const AudioData& audio, int bits, std::string& error) {
    if (bits != 16 && bits != 24) {
        error = "FLAC export supports 16 or 24 bits";
        return false;
    }
    const int channels = static_cast<int>(audio.channels.size());
    if (channels < 1 || channels > 8) {
        error = "FLAC needs 1 to 8 channels";
        return false;
    }
    const uint64_t frames = audio.numFrames();
    const uint32_t rate = static_cast<uint32_t>(std::lround(audio.sampleRate));
    if (rate == 0 || rate > 655350) {
        error = "unsupported sample rate";
        return false;
    }
    std::unique_ptr<FILE, int (*)(FILE*)> f(std::fopen(path.c_str(), "wb"), &std::fclose);
    if (!f) {
        error = "cannot write " + path;
        return false;
    }

    // Header and STREAMINFO.
    BitWriter h;
    for (char c : std::string("fLaC")) h.bits(static_cast<uint8_t>(c), 8);
    h.bits(1, 1);   // last metadata block
    h.bits(0, 7);   // STREAMINFO
    h.bits(34, 24);
    h.bits(kBlock, 16);
    h.bits(kBlock, 16);
    h.bits(0, 24);  // min frame size unknown
    h.bits(0, 24);  // max frame size unknown
    h.bits(rate, 20);
    h.bits(static_cast<uint64_t>(channels - 1), 3);
    h.bits(static_cast<uint64_t>(bits - 1), 5);
    h.bits(frames, 36);
    for (int i = 0; i < 16; ++i) h.bits(0, 8);  // MD5 unknown
    auto& hb = h.bytes();
    if (std::fwrite(hb.data(), 1, hb.size(), f.get()) != hb.size()) {
        error = "write failed";
        return false;
    }

    std::mt19937 rng(0x5eed);
    std::uniform_real_distribution<float> uni(-0.5f, 0.5f);
    std::vector<std::vector<int32_t>> pcm(static_cast<size_t>(channels), std::vector<int32_t>(kBlock));
    uint64_t frameNumber = 0;
    for (uint64_t pos = 0; pos < frames; pos += kBlock, ++frameNumber) {
        const int n = static_cast<int>(std::min<uint64_t>(kBlock, frames - pos));
        for (int c = 0; c < channels; ++c)
            for (int i = 0; i < n; ++i) {
                const float d = bits == 16 ? uni(rng) + uni(rng) : 0.0f;  // TPDF dither for 16-bit
                pcm[static_cast<size_t>(c)][static_cast<size_t>(i)] =
                    floatToPcm(audio.channels[static_cast<size_t>(c)][pos + static_cast<uint64_t>(i)], bits, d);
            }
        std::vector<uint8_t> frame;
        frame.push_back(0xFF);
        frame.push_back(0xF8);  // sync, fixed block size
        const bool full = n == kBlock;
        const uint8_t sizeCode = full ? 0b1100 : 0b0111;
        frame.push_back(static_cast<uint8_t>((sizeCode << 4) | 0b0000));  // sample rate from STREAMINFO
        frame.push_back(static_cast<uint8_t>(((channels - 1) << 4) | (0b000 << 1)));  // bits from STREAMINFO
        writeCodedNumber(frame, frameNumber);
        if (!full) {
            frame.push_back(static_cast<uint8_t>((n - 1) >> 8));
            frame.push_back(static_cast<uint8_t>((n - 1) & 0xFF));
        }
        frame.push_back(crc8(frame.data(), frame.size()));
        BitWriter w;
        for (int c = 0; c < channels; ++c) writeSubframe(w, pcm[static_cast<size_t>(c)].data(), n, bits);
        w.alignZero();
        frame.insert(frame.end(), w.bytes().begin(), w.bytes().end());
        const uint16_t crc = crc16(frame.data(), frame.size());
        frame.push_back(static_cast<uint8_t>(crc >> 8));
        frame.push_back(static_cast<uint8_t>(crc & 0xFF));
        if (std::fwrite(frame.data(), 1, frame.size(), f.get()) != frame.size()) {
            error = "write failed";
            return false;
        }
    }
    return true;
}

}  // namespace mainspring
