// SPDX-License-Identifier: AGPL-3.0-or-later
// Reference render tests: each scene in tests/scenes is rendered offline and
// compared with tests/references/<scene>.wav. Any audible change to the engine
// shows up here. When a change is intended, regenerate the references with
//
//   MAINSPRING_UPDATE_REFERENCES=1 ctest -R engine.render
//
// and listen to the new files before committing them.
#include <doctest/doctest.h>

#include <cstdlib>
#include <filesystem>
#include <string>

#include "mainspring/Scene.h"

using namespace mainspring;
namespace fs = std::filesystem;

namespace {
// 16-bit references are about 3e-5 per step; allow a little more for
// floating point differences between machines.
constexpr double kTolerance = 2e-4;
}  // namespace

TEST_SUITE("render") {
    TEST_CASE("scenes match their reference renders") {
        const bool update = std::getenv("MAINSPRING_UPDATE_REFERENCES") != nullptr;
        int scenes = 0;
        for (const auto& entry : fs::directory_iterator(MAINSPRING_SCENES_DIR)) {
            if (entry.path().extension() != ".json") continue;
            ++scenes;
            const std::string name = entry.path().stem().string();
            const fs::path refPath = fs::path(MAINSPRING_REFERENCES_DIR) / (name + ".wav");
            Scene scene = loadSceneFile(entry.path().string());
            const AudioData audio = renderScene(scene);
            if (update) {
                REQUIRE(writeWav(refPath.string(), audio, 16));
                MESSAGE("updated reference " << refPath.string());
                continue;
            }
            AudioData ref;
            std::string err;
            INFO("scene " << name);
            REQUIRE_MESSAGE(readWav(refPath.string(), ref, err),
                            "no reference for " << name << " (" << err << "); run with MAINSPRING_UPDATE_REFERENCES=1");
            const auto r = compareAudio(audio, ref, kTolerance);
            INFO("max difference " << r.maxDifference << ", " << r.framesOver << " samples over tolerance, first at frame "
                                   << r.firstFrameOver << " (" << static_cast<double>(r.firstFrameOver) / ref.sampleRate
                                   << " s)");
            CHECK(r.sameShape);
            CHECK(r.framesOver == 0);
        }
        CHECK(scenes >= 3);
    }
}
