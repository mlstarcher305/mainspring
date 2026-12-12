// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// What the scroll wheel and trackpad do over the arrange view's timeline
// (docs/ZOOM.md). Plain values in, plain values out, so the rules can be
// tested without a window.
#pragma once

#include <algorithm>
#include <cmath>

namespace signalbox::app::wheel {

struct Input {
    float deltaX = 0.0f, deltaY = 0.0f;  // JUCE's MouseWheelDetails: up and right are positive
    bool smooth = false;                 // a trackpad or other precise device
    bool inertial = false;               // coasting after the fingers lift
    bool command = false;                // Cmd on macOS, Ctrl elsewhere (Ctrl counts on macOS too)
    bool alt = false;
    bool shift = false;
    bool plainZooms = false;             // over the ruler, marker or chord lane
};

struct Action {
    enum class Kind { Pass, Zoom, Scroll, None } kind = Kind::Pass;
    double zoomFactor = 1.0;  // Zoom: above 1 zooms in
    float scroll = 0.0f;      // Scroll: wheel units; positive moves later in time
};

// One wheel event's zoom. A mouse wheel's notch is a fixed step; a trackpad
// scales with how far the fingers moved, so a slow swipe zooms a little and a
// fast one a lot. Up (or right, which is how macOS sends Shift + wheel) zooms in.
inline double zoomFactor(const Input& in) {
    const float d = std::abs(in.deltaY) >= std::abs(in.deltaX) ? in.deltaY : in.deltaX;
    if (d == 0.0f) return 1.0;
    if (in.smooth) return std::clamp(std::exp(static_cast<double>(d) * 1.5), 0.5, 2.0);
    return d > 0.0f ? 1.25 : 0.8;
}

// Cmd/Ctrl or Alt + wheel zooms around the pointer; Shift + wheel or a
// sideways swipe scrolls in time; over the ruler and the lanes above it the
// bare wheel zooms too. Anything else (a plain vertical wheel over the
// tracks) passes on, so the track list scrolls up and down.
inline Action decide(const Input& in) {
    const bool vertical = std::abs(in.deltaY) >= std::abs(in.deltaX);
    if (in.command || in.alt || (in.plainZooms && vertical && !in.shift)) {
        if (in.inertial) return {Action::Kind::None};
        const double f = zoomFactor(in);
        if (f == 1.0) return {Action::Kind::None};
        return {Action::Kind::Zoom, f};
    }
    // Shift + wheel: macOS already sends it sideways; elsewhere it arrives as deltaY.
    const float dx = in.deltaX != 0.0f ? in.deltaX : (in.shift ? in.deltaY : 0.0f);
    if (dx != 0.0f && (in.shift || !vertical)) return {Action::Kind::Scroll, 1.0, -dx};
    return {Action::Kind::Pass};
}

}  // namespace signalbox::app::wheel
