// Signalbox Guitar
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A plucked string: guitar, harp, koto, banjo. Each note is a short burst
// from the pick going round and round a delay as long as one swing of the
// string, losing a little of its top on every trip, which is what a real
// string does. Where the string is picked, how hard, and how much the
// string and a hand damp it shape the sound. Up to 12 notes at once.
//
//   pick      where the string is picked: 0 by the bridge (thin, twangy), 1 in the middle (round, hollow)
//   bright    how hard and sharp the pick is
//   decay     how long a middle C rings, in seconds
//   damping   how fast the string loses its top as it rings: low is steel, high is nylon or gut
//   mute      the side of a hand on the strings: shorter and duller
//   body      how much of the wooden box is heard
//   release   how fast a note stops when the key comes up
//   volume    output level in dB

declare name "Guitar";
declare category "Plucked";
declare description "Plucked strings: nylon and steel guitar, harp, koto and banjo, from where and how hard the string is picked";
declare options "[midi:on][nvoices:12]";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: sliding up picks that note brighter, and
// pressing on it damps it like a finger laid on the string.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

pick    = hslider("[1]pick", 0.25, 0, 1, 0.01);
bright  = hslider("[2]bright", 0.6, 0, 1, 0.01);
decay   = hslider("[3]decay [unit:s]", 3, 0.2, 12, 0.01);
damping = hslider("[4]damping", 0.3, 0, 1, 0.01);
mute    = hslider("[5]mute", 0, 0, 1, 0.01);
body    = hslider("[6]body", 0.4, 0, 1, 0.01) : glide(0.02);
release = hslider("[7]release [unit:s]", 0.25, 0.01, 3, 0.001);
volume  = hslider("[8]volume [unit:dB]", -6, -60, 6, 0.1) : ba.db2linear : glide(0.02);

f = max(20, min(freq, ma.SR * 0.2));
swing = ma.SR / f;                       // one swing of the string, in samples
hand = max(0, min(1, mute + pressure));  // everything resting on the string

// What each trip round takes away. `blend` mixes each sample with the one
// before, which dulls the top; `keep` is what is left of the level, set so
// the note has faded to a thousandth after `decay` seconds at middle C, in
// less the higher the note, and much sooner under a hand or after the key
// comes up.
blend = 0.5 * max(0, min(1, damping * 0.6 + hand * 0.4));
lasts = select2(gate, release, decay * (1 - 0.93 * hand) * pow(2, 0 - log(f / 261.63) / log(2) / 3)) : max(0.01);
keep  = pow(0.001, 1 / (f * lasts)) : min(0.9999);
trip  = (_ <: _, mem : *(1 - blend), *(blend) :> _) : *(keep);

// The pick: one swing's worth of noise with the notch a string has for
// where it is picked. Its top is set against the note, so a low string is
// as round for its pitch as a high one, and is lower for a soft pick and a
// soft touch; the level is made up for what the dulling took.
struck = no.noise * en.ar(0.0005, 1 / f + 0.001, gate) : fi.lowpass(1, top) : *(made) : notch
with {
    hard = max(0, min(1, bright + timbre));
    top = f * (1.5 + 24 * hard * (0.3 + 0.7 * gain)) : min(ma.SR * 0.45);
    made = sqrt(6000 / top) : max(0.7) : min(4);
    at = 0.04 + 0.46 * pick;
    notch = _ <: _, de.fdelay(8192, at * swing) : -;
};

// The string. The delay is one swing less what the rest of the loop adds:
// one sample for going round and `blend` of a sample for the dulling.
string = (+ : de.fdelay4(8192, max(2, swing - 1 - blend)) : trip) ~ _;

process = struck : string : *(gain);

// Runs once after all voices are mixed: the box (two bumps where its air
// and its top ring), the volume, and a soft ceiling so big chords never hard-clip.
effect = box : *(volume) : ma.tanh <: _, _
with {
    box = fi.peak_eq(body * 10, 105, 40) : fi.peak_eq(body * 7, 210, 70);
};
