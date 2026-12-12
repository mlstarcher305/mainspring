// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <string>

namespace signalbox::app {

// CLAP plugins as a format beside VST3 and Audio Units, so the scanner, the
// plugin browser, Settings > Plugins, favourites and presets treat them like
// any other plugin. Only finding and describing them goes through JUCE; the
// plugin itself is run by Signalbox's own CLAP host (signalbox/ClapModule.h),
// which the "plugin" slot loader calls for a description of this format.
class ClapFormat final : public juce::AudioPluginFormat {
public:
    static constexpr const char* kName = "CLAP";

    juce::String getName() const override { return kName; }
    void findAllTypesForFile(juce::OwnedArray<juce::PluginDescription>& results, const juce::String& file) override;
    bool fileMightContainThisPluginType(const juce::String& file) override;
    juce::String getNameOfPluginFromIdentifier(const juce::String& file) override;
    bool pluginNeedsRescanning(const juce::PluginDescription&) override;
    bool doesPluginStillExist(const juce::PluginDescription&) override;
    bool canScanForPlugins() const override { return true; }
    bool isTrivialToScan() const override { return false; }
    juce::StringArray searchPathsForPlugins(const juce::FileSearchPath& folders, bool recursive, bool) override;
    juce::FileSearchPath getDefaultLocationsToSearch() override;
    bool requiresUnblockedMessageThreadDuringCreation(const juce::PluginDescription&) const override { return false; }

    // The plugin's own CLAP id ("com.example.reverb") for a description this
    // format made; empty when the file no longer holds it.
    static std::string clapIdOf(const juce::PluginDescription& d);

protected:
    void createPluginInstance(const juce::PluginDescription&, double, int, PluginCreationCallback) override;
};

// VST3 and Audio Units (JUCE's own) plus CLAP.
void addPluginFormats(juce::AudioPluginFormatManager& formats);

}  // namespace signalbox::app
