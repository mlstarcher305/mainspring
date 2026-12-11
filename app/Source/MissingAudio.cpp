// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "MissingAudio.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <map>
#include <memory>

#include "signalbox/SampleLibrary.h"
#include "signalbox/Session.h"

namespace signalbox::app {

namespace {

juce::String str(const std::string& s) { return juce::String::fromUTF8(s.c_str()); }

// Clips play WAV: anything else becomes a WAV in `folder` first.
juce::File asWav(const juce::File& source, const juce::File& folder, juce::String& error) {
    if (source.hasFileExtension("wav;wave")) return source;
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(source));
    if (!reader) {
        error = "can't read " + source.getFileName();
        return {};
    }
    folder.createDirectory();
    const auto target = folder.getNonexistentChildFile(source.getFileNameWithoutExtension(), ".wav", false);
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(target);
    if (static_cast<juce::FileOutputStream*>(stream.get())->failedToOpen()) {
        error = "can't write " + target.getFullPathName();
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
    return target;
}

struct Finder : std::enable_shared_from_this<Finder> {
    Session& session;
    SampleLibrary* library;
    juce::File convertFolder;
    std::function<void(const juce::String&)> log;
    std::unique_ptr<juce::AlertWindow> window;
    std::unique_ptr<juce::FileChooser> chooser;

    Finder(Session& s, SampleLibrary* l, juce::File f, std::function<void(const juce::String&)> lg)
        : session(s), library(l), convertFolder(std::move(f)), log(std::move(lg)) {}

    // Relinks each missing file to the first candidate that works.
    void relink(const std::function<std::vector<juce::File>(const std::string& file)>& candidatesFor,
                const juce::String& where) {
        int done = 0, total = 0;
        for (const auto& m : session.missingAudio()) {
            ++total;
            for (const auto& candidate : candidatesFor(m.file)) {
                juce::String error;
                const auto wav = asWav(candidate, convertFolder, error);
                if (wav == juce::File()) continue;
                std::string err;
                if (session.relinkAudio(m.file, wav.getFullPathName().toStdString(), err) >= 0) {
                    ++done;
                    break;
                }
            }
        }
        if (log)
            log(done == total ? "Found all " + juce::String(total) + " missing audio files " + where + "."
                              : "Found " + juce::String(done) + " of " + juce::String(total) + " missing audio files " +
                                    where + ". File > Find Missing Audio tries again.");
    }

    void fromLibrary() {
        relink(
            [this](const std::string& file) {
                std::vector<juce::File> out;
                if (library)
                    for (const auto& p : library->findByName(file)) out.emplace_back(str(p));
                return out;
            },
            "in the sample library");
    }

    void fromFolder() {
        chooser = std::make_unique<juce::FileChooser>("Where are the missing audio files?",
                                                      juce::File::getSpecialLocation(juce::File::userMusicDirectory));
        chooser->launchAsync(
            juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
            [self = shared_from_this()](const juce::FileChooser& fc) {
                const auto folder = fc.getResult();
                if (!folder.isDirectory()) return;
                // Every file in the folder (and below) with a name we look for.
                std::map<juce::String, std::vector<juce::File>> byName;
                for (const auto& m : self->session.missingAudio())
                    byName[juce::File(str(m.file)).getFileName().toLowerCase()];
                int seen = 0;
                for (const auto& entry : juce::RangedDirectoryIterator(folder, true, "*", juce::File::findFiles)) {
                    if (++seen > 500000) break;
                    const auto name = entry.getFile().getFileName().toLowerCase();
                    if (auto it = byName.find(name); it != byName.end()) it->second.push_back(entry.getFile());
                }
                self->relink(
                    [&byName](const std::string& file) { return byName[juce::File(str(file)).getFileName().toLowerCase()]; },
                    "in " + folder.getFileName());
            });
    }

    void ask(const std::vector<Session::MissingAudio>& missing) {
        int inLibrary = 0;
        juce::StringArray names;
        for (const auto& m : missing) {
            if (library && !library->findByName(m.file).empty()) ++inLibrary;
            if (names.size() < 4) names.add(juce::File(str(m.file)).getFileName());
        }
        if (static_cast<int>(missing.size()) > names.size())
            names.add("and " + juce::String(static_cast<int>(missing.size()) - names.size()) + " more");
        juce::String text = juce::String(static_cast<int>(missing.size())) +
                            (missing.size() == 1 ? " audio file this project uses can't be found: "
                                                 : " audio files this project uses can't be found: ") +
                            names.joinIntoString(", ") +
                            ".\n\nThe project is open; those clips stay silent until they are found again.";
        if (inLibrary > 0)
            text << "\n\nThe sample library has files with the same name"
                 << (inLibrary == static_cast<int>(missing.size()) ? " for all of them." : " for " + juce::String(inLibrary) + " of them.");
        window = std::make_unique<juce::AlertWindow>("Missing audio", text, juce::MessageBoxIconType::WarningIcon);
        if (inLibrary > 0) window->addButton("Use the library's", 1, juce::KeyPress(juce::KeyPress::returnKey));
        window->addButton("Look in a folder...", 2);
        window->addButton("Later", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        window->enterModalState(true, juce::ModalCallbackFunction::create([self = shared_from_this()](int r) {
            self->window.reset();
            if (r == 1) self->fromLibrary();
            else if (r == 2) self->fromFolder();
        }));
    }
};

}  // namespace

void findMissingAudio(Session& session, SampleLibrary* library, juce::File convertFolder,
                      std::function<void(const juce::String&)> log, bool quietWhenNone) {
    const auto missing = session.missingAudio();
    if (missing.empty()) {
        if (!quietWhenNone) juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "Missing audio",
                                                                   "Every audio file this project uses is where it should be.");
        return;
    }
    auto finder = std::make_shared<Finder>(session, library, std::move(convertFolder), std::move(log));
    finder->ask(missing);
}

}  // namespace signalbox::app
