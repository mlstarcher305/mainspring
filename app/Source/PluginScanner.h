// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_audio_processors/juce_audio_processors.h>

namespace mainspring::app {

// Finds plugins without letting a bad one crash the app.
//
// Every plugin file is opened by a separate copy of the Mainspring executable
// started with --scan-plugin. If that helper crashes, hangs or writes nothing,
// the plugin goes on a block list and is never loaded. Results are cached, so
// a plugin is only scanned again when its file changes.
class PluginScanner {
public:
    PluginScanner(juce::AudioPluginFormatManager& formats, juce::File cacheFile);

    struct Result {
        int scanned = 0;
        int added = 0;
        juce::StringArray blocked;  // plugins that crashed, hung or failed
    };

    // Scans default plugin folders (when `useDefaultFolders`) plus any extra
    // folders or plugin files. Safe to call from a background thread.
    Result scan(const juce::StringArray& extraPaths, bool useDefaultFolders,
                const std::function<void(const juce::String&)>& progress = {},
                const std::function<bool()>& shouldStop = {});

    juce::KnownPluginList& list() { return known_; }
    void save();

    // Seconds the helper may take for one plugin before it counts as hung.
    int timeoutMs = 30000;

private:
    bool scanOne(juce::AudioPluginFormat& format, const juce::String& fileOrId, juce::String& error);

    juce::AudioPluginFormatManager& formats_;
    juce::File cacheFile_;
    juce::KnownPluginList known_;
};

// Entry point for the helper process: Mainspring --scan-plugin FORMAT ID OUT.xml
int runScannerChild(const juce::StringArray& args);

}  // namespace mainspring::app
