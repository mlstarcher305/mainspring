// Signalbox - a time-based platform for sending and receiving signals.
// Copyright (C) 2026 Matthew Starcher and Signalbox contributors.
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Every token a theme can set, in one list. The app turns each into a field
// of its Theme struct, the theme store uses it to fill in and check themes,
// and theme.tokens returns it so people and agents can write themes.
//
// To add a token: add a line here (name, default in the dark theme, what it
// colours), then use it in the app. Themes that don't set it get the
// default, so old themes keep working.
#pragma once

// Colours: "#RRGGBB" or "#RRGGBBAA".
#define SIGNALBOX_THEME_COLOURS(X)                                                                      \
    X(window, "#16171a", "Window background behind everything")                                         \
    X(panel, "#1f2125", "Panels: track headers, mixer strips, editors")                                 \
    X(panelAlt, "#25282d", "Alternate rows and raised areas inside panels")                             \
    X(header, "#2b2e34", "Toolbars and panel headers")                                                  \
    X(border, "#3a3e45", "Lines between panels and around controls")                                    \
    X(text, "#e6e7ea", "Main text")                                                                     \
    X(textDim, "#9aa0a8", "Secondary text: hints, units, inactive labels")                              \
    X(textOnAccent, "#0e0f11", "Text drawn on the accent colour")                                       \
    X(accent, "#4fb3ff", "Highlights: focused and active controls, selected tabs")                      \
    X(button, "#2f3238", "Button background")                                                           \
    X(buttonOn, "#4fb3ff", "Button background when switched on")                                        \
    X(field, "#141518", "Text fields and drop-down menus")                                              \
    X(control, "#3d4148", "Fader and knob tracks")                                                      \
    X(controlFill, "#4fb3ff", "The filled part of faders and knobs")                                    \
    X(thumb, "#d9dce0", "Fader caps and knob pointers")                                                 \
    X(mute, "#e0a030", "Mute buttons when on")                                                          \
    X(solo, "#e6d34a", "Solo buttons when on")                                                          \
    X(record, "#e5484d", "Record and arm buttons when on, recording clips")                             \
    X(automation, "#3ecf8e", "Controls and lanes that automation is moving")                            \
    X(bypass, "#6b7078", "Bypassed devices")                                                            \
    X(selection, "#f2c94c", "Outline of selected clips, notes and strips")                              \
    X(playhead, "#ff5a5a", "The play position line")                                                    \
    X(show, "#ff8a3d", "Show-safe mode: the Show button and the SHOW banner while editing is locked")   \
    X(loopRegion, "#4fb3ff33", "The loop range on rulers")                                              \
    X(ruler, "#1b1c20", "Ruler background")                                                             \
    X(gridBar, "#ffffff2e", "Bar lines")                                                                \
    X(gridBeat, "#ffffff14", "Beat lines")                                                              \
    X(gridSub, "#ffffff09", "Lines between beats")                                                      \
    X(clipMidi, "#4e7bd8", "MIDI clips")                                                                \
    X(clipAudio, "#3f9e7a", "Audio clips")                                                              \
    X(clipText, "#ffffff", "Clip names")                                                                \
    X(note, "#7fb0ff", "Notes in the piano roll and in clips")                                          \
    X(noteSelected, "#ffd166", "Selected notes")                                                        \
    X(velocity, "#7fb0ff", "Velocity and controller bars")                                              \
    X(waveform, "#e3f5ecd0", "Audio waveforms")                                                         \
    X(envelope, "#ffd166", "Gain envelopes and their points")                                           \
    X(keyWhite, "#d8d9dc", "White piano keys")                                                          \
    X(keyBlack, "#26282c", "Black piano keys")                                                          \
    X(scaleRow, "#ffffff0c", "Piano roll rows of notes in the chosen scale")                            \
    X(meterBack, "#0d0e10", "Meter background")                                                         \
    X(meterLow, "#3ecf8e", "Meter up to -18 dB")                                                        \
    X(meterMid, "#e6d34a", "Meter from -18 to -6 dB")                                                   \
    X(meterHigh, "#e5484d", "Meter above -6 dB and the clip light")                                     \
    X(meterRms, "#ffffff55", "The RMS bar drawn over the peak meter")                                   \
    X(error, "#ff6b6b", "Errors")                                                                       \
    X(warning, "#e0a030", "Warnings")                                                                   \
    X(clock1, "#4fb3ff", "First clock's colour (badges on strips and tracks)")                          \
    X(clock2, "#ff8f5a", "Second clock's colour")                                                       \
    X(clock3, "#3ecf8e", "Third clock's colour")                                                        \
    X(clock4, "#c58bff", "Fourth clock's colour")                                                       \
    X(clock5, "#f2c94c", "Fifth clock's colour")                                                        \
    X(clock6, "#ff6bb0", "Sixth clock's colour (later clocks reuse the six)")

// Fonts: a family name ("" for the system font) or a size in points.
#define SIGNALBOX_THEME_FONTS(X)                                       \
    X(family, "", "Font family for everything ('' = the system font)") \
    X(monoFamily, "", "Font family for numbers and code ('' = the system monospace font)")

// Sizes in pixels (or points for font sizes).
#define SIGNALBOX_THEME_METRICS(X)                                         \
    X(fontSize, 13.0, "Normal text size")                                  \
    X(smallFontSize, 11.0, "Small text: units, hints, meter scales")       \
    X(titleFontSize, 15.0, "Titles: strip and panel names")                \
    X(radius, 4.0, "Corner radius of buttons, clips and panels")           \
    X(spacing, 4.0, "Gap between controls")                                \
    X(stripWidth, 96.0, "Width of a mixer strip")                          \
    X(trackHeight, 72.0, "Height of a track row in the arrange view")      \
    X(meterWidth, 6.0, "Width of one meter channel")                       \
    X(borderWidth, 1.0, "Width of panel and control outlines")
