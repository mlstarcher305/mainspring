// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ClapFormat.h"
#if SIGNALBOX_WITH_CLAP
#include "signalbox/ClapModule.h"
#endif
#include "SlotLoaders.h"

#include "HostedPlugin.h"
#include "PluginSandbox.h"
#if SIGNALBOX_WITH_FAUST
#include "signalbox/FaustModule.h"
#endif
#if SIGNALBOX_WITH_WASM
#include "signalbox/WasmModule.h"
#endif

namespace signalbox::app {

namespace {
// Projects store the full path of a starter sound, which lives inside the app
// (Contents/Resources/modules on macOS, modules/ next to the binary
// elsewhere). A new download of the app sits somewhere else, so when that path
// is gone, look for the same file in this app's own modules folder.
juce::File findModuleFile(const std::string& path) {
    const juce::File f(path);
    if (f.existsAsFile()) return f;
    const juce::String p = juce::String(path).replaceCharacter('\\', '/');
    const int at = p.lastIndexOf("/modules/");
    if (at < 0) return f;
    const auto rest = p.substring(at + 9);
    const auto exe = juce::File::getSpecialLocation(juce::File::currentApplicationFile);
#if JUCE_MAC
    const auto bundled = exe.getChildFile("Contents/Resources/modules");
#else
    const auto bundled = exe.getParentDirectory().getChildFile("modules");
#endif
    for (const auto& dir : {bundled, juce::File::getCurrentWorkingDirectory().getChildFile("modules")}) {
        const auto candidate = dir.getChildFile(rest);
        if (candidate.existsAsFile()) return candidate;
    }
    return f;
}
}  // namespace

void registerSlotLoaders(Session& session, juce::AudioPluginFormatManager& formats, PluginScanner& scanner) {
#if SIGNALBOX_WITH_FAUST
    session.registerSlotLoader("faust", [](const SlotSpec& spec, double sampleRate, int) {
        SlotLoadResult r;
        std::string code = spec.code;
        std::string name = spec.name.empty() ? "faust" : spec.name;
        const juce::File f = spec.path.empty() ? juce::File() : findModuleFile(spec.path);
        if (!spec.path.empty()) {
            if (!f.existsAsFile()) {
                r.error = "Faust file not found: " + spec.path;
                return r;
            }
            code = f.loadFileAsString().toStdString();
            name = f.getFileNameWithoutExtension().toStdString();
        }
        FaustCompileOptions options;
        options.sourcePath = spec.path.empty() ? spec.path : f.getFullPathName().toStdString();  // samples sit next to the .dsp
        auto compiled = compileFaust(code, name, sampleRate, options);
        r.processor = std::move(compiled.processor);
        r.error = compiled.error;
        return r;
    });
#endif
#if SIGNALBOX_WITH_WASM
    session.registerSlotLoader("wasm", [](const SlotSpec& spec, double sampleRate, int maxBlock) {
        const std::string path = spec.path.empty() ? spec.path : findModuleFile(spec.path).getFullPathName().toStdString();
        auto w = loadWasmSlot(path, spec.code, spec.name, sampleRate, maxBlock);
        return SlotLoadResult{std::move(w.processor), w.error};
    });
#endif
#if SIGNALBOX_WITH_CLAP
    // A CLAP plugin named by its file and CLAP id (what the headless daemon
    // takes too); the plugin browser uses kind "plugin" for every format.
    session.registerSlotLoader(
        "clap",
        [](const SlotSpec& spec, double sampleRate, int maxBlock) {
            auto c = loadClapPlugin(spec.path, spec.pluginId, sampleRate, maxBlock);
            return SlotLoadResult{std::move(c.processor), c.error};
        },
        true);
#endif
    session.registerSlotLoader(
        "plugin",
        [&formats, &scanner](const SlotSpec& spec, double sampleRate, int maxBlock) {
            SlotLoadResult r;
            const auto types = scanner.list().getTypes();
            for (const auto& d : types) {
                if (d.createIdentifierString() != juce::String(spec.pluginId)) continue;
#if SIGNALBOX_WITH_CLAP
                if (d.pluginFormatName == ClapFormat::kName) {
                    // CLAP plugins run in Signalbox's own host (in this process).
                    const auto id = ClapFormat::clapIdOf(d);
                    if (id.empty()) {
                        r.error = ("could not load " + d.name + ": its file no longer holds it").toStdString();
                        return r;
                    }
                    auto c = loadClapPlugin(d.fileOrIdentifier.toStdString(), id, sampleRate, maxBlock);
                    r.processor = std::move(c.processor);
                    r.error = c.error;
                    return r;
                }
#endif
                if (spec.sandbox) {
                    r.processor = SandboxedPlugin::create(d, sampleRate, maxBlock, r.error);
                    return r;
                }
                juce::String err;
                auto instance = formats.createPluginInstance(d, sampleRate, maxBlock, err);
                if (!instance) {
                    r.error = ("could not load " + d.name + ": " + err).toStdString();
                    return r;
                }
                r.processor = std::make_unique<HostedPlugin>(std::move(instance));
                return r;
            }
            r.error = "plugin not found (scan plugins first): " + (spec.name.empty() ? spec.pluginId : spec.name);
            return r;
        },
        true);
}

}  // namespace signalbox::app
