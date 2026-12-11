// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Snap.h"

#include <cmath>
#include <map>

namespace signalbox::app::snap {

namespace {
bool on_ = true;
Grid grid_ = Grid::Adaptive;
std::map<void*, std::function<void()>>& listeners() {
    static std::map<void*, std::function<void()>> l;
    return l;
}
void changed() {
    const auto copy = listeners();
    for (const auto& [owner, fn] : copy) fn();
}
}  // namespace

bool on() { return on_; }
void setOn(bool on) {
    if (on == on_) return;
    on_ = on;
    changed();
}
Grid grid() { return grid_; }
void setGrid(Grid g) {
    if (g == grid_) return;
    grid_ = g;
    changed();
}

const std::vector<Grid>& grids() {
    static const std::vector<Grid> all{Grid::Adaptive,  Grid::Bar,          Grid::Half,           Grid::Quarter,
                                       Grid::Eighth,    Grid::Sixteenth,    Grid::ThirtySecond,   Grid::QuarterTriplet,
                                       Grid::EighthTriplet, Grid::SixteenthTriplet};
    return all;
}

juce::String name(Grid g) {
    switch (g) {
        case Grid::Adaptive: return "Adaptive";
        case Grid::Bar: return "Bar";
        case Grid::Half: return "1/2";
        case Grid::Quarter: return "1/4";
        case Grid::Eighth: return "1/8";
        case Grid::Sixteenth: return "1/16";
        case Grid::ThirtySecond: return "1/32";
        case Grid::QuarterTriplet: return "1/4T";
        case Grid::EighthTriplet: return "1/8T";
        case Grid::SixteenthTriplet: return "1/16T";
    }
    return "Adaptive";
}

double step(Grid g, double quartersPerBar, double quartersPerBeat, double beatPixels) {
    switch (g) {
        case Grid::Adaptive:
            // Bars when zoomed far out, beats, then halves and quarters of a beat.
            return beatPixels < 10 ? quartersPerBar
                                   : quartersPerBeat / (beatPixels > 160 ? 4.0 : beatPixels > 80 ? 2.0 : 1.0);
        case Grid::Bar: return quartersPerBar;
        case Grid::Half: return 2.0;
        case Grid::Quarter: return 1.0;
        case Grid::Eighth: return 0.5;
        case Grid::Sixteenth: return 0.25;
        case Grid::ThirtySecond: return 0.125;
        case Grid::QuarterTriplet: return 2.0 / 3.0;
        case Grid::EighthTriplet: return 1.0 / 3.0;
        case Grid::SixteenthTriplet: return 1.0 / 6.0;
    }
    return quartersPerBeat;
}

double toGrid(double quarter, double barStart, double quartersPerBar, double quartersPerBeat, double beatPixels,
              bool free) {
    if (free || !on_) return quarter;
    const double s = step(grid_, quartersPerBar, quartersPerBeat, beatPixels);
    if (s <= 0.0) return quarter;
    return barStart + std::round((quarter - barStart) / s) * s;
}

void addListener(void* owner, std::function<void()> fn) { listeners()[owner] = std::move(fn); }
void removeListener(void* owner) { listeners().erase(owner); }

void load(const juce::File& file) {
    const auto v = juce::JSON::parse(file.loadFileAsString());
    if (!v.isObject()) return;
    if (v.hasProperty("on")) on_ = static_cast<bool>(v["on"]);
    const auto g = v["grid"].toString();
    for (auto x : grids())
        if (name(x) == g) grid_ = x;
    changed();
}

void save(const juce::File& file) {
    auto* o = new juce::DynamicObject();
    o->setProperty("on", on_);
    o->setProperty("grid", name(grid_));
    file.replaceWithText(juce::JSON::toString(juce::var(o)));
}

}  // namespace signalbox::app::snap
