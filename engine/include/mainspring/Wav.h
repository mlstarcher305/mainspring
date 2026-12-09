// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <string>
#include <vector>

namespace mainspring {

// Plain multichannel audio held in memory, one vector per channel.
struct AudioData {
    double sampleRate = 48000.0;
    std::vector<std::vector<float>> channels;

    size_t numFrames() const { return channels.empty() ? 0 : channels[0].size(); }
};

// Writes a WAV file as 32-bit float (bits = 32) or 16-bit PCM (bits = 16).
// Returns false on I/O failure.
bool writeWav(const std::string& path, const AudioData& audio, int bits = 32);

// Reads 32-bit float or 16/24-bit PCM WAV. Returns false and sets `error`
// on failure.
bool readWav(const std::string& path, AudioData& audio, std::string& error);

}  // namespace mainspring
