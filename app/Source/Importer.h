// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_audio_formats/juce_audio_formats.h>
#include <string>

#include "LibraryItem.h"
#include "signalbox/Session.h"

namespace signalbox::app {

// Brings a file from the browser or the desktop into the project.
//
// Audio (wav, aiff, flac, ogg, mp3 where the system can decode it) becomes a
// clip at `seconds` on the track, or on a new audio track when the track
// can't hold audio or none is given. Anything but WAV is converted to a WAV
// in `folder` first (the project's audio folder, or the unsaved-recordings
// folder). A Faust .dsp loads as the instrument of a MIDI track when it is
// an instrument ([midi:on] or nvoices), else into the track's first free
// effect slot. Everything goes through the Session, so it can be undone.
struct Importer {
    Session& session;
    juce::File folder;
    std::function<void(const std::string& track, int slot, const SlotSpec&)> setSlot;
    std::function<void(const juce::String&)> log;

    // The track it went to ("" when it failed).
    std::string import(const juce::File& file, const std::string& track, double seconds);

    // A library item: files go through import(); plugins, sound modules and
    // built-in instruments load into `slot` when it is given (>= 0) and fits,
    // else an instrument becomes the instrument of a MIDI track and an effect
    // takes the track's first free effect slot. When the track can't take it
    // (or none is given), a new track that suits it is made. Returns the
    // track it went to ("" when it failed).
    std::string importItem(const LibraryItem& item, const std::string& track, double seconds, int slot = -1);

    static bool isAudio(const juce::File& f);
    static bool isFaust(const juce::File& f) { return f.hasFileExtension("dsp"); }
    static bool canImport(const juce::File& f) { return isAudio(f) || isFaust(f); }
    static juce::String audioPattern() { return "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3"; }
};

}  // namespace signalbox::app
