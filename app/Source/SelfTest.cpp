// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Signalbox --self-test PLUGIN...
//
// The M2 done test, run headless in CI: scan the given plugins with the
// crash-safe scanner (with the crash test plugin armed), then put the same
// tempo-synced delay on two tracks with different clocks and check that each
// echo lands one eighth note later at its own track's tempo.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>

#include "ClapFormat.h"
#include "HostedPlugin.h"
#include "PluginCatalog.h"
#include "Importer.h"
#include "LibraryStore.h"
#include "PluginSandbox.h"
#include "PluginScanner.h"
#include "SelfTest.h"
#include "SlotLoaders.h"
#include "Widgets.h"
#include "signalbox/Session.h"
#include "signalbox/Engine.h"
#include "signalbox/Instruments.h"
#include "signalbox/Scene.h"

namespace signalbox::app {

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
                      const char* soloTrack, bool sandboxed = false) {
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
        std::unique_ptr<Processor> plugin;
        if (sandboxed) {
            std::string err;
            auto sb = SandboxedPlugin::create(delay, sr, block, err);
            if (!sb) {
                check(false, "load " + delay.name + " in its own process: " + juce::String(err));
                return {};
            }
            sb->setParameter(0, 1.0f);  // Mix: wet only
            sb->setParameter(1, 0.0f);  // Feedback: one echo per click
            plugin = std::move(sb);
        } else {
            juce::String err;
            auto instance = formats.createPluginInstance(delay, sr, block, err);
            if (!instance) {
                check(false, "load " + delay.name + ": " + err);
                return {};
            }
            setParameter(*instance, "Mix", 1.0f);       // wet only: we hear just the echo
            setParameter(*instance, "Feedback", 0.0f);  // one echo per click
            auto hostedPlugin = std::make_unique<HostedPlugin>(std::move(instance));
            if (juce::String(id) == soloTrack) hosted = hostedPlugin.get();
            plugin = std::move(hostedPlugin);
        }
        Track& added = engine.track(engine.addTrack(std::move(t)));
        added.insert(0).prepare(sr, block, 2);
        added.insert(0).requestSwap(std::move(plugin), 0.0);
    }
    engine.prepare(sr, block, 2);
    engine.play();
    OfflineRenderScope offline;  // faster than real time: no deadlines (and no flaky CI)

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

// Plugins in their own process (M11): same sound as in-process, state goes
// both ways, and a plugin that crashes or hangs costs only its own slot.
void runSandboxTests(juce::AudioPluginFormatManager& formats, const juce::PluginDescription& delay,
                     const std::vector<int64_t>& inProcessOnsets) {
#if JUCE_WINDOWS
    (void)formats;
    (void)delay;
    (void)inProcessOnsets;
#else
    std::printf("Plugins in their own process (M11)\n");
    const auto a = renderSolo(formats, delay, "A-click", true);
    check(!a.onsets.empty() && a.onsets == inProcessOnsets,
          "in its own process the delay sounds the same: echoes at the same samples as in-process");

    constexpr double sr = 48000.0;
    constexpr int block = 512;
    TimeInfo time;
    time.sampleRate = sr;
    time.playing = true;
    std::vector<float> l(block), r(block), inL(block), inR(block);
    auto fillInput = [&](int k) {
        for (int i = 0; i < block; ++i) inL[i] = inR[i] = std::sin(0.01f * static_cast<float>(i + k * block));
        l = inL;
        r = inR;
    };

    {
        std::string err;
        auto sb = SandboxedPlugin::create(delay, sr, block, err);
        check(sb != nullptr, "the delay loads in its own process" + (err.empty() ? juce::String() : ": " + juce::String(err)));
        if (sb) {
            juce::String loadError;
            HostedPlugin local(formats.createPluginInstance(delay, sr, block, loadError));
            local.setParameter(0, 0.25f);
            local.setParameter(1, 0.5f);
            const auto state = local.saveState();
            sb->loadState(state);
            check(!state.empty() && sb->saveState() == state, "plugin state set in its own process comes back unchanged");
            check(sb->parameters().size() == local.parameters().size() && sb->parameters()[0].id == local.parameters()[0].id,
                  "its parameters are listed the same way as in-process");
        }
    }

    auto failing = [&](const char* mode, int after) {
        setenv("SIGNALBOX_SYNC_DELAY_FAIL", (juce::String(mode) + ":" + juce::String(after)).toRawUTF8(), 1);
        std::string err;
        auto sb = SandboxedPlugin::create(delay, sr, block, err);
        unsetenv("SIGNALBOX_SYNC_DELAY_FAIL");
        return sb;
    };

    {
        auto sb = failing("crash", 10);
        check(sb != nullptr, "a delay armed to crash loads in its own process");
        if (sb) {
            // Run blocks at about the real-time rate: a crashing helper can
            // take longer than one block's deadline to exit, and the host
            // notices on a later block.
            bool passesThrough = false;
            const int blockMs = std::max(1, static_cast<int>(1000.0 * block / sr));
            for (int k = 0; k < 400; ++k) {
                fillInput(k);
                float* io[2] = {l.data(), r.data()};
                sb->process(io, 2, block, {}, time);
                passesThrough = l == inL && r == inR;
                if (k >= 39 && sb->failed()) break;
                juce::Thread::sleep(blockMs);
            }
            check(sb->failed(), "when the plugin crashes in its own process, Signalbox notices and keeps running");
            check(passesThrough, "after the crash the effect slot passes audio through unchanged");
        }
    }
    {
        // A shared CI machine can pause this thread for longer than the
        // deadline, so the timing check gets three tries; a host that ignores
        // its deadline fails all three.
        bool loaded = true, skipped = true;
        double bestWorstMs = 1e9;
        for (int attempt = 0; attempt < 3 && bestWorstMs >= 15.0; ++attempt) {
            auto sb = failing("hang", 5);
            if (!sb) {
                loaded = false;
                break;
            }
            double worstMs = 0;
            for (int k = 0; k < 200; ++k) {
                fillInput(k);
                float* io[2] = {l.data(), r.data()};
                const auto b0 = juce::Time::getMillisecondCounterHiRes();
                sb->process(io, 2, block, {}, time);
                worstMs = std::max(worstMs, juce::Time::getMillisecondCounterHiRes() - b0);
                if (k > 100 && sb->lateBlocks() > 0) break;
                juce::Thread::sleep(10);
            }
            skipped = skipped && sb->lateBlocks() > 0 && !sb->failed();
            bestWorstMs = std::min(bestWorstMs, worstMs);
        }
        check(loaded, "a delay armed to stall loads in its own process");
        if (loaded) {
            check(skipped, "a block the plugin answers late is skipped, and the plugin carries on");
            check(bestWorstMs < 15.0, "a stalled plugin holds up a block by at most its deadline (worst " + juce::String(bestWorstMs, 1) + " ms)");
        }
    }
#endif
}

// CLAP plugins come through the same scanner and the same "plugin" slot as
// VST3 and Audio Units (only when a .clap file was given to the self-test).
void runClapTests(PluginScanner& scanner, const juce::StringArray& paths) {
#if SIGNALBOX_WITH_CLAP
    juce::String file;
    for (const auto& p : paths)
        if (p.endsWithIgnoreCase(".clap")) file = p;
    if (file.isEmpty()) return;
    std::optional<juce::PluginDescription> gain, sine;
    for (const auto& d : scanner.list().getTypes())
        if (d.pluginFormatName == "CLAP" && d.fileOrIdentifier == file) (d.isInstrument ? sine : gain) = d;
    check(gain && sine, "the scanner finds both plugins in a CLAP file, in its helper process");
    if (!gain || !sine) return;
    check(gain->name == "Test Gain" && gain->manufacturerName == "Signalbox tests" && !gain->isInstrument,
          "a CLAP effect is listed with its name and maker");
    check(PluginCatalog::idOf(*gain) != PluginCatalog::idOf(*sine), "two plugins in one CLAP file get different ids");
    check(ClapFormat::clapIdOf(*sine) == "org.signalbox.test.sine", "a listed CLAP plugin leads back to its CLAP id");

    Session session;
    registerSlotLoaders(session, scanner.formats(), scanner);
    session.prepare(48000.0, 256, 0, 2);
    SlotSpec spec;
    spec.kind = "plugin";
    spec.pluginId = PluginCatalog::idOf(*gain).toStdString();
    session.setSlot("t2", 1, spec);
    std::vector<float> l(256), r(256);
    float* out[2] = {l.data(), r.data()};
    std::string loaded;
    for (int i = 0; i < 400 && loaded.empty(); ++i) {
        juce::Thread::sleep(2);
        session.process(nullptr, 0, out, 2, 256);
        session.idle();
        for (const auto& t : session.state().tracks)
            if (t.id == "t2" && t.slots.size() > 1) loaded = t.slots[1].loadedName;
    }
    check(loaded == "Test Gain", "a CLAP plugin loads into a plugin slot (loaded \"" + juce::String(loaded) + "\")");
#else
    juce::ignoreUnused(scanner, paths);
#endif
}

// Settings > Plugins: blocked plugins keep why, can be tried again, and the
// catalog (turned off, formats, folders, recents, presets) survives a restart.
void runCatalogTests(PluginScanner& scanner, const PluginScanner::Result& scan, const juce::PluginDescription& delay,
                     const juce::StringArray& paths) {
    juce::String crasher;
    for (const auto& b : scan.blocked)
        if (b.contains("Crash")) crasher = b;
    check(scan.reasons[crasher].contains("crashed"), "a blocked plugin records why: \"" + scan.reasons[crasher] + "\"");

    const auto again = scanner.retry({crasher});
    check(again.blocked.contains(crasher) && scanner.list().getBlacklistedFiles().contains(crasher),
          "trying a crashing plugin again blocks it again, and the app keeps running");
    const int before = scanner.list().getNumTypes();
    const auto redo = scanner.retry({delay.fileOrIdentifier});
    check(redo.blocked.isEmpty() && scanner.list().getNumTypes() == before,
          "trying a good plugin again keeps it in the list exactly once");

    const auto dir = juce::File::createTempFile("catalog");
    dir.createDirectory();
    const auto file = dir.getChildFile("plugins.json");
    {
        PluginCatalog c(file);
        c.setDisabled(PluginCatalog::idOf(delay), true);
        c.recordFailure(crasher, scan.reasons[crasher]);
        c.recordFailure(crasher, "crashed while loading");
        c.noteUsed("a");
        c.noteUsed(PluginCatalog::idOf(delay));
        c.setFormatOn("AudioUnit", false);
        c.addFolder("/tmp/my-plugins");
        c.setUseStandardFolders(false);
        check(c.savePreset(delay, "Slap back", "c3RhdGU="), "a preset saves");
    }
    PluginCatalog c(file);
    check(c.isDisabled(PluginCatalog::idOf(delay)) && !c.isListed(delay), "a turned-off plugin stays off after a restart");
    check(c.failureFor(crasher).attempts == 2 && c.failureFor(crasher).reason.contains("crashed"),
          "failure reasons and tries are kept");
    check(c.recent(5) == juce::StringArray{PluginCatalog::idOf(delay), "a"}, "recently used plugins are newest first");
    check(!c.isFormatOn("AudioUnit") && c.isFormatOn("VST3"), "formats turned off are kept");
    check(c.folders() == juce::StringArray{"/tmp/my-plugins"} && !c.useStandardFolders(), "scan folders are kept");
    const auto presets = c.presets(delay);
    check(presets.size() == 1 && presets[0].name == "Slap back" && PluginCatalog::loadPreset(presets[0].file) == "c3RhdGU=",
          "a saved preset lists and loads its state");
    check(PluginCatalog::categoryOf(delay).isNotEmpty(), "every plugin gets a category for grouping");
    dir.deleteRecursively();

    // Rescan everything, first with VST3 turned off: none of its plugins are checked.
    scanner.forgetAll();
    const auto skipped = scanner.scan(paths, false, {}, {}, {"VST3", "CLAP"});
    check(skipped.scanned == 0 && scanner.list().getNumTypes() == 0, "a scan with VST3 and CLAP turned off checks none of their plugins");
    const auto full = scanner.scan(paths, false);
    check(full.scanned > 0 && scanner.list().getNumTypes() > 0, "after forgetting everything, a scan finds the plugins again");
}

}  // namespace

// What a knob says and what typing into "Type a value..." means.
void runValueTextTests() {
    ParameterInfo cutoff{"cutoff", "Cutoff", 20.0f, 20000.0f, 1000.0f, {}};
    cutoff.unit = "Hz";
    cutoff.mid = 632.4555f;
    ControlSpec knob;
    knob.rangeFrom(cutoff);
    check(formatParameter(cutoff, 440.0) == "440 Hz" && formatParameter(cutoff, 2000.0) == "2.00 kHz",
          "a frequency reads in Hz, and in kHz from 1000 up");
    check(std::abs(parseControl(knob, "2 kHz") - 2000.0) < 1e-6 && std::abs(parseControl(knob, "440") - 440.0) < 1e-6 &&
              std::abs(parseControl(knob, "1.2k") - 1200.0) < 1e-6,
          "a typed frequency is taken in Hz, or in kHz with a k");
    ControlSpec pan;
    pan.target = "pan";
    pan.min = -1.0f;
    check(std::abs(parseControl(pan, "30 L") + 0.3) < 1e-6 && std::abs(parseControl(pan, "R45") - 0.45) < 1e-6 &&
              std::abs(parseControl(pan, "c")) < 1e-6 && !pan.skewed(),
          "a typed pan is a side and how far, or C");
    ParameterInfo threshold{"threshold", "Threshold", -60.0f, 0.0f, -18.0f, {}};
    threshold.unit = "dB";
    ControlSpec t;
    t.rangeFrom(threshold);
    check(formatParameter(threshold, -18.0) == "-18.0 dB", "a parameter in dB reads as that many dB");
    check(t.unit == "dB" && t.plain && formatControl(t, -18.0) == "-18.0 dB" && formatControl(t, 3.0) == "+3.0 dB",
          "a control pinned from a parameter in dB reads as that many dB");
    check(std::abs(parseControl(t, "-24 dB") + 24.0) < 1e-6 && !t.skewed(),
          "a typed threshold is that many dB, and its knob turns evenly");
}

// The library: drags carry items whole, drops land where they fit, and the
// store keeps favorites and tags.
void runLibraryTests(const juce::PluginDescription& delay) {
    const auto fx = LibraryItem::plugin(delay);
    juce::DragAndDropTarget::SourceDetails details(fx.toDrag(), nullptr, {});
    const auto back = LibraryItem::fromDrag(details);
    check(back && back->kind == LibraryItem::Kind::Plugin && back->spec.pluginId == fx.spec.pluginId && !back->instrument,
          "a plugin dragged from the library arrives as the same plugin");

    Session session;
    Importer importer{session, juce::File::getSpecialLocation(juce::File::tempDirectory),
                      [&](const std::string& t, int slot, const SlotSpec& spec) { session.setSlot(t, slot, spec); }, {}};
    const auto audio = session.addTrack("audio", "Audio");
    const auto onAudio = importer.importItem(fx, audio, 0.0);
    auto slotOf = [&](const std::string& track, int slot) {
        for (const auto& t : session.state().tracks)
            if (t.id == track && slot < static_cast<int>(t.slots.size())) return t.slots[static_cast<size_t>(slot)].spec;
        return SlotSpec{};
    };
    check(onAudio == audio && slotOf(audio, 1).pluginId == fx.spec.pluginId,
          "an effect dropped on a track takes its first free effect slot");
    importer.importItem(fx, audio, 0.0, 3);
    check(slotOf(audio, 3).pluginId == fx.spec.pluginId, "an effect dropped on a slot goes into that slot");
    const auto before = session.state().tracks.size();
    const auto synthTrack = importer.importItem(LibraryItem::builtin("synth", "Synth"), audio, 0.0);
    check(synthTrack != audio && session.state().tracks.size() == before + 1 && slotOf(synthTrack, 0).name == "synth",
          "an instrument dropped on an audio track makes a new MIDI track with it");
    const auto again = importer.importItem(LibraryItem::builtin("click", "Click"), synthTrack, 0.0);
    check(again == synthTrack && slotOf(synthTrack, 0).name == "click", "an instrument dropped on a MIDI track replaces its instrument");

    // A preset of a sound is an item of its own: it carries its values through a drag, and a drop sets them.
    auto synthItem = LibraryItem::builtin("synth", "Synth");
    synthItem.kind = LibraryItem::Kind::Module;
    synthItem.file = juce::File("/sounds/synth.dsp");
    const auto presetItem = LibraryItem::presetOf(synthItem, "Soft", {{"release", 0.75f}});
    juce::DragAndDropTarget::SourceDetails presetDrag(presetItem.toDrag(), nullptr, {});
    const auto presetBack = LibraryItem::fromDrag(presetDrag);
    check(presetBack && presetBack->preset == "Soft" && presetBack->presetValues.size() == 1 &&
              std::abs(presetBack->presetValues.at("release") - 0.75f) < 1e-6f && presetBack->key() != synthItem.key() &&
              presetBack->key() == presetItem.key(),
          "a preset dragged from the library arrives with its values, under a key of its own");
    // What a sound is, in a sentence, goes with it and is found by search, also for its presets.
    auto plate = LibraryItem::module("Plate", juce::File("/sounds/plate.dsp"), "faust", false);
    plate.about = "The dense, bright, even wash of a plate reverb.";
    juce::DragAndDropTarget::SourceDetails plateDrag(plate.toDrag(), nullptr, {});
    const auto plateBack = LibraryItem::fromDrag(plateDrag);
    check(plateBack && plateBack->about == plate.about && LibraryStore::get().matches(plate, "reverb") &&
              LibraryStore::get().matches(plate, "plate bright") && !LibraryStore::get().matches(plate, "guitar") &&
              LibraryStore::get().matches(LibraryItem::presetOf(plate, "Vocal plate", {}), "reverb vocal"),
          "a sound is found by what it is as well as by its name");
    const auto presetTrack = importer.importItem(*presetBack, synthTrack, 0.0);
    bool presetSet = false;
    for (const auto& p : session.parameters(presetTrack, 0))
        if (p.info.id == "release") presetSet = std::abs(p.value - 0.75f) < 1e-4f;
    check(presetTrack == synthTrack && slotOf(synthTrack, 0).name == "synth" && presetSet,
          "a preset dropped on a track loads its sound and sets its values");

    const auto file = juce::File::createTempFile(".json");
    {
        LibraryStore store(file);
        store.setFavorite(fx, true);
        store.addTag(fx, "Delays");
        store.noteUsed(fx);
    }
    LibraryStore reread(file);
    check(reread.isFavorite(fx.key()) && reread.tagsOf(fx.key()).contains("Delays") && reread.favorites().size() == 1 &&
              reread.recent().size() == 1 && reread.matches(fx, "delays sync"),
          "favorites, tags and recents are saved and searchable");
    file.deleteFile();

    // The sounds used lately, for the foot of the add menus: effects and instruments apart, newest first, presets left out.
    const auto usedFile = juce::File::createTempFile(".json");
    {
        LibraryStore store(usedFile);
        const auto echo = LibraryItem::module("Echo", juce::File("/sounds/echo.dsp"), "faust", false);
        const auto keys = LibraryItem::module("Keys", juce::File("/sounds/keys.dsp"), "faust", true);
        store.noteUsed(echo);
        juce::Thread::sleep(3);
        store.noteUsed(keys);
        juce::Thread::sleep(3);
        store.noteUsed(LibraryItem::presetOf(plate, "Vocal plate", {}));
        juce::Thread::sleep(3);
        store.noteUsed(plate);
        juce::Thread::sleep(3);
        store.noteUsed(LibraryItem::fromFile(juce::File("/sounds/hit.wav")));
        const auto effects = store.recentModules(false, 5), instruments = store.recentModules(true, 5);
        check(effects.size() == 2 && effects[0].name == "Plate" && effects[1].name == "Echo" && instruments.size() == 1 &&
                  instruments[0].name == "Keys" && store.recentModules(false, 1).size() == 1,
              "the sounds used lately are listed newest first, effects and instruments apart, without presets or files");
    }
    usedFile.deleteFile();
}

int runSelfTest(const juce::StringArray& args) {
    const int i = args.indexOf("--self-test");
    juce::StringArray paths;
    for (int k = i + 1; k < args.size(); ++k) paths.add(args[k]);

    std::printf("Signalbox self-test: plugin hosting (M2)\n");
#if JUCE_WINDOWS
    _putenv_s("SIGNALBOX_CRASH_TEST_PLUGIN", "1");
#else
    setenv("SIGNALBOX_CRASH_TEST_PLUGIN", "1", 1);
#endif

    juce::AudioPluginFormatManager formats;
    addPluginFormats(formats);
    const auto cache = juce::File::createTempFile(".xml");
    PluginScanner scanner(formats, cache);
    const auto result = scanner.scan(paths, false, [](const juce::String& s) { std::printf("  %s\n", s.toRawUTF8()); });
    cache.deleteFile();

    std::optional<juce::PluginDescription> delay;
    for (const auto& d : scanner.list().getTypes())  // getTypes() returns a copy
        if (d.name == "Signalbox Sync Delay") delay = d;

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

    runClapTests(scanner, paths);
    runSandboxTests(formats, delayDesc, a.onsets);
    runCatalogTests(scanner, result, delayDesc, paths);
    runLibraryTests(delayDesc);
    runValueTextTests();

    std::printf("%s (%d failure%s)\n", failures ? "SELF-TEST FAILED" : "SELF-TEST PASSED", failures,
                failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}

}  // namespace signalbox::app
