// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Mainspring --self-test PLUGIN...
//
// The M2 done test, run headless in CI: scan the given plugins with the
// crash-safe scanner (with the crash test plugin armed), then put the same
// tempo-synced delay on two tracks with different clocks and check that each
// echo lands one eighth note later at its own track's tempo.
#include <cstdio>
#include <cstdlib>
#include <optional>

#include "HostedPlugin.h"
#include "PluginScanner.h"
#include "SelfTest.h"
#include "mainspring/Engine.h"
#include "mainspring/Instruments.h"
#include "mainspring/Scene.h"

namespace mainspring::app {

namespace {

int failures = 0;

void check(bool ok, const juce::String& what) {
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
    std::fflush(stdout);
    if (!ok) ++failures;
}

void setParameter(juce::AudioPluginInstance& p, const juce::String& name, float normalised) {
    for (auto* param : p.getParameters())
        if (param->getName(64) == name) param->setValueNotifyingHost(normalised);
}

struct SoloResult {
    std::vector<int64_t> onsets;
    double minBpm = 0, maxBpm = 0;
};

SoloResult renderSolo(juce::AudioPluginFormatManager& formats, const juce::PluginDescription& delay,
                      const char* soloTrack) {
    constexpr double sr = 48000.0;
    constexpr int block = 512;
    Engine engine;
    const int a = engine.addClock("A", Clock(sr, 120, {4, 4}));
    const int b = engine.addClock("B", Clock(sr, 90, {7, 8}));
    HostedPlugin* hosted = nullptr;
    for (auto [id, clock] : {std::pair{"A-click", a}, std::pair{"B-click", b}}) {
        auto t = std::make_unique<Track>(id, clock, Pattern::metronome(engine.clock(clock).meter()));
        t->setInitialInstrument(std::make_unique<ClickInstrument>());
        t->pan.store(0.0f);
        t->muted.store(juce::String(id) != soloTrack);
        juce::String err;
        auto instance = formats.createPluginInstance(delay, sr, block, err);
        if (!instance) {
            check(false, "load " + delay.name + ": " + err);
            return {};
        }
        setParameter(*instance, "Mix", 1.0f);       // wet only: we hear just the echo
        setParameter(*instance, "Feedback", 0.0f);  // one echo per click
        auto plugin = std::make_unique<HostedPlugin>(std::move(instance));
        if (juce::String(id) == soloTrack) hosted = plugin.get();
        Track& added = engine.track(engine.addTrack(std::move(t)));
        added.insert(0).prepare(sr, block, 2);
        added.insert(0).requestSwap(std::move(plugin), 0.0);
    }
    engine.prepare(sr, block, 2);
    engine.play();

    const int total = static_cast<int>(4 * sr);
    std::vector<float> left(total), right(total);
    for (int pos = 0; pos < total; pos += block) {
        float* out[2] = {left.data() + pos, right.data() + pos};
        engine.process(out, 2, std::min(block, total - pos));
    }
    SoloResult r;
    for (int i = 0; i < total; ++i) left[i] = std::max(std::abs(left[i]), std::abs(right[i]));
    r.onsets = findOnsets(left);
    if (hosted) {
        r.minBpm = hosted->minBpmSent();
        r.maxBpm = hosted->maxBpmSent();
    }
    engine.stop();
    float* none[2] = {left.data(), right.data()};
    engine.process(none, 2, block);
    engine.collectGarbage();
    return r;
}

std::vector<int64_t> grid(int64_t start, int64_t step, int64_t end) {
    std::vector<int64_t> v;
    for (int64_t s = start; s < end; s += step) v.push_back(s);
    return v;
}

}  // namespace

int runSelfTest(const juce::StringArray& args) {
    const int i = args.indexOf("--self-test");
    juce::StringArray paths;
    for (int k = i + 1; k < args.size(); ++k) paths.add(args[k]);

    std::printf("Mainspring self-test: plugin hosting (M2)\n");
#if JUCE_WINDOWS
    _putenv_s("MAINSPRING_CRASH_TEST_PLUGIN", "1");
#else
    setenv("MAINSPRING_CRASH_TEST_PLUGIN", "1", 1);
#endif

    juce::AudioPluginFormatManager formats;
    juce::addDefaultFormatsToManager(formats);
    const auto cache = juce::File::createTempFile(".xml");
    PluginScanner scanner(formats, cache);
    const auto result = scanner.scan(paths, false, [](const juce::String& s) { std::printf("  %s\n", s.toRawUTF8()); });
    cache.deleteFile();

    std::optional<juce::PluginDescription> delay;
    for (const auto& d : scanner.list().getTypes())  // getTypes() returns a copy
        if (d.name == "Mainspring Sync Delay") delay = d;

    bool crasherBlocked = false;
    for (const auto& b : result.blocked) crasherBlocked = crasherBlocked || b.contains("Crash");
    check(crasherBlocked, "a plugin that crashes during scanning is blocked, and the app keeps running");
    check(delay.has_value(), "the tempo-synced test delay is found by the scanner");
    if (!delay) return 1;
    const auto delayDesc = *delay;

    // A at 120 BPM: an eighth is 12000 samples at 48 kHz. B at 90 BPM: 16000.
    const auto a = renderSolo(formats, delayDesc, "A-click");
    check(a.onsets == grid(12000, 24000, 4 * 48000), "track A (120 BPM, 4/4): echoes land 12000 samples after each click");
    check(a.minBpm == 120.0 && a.maxBpm == 120.0,
          "the plugin on track A was told 120 BPM in every block (saw " + juce::String(a.minBpm) + " to " +
              juce::String(a.maxBpm) + ")");

    const auto b = renderSolo(formats, delayDesc, "B-click");
    check(b.onsets == grid(16000, 16000, 4 * 48000), "track B (90 BPM, 7/8): echoes land 16000 samples after each click");
    check(b.minBpm == 90.0 && b.maxBpm == 90.0,
          "the plugin on track B was told 90 BPM in every block (saw " + juce::String(b.minBpm) + " to " +
              juce::String(b.maxBpm) + ")");

    std::printf("%s (%d failure%s)\n", failures ? "SELF-TEST FAILED" : "SELF-TEST PASSED", failures,
                failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}

}  // namespace mainspring::app
