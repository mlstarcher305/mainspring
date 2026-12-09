// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <memory>
#include <string>

#include "mainspring/Processor.h"

namespace mainspring {

struct FaustCompileResult {
    std::unique_ptr<Processor> processor;  // null on error
    std::string error;
    double compileSeconds = 0.0;
};

// Compiles Faust source code into a processor that can go in any slot.
//
// Safe to call from any thread except the audio thread (compiling takes
// milliseconds to seconds). The processor it returns is real-time safe.
// Faust's standard libraries (import("stdfaust.lib");) are available.
//
// A module with no inputs adds its output to the track (a sound source); a
// module with inputs processes the track's audio. Mono modules are applied to
// a mono mix and their output sent to both channels.
FaustCompileResult compileFaust(const std::string& code, const std::string& name, double sampleRate);

// Where the Faust standard libraries are looked up. Defaults to the copy
// fetched at build time; the app points it at its bundled copy.
void setFaustLibrariesPath(const std::string& path);

}  // namespace mainspring
