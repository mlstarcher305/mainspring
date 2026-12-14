// Signalbox Gong
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A big sheet of metal hit with a mallet. The note you play is the lowest
// thing it sings, and above it sit partials that are not in tune with it
// or with each other, which is what makes metal sound like metal. A real
// gong does not answer at once: the low boom comes first and the upper
// partials and the wash swell in after it. A hard stroke on a small gong
// also bends the pitch as it settles, the swoop of an opera gong.
//
//   mallet    soft felt (0, mostly boom) to hard wood (1, bright and clangy)
//   bloom     how much the upper partials swell in after the stroke
//   wash      how much of the hissing shimmer of a tam-tam there is
//   shimmer   how much the partials slowly beat against each other
//   bend      the pitch starts this far off and settles: up to 3 semitones
//             below (negative) or above (positive)
//   ring      how long it rings, in seconds
//   release   how fast a hand stops it when the key comes up
//   volume    output level in dB

declare name "Gong";
declare category "Percussion";
declare description "A big sheet of metal hit with a mallet: gongs, tam-tams and singing bowls, with a boom first, a bloom after it and a bend as it settles";
declare options "[midi:on][nvoices:4]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 110, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: sliding up makes that stroke harder.
timbre = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

mallet  = hslider("[1]mallet", 0.35, 0, 1, 0.01);
bloom   = hslider("[2]bloom", 0.5, 0, 1, 0.01);
wash    = hslider("[3]wash", 0.3, 0, 1, 0.01);
shimmer = hslider("[4]shimmer", 0.4, 0, 1, 0.01);
bend    = hslider("[5]bend", 0, -1, 1, 0.01);
ring    = hslider("[6]ring [unit:s]", 6, 0.3, 20, 0.01);
release = hslider("[7]release [unit:s]", 2.5, 0.02, 10, 0.001);
volume  = hslider("[8]volume [unit:dB]", -6, -60, 6, 0.1) : ba.db2linear : glide(0.02);

struck = gate > gate';
since = (+(1 / ma.SR) : *(1 - struck)) ~ _;

force = 0.25 + 0.75 * gain;
hard = mallet + timbre : max(0) : min(1);

// A small gong rings for less time than a big one.
length = ring * pow(2, 0 - log(max(freq, 20) / 110) / log(2) / 3) : max(0.05) : min(30);

// The bend is deeper the harder the stroke, and is over in about half a second.
f = max(20, min(freq, ma.SR * 0.06)) * pow(2, bend * 3 * force * exp(0 - since * 5) / 12);

// One way the sheet moves: `times` the pitch of the note, number `i` from
// the bottom. Each has its own counter, started again by every stroke.
// The higher ones are quieter with a soft mallet, die sooner, come in
// later the more bloom there is, and waver slowly at their own speed.
mode(i, times, speed) = sin(2 * ma.PI * turn) * level * fade * swell * waver
with {
    turn = ((+(times * f / ma.SR) : \(x).(x - (x >= 1))) ~ *(1 - struck))';
    level = pow(0.42 + 0.4 * hard, i) * (1 + 1.2 * bloom * (i > 0));
    fade = exp(0 - since * 6.9 * (1 + 0.12 * i) / length) * (since > 0);
    swell = 1 - exp(0 - since / (0.002 + 0.16 * bloom * i));
    waver = 1 - shimmer * 0.35 * (i > 0) * (1 + sin(2 * ma.PI * speed * since));
};

tone = mode(0, 1, 0) + mode(1, 1.48, 0.7) + mode(2, 1.97, 1.1) + mode(3, 2.43, 1.7)
     + mode(4, 2.91, 2.3) + mode(5, 3.47, 0.9) + mode(6, 4.09, 2.9) + mode(7, 4.83, 1.3);

// The wash: hiss around the upper partials that swells in after the boom
// and is gone before the note is.
hiss = no.noise : fi.resonbp(min(f * 20, ma.SR * 0.3), 0.7, 1) : fi.highpass(1, 1200)
     : *(wash * (0.3 + 0.7 * hard) * 4.5 * (1 - exp(0 - since / (0.03 + 0.5 * bloom))) * exp(0 - since * 6.9 / (length * 0.45)) * (since > 0));

// The mallet landing: a short thump, sharper with wood.
landing = no.noise : fi.lowpass(2, 200 + 4000 * hard * hard) : *(exp(0 - since / (0.006 + 0.02 * (1 - hard))) * (since > 0) * (0.2 + 0.5 * hard));

held = en.asr(0.001, 1, release, gate);
process = (tone + hiss + landing) * force * held * 0.3;

// Runs once after all voices are mixed: the volume and a soft ceiling so
// several gongs together never hard-clip.
effect = *(volume) : ma.tanh <: _, _;
