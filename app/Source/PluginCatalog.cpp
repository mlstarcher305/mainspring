// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginCatalog.h"

namespace signalbox::app {

namespace {
juce::var toArray(const juce::StringArray& a) {
    juce::Array<juce::var> out;
    for (const auto& s : a) out.add(s);
    return out;
}
juce::StringArray fromArray(const juce::var& v) {
    juce::StringArray out;
    if (auto* arr = v.getArray())
        for (const auto& s : *arr) out.add(s.toString());
    return out;
}
// Safe as one path component on every OS.
juce::String safeName(const juce::String& s) {
    auto out = juce::File::createLegalFileName(s.trim()).replaceCharacters("/\\:", "---");
    return out.isEmpty() ? juce::String("Untitled") : out;
}
}  // namespace

PluginCatalog::PluginCatalog(juce::File file)
    : file_(std::move(file)), presetsRoot_(file_.getParentDirectory().getChildFile("presets")) {
    const auto j = juce::JSON::parse(file_);
    if (!j.isObject()) return;
    disabled_ = fromArray(j["disabled"]);
    recent_ = fromArray(j["recent"]);
    folders_ = fromArray(j["folders"]);
    formatsOff_ = fromArray(j["formatsOff"]);
    if (j.hasProperty("standardFolders")) standardFolders_ = static_cast<bool>(j["standardFolders"]);
    if (auto* uses = j["uses"].getDynamicObject())
        for (const auto& p : uses->getProperties()) uses_[p.name.toString()] = static_cast<int>(p.value);
    if (auto* prefs = j["prefs"].getDynamicObject())
        for (const auto& p : prefs->getProperties()) prefs_.set(p.name.toString(), p.value.toString());
    if (auto* arr = j["failures"].getArray())
        for (const auto& f : *arr) {
            Failure x;
            x.file = f["file"].toString();
            x.reason = f["reason"].toString();
            x.when = juce::Time(static_cast<juce::int64>(f["when"]));
            x.attempts = juce::jmax(1, static_cast<int>(f["attempts"]));
            if (x.file.isNotEmpty()) failures_[x.file] = x;
        }
}

void PluginCatalog::save() const {
    auto* o = new juce::DynamicObject();
    o->setProperty("disabled", toArray(disabled_));
    o->setProperty("recent", toArray(recent_));
    o->setProperty("folders", toArray(folders_));
    o->setProperty("formatsOff", toArray(formatsOff_));
    o->setProperty("standardFolders", standardFolders_);
    auto* uses = new juce::DynamicObject();
    for (const auto& [id, n] : uses_) uses->setProperty(id, n);
    o->setProperty("uses", juce::var(uses));
    juce::Array<juce::var> fails;
    for (const auto& [file, f] : failures_) {
        auto* x = new juce::DynamicObject();
        x->setProperty("file", f.file);
        x->setProperty("reason", f.reason);
        x->setProperty("when", f.when.toMilliseconds());
        x->setProperty("attempts", f.attempts);
        fails.add(juce::var(x));
    }
    o->setProperty("failures", fails);
    auto* prefs = new juce::DynamicObject();
    for (const auto& k : prefs_.getAllKeys()) prefs->setProperty(k, prefs_[k]);
    o->setProperty("prefs", juce::var(prefs));
    file_.getParentDirectory().createDirectory();
    file_.replaceWithText(juce::JSON::toString(juce::var(o)));
}

juce::String PluginCatalog::pref(const juce::String& key, const juce::String& fallback) const {
    return prefs_.containsKey(key) ? prefs_[key] : fallback;
}

void PluginCatalog::setPref(const juce::String& key, const juce::String& value) {
    if (prefs_.containsKey(key) && prefs_[key] == value) return;
    prefs_.set(key, value);
    save();  // no change message: only the view that set it cares
}

void PluginCatalog::changed() {
    save();
    sendChangeMessage();
}

void PluginCatalog::setDisabled(const juce::String& id, bool off) {
    if (off == isDisabled(id)) return;
    if (off) disabled_.add(id);
    else disabled_.removeString(id);
    changed();
}

void PluginCatalog::recordFailure(const juce::String& file, const juce::String& reason) {
    auto& f = failures_[file];
    f.attempts = f.file.isEmpty() ? 1 : f.attempts + 1;
    f.file = file;
    f.reason = reason;
    f.when = juce::Time::getCurrentTime();
    changed();
}

void PluginCatalog::clearFailure(const juce::String& file) {
    if (failures_.erase(file)) changed();
}

PluginCatalog::Failure PluginCatalog::failureFor(const juce::String& file) const {
    if (auto it = failures_.find(file); it != failures_.end()) return it->second;
    Failure f;
    f.file = file;
    f.reason = "blocked by an earlier scan";
    f.attempts = 0;
    return f;
}

void PluginCatalog::noteUsed(const juce::String& id) {
    if (id.isEmpty()) return;
    recent_.removeString(id);
    recent_.insert(0, id);
    while (recent_.size() > 40) recent_.remove(recent_.size() - 1);
    ++uses_[id];
    changed();
}

juce::StringArray PluginCatalog::recent(int max) const {
    juce::StringArray out;
    for (int i = 0; i < juce::jmin(max, recent_.size()); ++i) out.add(recent_[i]);
    return out;
}

int PluginCatalog::useCount(const juce::String& id) const {
    auto it = uses_.find(id);
    return it == uses_.end() ? 0 : it->second;
}

void PluginCatalog::setUseStandardFolders(bool on) {
    if (on == standardFolders_) return;
    standardFolders_ = on;
    changed();
}

void PluginCatalog::setFormatOn(const juce::String& format, bool on) {
    if (on == isFormatOn(format)) return;
    if (on) formatsOff_.removeString(format);
    else formatsOff_.add(format);
    changed();
}

void PluginCatalog::addFolder(const juce::String& path) {
    if (path.isEmpty() || folders_.contains(path)) return;
    folders_.add(path);
    changed();
}

void PluginCatalog::removeFolder(const juce::String& path) {
    if (!folders_.contains(path)) return;
    folders_.removeString(path);
    changed();
}

juce::String PluginCatalog::categoryOf(const juce::PluginDescription& d) {
    // VST3 categories look like "Fx|Delay" or "Instrument|Synth"; Audio Units
    // give one word ("Effect", "Synth", "Music Effect").
    juce::StringArray parts;
    parts.addTokens(d.category, "|", "");
    parts.trim();
    parts.removeEmptyStrings();
    for (int i = parts.size(); --i >= 0;)
        if (parts[i].equalsIgnoreCase("Fx") || parts[i].equalsIgnoreCase("Instrument") || parts[i].equalsIgnoreCase("Stereo") ||
            parts[i].equalsIgnoreCase("Mono"))
            parts.remove(i);
    if (!parts.isEmpty()) return parts[0];
    return d.isInstrument ? "Instrument" : "Effect";
}

juce::File PluginCatalog::fileOf(const juce::PluginDescription& d) {
    if (!juce::File::isAbsolutePath(d.fileOrIdentifier)) return {};
    return juce::File(d.fileOrIdentifier);
}

juce::File PluginCatalog::presetFolder(const juce::PluginDescription& d) const {
    const auto vendor = d.manufacturerName.isEmpty() ? juce::String("Unknown") : d.manufacturerName;
    return presetsRoot_.getChildFile(safeName(vendor + " - " + d.name));
}

std::vector<PluginCatalog::Preset> PluginCatalog::presets(const juce::PluginDescription& d) const {
    std::vector<Preset> out;
    for (const auto& f : presetFolder(d).findChildFiles(juce::File::findFiles, false, "*.sbpreset")) {
        const auto j = juce::JSON::parse(f);
        // A preset saved from another build of the plugin (other format) still
        // has the same vendor and name, so it is offered too.
        if (!j.isObject()) continue;
        out.push_back({j["name"].toString().isNotEmpty() ? j["name"].toString() : f.getFileNameWithoutExtension(), f});
    }
    std::sort(out.begin(), out.end(), [](const Preset& a, const Preset& b) { return a.name.compareNatural(b.name) < 0; });
    return out;
}

bool PluginCatalog::savePreset(const juce::PluginDescription& d, const juce::String& name, const std::string& state) const {
    if (name.trim().isEmpty() || state.empty()) return false;
    const auto folder = presetFolder(d);
    if (!folder.createDirectory()) return false;
    auto* o = new juce::DynamicObject();
    o->setProperty("format", "signalbox-preset");
    o->setProperty("version", 1);
    o->setProperty("name", name.trim());
    o->setProperty("plugin", d.name);
    o->setProperty("vendor", d.manufacturerName);
    o->setProperty("pluginId", idOf(d));
    o->setProperty("state", juce::String(state));
    return folder.getChildFile(safeName(name) + ".sbpreset").replaceWithText(juce::JSON::toString(juce::var(o)));
}

std::string PluginCatalog::loadPreset(const juce::File& file) {
    const auto j = juce::JSON::parse(file);
    return j.isObject() ? j["state"].toString().toStdString() : std::string();
}

}  // namespace signalbox::app
