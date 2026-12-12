// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Importer.h"

namespace signalbox::app {

namespace {

const TrackInfo* findTrack(const SessionState& st, const std::string& id) {
    for (const auto& t : st.tracks)
        if (t.id == id) return &t;
    return nullptr;
}

// Decodes any format JUCE reads into a 24-bit WAV next to the project.
juce::File toWav(const juce::File& source, const juce::File& folder, juce::String& error) {
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(source));
    if (!reader) {
        error = "can't read " + source.getFileName();
        return {};
    }
    folder.createDirectory();
    auto out = folder.getNonexistentChildFile(source.getFileNameWithoutExtension(), ".wav", false);
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(out);
    if (static_cast<juce::FileOutputStream*>(stream.get())->failedToOpen()) {
        error = "can't write " + out.getFullPathName();
        return {};
    }
    const int channels = static_cast<int>(juce::jlimit(1u, 2u, reader->numChannels));
    std::unique_ptr<juce::AudioFormatWriter> writer(
        wav.createWriterFor(stream, juce::AudioFormatWriterOptions{}
                                        .withSampleRate(reader->sampleRate)
                                        .withNumChannels(channels)
                                        .withBitsPerSample(24)));
    if (!writer || !writer->writeFromAudioReader(*reader, 0, reader->lengthInSamples)) {
        error = "can't convert " + source.getFileName();
        return {};
    }
    return out;
}

bool faustIsInstrument(const juce::File& f) {
    const auto text = f.loadFileAsString();
    return text.contains("[midi:on]") || text.contains("nvoices");
}

}  // namespace

bool Importer::isAudio(const juce::File& f) {
    return f.hasFileExtension("wav;aif;aiff;flac;ogg;mp3");
}

std::string Importer::import(const juce::File& file, const std::string& trackId, double seconds) {
    const auto st = session.state();
    const TrackInfo* track = findTrack(st, trackId);
    if (isFaust(file))
        return importItem(LibraryItem::module(file.getFileNameWithoutExtension(), file, "faust", faustIsInstrument(file)),
                          trackId, seconds);
    if (!isAudio(file)) {
        if (log) log("Signalbox can't import " + file.getFileName() + " (audio files and Faust .dsp files only).");
        return {};
    }
    juce::File wav = file;
    if (!file.hasFileExtension("wav")) {
        juce::String error;
        wav = toWav(file, folder, error);
        if (wav == juce::File()) {
            if (log) log("Import: " + error);
            return {};
        }
    }
    if (track && track->holdsType("midi") && !track->holdsType("audio")) {
        // A sound dropped on a MIDI track: the built-in sampler plays it across the keys.
        SlotSpec spec;
        spec.kind = "builtin";
        spec.name = "sampler";
        spec.path = wav.getFullPathName().toStdString();
        setSlot(trackId, Session::kInstrumentSlot, spec);
        if (log) log("Loaded " + file.getFileName() + " into the sampler on " + juce::String(track->name) + ".");
        return trackId;
    }
    session.beginEdit("Import audio");
    std::string target = trackId;
    if (!track || !track->holdsType("audio"))
        target = session.addTrack("audio", file.getFileNameWithoutExtension().toStdString(), track ? track->clock : std::string());
    const auto st2 = session.state();
    const TrackInfo* t = findTrack(st2, target);
    std::string error;
    const double quarter = t ? session.quarterAt(t->clock, std::max(0.0, seconds)) : 0.0;
    const auto clip = session.addAudioClip(target, wav.getFullPathName().toStdString(), quarter, error);
    session.endEdit();
    if (clip.empty()) {
        if (log) log("Import: " + juce::String(error));
        return {};
    }
    return target;
}

std::string Importer::importItem(const LibraryItem& item, const std::string& trackId, double seconds, int wanted) {
    juce::ignoreUnused(seconds);
    if (item.kind == LibraryItem::Kind::File) {
        if (isFaust(item.file))
            return importItem(LibraryItem::module(item.file.getFileNameWithoutExtension(), item.file, "faust",
                                                  faustIsInstrument(item.file)),
                              trackId, seconds, wanted);
        return import(item.file, trackId, seconds);
    }
    const auto st = session.state();
    const TrackInfo* track = findTrack(st, trackId);
    if (item.midiEffect) {
        // The end of the MIDI-effect chain, in front of the instrument.
        if (!track || !track->holdsType("midi")) {
            if (log) log(item.name + " is a MIDI effect: it goes on a MIDI track, in front of the instrument.");
            return {};
        }
        std::string error;
        if (!session.addMidiEffect(trackId, -1, item.spec, error)) {
            if (log) log("MIDI effects: " + juce::String(error));
            return {};
        }
        if (log) log("Loaded " + item.name + " as a MIDI effect.");
        return trackId;
    }
    std::string target = trackId;
    int slot = -1;
    if (track) {
        const int count = static_cast<int>(track->slots.size());
        if (wanted >= 0 && wanted < count && (wanted == Session::kInstrumentSlot) == item.instrument &&
            (!item.instrument || track->holdsType("midi"))) {
            slot = wanted;
        } else if (item.instrument && track->holdsType("midi")) {
            slot = Session::kInstrumentSlot;
        } else if (!item.instrument && wanted >= count && wanted < Session::kMaxSlots) {
            slot = wanted;  // past the last slot: the chain grows
        } else if (!item.instrument) {
            for (int s = 1; s < count; ++s)
                if (track->slots[static_cast<size_t>(s)].spec.empty()) {
                    slot = s;
                    break;
                }
            // No gap: it goes on the end, as the chain has no fixed length.
            if (slot < 0 && count < Session::kMaxSlots) slot = std::max(1, count);
            if (slot < 0) {
                if (log) log(juce::String(track->name) + " has no room left for " + item.name + ".");
                return {};
            }
        }
    }
    if (slot < 0) {
        // No fitting place on that track: a new track that suits the item.
        target = session.addTrack(item.instrument ? "midi" : "audio", item.name.toStdString(),
                                  track ? track->clock : std::string());
        if (target.empty()) {
            if (log) log("Could not add a track for " + item.name + ".");
            return {};
        }
        slot = item.instrument ? Session::kInstrumentSlot : 1;
    }
    if (item.preset.isEmpty()) {
        setSlot(target, slot, item.spec);
    } else {
        // The sound and its values go in together, as one step to undo. The
        // values are kept with the slot, so they hold even while the sound
        // is still being built.
        DeviceCopy copy;
        copy.spec = item.spec;
        copy.params = item.presetValues;
        copy.instrument = item.instrument;
        std::string error;
        session.beginEdit("Load " + item.name.toStdString());
        setSlot(target, slot, item.spec);
        const bool ok = session.pasteDevice(target, slot, copy, error);
        session.endEdit();
        if (!ok && log) log("Preset: " + juce::String(error));
    }
    if (log) log("Loaded " + item.name + (item.instrument ? " as the instrument" : " as an effect") + ".");
    return target;
}

}  // namespace signalbox::app
