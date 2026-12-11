// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <atomic>
#include <functional>
#include <juce_audio_processors/juce_audio_processors.h>

namespace signalbox::app {

// Finds plugins without letting a bad one crash the app.
//
// Plugins are opened by a separate copy of the Signalbox executable started
// with --scan-plugins, which works through a batch and records when it starts
// and finishes each plugin. If the helper crashes or hangs, the plugin it was
// on goes on a block list and a fresh helper carries on with the rest. Results
// are cached, so a plugin is only scanned again when its file changes.
class PluginScanner {
public:
    PluginScanner(juce::AudioPluginFormatManager& formats, juce::File cacheFile);

    struct Result {
        int scanned = 0;
        int added = 0;
        juce::StringArray blocked;  // plugins that crashed, hung or failed
        juce::StringPairArray reasons;  // blocked plugin -> why ("crashed while loading", ...)
        int removed = 0;                // plugins whose files are gone, dropped from the list
    };

    // Scans the default plugin locations (when `useDefaultFolders`, which for
    // Audio Units means every installed Audio Unit) plus extra folders or
    // plugin files. Safe to call from a background thread.
    // `skipFormats` names formats to leave out ("VST3", "AudioUnit").
    Result scan(const juce::StringArray& extraPaths, bool useDefaultFolders,
                const std::function<void(const juce::String&)>& progress = {},
                const std::function<bool()>& shouldStop = {}, const juce::StringArray& skipFormats = {});

    // Where a format looks by default on this computer (empty for Audio
    // Units, which macOS lists from its component registry, not folders).
    static juce::StringArray defaultFolders(juce::AudioPluginFormat& format);
    juce::AudioPluginFormatManager& formats() { return formats_; }

    // Scans just these plugin files (or Audio Unit ids) again, taking them off
    // the block list first. A plugin that still fails goes back on it.
    Result retry(const juce::StringArray& ids, const std::function<void(const juce::String&)>& progress = {},
                 const std::function<bool()>& shouldStop = {});

    // Forgets every scanned plugin and every block, so the next scan checks
    // everything from scratch.
    void forgetAll();

    juce::KnownPluginList& list() { return known_; }
    void save();

    // How long the helper may spend on one plugin before it counts as hung.
    int timeoutMs = 30000;
    // How many plugins one helper process scans before a fresh one starts.
    int batchSize = 50;
    // How many helper processes run at once.
    int parallelHelpers = juce::jlimit(1, 6, juce::SystemStats::getNumCpus() / 2);

private:
    // Scans `todo` with several helpers at once and blocks what fails.
    void scanList(juce::AudioPluginFormat& format, const juce::StringArray& todo, Result& r,
                  const std::function<void(const juce::String&)>& progress, const std::function<bool()>& shouldStop);
    // Scans `ids` in as few helper processes as possible. Returns the ids that
    // crashed, hung or held no plugins, with why.
    juce::StringPairArray scanBatch(juce::AudioPluginFormat& format, const juce::StringArray& ids, Result& result,
                                const std::function<void(const juce::String&)>& progress,
                                const std::function<bool()>& shouldStop, std::atomic<int>& checked, int total);

    juce::AudioPluginFormatManager& formats_;
    juce::File cacheFile_;
    juce::KnownPluginList known_;
};

// Entry point for the helper process: Signalbox --scan-plugins FORMAT LIST.txt OUT.txt
int runScannerChild(const juce::StringArray& args);

}  // namespace signalbox::app
