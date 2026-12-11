// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Snap to grid: one setting for the whole window (toolbar button, Cmd-4).
// Clips, the loop, markers, time selections, pastes and piano-roll notes all
// snap while it is on; holding Alt (Option) moves freely for one drag. The
// grid is a fixed note value, or Adaptive: bars when zoomed far out, then
// beats, halves and quarters of a beat as you zoom in.
#pragma once

#include <functional>
#include <juce_core/juce_core.h>

namespace signalbox::app::snap {

enum class Grid { Adaptive, Bar, Half, Quarter, Eighth, Sixteenth, ThirtySecond, QuarterTriplet, EighthTriplet, SixteenthTriplet };

bool on();
void setOn(bool on);
Grid grid();
void setGrid(Grid g);

// Every grid in menu order, and its short name ("Adaptive", "Bar", "1/8T" ...).
const std::vector<Grid>& grids();
juce::String name(Grid g);

// The snap step in quarter notes. Adaptive needs the width of one meter beat
// on screen; the meter is passed as quarters per bar and per meter beat.
double step(Grid g, double quartersPerBar, double quartersPerBeat, double beatPixels);

// Rounds `quarter` to the grid, counting from `barStart` so odd meters keep
// their beats. Returns it unchanged when snapping is off or `free` is true.
double toGrid(double quarter, double barStart, double quartersPerBar, double quartersPerBeat, double beatPixels,
              bool free = false);

// Called on the message thread after any change (to repaint, save, update buttons).
void addListener(void* owner, std::function<void()> fn);
void removeListener(void* owner);

// Kept between runs as JSON: {"on": true, "grid": "1/16"}.
void load(const juce::File& file);
void save(const juce::File& file);

}  // namespace signalbox::app::snap
