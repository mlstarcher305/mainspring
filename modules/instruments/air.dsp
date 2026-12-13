// Signalbox Air
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A pad made of nothing but air: noise that is made to ring at the note you
// play. Wide open it is wind and surf with a hint of pitch; focused it
// narrows to a glassy whistle, like a wet finger on the rim of a glass or
// a bottle blown across. The two sides are different air, so it is wide.
// Up to 8 notes at once.
//
//   focus     0 = a wide rush of air around the note, 1 = a thin whistle exactly on it
//   octave    how much of the same an octave up
//   fifth     how much an octave and a fifth up
//   drift     how much each note wanders around its pitch
//   width     0 = the same air on both sides, 1 = different air left and right
//   attack    how fast a note comes in
//   release   how long it takes to go when the key comes up
//   volume    output level in dB

declare name "Air";
declare category "Pad";
declare description "A pad made of air: noise that rings at the note you play, from a wide rush of wind to a thin glassy whistle";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 440, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder blows harder, sliding
// up focuses the note.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

focus   = hslider("[1]focus", 0.5, 0, 1, 0.01);
octave  = hslider("[2]octave", 0.3, 0, 1, 0.01);
fifth   = hslider("[3]fifth", 0, 0, 1, 0.01);
drift   = hslider("[4]drift", 0.3, 0, 1, 0.01);
width   = hslider("[5]width", 1, 0, 1, 0.01);
attack  = hslider("[6]attack [unit:s]", 0.4, 0.005, 4, 0.001);
release = hslider("[7]release [unit:s]", 1.2, 0.02, 8, 0.001);
volume  = hslider("[8]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// Two slow sines at rates that depend on the note, so the notes of a
// chord wander apart: up to a third of a semitone either way.
wander = 0.6 * os.osc(0.23 + freq * 0.0003) + 0.4 * os.osc(0.61 + freq * 0.0002);
f = max(20, min(freq, ma.SR * 0.12)) * pow(2, drift * wander * 0.33 / 12);

// How sharply the air rings: from 3 (a rush) to 300 (a whistle).
q = 3 * pow(100, max(0, min(1, focus + timbre)));

// Noise ringing at one pitch. A sharper ring lets less air through, so it
// is turned up to stay as loud.
ring(hz) = fi.resonbp(hz, q, 1) / sqrt(q * hz / ma.SR) * 0.1;
rings = _ <: ring(f), ring(2 * f) * octave, ring(3 * f) * fifth :> _;

// Different air for each note, so a chord is not the same hiss at several
// pitches: the same two noises, taken from a different moment.
air(i) = no.noises(2, i) : @(int(freq * 9) % 4093);

held = en.asr(attack, 1, release, gate) * (0.35 + 0.65 * gain) * (1 + 0.6 * pressure);

process = (air(0) : rings), (air(1) : rings) : (\(l, r).((l + r) * 0.5 + (l - r) * 0.5 * width, (l + r) * 0.5 - (l - r) * 0.5 * width)) : *(held), *(held);

// Runs once after all voices are mixed: the volume and a soft ceiling.
effect = par(i, 2, *(volume) : ma.tanh);
