// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>

namespace signalbox {
class Session;
class SampleLibrary;
}  // namespace signalbox

namespace signalbox::app {

// A project whose audio files moved opens with those clips silent. This asks
// the user once what to do: find the files in the sample library (same name,
// same size first), look in a folder they pick, or leave it for later
// (File > Find Missing Audio asks again). Files that aren't WAV are converted
// into `convertFolder` first, since clips play WAV.
//
// `quietWhenNone`: say nothing when nothing is missing (on open); otherwise
// say so (from the menu).
void findMissingAudio(Session& session, SampleLibrary* library, juce::File convertFolder,
                      std::function<void(const juce::String&)> log, bool quietWhenNone);

}  // namespace signalbox::app
