// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginScanner.h"

#include <atomic>
#include <thread>

namespace mainspring::app {

namespace {
// The helper writes one line per step, flushed as it goes, so the parent can
// tell exactly which plugin it was on if it dies:
//   BEGIN <id>    DESC <one-line XML>    END <id>
const juce::String kBegin = "BEGIN\t", kDesc = "DESC\t", kEnd = "END\t";
}  // namespace

PluginScanner::PluginScanner(juce::AudioPluginFormatManager& formats, juce::File cacheFile)
    : formats_(formats), cacheFile_(std::move(cacheFile)) {
    if (auto xml = juce::parseXML(cacheFile_)) known_.recreateFromXml(*xml);
}

void PluginScanner::save() {
    cacheFile_.getParentDirectory().createDirectory();
    if (auto xml = known_.createXml()) xml->writeTo(cacheFile_);
}

juce::StringArray PluginScanner::scanBatch(juce::AudioPluginFormat& format, const juce::StringArray& ids,
                                           Result& result, const std::function<void(const juce::String&)>& progress,
                                           const std::function<bool()>& shouldStop, std::atomic<int>& checked,
                                           int total) {
    juce::StringArray failed;
    const auto self = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
    int next = 0;
    while (next < ids.size()) {
        if (shouldStop && shouldStop()) break;
        juce::StringArray batch;
        for (int i = next; i < juce::jmin(ids.size(), next + batchSize); ++i) batch.add(ids[i]);
        const auto listFile = juce::File::createTempFile(".txt");
        const auto outFile = juce::File::createTempFile(".txt");
        listFile.replaceWithText(batch.joinIntoString("\n"));
        outFile.create();

        juce::ChildProcess child;
        const juce::StringArray cmd{self.getFullPathName(), "--scan-plugins", format.getName(),
                                    listFile.getFullPathName(), outFile.getFullPathName()};
        if (!child.start(cmd, 0)) {
            for (const auto& id : batch) failed.add(id);
            listFile.deleteFile();
            outFile.deleteFile();
            break;
        }

        // Watch the helper's progress; a plugin that takes too long is hung.
        auto lastProgress = juce::Time::getMillisecondCounter();
        juce::int64 lastSize = 0;
        bool hung = false;
        while (child.isRunning()) {
            juce::Thread::sleep(20);
            const auto size = outFile.getSize();
            if (size != lastSize) {
                lastSize = size;
                lastProgress = juce::Time::getMillisecondCounter();
            } else if (juce::Time::getMillisecondCounter() - lastProgress > static_cast<juce::uint32>(timeoutMs)) {
                child.kill();
                hung = true;
                break;
            }
            if (shouldStop && shouldStop()) {
                child.kill();
                break;
            }
        }

        // Read what got done.
        juce::StringArray lines;
        outFile.readLines(lines);
        listFile.deleteFile();
        outFile.deleteFile();
        juce::String current;
        int completed = 0, foundHere = 0;
        for (const auto& line : lines) {
            if (line.startsWith(kBegin)) {
                current = line.fromFirstOccurrenceOf(kBegin, false, false);
                foundHere = 0;
            } else if (line.startsWith(kDesc)) {
                if (auto xml = juce::parseXML(line.fromFirstOccurrenceOf(kDesc, false, false))) {
                    juce::PluginDescription d;
                    if (d.loadFromXml(*xml)) {
                        known_.addType(d);
                        ++result.added;
                        ++foundHere;
                    }
                }
            } else if (line.startsWith(kEnd)) {
                const auto id = line.fromFirstOccurrenceOf(kEnd, false, false);
                if (foundHere == 0) failed.add(id);  // loaded, but no plugins inside
                current.clear();
                ++completed;
            }
        }
        result.scanned += completed;
        next += completed;
        checked.fetch_add(completed);
        if (completed < batch.size()) {
            // The helper died or hung part-way. Block the plugin it was on and
            // carry on with the next one in a fresh helper.
            if (shouldStop && shouldStop()) break;
            const auto culprit = current.isNotEmpty() ? current : batch[completed];
            failed.add(culprit);
            ++result.scanned;
            ++next;
            checked.fetch_add(1);
            if (progress) progress("Blocked " + culprit + (hung ? " (hung while loading)" : " (crashed while loading)"));
        }
        if (progress) progress(format.getName() + ": " + juce::String(checked.load()) + " of " + juce::String(total) + " checked");
    }
    return failed;
}

PluginScanner::Result PluginScanner::scan(const juce::StringArray& extraPaths, bool useDefaultFolders,
                                          const std::function<void(const juce::String&)>& progress,
                                          const std::function<bool()>& shouldStop) {
    Result r;
    for (auto* format : formats_.getFormats()) {
        // Audio Units are found by asking macOS, not by looking in folders:
        // their "search" lists every installed Audio Unit whatever folder it
        // is given. So they are only included when scanning everything.
        const bool folderBased = format->getName() != "AudioUnit";
        juce::StringArray candidates;
        if (useDefaultFolders)
            candidates.addArray(format->searchPathsForPlugins(format->getDefaultLocationsToSearch(), true, true));
        if (folderBased) {
            for (const auto& p : extraPaths) {
                const juce::File f(p);
                if (format->fileMightContainThisPluginType(p))
                    candidates.add(p);
                else if (f.isDirectory())
                    candidates.addArray(format->searchPathsForPlugins(juce::FileSearchPath(p), true, true));
            }
        }
        candidates.removeDuplicates(false);

        juce::StringArray todo;
        for (const auto& id : candidates)
            if (!known_.getBlacklistedFiles().contains(id) && !known_.isListingUpToDate(id, *format)) todo.add(id);
        if (todo.isEmpty()) continue;
        if (progress) progress(format->getName() + ": " + juce::String(todo.size()) + " to check");

        // Several helpers at once, each on its own share of the list. Loading
        // a plugin mostly waits on disk and the OS, so this scales well.
        const int helpers = juce::jlimit(1, juce::jmax(1, parallelHelpers), (todo.size() + 7) / 8);
        std::vector<juce::StringArray> shares(static_cast<size_t>(helpers));
        for (int i = 0; i < todo.size(); ++i) shares[static_cast<size_t>(i % helpers)].add(todo[i]);
        std::vector<Result> results(static_cast<size_t>(helpers));
        std::vector<juce::StringArray> failed(static_cast<size_t>(helpers));
        std::atomic<int> checked{0};
        std::vector<std::thread> threads;
        for (int h = 0; h < helpers; ++h)
            threads.emplace_back([&, h] {
                failed[static_cast<size_t>(h)] = scanBatch(*format, shares[static_cast<size_t>(h)],
                                                           results[static_cast<size_t>(h)], progress, shouldStop,
                                                           checked, todo.size());
            });
        for (auto& t : threads) t.join();
        for (size_t h = 0; h < results.size(); ++h) {
            r.scanned += results[h].scanned;
            r.added += results[h].added;
            for (const auto& id : failed[h]) {
                known_.addToBlacklist(id);
                r.blocked.add(id);
            }
        }
        if (shouldStop && shouldStop()) break;
    }
    save();
    return r;
}

int runScannerChild(const juce::StringArray& args) {
    const int i = args.indexOf("--scan-plugins");
    if (i < 0 || args.size() < i + 4) return 2;
    const juce::String formatName = args[i + 1];
    juce::StringArray ids;
    juce::File(args[i + 2]).readLines(ids);
    ids.removeEmptyStrings();
    juce::FileOutputStream out{juce::File(args[i + 3])};
    if (!out.openedOk()) return 1;
    out.setPosition(0);
    out.truncate();

    juce::AudioPluginFormatManager formats;
    juce::addDefaultFormatsToManager(formats);
    juce::AudioPluginFormat* format = nullptr;
    for (auto* f : formats.getFormats())
        if (f->getName() == formatName) format = f;
    if (!format) return 2;

    const auto oneLine = juce::XmlElement::TextFormat().singleLine().withoutHeader();
    for (const auto& id : ids) {
        out << kBegin << id << "\n";
        out.flush();
        juce::OwnedArray<juce::PluginDescription> found;
        format->findAllTypesForFile(found, id);
        for (auto* d : found) out << kDesc << d->createXml()->toString(oneLine) << "\n";
        // Written only after the plugin loaded: if it crashed, this never happens.
        out << kEnd << id << "\n";
        out.flush();
    }
    return 0;
}

}  // namespace mainspring::app
