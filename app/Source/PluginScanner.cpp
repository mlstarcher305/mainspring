// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginScanner.h"

namespace mainspring::app {

namespace {
const juce::Identifier kScanResult{"SCANRESULT"};
}

PluginScanner::PluginScanner(juce::AudioPluginFormatManager& formats, juce::File cacheFile)
    : formats_(formats), cacheFile_(std::move(cacheFile)) {
    if (auto xml = juce::parseXML(cacheFile_)) known_.recreateFromXml(*xml);
}

void PluginScanner::save() {
    cacheFile_.getParentDirectory().createDirectory();
    if (auto xml = known_.createXml()) xml->writeTo(cacheFile_);
}

bool PluginScanner::scanOne(juce::AudioPluginFormat& format, const juce::String& fileOrId, juce::String& error) {
    const auto out = juce::File::createTempFile(".xml");
    const auto self = juce::File::getSpecialLocation(juce::File::currentExecutableFile);

    juce::ChildProcess child;
    juce::StringArray cmd{self.getFullPathName(), "--scan-plugin", format.getName(), fileOrId, out.getFullPathName()};
    if (!child.start(cmd, 0)) {
        error = "could not start the scanning helper";
        return false;
    }
    if (!child.waitForProcessToFinish(timeoutMs)) {
        child.kill();
        out.deleteFile();
        error = "timed out";
        return false;
    }
    // A crashed helper may report exit code 0, so trust only a complete file.
    auto xml = juce::parseXML(out);
    out.deleteFile();
    if (!xml || !xml->hasTagName(kScanResult) || !xml->getBoolAttribute("complete")) {
        error = "crashed or failed while loading";
        return false;
    }
    int found = 0;
    for (auto* e : xml->getChildIterator()) {
        juce::PluginDescription d;
        if (d.loadFromXml(*e)) {
            known_.addType(d);
            ++found;
        }
    }
    if (found == 0) {
        error = xml->getStringAttribute("error", "no plugins inside");
        return false;
    }
    return true;
}

PluginScanner::Result PluginScanner::scan(const juce::StringArray& extraPaths, bool useDefaultFolders,
                                          const std::function<void(const juce::String&)>& progress,
                                          const std::function<bool()>& shouldStop) {
    Result r;
    for (auto* format : formats_.getFormats()) {
        juce::StringArray candidates;
        if (useDefaultFolders)
            candidates.addArray(format->searchPathsForPlugins(format->getDefaultLocationsToSearch(), true, true));
        for (const auto& p : extraPaths) {
            const juce::File f(p);
            if (format->fileMightContainThisPluginType(p))
                candidates.addIfNotAlreadyThere(p);
            else if (f.isDirectory())
                candidates.addArray(format->searchPathsForPlugins(juce::FileSearchPath(p), true, true));
        }
        candidates.removeDuplicates(false);

        for (const auto& id : candidates) {
            if (shouldStop && shouldStop()) return r;
            if (known_.getBlacklistedFiles().contains(id)) continue;
            if (known_.isListingUpToDate(id, *format)) continue;
            ++r.scanned;
            if (progress) progress("Scanning " + format->getName() + ": " + id);
            juce::String error;
            if (scanOne(*format, id, error)) {
                ++r.added;
            } else {
                known_.addToBlacklist(id);
                r.blocked.add(id);
                if (progress) progress("Blocked " + id + " (" + error + ")");
            }
        }
    }
    save();
    return r;
}

int runScannerChild(const juce::StringArray& args) {
    const int i = args.indexOf("--scan-plugin");
    if (i < 0 || args.size() < i + 4) return 2;
    const juce::String formatName = args[i + 1], id = args[i + 2];
    const juce::File out(args[i + 3]);

    juce::AudioPluginFormatManager formats;
    juce::addDefaultFormatsToManager(formats);
    juce::XmlElement result(kScanResult);
    for (auto* format : formats.getFormats()) {
        if (format->getName() != formatName) continue;
        juce::OwnedArray<juce::PluginDescription> found;
        format->findAllTypesForFile(found, id);
        for (auto* d : found) result.addChildElement(d->createXml().release());
        if (found.isEmpty()) result.setAttribute("error", "no plugins inside");
    }
    // Written last: if loading the plugin crashed, this never happens.
    result.setAttribute("complete", true);
    return result.writeTo(out) ? 0 : 1;
}

}  // namespace mainspring::app
