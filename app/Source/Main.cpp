// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include <juce_gui_basics/juce_gui_basics.h>

#include "MainComponent.h"
#include "Theme.h"
#include "PluginScanner.h"
#include "PluginSandbox.h"
#include "SelfTest.h"
#include "BinaryData.h"
#if SIGNALBOX_WITH_FAUST
#include "signalbox/FaustModule.h"
#endif

namespace signalbox::app {

class MainWindow final : public juce::DocumentWindow {
public:
    MainWindow()
        : DocumentWindow("Signalbox", Theme::current().window, allButtons) {
        setUsingNativeTitleBar(true);
        setContentOwned(new MainComponent(), true);
        setResizable(true, true);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
#if JUCE_LINUX || JUCE_BSD
        // Mac and Windows take the icon from the bundle or the .exe; Linux needs it set per window.
        if (auto* peer = getPeer())
            peer->setIcon(juce::ImageCache::getFromMemory(BinaryData::AppIcon256_png, BinaryData::AppIcon256_pngSize));
#endif
    }
    void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
};

class Application final : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return "Signalbox"; }
    const juce::String getApplicationVersion() override { return SIGNALBOX_VERSION; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise(const juce::String&) override {
        const auto args = getCommandLineParameterArray();
        // Helper and test modes run without a window and quit when done.
        if (args.contains("--scan-plugins")) {
            setApplicationReturnValue(runScannerChild(args));
            quit();
            return;
        }
        if (args.contains("--plugin-sandbox")) {
            // A helper that runs one plugin for a Signalbox app (PluginSandbox.cpp).
            sandbox_ = startPluginSandbox(args);
            if (!sandbox_) quit();
            return;
        }
        if (args.contains("--self-test")) {
            setApplicationReturnValue(runSelfTest(args));
            quit();
            return;
        }
#if SIGNALBOX_WITH_FAUST
        // Use the Faust libraries shipped inside the app when present.
        const auto exe = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
        for (const auto& dir : {exe.getParentDirectory().getSiblingFile("Resources").getChildFile("faustlibraries"),
                                exe.getSiblingFile("faustlibraries")})
            if (dir.isDirectory()) {
                setFaustLibrariesPath(dir.getFullPathName().toStdString());
                break;
            }
#endif
        juce::LookAndFeel::setDefaultLookAndFeel(&ThemeLookAndFeel::instance());
        window_ = std::make_unique<MainWindow>();
        // --show mixer|devices|log|extensions|library[:section]|settings[:page]|<view id>[,<view id>] opens that too (handy for screenshots).
        if (const int i = args.indexOf("--show"); i >= 0 && i + 1 < args.size())
            if (auto* main = dynamic_cast<MainComponent*>(window_->getContentComponent())) {
                const auto what = args[i + 1];
                if (what == "mixer") main->showMixer();
                if (what == "devices") main->showDevices({});
                if (what == "drums") main->openInstrumentEditor({});
                if (what == "log") main->toggleLog();
                if (what == "extensions") main->showExtensions();
                if (what.startsWith("library")) main->showLibrary(what.fromFirstOccurrenceOf(":", false, false));
                if (what.startsWith("settings")) main->showSettings(what.fromFirstOccurrenceOf(":", false, false));
                for (const auto& id : juce::StringArray::fromTokens(what, ",", ""))
                    if (id == "cues" || id == "stage" || id == "browser" || id == "devices" || id == "loudness") main->showView(id.toStdString());
            }
    }

    void shutdown() override {
        sandbox_.reset();
        window_.reset();
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    }
    void systemRequestedQuit() override {
        if (window_ != nullptr)
            if (auto* main = dynamic_cast<MainComponent*>(window_->getContentComponent())) {
                main->requestQuit([] { juce::JUCEApplication::getInstance()->quit(); });
                return;
            }
        quit();
    }

private:
    std::unique_ptr<MainWindow> window_;
    std::unique_ptr<PluginSandboxHelper> sandbox_;
};

}  // namespace signalbox::app

START_JUCE_APPLICATION(signalbox::app::Application)
