// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "mainspring/Wav.h"

namespace mainspring {

// Time stretchers for one track's audio clips that follow its tempo.
//
// Built on the message thread with everything allocated up front; render()
// runs on the audio thread and never allocates. A voice follows one clip
// region; regions are told apart by a key that stays the same while the clip
// is not moved, so editing other clips doesn't restart the sound.
class StretchPool {
public:
    static constexpr int kVoices = 4;
    static constexpr double kMinRate = 0.125, kMaxRate = 8.0;

    StretchPool(double sampleRate, int maxBlockSize, int numChannels);
    ~StretchPool();
    StretchPool(const StretchPool&) = delete;
    StretchPool& operator=(const StretchPool&) = delete;

    // Audio thread. Call beginBlock, then render for each piece of each
    // stretched region in the block, then endBlock. Output covers source
    // frames [sourceStart, sourceEnd) squeezed or stretched into `frames`
    // output samples. Returns the channels, or nullptr when no voice is free.
    void beginBlock();
    const float* const* render(uint64_t key, const AudioData& source, double sourceStart, double sourceEnd, int frames);
    void endBlock();
    void releaseAll();  // the transport stopped: start fresh next time

    int numChannels() const { return channels_; }

private:
    struct Voice;
    void fill(const AudioData& source, int64_t start, int count);

    int channels_ = 2;
    int maxBlock_ = 0;
    int maxInput_ = 0;
    std::vector<std::unique_ptr<Voice>> voices_;
    std::vector<std::vector<float>> in_, out_;
    std::vector<float*> inPtrs_, outPtrs_;
};

}  // namespace mainspring
