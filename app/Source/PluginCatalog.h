// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <map>
#include <vector>

namespace signalbox::app {

// What Signalbox knows about plugins beyond what the scanner found: which
// ones are turned off, why the blocked ones failed, which were used lately,
// the user's own plugin folders, and saved presets. Kept in
// ~/.signalbox/plugins.json (the scan cache itself stays in plugins.xml).
//
// Favorites and tags are not here: they live in the shared library store,
// keyed "plugin:<identifier>", so plugins, samples and modules share them.
//
// A plugin's id everywhere is PluginDescription::createIdentifierString(),
// the same string a plugin slot's pluginId holds. Message thread only.
class PluginCatalog : public juce::ChangeBroadcaster {
public:
    explicit PluginCatalog(juce::File file);

    static juce::String idOf(const juce::PluginDescription& d) { return d.createIdentifierString(); }

    // Turned-off plugins stay installed and keep working in projects that use
    // them, but are left out of the browser and the slot menus.
    bool isDisabled(const juce::String& id) const { return disabled_.contains(id); }
    void setDisabled(const juce::String& id, bool off);
    int numDisabled() const { return disabled_.size(); }

    // Why a plugin file was blocked during a scan, and when.
    struct Failure {
        juce::String file;    // the plugin file, or an Audio Unit's id
        juce::String reason;  // "crashed while loading", "hung while loading", ...
        juce::Time when;
        int attempts = 1;
    };
    void recordFailure(const juce::String& file, const juce::String& reason);
    void clearFailure(const juce::String& file);
    // The reason recorded for a blocked file, or "blocked" when none was.
    Failure failureFor(const juce::String& file) const;

    // Recently used plugins, newest first, and how often each was used.
    void noteUsed(const juce::String& id);
    juce::StringArray recent(int max = 20) const;
    int useCount(const juce::String& id) const;

    // Scan locations. The standard folders are where installers put plugins
    // (and, for Audio Units, every installed Audio Unit).
    bool useStandardFolders() const { return standardFolders_; }
    void setUseStandardFolders(bool on);
    const juce::StringArray& folders() const { return folders_; }
    // Which formats to scan and list ("VST3", "AudioUnit"). A format that is
    // off is skipped by scans and its plugins are left out of the lists.
    bool isFormatOn(const juce::String& format) const { return !formatsOff_.contains(format); }
    void setFormatOn(const juce::String& format, bool on);
    // Whether a plugin shows in the browser and slot menus.
    bool isListed(const juce::PluginDescription& d) const {
        return isFormatOn(d.pluginFormatName) && !isDisabled(idOf(d));
    }
    void addFolder(const juce::String& path);
    void removeFolder(const juce::String& path);

    // A readable category for grouping: VST3 sub-categories ("Fx|Delay")
    // become "Delay", empty ones become "Instrument" or "Effect".
    static juce::String categoryOf(const juce::PluginDescription& d);
    // The plugin's file, revealed in Finder (empty for an Audio Unit id).
    static juce::File fileOf(const juce::PluginDescription& d);

    // Presets saved from a plugin's state, one file each in
    // ~/.signalbox/presets/<vendor> - <plugin>/<name>.sbpreset (JSON with
    // pluginId, name and the base64 state the slot's spec.state holds).
    struct Preset {
        juce::String name;
        juce::File file;
    };
    juce::File presetFolder(const juce::PluginDescription& d) const;
    std::vector<Preset> presets(const juce::PluginDescription& d) const;
    bool savePreset(const juce::PluginDescription& d, const juce::String& name, const std::string& state) const;
    // The state stored in a preset file, empty if it cannot be read.
    static std::string loadPreset(const juce::File& file);

    // Small view settings (the browser's grouping and filter), kept here too.
    juce::String pref(const juce::String& key, const juce::String& fallback = {}) const;
    void setPref(const juce::String& key, const juce::String& value);

    void save() const;

private:
    void changed();

    juce::File file_;
    juce::File presetsRoot_;
    juce::StringArray disabled_;
    std::map<juce::String, Failure> failures_;
    juce::StringArray recent_;
    std::map<juce::String, int> uses_;
    bool standardFolders_ = true;
    juce::StringArray folders_;
    juce::StringArray formatsOff_;
    juce::StringPairArray prefs_;
};

}  // namespace signalbox::app
