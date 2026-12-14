// Signalbox West Coast
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The other way to build a synth, from the American west coast of the
// sixties: instead of a bright wave with the top filtered off, start with a
// sine and add to it. A second sine pushes the first one's timing for a
// metallic edge, a wavefolder turns the peaks of the wave back on themselves
// so it grows harmonics, and a "low-pass gate" lets the sound through the
// way a struck thing sounds: it opens bright and loud and closes darker as
// it gets quieter. The plucks are woody, hollow and bongo-like; held open it
// drones and growls. Up to 6 notes.
//
//   fold     how far the peaks of the wave are folded back
//   ratio    the second sine's pitch as a multiple of the note
//   push     how hard the second sine pushes the first
//   ring     how long the gate takes to close after each note starts
//   hold     how far open the gate stays while a key is held: 0 = a pluck
//   tone     how bright the gate is when it is wide open
//   release  how fast the gate closes when the key comes up
//   volume   output level in dB

declare name "West Coast";
declare category "Synth";
declare description "A sine pushed by a second sine, folded back on itself and let through a gate that closes darker as it gets quieter: woody, hollow plucks and growling drones";
declare options "[midi:on][nvoices:6]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder or sliding up folds that note further.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

fold    = hslider("[1]fold", 0.4, 0, 1, 0.01) : glide(0.02);
ratio   = hslider("[2]ratio", 2, 0.25, 8, 0.01);
push    = hslider("[3]push", 0.2, 0, 1, 0.01) : glide(0.02);
ring    = hslider("[4]ring [unit:s]", 0.5, 0.02, 8, 0.01);
hold    = hslider("[5]hold", 0, 0, 1, 0.01);
tone    = hslider("[6]tone", 0.7, 0, 1, 0.01) : glide(0.02);
release = hslider("[7]release [unit:s]", 0.3, 0.01, 8, 0.01);
volume  = hslider("[8]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

struck = gate > gate';
f = max(20, min(freq, ma.SR * 0.2));
force = 0.4 + 0.6 * gain;

// How far open the gate is, 0 to 1.
open = en.adsre(0.002, ring, hold, release, gate);

turn(hz) = ((+(min(hz, ma.SR * 0.45) / ma.SR) : \(x).(x - (x >= 1))) ~ *(1 - struck))';
second = sin(2 * ma.PI * turn(f * ratio));
first = sin(2 * ma.PI * (turn(f) + push * 0.5 * second));

// The folder: under its ceiling the wave is itself; pushed past it, the
// peaks turn back. It folds further while the gate is wide and for hard notes.
far = fold + pressure * 0.4 + timbre * 0.6 : max(0) : min(1);
reach = 1 + 7 * far * (0.3 + 0.7 * open) * (0.5 + 0.5 * force);
some = min(1, far * 8);
folded(x) = x * (1 - some) + sin(ma.PI / 2 * reach * x) * some;

// The gate: two gentle low-passes whose corner falls as it closes, and the level with it.
corner = 60 * pow(2, open * (4 + 4.4 * tone)) : min(ma.SR * 0.45);
lean = exp(0 - 2 * ma.PI * corner / ma.SR);
soft = *(1 - lean) : + ~ *(lean);
process = first : folded : soft : soft : *(open * force * 0.5);

// Runs once after all voices are mixed: the volume and a soft ceiling so big
// chords never hard-clip the track.
effect = *(volume) : ma.tanh <: _, _;
