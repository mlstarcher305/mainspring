// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// mainspring-render: render a scene file to a WAV file offline.
//
//   mainspring-render SCENE.json OUT.wav [--solo TRACK] [--block N] [--bits 16|32]
//   mainspring-render SCENE.json --compare REFERENCE.wav [--tolerance T]

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>

#include "mainspring/Scene.h"

using namespace mainspring;

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr,
                     "usage: mainspring-render SCENE.json OUT.wav [--solo TRACK] [--block N] [--bits 16|32]\n"
                     "       mainspring-render SCENE.json --compare REFERENCE.wav [--tolerance T]\n");
        return 2;
    }
    std::string scenePath = argv[1], outPath, comparePath, solo;
    int block = 256, bits = 32;
    double tolerance = 2e-4;
    for (int i = 2; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) { std::fprintf(stderr, "missing value after %s\n", a.c_str()); std::exit(2); }
            return argv[++i];
        };
        if (a == "--solo") solo = next();
        else if (a == "--block") block = std::atoi(next().c_str());
        else if (a == "--bits") bits = std::atoi(next().c_str());
        else if (a == "--compare") comparePath = next();
        else if (a == "--tolerance") tolerance = std::atof(next().c_str());
        else outPath = a;
    }
    try {
        Scene scene = loadSceneFile(scenePath);
        RenderOptions opt;
        opt.blockSize = block;
        opt.soloTrack = solo;
        AudioData audio = renderScene(scene, opt);
        if (!comparePath.empty()) {
            AudioData ref;
            std::string err;
            if (!readWav(comparePath, ref, err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 1; }
            const auto r = compareAudio(audio, ref, tolerance);
            if (!r.sameShape) { std::printf("FAIL: length, channels or sample rate differ\n"); return 1; }
            std::printf("%s: max difference %.6g, %zu samples over %.3g (first at frame %zu)\n",
                        r.framesOver ? "FAIL" : "PASS", r.maxDifference, r.framesOver, tolerance, r.firstFrameOver);
            return r.framesOver ? 1 : 0;
        }
        if (outPath.empty()) { std::fprintf(stderr, "no output file given\n"); return 2; }
        if (!writeWav(outPath, audio, bits)) { std::fprintf(stderr, "cannot write %s\n", outPath.c_str()); return 1; }
        std::printf("wrote %s (%.2f s)\n", outPath.c_str(), static_cast<double>(audio.numFrames()) / audio.sampleRate);
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}
