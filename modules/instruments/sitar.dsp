// Signalbox Sitar
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A plucked string that buzzes, with more strings beside it that nobody
// plays. The buzz comes from a wide, curved bridge: on every swing the
// string touches the curve, and that keeps putting back the top of the
// sound when a plain string's would have gone. The other strings are tuned to
// one note, its fifth and its octaves; they ring by themselves whenever the
// playing lands on something they share, and carry on after it stops.
// Sitar, tanpura, and with the buzz down, a dry lute. Up to 8 notes at once.
//
//   buzz      how much the bridge buzzes
//   bright    how hard and sharp the pluck is
//   decay     how long a middle C rings, in seconds
//   strings   how loud the strings that ring in sympathy are
//   tuning    the note those strings are tuned to
//   ring      how long they carry on, in seconds
//   release   how fast a note stops when the key comes up
//   volume    output level in dB

declare name "Sitar";
declare category "Plucked";
declare description "A buzzing plucked string with strings beside it that ring in sympathy: sitar and tanpura";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: sliding up makes that note buzz more.
timbre = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

buzz    = hslider("[1]buzz", 0.6, 0, 1, 0.01);
bright  = hslider("[2]bright", 0.6, 0, 1, 0.01);
decay   = hslider("[3]decay [unit:s]", 4, 0.2, 12, 0.01);
strings = hslider("[4]strings", 0.5, 0, 1, 0.01) : glide(0.02);
tuning  = nentry("[5]tuning [style:menu{'C':0;'C sharp':1;'D':2;'E flat':3;'E':4;'F':5;'F sharp':6;'G':7;'A flat':8;'A':9;'B flat':10;'B':11}]", 0, 0, 11, 1);
ring    = hslider("[6]ring [unit:s]", 4, 0.5, 12, 0.01);
release = hslider("[7]release [unit:s]", 0.4, 0.01, 3, 0.001);
volume  = hslider("[8]volume [unit:dB]", -6, -60, 6, 0.1) : ba.db2linear : glide(0.02);

f = max(20, min(freq, ma.SR * 0.2));
swing = ma.SR / f;                       // one swing of the string, in samples

// What each trip round takes away: a little of the top and a little of the
// level, set so the note has faded to a thousandth after `decay` seconds at
// middle C, in less the higher the note and much sooner after the key comes up.
blend = 0.3;
lasts = select2(gate, release, decay * pow(2, 0 - log(f / 261.63) / log(2) / 3)) : max(0.01);
keep  = pow(0.001, 1 / (f * lasts)) : min(0.9999);
trip  = (_ <: _, mem : *(1 - blend), *(blend) :> _) : *(keep);

// The pluck: one swing's worth of noise, plucked near the bridge.
struck = no.noise * en.ar(0.0005, 1 / f + 0.001, gate) : fi.lowpass(1, top) : *(made) : notch
with {
    top = f * (2 + 22 * bright * (0.3 + 0.7 * gain)) : min(ma.SR * 0.45);
    made = sqrt(6000 / top) : max(0.7) : min(4);
    notch = _ <: _, de.fdelay(8192, 0.09 * swing) : -;
};

// The bridge. On each swing the string comes down on the curve and the
// tip of the swing is knocked flat, which puts back the top that the string
// keeps losing. How high the string has to swing to touch goes by how big
// its swings are now, so a note buzzes all the way down as it dies. What is
// knocked off has its average taken out, so the string never drifts to one side.
amount = max(0, min(1, buzz + timbre));
bridge(x) = x - 0.9 * amount * (knocked - (knocked : si.smooth(ba.tau2pole(0.05))))
with {
    touches = (x : an.amp_follower_ar(0.0005, 0.08)) * (0.75 - 0.4 * amount);
    knocked = max(0, x - touches);
};

// The string. The delay is one swing less what the rest of the loop adds:
// one sample for going round and `blend` of a sample for the dulling.
string = (+ : de.fdelay4(8192, max(2, swing - 1 - blend)) : bridge : trip) ~ _;

process = struck : string : *(gain);

// Runs once after all voices are mixed: the strings that ring in sympathy,
// the gourd, the volume, and a soft ceiling so nothing ever hard-clips.
effect = fi.dcblockerat(30) <: _, (beside : fi.dcblockerat(30) : *(strings)) :> gourd : *(volume) : ma.tanh <: _, _
with {
    low = 130.8128 * pow(2, tuning / 12);
    // One string nobody plays: it takes in a little of everything and keeps
    // what falls on its own note and that note's partials.
    // Half of each sample and half of the one before takes its top away
    // quickly, as a thin slack string loses it, and is half a sample of delay.
    one(hz) = *(0.05) : (+ : de.fdelay(4096, max(2, ma.SR / hz - 1.5)) : (_ <: _, mem :> *(0.5)) : *(g)) ~ _
    with {
        g = pow(0.001, 1 / (hz * ring)) : min(0.9999);
    };
    beside = _ <: one(low), one(low * 1.5), one(low * 2), one(low * 3) :> _;
    gourd = fi.peak_eq(5, 190, 90) : fi.peak_eq(3, 520, 200);
};
