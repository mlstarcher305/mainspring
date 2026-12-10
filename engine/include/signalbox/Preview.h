// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <atomic>
#include <memory>
#include <mutex>
#include <string>

#include "signalbox/Retire.h"
#include "signalbox/Wav.h"

namespace signalbox {

class StretchPool;

// Auditions one sound at a time (the sample browser's preview), mixed into
// the first two outputs after everything else, whether or not the transport
// runs. Starting a new sound fades the old one out.
class Preview {
public:
    struct Options {
        double speed = 1.0;    // source seconds per second (tempo sync: project bpm / sample bpm)
        bool keepPitch = true; // time-stretch instead of varispeed when speed != 1
        bool loop = false;
        float gain = 0.7f;
        double startSeconds = 0.0;
    };
    struct State {
        bool playing = false;
        std::string name;      // what the front end called it (usually the path)
        double seconds = 0.0;  // position in the source
        double length = 0.0;   // source seconds
        double speed = 1.0;
        bool loop = false;
    };

    Preview();
    ~Preview();
    Preview(const Preview&) = delete;
    Preview& operator=(const Preview&) = delete;

    // Message thread, with audio stopped.
    void prepare(double sampleRate, int maxBlockSize);

    // Message thread.
    void play(std::shared_ptr<const AudioData> audio, const std::string& name, const Options& options);
    void stop();
    // Changes the speed of the sound playing (the project tempo moved).
    void setSpeed(double speed);
    State state() const;
    void collect();  // frees finished sounds; call now and then

    // Audio thread: adds the preview to outputs 0 and 1 (or 0 alone).
    void process(float* const* out, int numOutputs, int numFrames);

private:
    struct Voice;
    void renderVoice(Voice& v, float* const* out, int numOutputs, int numFrames, uint64_t key);

    double sampleRate_ = 48000.0;
    int maxBlock_ = 512;
    std::unique_ptr<StretchPool> stretch_;
    std::atomic<Voice*> current_{nullptr};
    std::atomic<Voice*> fading_{nullptr};
    AudioEpoch epoch_;
    RetireList retired_{epoch_};
    mutable std::mutex mutex_;  // message-thread callers
    uint64_t nextKey_ = 1;
};

}  // namespace signalbox
