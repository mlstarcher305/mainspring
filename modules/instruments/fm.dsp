// Signalbox FM
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Two sines, one pushing the timing of the other: the small, sharp, glassy
// sound of the eighties. With the second sine at a whole multiple of the note
// the result is a bright, tuned tone (basses, brass, clavs); in between, it
// clangs like a bell. How hard it pushes has its own envelope, so a note can
// start bright and settle, and playing harder pushes harder. Up to 8 notes.
//
//   ratio     the second sine's pitch, as a multiple of the note
//   depth     how hard it pushes: 0 is a plain sine, more is brighter
//   bite      how long the brightness at the start of a note takes to settle
//   settle    how much of the brightness stays while the note is held
//   feedback  the second sine pushing itself: from pure towards buzzing
//   attack, decay, sustain, release   the loudness of each note
//   touch     how much harder playing brightens the sound
//   volume    output level in dB

declare name "FM";
declare category "Synth";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder or sliding up brightens that note.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

ratio    = hslider("[01]ratio", 2, 0.5, 16, 0.01);
depth    = hslider("[02]depth", 3, 0, 10, 0.01);
bite     = hslider("[03]bite [unit:s]", 0.4, 0.01, 8, 0.01);
settle   = hslider("[04]settle", 0.3, 0, 1, 0.01);
feedback = hslider("[05]feedback", 0, 0, 1, 0.01);
attack   = hslider("[06]attack [unit:s]", 0.003, 0.001, 4, 0.001);
decay    = hslider("[07]decay [unit:s]", 1.5, 0.01, 12, 0.01);
sustain  = hslider("[08]sustain", 0.5, 0, 1, 0.01);
release  = hslider("[09]release [unit:s]", 0.3, 0.01, 8, 0.01);
touch    = hslider("[10]touch", 0.6, 0, 1, 0.01);
volume   = hslider("[11]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// The pushing sine, kept under what the sample rate can hold, pushing itself by `feedback`.
pusher = (\(back).(os.oscp(min(freq * ratio, ma.SR * 0.45), back * feedback * 1.5))) ~ _;

// How hard it pushes right now, in radians: bright at the start, settling to
// `settle` of that, more for a harder hit, a harder press or a slide up.
push = depth * (settle + (1 - settle) * en.adsre(0.001, bite, 0, release, gate))
             * (1 - touch + touch * gain * 1.25) + (pressure + timbre) * 3 : max(0);

process = os.oscp(freq, pusher * push) * en.adsre(attack, decay, sustain, release, gate) * gain * 0.5;

// Runs once after all voices are mixed: the volume and a soft ceiling so big
// chords never hard-clip the track.
effect = *(volume) : ma.tanh <: _, _;
