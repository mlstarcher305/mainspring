// Signalbox Bass Guitar
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// An electric bass: a heavy string, plucked with a finger or a pick, heard
// through a pickup. Where the pickup sits decides the sound as much as the
// hand does: by the neck it is round and deep, by the bridge it is thin and
// growls. The tone knob rolls the top off like the one on the instrument, a
// palm on the strings makes the short thud of old soul records, and an amp
// pushed a little holds the note up. Up to 4 notes at once.
//
//   pluck    from the soft pad of a finger (0) to a hard pick (1)
//   pickup   where the string is heard: 0 by the neck, 1 by the bridge
//   tone     the tone knob: how much of the top is let through
//   decay    how long an open note rings, in seconds
//   mute     a palm resting on the strings
//   growl    how hard the amp is pushed
//   release  how fast a note stops when the key comes up
//   volume   output level in dB

declare name "Bass Guitar";
declare category "Bass";
declare description "Electric bass: fingered or picked, neck or bridge pickup, a tone knob, palm mutes and an amp that growls";
declare options "[midi:on][nvoices:4]";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 55, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: sliding up plucks that note harder, and
// pressing on it damps it like a finger laid on the string.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

pluck   = hslider("[1]pluck", 0.3, 0, 1, 0.01);
pickup  = hslider("[2]pickup", 0.3, 0, 1, 0.01);
tone    = hslider("[3]tone", 0.6, 0, 1, 0.01) : glide(0.02);
decay   = hslider("[4]decay [unit:s]", 10, 0.3, 30, 0.01);
mute    = hslider("[5]mute", 0, 0, 1, 0.01);
growl   = hslider("[6]growl", 0.2, 0, 1, 0.01) : glide(0.02);
release = hslider("[7]release [unit:s]", 0.12, 0.01, 3, 0.001);
volume  = hslider("[8]volume [unit:dB]", -6, -60, 6, 0.1) : ba.db2linear : glide(0.02);

f = max(20, min(freq, ma.SR * 0.1));
swing = ma.SR / f;                       // one swing of the string, in samples
hand = max(0, min(1, mute + pressure));  // everything resting on the string

// What each trip round takes away. The top goes first: a smoothing of
// `lag` samples, a set part of one swing, so every string loses the same
// share of each overtone on every trip (a wound string is dull to begin
// with, and duller under a palm). `keep` is what is left of the level, set
// so the note has faded to a thousandth after `decay` seconds at the open A
// string, sooner the higher the note, and much sooner under a palm or after
// the key comes up.
lag   = (0.6 + 2.5 * hand) * swing / 300;
lasts = select2(gate, release, decay * pow(0.02, hand) * pow(2, 0 - log(f / 55) / log(2) / 3)) : max(0.01);
keep  = pow(0.001, 1 / (f * lasts)) : min(0.9999);
trip  = si.smooth(lag / (1 + lag)) : *(keep);

// The pluck: one swing's worth of noise. A finger is soft and round, a pick
// is hard and has a click; a harder touch is brighter with either.
struck = no.noise * en.ar(0.0005, 1 / f + 0.001, gate) : fi.lowpass(2, top) : *(made)
with {
    hard = max(0, min(1, pluck + timbre));
    top = f * (2 + (5 + 30 * hard * hard) * gain) : min(ma.SR * 0.45);
    made = sqrt(1500 / top) : max(0.6) : min(4);
};

// The string. The delay is one swing less what the rest of the loop adds:
// one sample for going round and `lag` samples for the smoothing.
string = (+ : de.fdelay4(8192, max(2, swing - 1 - lag)) : trip) ~ _;

// The pickup hears the string at one place along it, which takes out the
// overtones that stand still there: every fourth one by the neck, far
// fewer by the bridge, where the low ones are also weaker.
heard(x) = (x - de.fdelay(8192, at * swing, x)) * 0.7
with {
    at = 0.25 - 0.17 * pickup;
};

process = struck : string : heard : *((0.4 + 0.6 * gain) * 4);

// Runs once after all voices are mixed: the tone knob, the amp (pushed
// harder it flattens the pluck and holds the note up), the volume, and a
// soft ceiling.
effect = fi.lowpass(2, 250 * pow(24, tone)) : amp : *(volume) : ma.tanh <: _, _
with {
    push = 1 + 9 * growl * growl;
    amp(x) = ma.tanh(x * push) / pow(push, 0.7);
};
