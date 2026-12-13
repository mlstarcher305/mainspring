// Signalbox 808 Bass
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The long, booming bass of hip-hop and trap: a sine that starts a little
// high and drops onto its note like a kick drum, then rings for seconds.
// Pushed into the ceiling it grows overtones that small speakers can hear.
// One note at a time; play a new note over a held one and the pitch slides
// there.
//
//   decay     how long a note rings while the key is held, in seconds
//   drop      how far above the note it starts, in semitones
//   drop time how long the drop takes, in milliseconds
//   punch     a click at the very start, like the beater of a kick
//   drive     pushes the sine into a soft ceiling: more overtones, more level
//   glide     how long the pitch takes to slide to the next held note, in seconds
//   release   how fast a note stops when the key comes up
//   volume    output level in dB

declare name "808 Bass";
declare category "Bass";
declare description "The long booming bass of hip-hop: a sine that drops onto its note like a kick and rings for seconds, with drive for small speakers and slides between notes";
declare options "[midi:on][nvoices:1]";   // one voice: a new note takes over the old one

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 55, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

decay    = hslider("[1]decay [unit:s]", 2.5, 0.1, 10, 0.01);
drop     = hslider("[2]drop [unit:st]", 12, 0, 36, 0.1);
dropTime = hslider("[3]drop time [unit:ms]", 40, 5, 300, 1);
punch    = hslider("[4]punch", 0.4, 0, 1, 0.01);
drive    = hslider("[5]drive", 0.35, 0, 1, 0.01) : glide(0.03);
slide    = hslider("[6]glide [unit:s]", 0.08, 0, 1, 0.001);
release  = hslider("[7]release [unit:s]", 0.12, 0.01, 3, 0.001);
volume   = hslider("[8]volume [unit:dB]", -6, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// The start of a note: the key going down.
struck = gate > gate';

// The pitch slides in octaves between held notes, and every note starts
// `drop` semitones high and falls onto its pitch.
fall = en.ar(0, dropTime * 0.001 * 2.3, struck);     // 1 at the start, gone after about the drop time
pitch = (freq : max(20) : log : glide(slide / 3) : exp) * pow(2, drop * fall * fall / 12);

// A sine that starts each note from the same place, so every note hits alike.
turn = (+(pitch / ma.SR) : ma.frac) ~ *(1 - struck);
sine = sin(2 * ma.PI * turn);

// The beater: a few milliseconds of click.
click = no.noise : fi.lowpass(1, 3000) : *(en.ar(0.0003, 0.006, struck) * punch * 0.8);

held = en.adsre(0.002, decay, 0, release, gate);
push = 1 + drive * 9;
process = (sine + click) * held * (0.3 + 0.7 * gain) : *(push) : ma.tanh : *(volume * 0.8 / (1 + drive * 0.25)) <: _, _;
