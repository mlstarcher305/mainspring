// Signalbox Upright Bass
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A double bass played with the fingers, as in jazz, folk and old soul
// records. A long thick string is pulled sideways and let go: there is the
// thump of the finger and the string landing on the fingerboard, then a
// deep note that swells for an instant and dies away sooner than a bass
// guitar's would. Pulled hard, the string rattles against the fingerboard
// as it rings, which players call growl. The big hollow body speaks under
// everything. Up to 4 notes at once.
//
//   pull      how far the string is pulled: soft and round to hard and woody
//   growl     how much the string rattles against the fingerboard
//   thump     how loud the finger and the fingerboard are at the start of a note
//   decay     how long an open A string rings, in seconds
//   gut       0 steel strings (long, clear), 1 gut strings (short, dark, thuddy)
//   body      how much of the hollow body is heard
//   release   how fast a note stops when the key comes up
//   volume    output level in dB

declare name "Upright Bass";
declare category "Bass";
declare description "A double bass played with the fingers: thump, a deep woody note, growl when pulled hard, steel or gut strings";
declare options "[midi:on][nvoices:4]";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 55, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: sliding up pulls that note harder, and
// pressing on it damps it like a hand laid on the string.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

pull    = hslider("[1]pull", 0.5, 0, 1, 0.01);
growl   = hslider("[2]growl", 0.3, 0, 1, 0.01);
thump   = hslider("[3]thump", 0.5, 0, 1, 0.01);
decay   = hslider("[4]decay [unit:s]", 4, 0.3, 15, 0.01);
gut     = hslider("[5]gut", 0.3, 0, 1, 0.01);
body    = hslider("[6]body", 0.6, 0, 1, 0.01) : glide(0.02);
release = hslider("[7]release [unit:s]", 0.15, 0.01, 3, 0.001);
volume  = hslider("[8]volume [unit:dB]", -6, -60, 6, 0.1) : ba.db2linear : glide(0.02);

f = max(20, min(freq, ma.SR * 0.1));
swing = ma.SR / f;                       // one swing of the string, in samples
hard = max(0, min(1, pull + timbre));
force = 0.3 + 0.7 * gain;

// What each trip round takes away. The top goes first: a smoothing of
// `lag` samples, a set part of one swing, more for gut and under a hand.
// `keep` is what is left of the level, set so the note has faded to a
// thousandth after `decay` seconds at the open A string, sooner the higher
// the note, with gut, under a hand, and after the key comes up.
lag   = (0.7 + 1.6 * gut + 2.5 * pressure) * swing / 300;
lasts = select2(gate, release, decay * (1 - 0.6 * gut) * pow(0.05, pressure) * pow(2, 0 - log(f / 55) / log(2) / 2.5)) : max(0.01);
keep  = pow(0.001, 1 / (f * lasts)) : min(0.9999);
trip  = si.smooth(lag / (1 + lag)) : *(keep);

// The pull: one swing's worth of noise, let go about a fifth of the way
// along the string, rounder for a soft pull and for gut.
struck = no.noises(2, 0) * en.ar(0.0005, 1 / f + 0.001, gate) : fi.lowpass(2, top) : *(made)
         <: _, de.fdelay(8192, 0.2 * swing) : -
with {
    top = f * (2 + (3 + 16 * hard * hard) * force * (1 - 0.5 * gut)) : min(ma.SR * 0.45);
    made = sqrt(1200 / top) : max(0.6) : min(4);
};

// The fingerboard. A string swinging widely touches the wood at the tip of
// each swing, and the tip is knocked flat, which rattles. The swings have
// to be big to reach, so the rattle is there after a hard pull and goes
// as the note dies down. What is knocked off has its average taken out.
amount = growl * (0.3 + 0.7 * hard * force);
board(x) = x - 0.3 * amount * (knocked - (knocked : si.smooth(ba.tau2pole(0.05))))
with {
    touches = (max(0, x) : an.amp_follower_ar(0.0005, 0.25)) * (0.9 - 0.25 * amount);
    // Touching the wood is sudden: the tip is cut off and a little more with it.
    knocked = max(0, x - touches) + (x > touches) * 0.25 * touches;
};

// The string. The delay is one swing less what the rest of the loop adds:
// one sample for going round and `lag` samples for the smoothing.
string = (+ : de.fdelay4(8192, max(2, swing - 1 - lag)) : board : trip) ~ _;

// The finger leaving the string and the string landing on the wood: a low
// knock at the start of every note, the same whatever the pitch.
knock = no.noises(2, 1) * en.ar(0.001, 0.03, gate) : fi.lowpass(2, 350 + 900 * hard) : fi.highpass(1, 70) : *(thump * 1.2);

process = (struck : string : *(3.2)), knock :> *(force * 0.65);

// Runs once after all voices are mixed: the body (the air in it, then two
// places where the wood rings, and the top rolled off as a big box does),
// the volume, and a soft ceiling.
effect = box : *(volume) : ma.tanh <: _, _
with {
    box = fi.peak_eq(body * 7, 62, 30) : fi.peak_eq(body * 5, 110, 50) : fi.peak_eq(body * 4, 220, 90)
        : fi.lowpass(1, 6000 - 3500 * body);
};
