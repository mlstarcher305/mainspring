// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "signalbox/Processor.h"

namespace signalbox {

struct FaustCompileResult {
    std::unique_ptr<Processor> processor;  // null on error
    std::string error;
    double compileSeconds = 0.0;
    // Problems that did not stop the module from loading, such as a sample
    // file that could not be found (it plays silence instead).
    std::vector<std::string> warnings;
    int voices = 0;  // polyphonic voices; 0 for a plain effect or source
};

struct FaustCompileOptions {
    // The .dsp file the code came from, if any. Sample files named in
    // soundfile() are looked up next to it first.
    std::string sourcePath;
    // Starting values for parameters, by label (for example "cutoff"). Values
    // are used as given, not clamped to the parameter's range.
    std::map<std::string, float> parameterValues;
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
//
// Instruments: a module that declares `declare options "[midi:on][nvoices:8]";`
// and has parameters named freq, gain and gate is played polyphonically from
// the track's MIDI notes, and its `effect = ...;` definition, if any, runs once
// after all voices. See docs/faust-modules.md.
//
// Time: a parameter whose label carries [signalbox:bpm] is set to the
// track's own tempo before every block, so tempo-synced modules follow their
// track's clock. [signalbox:playing] (0 or 1), [signalbox:beat] (position
// in quarter notes) and [signalbox:barbeat] (quarter notes since the last
// bar line) work the same way. The older [mainspring:...] spelling is still read.
//
// Samples: soundfile("name[url:{'kick.wav'}]", 2) loads WAV files (16/24-bit
// PCM or 32-bit float) next to the .dsp file, then in the folders given to
// setFaustSoundfilePaths(). A missing file plays silence and adds a warning.
FaustCompileResult compileFaust(const std::string& code, const std::string& name, double sampleRate);
FaustCompileResult compileFaust(const std::string& code, const std::string& name, double sampleRate,
                                const FaustCompileOptions& options);

// Where the Faust standard libraries are looked up. Defaults to the copy
// fetched at build time; the app points it at its bundled copy.
void setFaustLibrariesPath(const std::string& path);

// Folders searched for sample files after the .dsp file's own folder.
// Defaults to modules/samples next to the app, then the source tree's copy.
void setFaustSoundfilePaths(const std::vector<std::string>& paths);

}  // namespace signalbox
