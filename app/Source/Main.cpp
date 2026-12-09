// Mainspring - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Mainspring contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include <juce_gui_basics/juce_gui_basics.h>

#include "MainComponent.h"
#include "PluginScanner.h"
#include "SelfTest.h"
#if MAINSPRING_WITH_FAUST
#include "mainspring/FaustModule.h"
#endif

namespace mainspring::app {

class MainWindow final : public juce::DocumentWindow {
public:
    MainWindow()
        : DocumentWindow("Mainspring", juce::Desktop::getInstance().getDefaultLookAndFeel().findColour(
                                           juce::ResizableWindow::backgroundColourId),
                         allButtons) {
        setUsingNativeTitleBar(true);
        setContentOwned(new MainComponent(), true);
        setResizable(true, true);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
    }
    void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
};

class Application final : public juce::JUCEApplication {
public:
    const juce::String getApplicationName() override { return "Mainspring"; }
    const juce::String getApplicationVersion() override { return MAINSPRING_VERSION; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise(const juce::String&) override {
        const auto args = getCommandLineParameterArray();
        // Helper and test modes run without a window and quit when done.
        if (args.contains("--scan-plugins")) {
            setApplicationReturnValue(runScannerChild(args));
            quit();
            return;
        }
        if (args.contains("--self-test")) {
            setApplicationReturnValue(runSelfTest(args));
            quit();
            return;
        }
#if MAINSPRING_WITH_FAUST
        // Use the Faust libraries shipped inside the app when present.
        const auto exe = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
        for (const auto& dir : {exe.getParentDirectory().getSiblingFile("Resources").getChildFile("faustlibraries"),
                                exe.getSiblingFile("faustlibraries")})
            if (dir.isDirectory()) {
                setFaustLibrariesPath(dir.getFullPathName().toStdString());
                break;
            }
#endif
        window_ = std::make_unique<MainWindow>();
    }

    void shutdown() override { window_.reset(); }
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
};

}  // namespace mainspring::app

START_JUCE_APPLICATION(mainspring::app::Application)
