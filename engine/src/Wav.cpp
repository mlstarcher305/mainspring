// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "mainspring/Wav.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>

namespace mainspring {

namespace {
void put16(std::ofstream& f, uint16_t v) { f.put(static_cast<char>(v & 0xFF)); f.put(static_cast<char>(v >> 8)); }
void put32(std::ofstream& f, uint32_t v) {
    for (int i = 0; i < 4; ++i) f.put(static_cast<char>((v >> (8 * i)) & 0xFF));
}
uint32_t le32(const unsigned char* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24); }
uint16_t le16(const unsigned char* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
}  // namespace

bool writeWav(const std::string& path, const AudioData& audio, int bits) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    const bool pcm16 = bits == 16;
    const uint32_t bytesPer = pcm16 ? 2u : 4u;
    const auto ch = static_cast<uint16_t>(audio.channels.size());
    const auto frames = static_cast<uint32_t>(audio.numFrames());
    const uint32_t dataBytes = frames * ch * bytesPer;
    f.write("RIFF", 4);
    put32(f, 36 + dataBytes);
    f.write("WAVE", 4);
    f.write("fmt ", 4);
    put32(f, 16);
    put16(f, pcm16 ? 1 : 3);  // PCM or IEEE float
    put16(f, ch);
    put32(f, static_cast<uint32_t>(audio.sampleRate));
    put32(f, static_cast<uint32_t>(audio.sampleRate) * ch * bytesPer);
    put16(f, static_cast<uint16_t>(ch * bytesPer));
    put16(f, pcm16 ? 16 : 32);
    f.write("data", 4);
    put32(f, dataBytes);
    if (pcm16) {
        std::vector<int16_t> pcm(static_cast<size_t>(frames) * ch);
        for (uint32_t i = 0; i < frames; ++i)
            for (uint16_t c = 0; c < ch; ++c) {
                const float v = std::clamp(audio.channels[c][i], -1.0f, 1.0f);
                pcm[static_cast<size_t>(i) * ch + c] = static_cast<int16_t>(std::lrint(v * 32767.0f));
            }
        f.write(reinterpret_cast<const char*>(pcm.data()), static_cast<std::streamsize>(dataBytes));
        return static_cast<bool>(f);
    }
    std::vector<float> interleaved(static_cast<size_t>(frames) * ch);
    for (uint32_t i = 0; i < frames; ++i)
        for (uint16_t c = 0; c < ch; ++c) interleaved[static_cast<size_t>(i) * ch + c] = audio.channels[c][i];
    f.write(reinterpret_cast<const char*>(interleaved.data()), static_cast<std::streamsize>(dataBytes));
    return static_cast<bool>(f);
}

bool readWav(const std::string& path, AudioData& audio, std::string& error) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { error = "cannot open " + path; return false; }
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (bytes.size() < 12 || std::memcmp(bytes.data(), "RIFF", 4) != 0 || std::memcmp(bytes.data() + 8, "WAVE", 4) != 0) {
        error = "not a WAV file";
        return false;
    }
    uint16_t format = 0, ch = 0, bits = 0;
    uint32_t rate = 0;
    const unsigned char* data = nullptr;
    uint32_t dataSize = 0;
    size_t pos = 12;
    while (pos + 8 <= bytes.size()) {
        const unsigned char* chunk = bytes.data() + pos;
        const uint32_t size = le32(chunk + 4);
        if (pos + 8 + size > bytes.size()) break;
        if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= 16) {
            format = le16(chunk + 8);
            ch = le16(chunk + 10);
            rate = le32(chunk + 12);
            bits = le16(chunk + 22);
            if (format == 0xFFFE && size >= 40) format = le16(chunk + 32);
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            data = chunk + 8;
            dataSize = size;
        }
        pos += 8 + size + (size & 1);
    }
    if (!data || ch == 0) { error = "missing fmt or data chunk"; return false; }
    const int bytesPerSample = bits / 8;
    if (!((format == 3 && bits == 32) || (format == 1 && (bits == 16 || bits == 24)))) {
        error = "unsupported WAV format";
        return false;
    }
    const size_t frames = dataSize / (static_cast<size_t>(bytesPerSample) * ch);
    audio.sampleRate = rate;
    audio.channels.assign(ch, std::vector<float>(frames));
    for (size_t i = 0; i < frames; ++i) {
        for (uint16_t c = 0; c < ch; ++c) {
            const unsigned char* p = data + (i * ch + c) * bytesPerSample;
            float v = 0.0f;
            if (format == 3) {
                uint32_t u = le32(p);
                std::memcpy(&v, &u, 4);
            } else if (bits == 16) {
                v = static_cast<int16_t>(le16(p)) / 32768.0f;
            } else {
                int32_t s = (p[0] << 8) | (p[1] << 16) | (p[2] << 24);
                v = static_cast<float>(s >> 8) / 8388608.0f;
            }
            audio.channels[c][i] = v;
        }
    }
    return true;
}

}  // namespace mainspring
