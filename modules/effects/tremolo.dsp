// Signalbox Tremolo
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Turns the level up and down in a steady cycle, in time with the track's own
// clock if you like. With `pan` up the two sides take turns, so the sound
// moves from left to right and back.
//
//   depth     how far the level drops at the bottom of each cycle (1 = to silence)
//   shape     0 = smooth (a sine), 1 = hard on and off (a chopper)
//   pan       0 = both sides move together, 1 = the sides take turns (auto-pan)
//   sync      1 = the cycle keeps time with the clock and sits on its beats, 0 = use `rate`
//   division  one cycle every: 0 = bar of 4/4 (4 quarters), 1 = half, 2 = quarter,
//             3 = eighth, 4 = eighth triplet, 5 = sixteenth
//   rate      cycles a second when not synced

declare name "Tremolo";
declare category "Modulation";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// Filled in by Signalbox before every block with the track's tempo.
bpm = hslider("bpm [signalbox:bpm] [hidden:1]", 120, 20, 400, 0.01);

depth    = hslider("[1]depth", 0.6, 0, 1, 0.01) : glide(0.02);
shape    = hslider("[2]shape", 0, 0, 1, 0.01) : glide(0.02);
pan      = hslider("[3]pan", 0, 0, 1, 0.01) : glide(0.02);
sync     = nentry("[4]sync [style:menu{'Off':0;'On':1}]", 1, 0, 1, 1);
division = nentry("[5]division [style:menu{'Bar':0;'Half':1;'Quarter':2;'Eighth':3;'Eighth triplet':4;'Sixteenth':5}]", 3, 0, 5, 1);
freeHz   = hslider("[6]rate [unit:Hz]", 5, 0.05, 20, 0.01);

quarters = ba.selectn(6, division, 4, 2, 1, 0.5, 1 / 3, 0.25);
syncedHz = max(bpm, 1) / 60 / quarters;
// Where in the cycle we are, 0 to 1. Synced, it goes by where the track's
// clock is, so the cycle sits on the beat wherever playback starts and
// after every jump. The clock's position arrives once a block: the cycle
// runs on at the tempo by itself and is only put right when it is more than
// a hundredth of a cycle from where the clock says.
beat = hslider("beat [signalbox:beat] [hidden:1]", 0, 0, 100000000, 0.0001);
cycle = follow ~ _
with {
    step = select2(sync, freeHz, syncedHz) / ma.SR;
    follow(was) = select2(sync * (beat != beat') * (apart > 0.01), was + step, there) : ma.frac
    with {
        there = beat / quarters;
        apart = abs(ma.frac(there - was - step + 0.5) - 0.5);
    };
};

// The level through one cycle, from 1 (open) down to 0 (shut) and back. The
// cycle starts open, so a synced tremolo lets the beat itself through.
// `shape` sharpens the sine towards a square; the edges stay a few
// milliseconds long so the chopper does not click.
wave(offset) = 0.5 + 0.5 * (sharp : ma.tanh) / ma.tanh(k)
with {
    k = 1 + shape * 24;
    sharp = k * cos(2 * ma.PI * (cycle + offset));
};

gain(offset) = 1 - depth * (1 - wave(offset));

// At pan 1 the right side is half a cycle behind the left.
process = *(gain(0)), *(gain(0.5 * pan));
