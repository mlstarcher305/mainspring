// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <string>
#include <vector>

#include "signalbox/Session.h"

namespace signalbox::app {

// What File > Export Mix starts with. The format is chosen in Settings >
// Audio & MIDI; stems and normalize are remembered from the last export.
// Kept in Signalbox's app data folder as export.json.
struct ExportPrefs {
    std::string format = "wav24";  // an id from exportFormats()
    bool stems = false;
    bool normalize = false;
    bool loudness = false;  // bring the mix to streaming loudness (-14 LUFS)
};
ExportPrefs loadExportPrefs();
void saveExportPrefs(const ExportPrefs& prefs);

// The formats Session::startExport writes: id and what people read.
struct ExportFormat {
    const char* id;
    const char* label;
};
const std::vector<ExportFormat>& exportFormats();

// File > Export Mix (and a marker's "Export this section..."), shown in the
// window's modal: the format, stems, only the loop or the section,
// normalize and which groups to bounce, then Export... asks for a file name.
// Stems and bounced groups go in the same folder, named after the mix.
class ExportPanel final : public juce::Component {
public:
    // `from`..`to` (seconds) with `part`: a section to export; to < 0 means
    // the whole song (or the loop, when that is ticked). `bounce` is the
    // owner's list of group ids to bounce, kept between exports.
    ExportPanel(Session& session, std::vector<std::string>& bounce, double from, double to, juce::String part,
                std::function<void(const juce::String&)> log, std::function<void()> started);

    void resized() override;
    void paint(juce::Graphics& g) override;
    int preferredHeight() const;

    static constexpr int kWidth = 380;

private:
    void chooseFileAndExport();

    Session& session_;
    std::vector<std::string>& bounce_;
    double from_, to_;
    juce::String part_;
    std::function<void(const juce::String&)> log_;
    std::function<void()> started_;
    juce::ComboBox format_;
    juce::ToggleButton stems_{"Stems"};
    juce::ToggleButton range_;
    juce::ToggleButton normalize_{"Normalize"};
    juce::ToggleButton loudness_{"To streaming loudness"};
    std::vector<std::unique_ptr<juce::ToggleButton>> groups_;
    std::vector<std::string> groupIds_;
    juce::TextButton export_{"Export..."};
    std::unique_ptr<juce::FileChooser> chooser_;
};

}  // namespace signalbox::app
