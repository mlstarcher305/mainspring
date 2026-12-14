// Signalbox Shakers
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Things that are shaken: a maraca, a cabasa, a tambourine and sleigh
// bells. Nothing is recorded. Each key is one shake: beads or jingles are
// thrown against their shell, many at first and fewer as they settle, and
// every hit rings the shell for a moment. Seeds in a gourd make a hiss with
// a pitch; metal jingles ring at their own notes. Higher keys shake a
// smaller one. How long a key is held does not matter.
//
//   shaker   Maraca, Cabasa, Tambourine or Sleigh bells
//   beads    how many beads or jingles there are: few are heard one by one
//   length   how long a shake takes to settle
//   size     smaller and higher, or bigger and lower, in octaves
//   back     the hand coming back: a second, softer shake this long after the first (0 = none)
//   volume   output level in dB

declare name "Shakers";
declare category "Percussion";
declare description "A maraca, a cabasa, a tambourine and sleigh bells, made from beads thrown against a shell: every key is one shake, with the hand coming back if wanted";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 261.63, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

shaker = nentry("[1]shaker [style:menu{'Maraca':0;'Cabasa':1;'Tambourine':2;'Sleigh bells':3}]", 0, 0, 3, 1);
beads  = hslider("[2]beads", 0.6, 0, 1, 0.01);
length = hslider("[3]length [unit:s]", 0.15, 0.02, 2, 0.001);
size   = hslider("[4]size [unit:oct]", 0, -1, 1, 0.01);
back   = hslider("[5]back [unit:ms]", 0, 0, 400, 1) * 0.001;
volume = hslider("[6]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

of(maraca, cabasa, tambourine, bells) = ba.selectn(4, shaker, maraca, cabasa, tambourine, bells);

struck = gate > gate';
since = (+(1 / ma.SR) : *(1 - struck)) ~ _;
played = gate : max ~ _;
// The force of the last key, kept after it comes up.
force = (0.3 + 0.7 * gain) : ba.sAndH(struck);

// How hard the beads are flying: up at once, then settling.
long = length * of(1, 0.7, 1.5, 2.2);
thrown(t) = exp(0 - max(t, 0) * 6.9 / long) * (1 - exp(0 - max(t, 0) * 900)) * (t > 0);
energy = (thrown(since) + 0.55 * thrown(since - back) * (back > 0)) * played;

// Beads hitting the shell: so many a second while they fly hard, each a
// tick of its own strength. Few of them are heard one by one.
many = of(5000, 9000, 700, 450) * (0.04 + beads * beads) * energy;
tick = (abs(no.noises(3, 0)) > 1 - many / ma.SR) * no.noises(3, 1) * energy;

// The shell: three rings, wide and dull for a gourd of seeds, narrow and
// bright for metal. A smaller shaker is higher; an octave of keys is half an octave of pitch.
up = pow(2, size + log(max(freq, 20) / 261.63) / log(2) / 2);
ring(hz, q, level) = fi.resonbp(min(hz * up, ma.SR * 0.45), q, level);
shell = _ <: ring(of(3200, 5600, 2600, 2500), of(2.5, 4, 35, 80), 1),
             ring(of(6500, 9200, 5600, 5300), of(2, 3, 45, 90), of(0.5, 0.7, 0.9, 0.9)),
             ring(of(1500, 12500, 8100, 8300), of(2, 3, 55, 100), of(0.15, 0.3, 0.7, 0.8)) :> _;

// Under the ticks there is a faint rustle of everything else moving, which
// also keeps a shake of a few jingles sounding between one tick and the next.
rustle = no.noises(3, 2) * sqrt(energy) * 0.003;
process = tick : shell : *(of(1.8, 1.4, 1, 1)) : +(rustle) : *(force);

effect = *(volume) : ma.tanh <: _, _;
