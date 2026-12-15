// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include <optional>

#include "signalbox/Session.h"

namespace signalbox::app {

// One thing in the library that can be dragged onto a track or a slot: an
// audio file, a third-party plugin, a Faust or Wasm sound module, or one of
// the built-in instruments.
//
// Every section of the library (plugins, samples, sounds, favorites) starts
// its drags with toDrag(), and every drop target (arrangement, device cards,
// mixer slots) reads them back with fromDrag(). The payload is the item
// itself as JSON, so a drop never needs to ask the section that started it.
//
// key() names the item in the library store (favorites, tags, recents):
//   file:<full path>   plugin:<PluginDescription::createIdentifierString()>
//   module:<full path> builtin:<name>
struct LibraryItem {
    enum class Kind { File, Plugin, Module, Builtin };

    Kind kind = Kind::File;
    juce::String name;
    juce::File file;           // File, and Module (its .dsp or .wasm)
    SlotSpec spec;             // Plugin, Module, Builtin: what loads into a slot
    bool instrument = false;   // Plugin, Module, Builtin: an instrument, not an effect
    bool midiEffect = false;   // goes in the MIDI-effect chain, in front of the instrument
    juce::String detail;       // what the browser shows next to the name (vendor, format, folder)
    juce::String about;        // what it is, in a sentence: shown as a tip and found by search
    // A preset of a sound module: the module loads, then these values are
    // set and every other parameter goes to where it starts.
    juce::String preset;
    std::map<std::string, float> presetValues;

    static constexpr const char* kDragPrefix = "signalbox-item:";

    static LibraryItem fromFile(const juce::File& f) {
        LibraryItem i;
        i.kind = Kind::File;
        i.name = f.getFileName();
        i.file = f;
        i.detail = f.getParentDirectory().getFileName();
        return i;
    }

    static LibraryItem plugin(const juce::PluginDescription& d) {
        LibraryItem i;
        i.kind = Kind::Plugin;
        i.name = d.name;
        i.instrument = d.isInstrument;
        // An Audio Unit MIDI effect (type aumi). VST3s that play MIDI only
        // show it once loaded, so they list as effects.
        i.midiEffect = !d.isInstrument && d.fileOrIdentifier.contains("/aumi,");
        i.detail = d.manufacturerName + ", " + d.pluginFormatName;
        i.spec.kind = "plugin";
        i.spec.name = d.name.toStdString();
        i.spec.pluginId = d.createIdentifierString().toStdString();
        return i;
    }

    // A Faust (.dsp) or Wasm sound module.
    static LibraryItem module(const juce::String& name, const juce::File& f, const std::string& kind, bool instrument) {
        LibraryItem i;
        i.kind = Kind::Module;
        i.name = name;
        i.file = f;
        i.instrument = instrument;
        i.detail = kind == "wasm" ? "Signalbox, Wasm" : "Signalbox, Faust";
        i.spec.kind = kind;
        i.spec.name = name.toStdString();
        i.spec.path = f.getFullPathName().toStdString();
        return i;
    }

    // One preset of a sound module, as a thing of its own to find and drop.
    static LibraryItem presetOf(const LibraryItem& module, const juce::String& presetName, std::map<std::string, float> values) {
        auto i = module;
        i.preset = presetName;
        i.presetValues = std::move(values);
        i.name = presetName;
        i.detail = module.name + " preset";
        return i;
    }

    // "synth" or "click".
    static LibraryItem builtin(const juce::String& builtinName, const juce::String& displayName) {
        LibraryItem i;
        i.kind = Kind::Builtin;
        i.name = displayName;
        i.instrument = true;
        i.detail = "Signalbox";
        i.spec.kind = "builtin";
        i.spec.name = builtinName.toStdString();
        return i;
    }

    // A built-in device of another slot kind: the Drum Machine (kind "drums",
    // a kit preset as its code) or a MIDI effect (kind "builtin", midiEffect).
    static LibraryItem builtinDevice(const std::string& slotKind, const juce::String& slotName, const juce::String& displayName,
                                     const std::string& code, bool instrument, bool midiEffect) {
        auto i = builtin(slotName, displayName);
        i.spec.kind = slotKind;
        i.spec.code = code;
        i.instrument = instrument;
        i.midiEffect = midiEffect;
        return i;
    }

    juce::String key() const {
        switch (kind) {
            case Kind::File: return "file:" + file.getFullPathName();
            case Kind::Plugin: return "plugin:" + juce::String(spec.pluginId);
            case Kind::Module: return "module:" + file.getFullPathName() + (preset.isEmpty() ? juce::String() : "#" + preset);
            case Kind::Builtin: return "builtin:" + juce::String(spec.name);
        }
        return {};
    }

    // Loads into a slot (everything but a plain file).
    bool loadsIntoSlot() const { return kind != Kind::File; }

    juce::var toJson() const {
        auto* o = new juce::DynamicObject();
        o->setProperty("kind", kindName(kind));
        o->setProperty("name", name);
        o->setProperty("file", file.getFullPathName());
        o->setProperty("slotKind", juce::String(spec.kind));
        o->setProperty("slotName", juce::String(spec.name));
        o->setProperty("path", juce::String(spec.path));
        o->setProperty("pluginId", juce::String(spec.pluginId));
        o->setProperty("instrument", instrument);
        o->setProperty("midiEffect", midiEffect);
        o->setProperty("code", juce::String(spec.code));
        o->setProperty("detail", detail);
        if (about.isNotEmpty()) o->setProperty("about", about);
        if (preset.isNotEmpty()) {
            o->setProperty("preset", preset);
            auto* values = new juce::DynamicObject();
            for (const auto& [id, value] : presetValues) values->setProperty(juce::Identifier(juce::String(id)), value);
            o->setProperty("presetValues", juce::var(values));
        }
        return juce::var(o);
    }

    static std::optional<LibraryItem> fromJson(const juce::var& v) {
        if (!v.isObject()) return std::nullopt;
        LibraryItem i;
        const auto k = v.getProperty("kind", "").toString();
        if (k == "file") i.kind = Kind::File;
        else if (k == "plugin") i.kind = Kind::Plugin;
        else if (k == "module") i.kind = Kind::Module;
        else if (k == "builtin") i.kind = Kind::Builtin;
        else return std::nullopt;
        i.name = v.getProperty("name", "").toString();
        if (const auto f = v.getProperty("file", "").toString(); juce::File::isAbsolutePath(f)) i.file = juce::File(f);
        i.spec.kind = v.getProperty("slotKind", "").toString().toStdString();
        i.spec.name = v.getProperty("slotName", "").toString().toStdString();
        i.spec.path = v.getProperty("path", "").toString().toStdString();
        i.spec.pluginId = v.getProperty("pluginId", "").toString().toStdString();
        i.instrument = static_cast<bool>(v.getProperty("instrument", false));
        i.midiEffect = static_cast<bool>(v.getProperty("midiEffect", false));
        i.spec.code = v.getProperty("code", "").toString().toStdString();
        i.detail = v.getProperty("detail", "").toString();
        i.about = v.getProperty("about", "").toString();
        i.preset = v.getProperty("preset", "").toString();
        if (auto* values = v.getProperty("presetValues", juce::var()).getDynamicObject())
            for (const auto& p : values->getProperties())
                if (p.value.isDouble() || p.value.isInt() || p.value.isInt64()) i.presetValues[p.name.toString().toStdString()] = static_cast<float>(static_cast<double>(p.value));
        return i;
    }

    // The drag description to pass to DragAndDropContainer::startDragging.
    juce::var toDrag() const { return juce::String(kDragPrefix) + juce::JSON::toString(toJson(), true); }

    // The item a drag carries, if it is one (also files dragged from the old
    // folder tree, whose description is "signalbox-file").
    static std::optional<LibraryItem> fromDrag(const juce::DragAndDropTarget::SourceDetails& d) {
        const auto s = d.description.toString();
        if (s.startsWith(kDragPrefix)) return fromJson(juce::JSON::parse(s.substring(juce::String(kDragPrefix).length())));
        if (s == "signalbox-file")
            if (auto* tree = dynamic_cast<juce::FileTreeComponent*>(d.sourceComponent.get()))
                if (const auto f = tree->getSelectedFile(); f.existsAsFile()) return fromFile(f);
        return std::nullopt;
    }

    static juce::String kindName(Kind k) {
        switch (k) {
            case Kind::File: return "file";
            case Kind::Plugin: return "plugin";
            case Kind::Module: return "module";
            case Kind::Builtin: return "builtin";
        }
        return {};
    }
};

}  // namespace signalbox::app
