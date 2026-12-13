// Signalbox Piano
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A piano made of strings. Each note is a felt hammer hitting three strings
// tuned a hair apart; each string is a delay one swing long that the hit
// goes round and round, losing a little of its top on every trip. The three
// drift in and out of step, which gives a piano note its slow shimmer and
// its long, two-part fade. A hard hit is bright and a soft one round, and
// lifting the key drops the damper. Up to 16 notes at once.
//
//   hammer    how hard the felt is: soft and round, or hard and bright
//   decay     how long a middle C rings while the key is held, in seconds
//   felt      how fast the strings lose their top: more for a muffled, felted piano
//   detune    how far apart the three strings of a note are tuned: a little is alive, a lot is a bar-room piano
//   width     how far the strings of a note are spread between the sides
//   body      how much of the wooden soundboard is heard
//   release   how fast the damper stops a note when the key comes up
//   volume    output level in dB

declare name "Piano";
declare category "Keys";
declare description "A piano made of strings: a felt hammer on three strings a hair apart, from a soft felted upright to a bright grand or a bar-room piano";
declare options "[midi:on][nvoices:16]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

hammer  = hslider("[1]hammer", 0.5, 0, 1, 0.01);
decay   = hslider("[2]decay [unit:s]", 9, 1, 30, 0.01);
felt    = hslider("[3]felt", 0.2, 0, 1, 0.01);
detune  = hslider("[4]detune", 0.15, 0, 1, 0.01);
width   = hslider("[5]width", 0.6, 0, 1, 0.01) : glide(0.02);
body    = hslider("[6]body", 0.5, 0, 1, 0.01) : glide(0.02);
release = hslider("[7]release [unit:s]", 0.18, 0.02, 3, 0.001);
volume  = hslider("[8]volume [unit:dB]", -6, -60, 6, 0.1) : ba.db2linear : glide(0.02);

f = max(25, min(freq, ma.SR * 0.2));

// What each trip round a string takes away: `blend` of the top, and enough
// of the level that the note has faded to a thousandth after `decay` seconds
// at middle C, sooner the higher the note, and at once under the damper.
blend = 0.5 * max(0, min(1, 0.06 + felt * 0.6));
lasts = select2(gate, release, decay * pow(2, 0 - log(f / 261.63) / log(2) / 2.5)) : max(0.01);
trip(hz) = (_ <: _, mem : *(1 - blend), *(blend) :> _) : *(keep)
with {
    keep = pow(0.001, 1 / (hz * lasts)) : min(0.99995);
};

// The hammer: one knock when the key goes down, rounder for soft felt and a
// soft touch, with the notch a string has for where it is struck (an eighth
// of the way along), and made up in level for some of what the rounding took.
knock = (gate > gate') : fi.lowpass(2, top) : *(made) : struckAt
with {
    hard = max(0, min(1, hammer * (0.2 + 0.8 * gain) + 0.25 * gain));
    top = f * (1.2 + 20 * pow(hard, 1.5)) + 300 + 2500 * hard : min(ma.SR * 0.4);
    // A knock is one sample tall, so a long string would get less of it than a short one.
    made = sqrt(ma.SR / f) / 10 * (pow(14000 / top, 0.25) : max(1) : min(2.5));
    struckAt = _ <: _, de.fdelay(4096, ma.SR / f / 8) : -;
};

// One string, tuned `cents` away from the note.
string(cents) = (+ : de.fdelay4(8192, max(2, ma.SR / hz - 1 - blend)) : trip(hz)) ~ _
with {
    hz = f * pow(2, cents / 1200);
};

// Three strings a few cents apart, the outer two leaning to a side each.
apart = 14 * detune * detune + 0.3 * detune;
process = knock * gain <: string(0 - apart), string(0.11 * apart), string(apart * 0.83)
        : (\(a, b, c).(b * 0.7 + a * (0.5 + 0.5 * width) + c * (0.5 - 0.5 * width),
                       b * 0.7 + c * (0.5 + 0.5 * width) + a * (0.5 - 0.5 * width)))
        : par(i, 2, *(0.9));

// Runs once after all voices are mixed: the soundboard (two bumps where the
// wood rings and a little off the very top), the volume, and a soft ceiling
// so big chords never hard-clip.
effect = par(i, 2, board : *(volume) : ma.tanh)
with {
    board = fi.peak_eq(body * 6, 110, 60) : fi.peak_eq(body * 4, 280, 120) : fi.high_shelf(0 - body * 4, 6000);
};
