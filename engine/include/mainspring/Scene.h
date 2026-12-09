// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <memory>
#include <nlohmann/json_fwd.hpp>
#include <string>
#include <vector>

#include "mainspring/Engine.h"
#include "mainspring/Wav.h"

namespace mainspring {

// A scene is a small JSON description of clocks, tracks and timed commands.
// It is the spike-stage stand-in for a project file, and what the render
// tests and the command-line renderer work from. See docs/scene-format.md.
struct SceneCommand {
    double atSeconds = 0.0;
    Engine::Command command;
    bool resolveAtNextBar = false;
};

struct Scene {
    std::string name;
    double sampleRate = 48000.0;
    double seconds = 8.0;
    std::unique_ptr<Engine> engine;
    std::vector<SceneCommand> commands;
};

// Parses JSON text into a ready-to-prepare engine. Throws std::runtime_error
// with a readable message on bad input.
Scene loadScene(const std::string& jsonText);

// Pattern JSON shared by scenes and project files: "metronome" or
// {"lengthQuarters" | "lengthBars", "notes": [{"at", "pitch", "length", "velocity"}]}.
Pattern patternFromJson(const nlohmann::json& j, const Meter& meter);
nlohmann::json patternToJson(const Pattern& p);
Scene loadSceneFile(const std::string& path);

struct RenderOptions {
    int blockSize = 256;
    std::string soloTrack;  // empty: all tracks
    int numChannels = 2;
};

// Renders a scene offline from the start, faster than real time. The result
// is deterministic for a given scene and block size.
AudioData renderScene(Scene& scene, const RenderOptions& options = {});

struct AudioComparison {
    bool sameShape = true;
    double maxDifference = 0.0;
    size_t firstFrameOver = 0;  // first frame whose difference exceeds tolerance
    size_t framesOver = 0;
};

AudioComparison compareAudio(const AudioData& actual, const AudioData& expected, double tolerance);

// Sample positions where a signal starts after at least `minSilence` frames of
// (near) silence. Used to check that notes land where the clock math says.
std::vector<int64_t> findOnsets(const std::vector<float>& signal, float threshold = 1e-4f, int minSilence = 64);

}  // namespace mainspring
