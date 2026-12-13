// Signalbox Bells
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Struck metal that rings on: a church bell, tubular chimes, handbells and a
// singing bowl. A bell rings at several fixed pitches at once that are not a
// plain harmonic series (a church bell has a minor third in it), and no two
// sides of a bell are quite alike, so each pitch slowly warbles. That is what
// this is: eight such pitches per note, the high ones dying first, and a
// clank from the clapper. Up to 8 notes at once.
//
//   bell      what is struck: Church bell, Tubular chimes, Handbell or Bowl
//   strike    a soft strike is round, a hard one is bright with a clank
//   decay     how long a middle C rings, in seconds
//   shimmer   how much each pitch warbles, and how far apart the two sides are
//   hum       how loud the lowest pitch is (a church bell's is an octave down)
//   release   how long a note rings on after the key comes up
//   volume    output level in dB

declare name "Bells";
declare category "Percussion";
declare description "Struck metal that rings on: church bell, tubular chimes, handbells and a singing bowl, each pitch slowly warbling";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder or sliding up brightens that note.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

bell    = nentry("[1]bell [style:menu{'Church bell':0;'Tubular chimes':1;'Handbell':2;'Bowl':3}]", 0, 0, 3, 1);
strike  = hslider("[2]strike", 0.5, 0, 1, 0.01);
decay   = hslider("[3]decay [unit:s]", 6, 0.3, 30, 0.01);
shimmer = hslider("[4]shimmer", 0.3, 0, 1, 0.01);
hum     = hslider("[5]hum", 0.6, 0, 1, 0.01);
release = hslider("[6]release [unit:s]", 4, 0.02, 20, 0.001);
volume  = hslider("[7]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// One of four numbers, by what is struck.
pick(a, b, c, d) = ba.selectn(4, bell, a, b, c, d);

// Where each kind rings, next to the note played. A church bell has its hum
// an octave under the note, a minor third and a fifth above it, and the
// octave; a chime's pitches are those of a tube; a handbell is mostly its
// note and the twelfth; a bowl's lie far apart.
ratio(0) = pick(0.5, 0.62, 1.0, 1.0);
ratio(1) = pick(1.0, 1.21, 2.0, 2.71);
ratio(2) = pick(1.2, 2.0, 3.0, 5.0);
ratio(3) = pick(1.5, 2.99, 4.1, 7.8);
ratio(4) = pick(2.0, 4.17, 5.8, 11.0);
ratio(5) = pick(2.5, 5.56, 7.4, 14.5);
ratio(6) = pick(3.0, 7.14, 9.2, 18.2);
ratio(7) = pick(4.17, 8.9, 11.3, 22.0);
// How loud each is with a middling strike.
level(0) = pick(0.8, 0.25, 1.0, 1.0);
level(1) = pick(1.0, 0.3, 0.15, 0.6);
level(2) = pick(0.7, 1.0, 0.6, 0.35);
level(3) = pick(0.3, 0.8, 0.25, 0.2);
level(4) = pick(0.9, 0.7, 0.15, 0.1);
level(5) = pick(0.4, 0.5, 0.1, 0.05);
level(6) = pick(0.35, 0.3, 0.06, 0.03);
level(7) = pick(0.25, 0.2, 0.04, 0.02);
// How long each rings next to the setting: the hum outlasts everything.
ring(0) = pick(1.6, 1.0, 1.0, 1.0);
ring(1) = pick(1.0, 1.0, 0.6, 0.8);
ring(2) = pick(0.8, 1.0, 0.5, 0.6);
ring(3) = pick(0.6, 0.8, 0.35, 0.45);
ring(4) = pick(0.7, 0.65, 0.25, 0.3);
ring(5) = pick(0.45, 0.5, 0.2, 0.2);
ring(6) = pick(0.35, 0.4, 0.15, 0.15);
ring(7) = pick(0.25, 0.3, 0.1, 0.1);

// High notes ring for less time than low ones: half as long two octaves up.
// A bowl rings twice as long as the others.
length = decay * pick(1, 1, 0.7, 2) * pow(2, 0 - log(max(freq, 20) / 261.63) / log(2) / 2) : max(0.05) : min(60);

hard = strike + timbre + pressure * 0.5 : max(0) : min(1);
// A hard strike and a hard hit both wake the high pitches, the highest most.
wake = 0.3 + 1.1 * hard * (0.4 + 0.6 * gain);
woken(n) = 1 + (wake - 1) * n / 3.5 : max(0.05);

// Counts from 0 to 1, `hz` times a second, and a sine wave looked up from
// it. These give the same samples as os.phasor and os.osc; a compare and a
// subtract are much cheaper here than the floor inside those, and a bell
// has eight pitches to a note.
round1(hz) = ((+(hz / ma.SR) : \(x).(x - (x >= 1))) ~ _)';
sine(phase) = rdtable(65536, os.sinwaveform(65536), int(phase * 65536));

// One pitch of the bell. Two tones a little apart beat against each other:
// their sum is one tone whose level rises and falls, which is how it is made
// here, rising on the left while it falls on the right.
pitch(n) = tone * (1 + warble), tone * (1 - warble) : par(i, 2, *(amount))
with {
    f = freq * ratio(n);
    heard = f < ma.SR * 0.45;
    tone = sine(round1(min(f, ma.SR * 0.45)));
    apart = shimmer * (0.5 + 0.37 * n);          // beats a second
    // A sine-shaped rise and fall that starts in the middle.
    turn = round1(apart) * 2 - 1;
    warble = 0 - 2.4 * turn * (1 - abs(turn));
    floorLevel = select2(n == 0, 1, hum * 1.6);
    amount = heard * level(n) * woken(n) * floorLevel * en.adsre(0.001, length * ring(n), 0, release, gate);
};

// The clapper landing: a few milliseconds of noise around the bell's upper pitches.
clank = no.noise : fi.resonbp(min(freq * ratio(4), ma.SR * 0.4), 2, 1) : *(en.ar(0.0005, 0.02, gate) * hard * 0.5);

process = par(n, 8, pitch(n)) :> (+(clank), +(clank)) : par(i, 2, *(gain * 0.2));

// Runs once after all voices are mixed: the volume, and a soft ceiling so a
// peal of bells never hard-clips.
effect = par(i, 2, *(volume) : ma.tanh);
