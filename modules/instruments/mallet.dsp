// Signalbox Mallets
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Bars and tines struck with a mallet: marimba, vibraphone, glockenspiel and
// kalimba. A struck bar rings at a few fixed pitches above its note that are
// not a plain harmonic series, and the high ones die away first; that is all
// this is: four sines per note, each with its own fade, and a short knock from
// the mallet. Up to 12 notes at once.
//
//   bar       what is struck: Marimba, Vibraphone, Glockenspiel or Kalimba
//   hardness  a soft mallet is round, a hard one is bright with a click
//   decay     how long a middle C rings, in seconds (metal rings longer than wood)
//   release   how fast a note stops when the key comes up
//   tremolo   the vibraphone's motor: how deeply the sound pulses
//   speed     how fast it pulses
//   volume    output level in dB

declare name "Mallets";
declare category "Percussion";
declare options "[midi:on][nvoices:12]";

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

bar      = nentry("[1]bar [style:menu{'Marimba':0;'Vibraphone':1;'Glockenspiel':2;'Kalimba':3}]", 0, 0, 3, 1);
hardness = hslider("[2]hardness", 0.5, 0, 1, 0.01);
decay    = hslider("[3]decay [unit:s]", 1.2, 0.1, 8, 0.01);
release  = hslider("[4]release [unit:s]", 0.4, 0.01, 4, 0.001);
tremolo  = hslider("[5]tremolo", 0, 0, 1, 0.01) : glide(0.02);
speed    = hslider("[6]speed [unit:Hz]", 5, 0.5, 12, 0.01);
volume   = hslider("[7]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// One of four numbers, by what is struck.
pick(a, b, c, d) = ba.selectn(4, bar, a, b, c, d);

// Where each bar rings above its note. A marimba or vibraphone bar is carved
// underneath until its second pitch sits two octaves up; a glockenspiel bar is
// left plain; a kalimba tine is held at one end.
ratio(1) = pick(4.0, 4.0, 2.756, 5.6);
ratio(2) = pick(10.0, 10.0, 5.404, 14.2);
ratio(3) = pick(17.6, 19.0, 8.933, 21.0);
// How loud each is with a middling mallet.
level(1) = pick(0.30, 0.20, 0.45, 0.18);
level(2) = pick(0.10, 0.06, 0.25, 0.07);
level(3) = pick(0.03, 0.02, 0.12, 0.02);
// How long each rings next to the note itself: wood swallows the high ones.
ring(1) = pick(0.30, 0.55, 0.60, 0.25);
ring(2) = pick(0.12, 0.30, 0.40, 0.10);
ring(3) = pick(0.06, 0.15, 0.25, 0.05);
// Metal rings longer than wood for the same setting.
metal = pick(1.0, 6.0, 4.0, 1.5);

// High notes ring for less time than low ones: half as long two octaves up.
length = decay * metal * pow(2, 0 - log(max(freq, 20) / 261.63) / log(2) / 2) : max(0.03) : min(30);

hard = hardness + timbre + pressure * 0.5 : max(0) : min(1);
// A hard hit and a hard mallet both wake the high pitches.
wake = (0.25 + 1.5 * hard) * (0.4 + 0.6 * gain);

note = os.osc(freq) * en.adsre(0.001, length, 0, release, gate);
over(n) = os.osc(min(f, ma.SR * 0.45)) * (f < ma.SR * 0.45) * level(n) * wake
          * en.adsre(0.001, length * ring(n), 0, release, gate)
with {
    f = freq * ratio(n);
};
// The mallet landing: a few milliseconds of noise, duller for a soft mallet.
knock = no.noise : fi.lowpass(1, 600 + 6000 * hard) : *(en.ar(0.0005, 0.012, gate) * hard * 0.35);

process = (note + over(1) + over(2) + over(3) + knock) * gain * 0.7;

// Runs once after all voices are mixed: the motor's pulse (a little apart on
// the two sides), the volume, and a soft ceiling so big chords never hard-clip.
effect = _ <: side(0), side(0.6)
with {
    side(apart) = *(1 - tremolo * (0.5 + 0.5 * os.oscp(speed, apart))) : *(volume) : ma.tanh;
};
