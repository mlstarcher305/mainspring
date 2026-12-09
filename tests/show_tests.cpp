// Performance mode: preloading the next project, and show-safe.
// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <random>
#include <thread>

#include "signalbox/Instruments.h"
#include "signalbox/Session.h"

using namespace signalbox;
namespace fs = std::filesystem;

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 256;

fs::path tempDir(const std::string& name) {
    auto p = fs::temp_directory_path() / ("signalbox-show-" + name + "-" + std::to_string(std::random_device{}()));
    fs::create_directories(p);
    return p;
}

std::atomic<int> loads{0};

void registerSlow(Session& s) {
    s.registerSlotLoader("slow", [](const SlotSpec&, double, int) {
        std::this_thread::sleep_for(std::chrono::milliseconds(80));
        ++loads;
        SlotLoadResult r;
        r.processor = std::make_unique<ClickInstrument>();
        return r;
    });
}

// Saves a project whose MIDI track's instrument comes from the slow loader.
fs::path saveSong(const std::string& name) {
    Session s;
    s.prepare(kRate, kBlock, 0, 2);
    registerSlow(s);
    SlotSpec spec;
    spec.kind = "slow";
    REQUIRE(s.setSlot(s.state().tracks[1].id, 0, spec));
    const fs::path dir = tempDir(name) / (name + ".signalbox");
    std::string error;
    REQUIRE_MESSAGE(s.save(dir.string(), error), error);
    return dir;
}

bool slotReady(Session& s) {
    const auto st = s.state();
    return !st.tracks[1].slots[0].loading && st.tracks[1].slots[0].loadedName == "click";
}

}  // namespace

TEST_SUITE("show") {
    TEST_CASE("a preloaded project opens with its slots already loaded") {
        const fs::path song = saveSong("second");
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        registerSlow(s);
        std::string error;
        loads = 0;
        REQUIRE_MESSAGE(s.preload(song.string(), error), error);
        auto info = s.preloadInfo();
        CHECK(info.slots == 1);
        CHECK_FALSE(info.ready);
        for (int i = 0; i < 400 && !s.preloadInfo().ready; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            s.idle();
        }
        info = s.preloadInfo();
        REQUIRE(info.ready);
        CHECK(info.slotsReady == info.slots);
        CHECK(loads == 1);

        REQUIRE_MESSAGE(s.open(song.string(), error), error);
        CHECK(slotReady(s));  // no waiting: the processor came from the preload
        CHECK(loads == 1);
        CHECK(s.preloadInfo().path.empty());
    }

    TEST_CASE("opening another project drops the preload; a changed file is read again") {
        const fs::path a = saveSong("a");
        const fs::path b = saveSong("b");
        Session s;
        s.prepare(kRate, kBlock, 0, 2);
        registerSlow(s);
        std::string error;
        loads = 0;
        REQUIRE(s.preload(a.string(), error));
        REQUIRE(s.open(b.string(), error));
        CHECK(s.preloadInfo().path.empty());
        CHECK_FALSE(slotReady(s));  // b loads the normal way
        for (int i = 0; i < 400 && !slotReady(s); ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            s.idle();
        }
        CHECK(slotReady(s));

        CHECK_FALSE(s.preload((a.parent_path() / "missing").string(), error));
        CHECK(s.preloadInfo().path.empty());
    }

    TEST_CASE("show-safe is a flag front ends read, announced once per change") {
        Session s;
        int shows = 0;
        s.addListener([&](const SessionEvent& e) {
            if (e.kind == SessionEvent::Kind::Show) ++shows;
        });
        CHECK_FALSE(s.showSafe());
        s.setShowSafe(true);
        s.setShowSafe(true);
        CHECK(s.showSafe());
        s.setShowSafe(false);
        CHECK(shows == 2);
    }
}
