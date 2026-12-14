// Signalbox Electric Guitar
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A solid electric guitar, plugged straight in: steel strings heard through
// a pickup, with no wooden box to speak for them. By the neck the pickup is
// round and warm, by the bridge it is thin and bites. The tone knob rolls
// the top off, the side of the hand on the strings gives the short chug of
// rhythm parts, and `crunch` pushes a small amp. It is made to go into the
// Amp, Overdrive and Fuzz effects, which is where an electric guitar gets
// most of its sound. Up to 8 notes at once.
//
//   pick     from a soft thumb (0) to a hard pick (1)
//   pickup   where the string is heard: 0 by the neck, 1 by the bridge
//   tone     the tone knob: how much of the top is let through
//   sustain  how long an open note rings, in seconds
//   mute     the side of the hand resting on the strings
//   crunch   how hard the amp is pushed
//   release  how fast a note stops when the key comes up
//   volume   output level in dB

declare name "Electric Guitar";
declare category "Plucked";
declare description "A solid electric guitar plugged straight in: neck or bridge pickup, a tone knob, palm mutes and a little crunch, ready for the Amp";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 110, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: sliding up picks that note harder, and
// pressing on it damps it like a finger laid on the string.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

pick    = hslider("[1]pick", 0.6, 0, 1, 0.01);
pickup  = hslider("[2]pickup", 0.5, 0, 1, 0.01);
tone    = hslider("[3]tone", 0.7, 0, 1, 0.01) : glide(0.02);
sustain = hslider("[4]sustain [unit:s]", 8, 0.3, 30, 0.01);
mute    = hslider("[5]mute", 0, 0, 1, 0.01);
crunch  = hslider("[6]crunch", 0.15, 0, 1, 0.01) : glide(0.02);
release = hslider("[7]release [unit:s]", 0.15, 0.01, 3, 0.001);
volume  = hslider("[8]volume [unit:dB]", -6, -60, 6, 0.1) : ba.db2linear : glide(0.02);

f = max(20, min(freq, ma.SR * 0.2));
swing = ma.SR / f;                       // one swing of the string, in samples
hand = max(0, min(1, mute + pressure));  // everything resting on the string

// What each trip round takes away. The top goes first: a smoothing of
// `lag` samples, a set part of one swing, so every string loses the same
// share of each overtone on every trip (a little for bare steel, much more
// under a palm). `keep` is what is left of the level, set so the note has
// faded to a thousandth after `sustain` seconds at the open A string, sooner
// the higher the note, and much sooner under a palm or after the key comes up.
lag   = (0.2 + 2.5 * hand) * swing / 300;
lasts = select2(gate, release, sustain * pow(0.02, hand) * pow(2, 0 - log(f / 110) / log(2) / 3)) : max(0.01);
keep  = pow(0.001, 1 / (f * lasts)) : min(0.9999);
trip  = si.smooth(lag / (1 + lag)) : *(keep);

// The pick: one swing's worth of noise. A thumb is soft and round, a pick
// is hard and has a click; a harder touch is brighter with either.
struck = no.noise * en.ar(0.0005, 1 / f + 0.001, gate) : fi.lowpass(2, top) : *(made)
with {
    hard = max(0, min(1, pick + timbre));
    top = f * (3 + (5 + 30 * hard * hard) * gain) : min(ma.SR * 0.45);
    made = sqrt(4000 / top) : max(0.6) : min(4);
};

// The string. The delay is one swing less what the rest of the loop adds:
// one sample for going round and `lag` samples for the smoothing.
string = (+ : de.fdelay4(8192, max(2, swing - 1 - lag)) : trip) ~ _;

// The pickup hears the string at one place along it, which takes out the
// overtones that stand still there: every fourth one by the neck, far
// fewer by the bridge, where the low ones are also weaker and the sound is thin.
heard(x) = (x - de.fdelay(8192, at * swing, x)) * 0.7
with {
    at = 0.25 - 0.19 * pickup;
};

process = struck : string : heard : *((0.25 + 0.75 * gain) * 3.2);

// Runs once after all voices are mixed: the tone knob, the amp (pushed
// harder it flattens the pick and holds the note up, and the notes of a
// chord start to grind against each other), the volume, and a soft ceiling.
effect = fi.lowpass(2, 500 * pow(16, tone)) : amp : *(volume) : ma.tanh <: _, _
with {
    push = 1 + 14 * crunch * crunch;
    amp(x) = ma.tanh(x * push) / pow(push, 0.7);
};
