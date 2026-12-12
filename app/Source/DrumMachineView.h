// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <array>
#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <string>
#include <vector>

#include "Widgets.h"
#include "signalbox/Session.h"

namespace signalbox::app {

// The drum machine's editor: the window that opens from the Drum Machine
// instrument's device card (double-click it, or its window button), laid out
// like a hardware drum machine. It belongs to the instrument, like a plugin's
// own window, not to a track type.
//
//   left    a 4 by 4 grid of pads (bank A, B, ... of 16). Click a pad to
//           play it (higher on the pad is harder), keys 1-4 / Q-R / A-F /
//           Z-V play the rows top to bottom. Drag a sample from the Library
//           (or the Finder) onto a pad to load it. Right-click for its voice,
//           choke group, note and the rest.
//   right   a step sequencer over one MIDI clip of the track: a row per pad
//           of the bank, a column per step, a page per bar. It writes the
//           clip's notes, so the piano roll shows and edits the same notes
//           and both stay in step. Click to set a step, Shift-click for an
//           accent, Alt-click to cycle its chance. The lane under the grid
//           sets the selected row's velocity or chance per step.
//           "Loop" loops the transport over the clip and plays it, so the
//           machine cycles while you tweak.
//   bottom  the selected pad: what it plays (synth voice and character, or a
//           sample) and its sound: tune, decay, tone, snap, noise, drive,
//           pan, level, velocity, start. The knobs are the rack's
//           parameters, so they automate and MIDI-learn.
//
// A window shows one track's Drum Machine (pinTo). Unpinned, it follows the
// selected track when that track has one.
class DrumMachineView final : public juce::Component,
                              public juce::DragAndDropTarget,
                              public juce::FileDragAndDropTarget,
                              private juce::Timer {
public:
    struct Host {
        std::function<std::string()> selectedTrack;
        // The clip open in the piano roll on `track`, or "".
        std::function<std::string(const std::string& track)> openClip;
        std::function<void(const std::string& track, const std::string& clip)> openPianoRoll;
        std::function<void(const juce::String&)> log;
        std::function<void()> addDrumTrack;
        // Lets the person pick an effect (for a pad's own effects).
        std::function<void(bool instruments, juce::Component& target, std::function<void(const SlotSpec&)>)> chooseDevice;
    };

    DrumMachineView(Session& session, Host host);
    ~DrumMachineView() override;

    // Shows this track's drum rack (and stops following the selection until
    // a track with one is selected).
    void showTrack(const std::string& track);
    // Shows this track's drum rack and never follows the selection.
    void pinTo(const std::string& track) {
        pinned_ = true;
        showTrack(track);
    }
    const std::string& track() const { return track_; }
    void setLocked(bool locked) { locked_ = locked; }
    // Called when its track loses its Drum Machine (or goes), so a window can close.
    std::function<void()> onGone;

    void paint(juce::Graphics& g) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress& key) override;
    bool keyStateChanged(bool isKeyDown) override;

    bool isInterestedInDragSource(const SourceDetails& d) override;
    void itemDropped(const SourceDetails& d) override;
    void itemDragMove(const SourceDetails& d) override;
    void itemDragExit(const SourceDetails& d) override;
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;
    void fileDragMove(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;

    class PadGrid;
    class StepGrid;
    class StepLane;

    // For the pieces inside.
    struct Data {
        std::vector<Session::PadInfo> pads;
        int bank = 0;
        int selected = 0;
        std::array<double, DrumKit::kMaxPads> flash{};  // ms when last hit
        Clip clip;
        bool hasClip = false;
        double barQuarters = 4.0;
        int stepsPerBar = 16;
        int page = 0;
        double playQuarter = -1.0;  // in the clip, while playing
        bool laneChance = false;    // the lane edits chance (else velocity)
        int dropPad = -1;           // a drag is over this pad
    };
    const Data& data() const { return data_; }

private:
    void timerCallback() override;
    void refresh(bool force = false);
    int padAt(juce::Point<int> inView) const;
    void hit(int pad, float velocity);
    void release(int pad);
    void selectPad(int pad);
    void padMenu(int pad);
    // Opens the settings of one of a pad's own effects.
    void showPadEffect(int pad, int effect);
    void kitMenu();
    void clipMenu();
    void loadSample(int pad, const juce::File& file);
    void changePad(int pad, const std::function<void(DrumPad&)>& change);
    void setSound(int pad, const std::string& param, float value);
    void syncEditor();
    void writeNotes(std::vector<ClipNote> notes);
    void toggleStep(int row, int step, const juce::ModifierKeys& mods);
    void setStepValue(int row, int step, float value);
    bool stepNote(int pad, int step, size_t& index) const;
    double stepQuarters() const { return data_.barQuarters / data_.stepsPerBar; }
    void newPattern(int bars);
    void setPatternBars(int bars);
    void loopPattern();
    void saveKit();
    void openKit();
    friend class PadGrid;
    friend class StepGrid;
    friend class StepLane;

    Session& session_;
    Host host_;
    std::string track_;
    int slot_ = -1;
    std::string clipId_;
    std::string clipTrack_;
    bool locked_ = false;
    bool pinned_ = false;
    bool hadRack_ = false;
    Data data_;
    std::array<uint32_t, DrumKit::kMaxPads> lastHits_{};
    int paintStroke_ = -1;  // while dragging over steps: 1 sets, 0 clears
    std::vector<int> heldKeys_;

    juce::Label title_, hint_;
    juce::TextButton kitButton_{"Kit"}, addBank_{"+"}, patternButton_{"Pattern"}, prevPage_{"<"}, nextPage_{">"},
        loopButton_{"Loop"}, followButton_{"Follow"}, pianoRollButton_{"Piano roll"}, velocityMode_{"Velocity"},
        chanceMode_{"Chance"}, sampleButton_{"Sample..."}, emptyButton_{"Add a drum machine track"};
    std::vector<std::unique_ptr<juce::TextButton>> bankButtons_;
    juce::Label pageLabel_, swingLabel_, padTitle_, chokeLabel_, noteLabel_;
    juce::ComboBox stepsBox_, barsBox_, sourceBox_, modelBox_, characterBox_, chokeBox_, modeBox_;
    juce::Slider swing_;
    DragNumber note_;
    struct Knob {
        std::string param;
        juce::Slider slider;
        juce::Label label;
    };
    std::vector<std::unique_ptr<Knob>> knobs_;
    std::unique_ptr<PadGrid> padGrid_;
    std::unique_ptr<StepGrid> stepGrid_;
    std::unique_ptr<StepLane> lane_;
    bool syncing_ = false;
    std::unique_ptr<juce::FileChooser> chooser_;
};

}  // namespace signalbox::app
