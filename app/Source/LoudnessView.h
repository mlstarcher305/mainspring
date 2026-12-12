// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <array>
#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include <string>
#include <vector>

#include "signalbox/Session.h"

namespace signalbox::app {

// Loudness targets offered in the meter's menu; the chosen one is a line on
// every bar and graph and colours the compact readouts.
struct LoudnessTarget {
    const char* name;
    float lufs;  // 0: no target
    float truePeak;  // highest true peak the target allows, dBTP
};
const std::vector<LoudnessTarget>& loudnessTargets();
// The target in use, kept in the app's data folder (loudness.json).
float loudnessTarget();
float loudnessTruePeakLimit();
void setLoudnessTarget(const juce::File& appData, int index);
void loadLoudnessTarget(const juce::File& appData);
int loudnessTargetIndex();

// "-14.2", or "-inf" before there is a measurement.
juce::String lufsText(float lufs);

// A compact loudness readout for a group's strip or header: short-term LUFS
// and, where it fits, integrated, with a thin bar that turns the accent
// colour near the target and red above it. Clicking it opens the full meter.
class LoudnessBadge final : public juce::Component, public juce::SettableTooltipClient {
public:
    LoudnessBadge();
    void setReading(const LoudnessInfo& l);
    std::function<void()> onClick;

    void paint(juce::Graphics& g) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    LoudnessInfo info_;
    juce::String shown_;
};

// The full loudness meter (view "loudness"): the mix outputs or any sum
// group. Momentary, short-term and integrated loudness against a target,
// loudness range, true peak, phase correlation, stereo width and balance,
// a minute of short-term history and, where there is room, a spectrum. Reset starts integrated, range and the
// maxima again.
class LoudnessView final : public juce::Component, private juce::Timer {
public:
    LoudnessView(Session& session, juce::File appData);
    ~LoudnessView() override;

    // "mix" or a sum group's id.
    void showStrip(const std::string& strip);
    const std::string& strip() const { return strip_; }

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void rebuildSources();
    void showTargetMenu();

    Session& session_;
    juce::File appData_;
    std::string strip_ = "mix";
    juce::ComboBox source_;
    std::vector<std::string> sourceIds_;
    juce::String sourceSignature_;
    juce::TextButton target_, reset_{"Reset"};
    LoudnessInfo info_;
    bool valid_ = false;
    bool trackChosen_ = false;  // a track is shown: spectrum only
    void paintSpectrum(juce::Graphics& g, juce::Rectangle<int> area);
    // A minute of history, 10 readings a second: short-term and momentary.
    static constexpr int kHistory = 600;
    std::array<float, kHistory> shortHistory_{}, momentaryHistory_{};
    int historyHead_ = 0, historyCount_ = 0;
    int tick_ = 0;
    // The spectrum now, falling back smoothly: dBFS per band, low to high.
    std::vector<float> spectrum_, spectrumHz_;
    juce::Rectangle<int> body_;
};

}  // namespace signalbox::app
