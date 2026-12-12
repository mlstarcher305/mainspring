// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ClapFormat.h"

#if SIGNALBOX_WITH_CLAP
#include "signalbox/ClapModule.h"
#endif

namespace signalbox::app {

namespace {
// JUCE tells the plugins in one file apart by a number; CLAP by a text id.
int numberFor(const std::string& clapId) { return juce::String(clapId).hashCode() & 0x7fffffff; }
}  // namespace

void ClapFormat::findAllTypesForFile(juce::OwnedArray<juce::PluginDescription>& results, const juce::String& file) {
#if SIGNALBOX_WITH_CLAP
    if (!fileMightContainThisPluginType(file)) return;
    const auto scan = scanClapFile(file.toStdString());
    for (const auto& p : scan.plugins) {
        auto* d = results.add(new juce::PluginDescription());
        d->name = juce::String::fromUTF8(p.name.c_str());
        d->descriptiveName = juce::String::fromUTF8(p.description.c_str());
        d->pluginFormatName = kName;
        d->manufacturerName = juce::String::fromUTF8(p.vendor.c_str());
        d->version = p.version;
        d->fileOrIdentifier = file;
        d->lastFileModTime = juce::File(file).getLastModificationTime();
        d->lastInfoUpdateTime = juce::Time::getCurrentTime();
        d->uniqueId = d->deprecatedUid = numberFor(p.id);
        d->isInstrument = p.instrument;
        d->numInputChannels = p.instrument ? 0 : 2;
        d->numOutputChannels = 2;
        // CLAP features ("audio-effect", "delay", "stereo") become a category
        // in the shape the catalog already reads: "Fx|Delay".
        juce::StringArray parts{p.instrument ? "Instrument" : "Fx"};
        for (const auto& f : p.features) {
            const juce::String feature(f);
            if (feature == "audio-effect" || feature == "instrument" || feature == "stereo" || feature == "mono" ||
                feature == "note-effect" || feature == "surround" || feature == "ambisonic")
                continue;
            parts.add(feature.replaceCharacter('-', ' ').substring(0, 1).toUpperCase() + feature.replaceCharacter('-', ' ').substring(1));
        }
        d->category = parts.joinIntoString("|");
    }
#else
    juce::ignoreUnused(results, file);
#endif
}

bool ClapFormat::fileMightContainThisPluginType(const juce::String& file) {
    const juce::File f(file);
    return juce::File::isAbsolutePath(file) && f.hasFileExtension(".clap") && f.exists();
}

juce::String ClapFormat::getNameOfPluginFromIdentifier(const juce::String& file) {
    return juce::File(file).getFileNameWithoutExtension();
}

bool ClapFormat::pluginNeedsRescanning(const juce::PluginDescription& d) {
    return juce::File(d.fileOrIdentifier).getLastModificationTime() != d.lastFileModTime;
}

bool ClapFormat::doesPluginStillExist(const juce::PluginDescription& d) { return juce::File(d.fileOrIdentifier).exists(); }

juce::StringArray ClapFormat::searchPathsForPlugins(const juce::FileSearchPath& folders, bool, bool) {
    juce::StringArray out;
#if SIGNALBOX_WITH_CLAP
    std::vector<std::string> list;
    for (int i = 0; i < folders.getNumPaths(); ++i) list.push_back(folders[i].getFullPathName().toStdString());
    for (const auto& f : findClapFiles(list)) out.add(juce::String::fromUTF8(f.c_str()));
#else
    juce::ignoreUnused(folders);
#endif
    return out;
}

juce::FileSearchPath ClapFormat::getDefaultLocationsToSearch() {
    juce::FileSearchPath path;
#if SIGNALBOX_WITH_CLAP
    for (const auto& f : clapFolders()) path.add(juce::File(juce::String::fromUTF8(f.c_str())));
#endif
    return path;
}

std::string ClapFormat::clapIdOf(const juce::PluginDescription& d) {
#if SIGNALBOX_WITH_CLAP
    for (const auto& p : scanClapFile(d.fileOrIdentifier.toStdString()).plugins)
        if (numberFor(p.id) == d.uniqueId) return p.id;
#else
    juce::ignoreUnused(d);
#endif
    return {};
}

void ClapFormat::createPluginInstance(const juce::PluginDescription& d, double, int, PluginCreationCallback done) {
    // Never reached from a slot: the "plugin" slot loader runs CLAP plugins
    // in Signalbox's own host. Anything else that asks gets a plain answer.
    done(nullptr, d.name + " is a CLAP plugin, which Signalbox runs in its own CLAP host");
}

void addPluginFormats(juce::AudioPluginFormatManager& formats) {
    juce::addDefaultFormatsToManager(formats);
#if SIGNALBOX_WITH_CLAP
    formats.addFormat(std::make_unique<ClapFormat>());
#endif
}

}  // namespace signalbox::app
