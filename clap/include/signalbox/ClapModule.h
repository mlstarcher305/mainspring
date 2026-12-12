// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "signalbox/Processor.h"

namespace signalbox {

// CLAP plugins (https://cleveraudio.org): instruments and effects in files
// ending in .clap. One file can hold several plugins, each with an id such
// as "com.example.reverb".
//
// What the host does: stereo (or mono) main input and output, notes and MIDI
// in, parameters with automation, saved state, reported latency, tempo and
// position. Not yet: the plugin's own window, extra buses (sidechain), note
// expression, and restarts a plugin asks for while it runs.

struct ClapPluginInfo {
    std::string id;
    std::string name;
    std::string vendor;
    std::string version;
    std::string description;
    std::vector<std::string> features;
    bool instrument = false;
};

struct ClapScan {
    std::vector<ClapPluginInfo> plugins;
    std::string error;  // why the file could not be read; empty when it could
};

// The plugins in one .clap file (on macOS, the .clap bundle folder).
ClapScan scanClapFile(const std::string& path);

// Where CLAP plugins are installed on this computer: the standard folders
// and those in $CLAP_PATH. Folders that do not exist are left out.
std::vector<std::string> clapFolders();

// Every .clap under the given folders, sorted.
std::vector<std::string> findClapFiles(const std::vector<std::string>& folders);

struct ClapLoadResult {
    std::unique_ptr<Processor> processor;
    std::string error;
};

// Loads one plugin from a file. An empty pluginId takes the file's first
// plugin. Call on the message thread.
ClapLoadResult loadClapPlugin(const std::string& path, const std::string& pluginId, double sampleRate, int maxBlockSize);

// Lets plugins that asked for a turn on the main thread have it. Call now
// and then from the message thread (a timer, or the host's idle loop).
void clapIdle();

}  // namespace signalbox
