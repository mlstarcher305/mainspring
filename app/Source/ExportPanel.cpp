// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ExportPanel.h"

#include <algorithm>
#include <nlohmann/json.hpp>

#include "Theme.h"

namespace signalbox::app {

namespace {

juce::File prefsFile() {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Signalbox")
        .getChildFile("export.json");
}

juce::String minutes(double s) {
    const int whole = static_cast<int>(s);
    return juce::String(whole / 60) + ":" + juce::String(whole % 60).paddedLeft('0', 2);
}

constexpr int kRowH = 26;

}  // namespace

const std::vector<ExportFormat>& exportFormats() {
    static const std::vector<ExportFormat> formats = {{"wav24", "WAV 24-bit"},
                                                      {"wav16", "WAV 16-bit"},
                                                      {"wav32f", "WAV 32-bit float"},
                                                      {"flac24", "FLAC 24-bit"},
                                                      {"flac16", "FLAC 16-bit"}};
    return formats;
}

ExportPrefs loadExportPrefs() {
    ExportPrefs p;
    const auto text = prefsFile().loadFileAsString().toStdString();
    const auto j = nlohmann::json::parse(text, nullptr, false);
    if (!j.is_object()) return p;
    const std::string format = j.value("format", p.format);
    for (const auto& f : exportFormats())
        if (format == f.id) p.format = format;
    p.stems = j.value("stems", false);
    p.normalize = j.value("normalize", false);
    p.loudness = j.value("loudness", false);
    return p;
}

void saveExportPrefs(const ExportPrefs& p) {
    const nlohmann::json j = {{"format", p.format}, {"stems", p.stems}, {"normalize", p.normalize}, {"loudness", p.loudness}};
    prefsFile().getParentDirectory().createDirectory();
    prefsFile().replaceWithText(j.dump(2));
}

ExportPanel::ExportPanel(Session& session, std::vector<std::string>& bounce, double from, double to, juce::String part,
                         std::function<void(const juce::String&)> log, std::function<void()> started)
    : session_(session), bounce_(bounce), from_(from), to_(to), part_(std::move(part)), log_(std::move(log)),
      started_(std::move(started)) {
    const ExportPrefs prefs = loadExportPrefs();
    int id = 1;
    for (const auto& f : exportFormats()) {
        format_.addItem(f.label, id);
        if (prefs.format == f.id) format_.setSelectedId(id, juce::dontSendNotification);
        ++id;
    }
    format_.setTooltip("The default is set in Settings > Audio & MIDI");
    stems_.setToggleState(prefs.stems, juce::dontSendNotification);
    stems_.setTooltip("Also write one file per track and group, lined up with the mix");
    normalize_.setToggleState(prefs.normalize, juce::dontSendNotification);
    normalize_.setTooltip("Turn every exported file up or down by one amount so the mix peaks at -1 dBFS");
    loudness_.setToggleState(prefs.loudness, juce::dontSendNotification);
    loudness_.setTooltip("Turn every exported file up or down by one amount so the mix measures -14 LUFS, as streaming services play it, with its peak kept under -1 dBFS");

    // Only a stretch: the section this came from, or else the loop.
    if (to_ > from_) {
        range_.setButtonText("Only " + (part_.isEmpty() ? juce::String("this section") : "\"" + part_ + "\"") + " (" +
                             minutes(from_) + " to " + minutes(to_) + ")");
        range_.setToggleState(true, juce::dontSendNotification);
    } else {
        const auto t = session_.state().transport;
        const bool loop = t.loopEndSeconds > t.loopStartSeconds + 0.01;
        range_.setButtonText(loop ? "Only the loop (" + minutes(t.loopStartSeconds) + " to " + minutes(t.loopEndSeconds) + ")"
                                  : juce::String("Only the loop"));
        range_.setEnabled(loop);
        range_.setTooltip("Export only the stretch between the loop's ends, whether or not looping is on");
    }

    // Sum groups can each be bounced to a file of their own.
    for (const auto& g : session_.groups()) {
        if (g.kind != "sum") continue;
        auto b = std::make_unique<juce::ToggleButton>("Bounce " + juce::String(g.name));
        b->setTooltip("Also write this group's own output as a file");
        b->setToggleState(std::find(bounce_.begin(), bounce_.end(), g.id) != bounce_.end(), juce::dontSendNotification);
        groupIds_.push_back(g.id);
        addAndMakeVisible(*b);
        groups_.push_back(std::move(b));
    }

    export_.onClick = [this] { chooseFileAndExport(); };
    setRole(export_, "accent");
    for (auto* c : std::initializer_list<juce::Component*>{&format_, &stems_, &range_, &normalize_, &loudness_, &export_})
        addAndMakeVisible(c);
    setSize(kWidth, preferredHeight());
}

// The modal's title bar (32) is part of the height it is given.
int ExportPanel::preferredHeight() const { return 32 + 24 + kRowH * (5 + static_cast<int>(groups_.size())) + 12 + 30; }

void ExportPanel::paint(juce::Graphics& g) { g.fillAll(Theme::current().panel); }

void ExportPanel::resized() {
    auto r = getLocalBounds().reduced(16, 12);
    format_.setBounds(r.removeFromTop(kRowH).reduced(0, 2).removeFromLeft(180));
    stems_.setBounds(r.removeFromTop(kRowH));
    range_.setBounds(r.removeFromTop(kRowH));
    normalize_.setBounds(r.removeFromTop(kRowH));
    loudness_.setBounds(r.removeFromTop(kRowH));
    for (auto& b : groups_) b->setBounds(r.removeFromTop(kRowH));
    export_.setBounds(r.removeFromBottom(30).removeFromRight(110));
}

void ExportPanel::chooseFileAndExport() {
    const auto& formats = exportFormats();
    const auto& format = formats[static_cast<size_t>(juce::jlimit(1, static_cast<int>(formats.size()), format_.getSelectedId()) - 1)];
    ExportPrefs prefs = loadExportPrefs();  // keep the default format from Settings
    prefs.stems = stems_.getToggleState();
    prefs.normalize = normalize_.getToggleState();
    prefs.loudness = loudness_.getToggleState();
    saveExportPrefs(prefs);
    bounce_.clear();
    for (size_t i = 0; i < groups_.size(); ++i)
        if (groups_[i]->getToggleState()) bounce_.push_back(groupIds_[i]);

    const juce::File project(session_.state().projectPath);
    auto name = project == juce::File() ? juce::String("song") : project.getFileNameWithoutExtension();
    if (to_ > from_ && range_.getToggleState() && part_.isNotEmpty()) name += " - " + juce::File::createLegalFileName(part_);
    const juce::String ext = juce::String(format.id).startsWith("flac") ? ".flac" : ".wav";
    const auto start = project == juce::File() ? juce::File::getSpecialLocation(juce::File::userMusicDirectory)
                                               : project.getParentDirectory();
    chooser_ = std::make_unique<juce::FileChooser>("Export the mix", start.getChildFile(name + ext), "*" + ext);
    const std::string formatId = format.id;
    chooser_->launchAsync(
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
            juce::FileBrowserComponent::warnAboutOverwriting,
        [safe = juce::Component::SafePointer<ExportPanel>(this), formatId, ext](const juce::FileChooser& fc) {
            if (!safe) return;
            auto file = fc.getResult();
            if (file == juce::File()) return;
            ExportOptions o;
            o.folder = file.getParentDirectory().getFullPathName().toStdString();
            o.name = file.getFileNameWithoutExtension().toStdString();
            o.format = formatId;
            o.stems = safe->stems_.getToggleState();
            o.normalize = safe->normalize_.getToggleState();
            o.loudness = safe->loudness_.getToggleState();
            o.groups = safe->bounce_;
            if (safe->range_.getToggleState()) {
                if (safe->to_ > safe->from_) {
                    o.startSeconds = safe->from_;
                    o.endSeconds = safe->to_;
                } else {
                    const auto t = safe->session_.state().transport;
                    o.startSeconds = t.loopStartSeconds;
                    o.endSeconds = t.loopEndSeconds;
                }
            }
            std::string error;
            if (!safe->session_.startExport(o, error)) {
                if (safe->log_) safe->log_("Export failed: " + juce::String(error));
                return;
            }
            if (safe->log_) safe->log_("Exporting to " + file.withFileExtension(ext).getFullPathName() + " ...");
            if (safe->started_) safe->started_();
        });
}

}  // namespace signalbox::app
