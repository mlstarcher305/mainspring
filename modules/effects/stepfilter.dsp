// Signalbox Step Filter
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A low-pass filter that jumps from one setting to the next in a rhythm.
// Sixteen steps go by in time with the track's own clock, and each step
// puts the filter at one of eight heights between `low` and `range`
// octaves above it: a held chord becomes a bubbling sequence, a drum loop
// opens and shuts in a pattern. The steps sit on the clock's grid wherever
// playback starts.
//
//   pattern   the height of the filter on each step, 0 (low) to 7 (high):
//   Up            0123 4567 0123 4567
//   Down          7654 3210 7654 3210
//   Up and down   0246 7642 0246 7642
//   High and low  0707 0707 0707 0707
//   Zigzag        0415 2637 0415 2637
//   Tresillo      7005 0070 7005 0070
//   Wander        3526 1472 5063 1742
//   Long climb    0011 2233 4455 6677
//   step        how long a step is: an eighth, a sixteenth or a thirty-second
//   low         where the filter is on the lowest step
//   range       how many octaves above that the highest step is
//   resonance   how much the filter rings at the place it is
//   glide       how long the filter takes to get to each new step
//   mix         1 = only the filtered sound

declare name "Step Filter";
declare category "EQ and filter";
declare description "A low-pass filter that jumps through sixteen-step patterns in time with the track's clock, for bubbling chords and loops that open and shut";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// Filled in by Signalbox before every block from the track's own clock.
bpm  = hslider("bpm [signalbox:bpm] [hidden:1]", 120, 20, 400, 0.01);
beat = hslider("beat [signalbox:beat] [hidden:1]", 0, 0, 100000000, 0.0001);

pattern   = nentry("[1]pattern [style:menu{'Up':0;'Down':1;'Up and down':2;'High and low':3;'Zigzag':4;'Tresillo':5;'Wander':6;'Long climb':7}]", 4, 0, 7, 1);
size      = nentry("[2]step [style:menu{'Eighth':0;'Sixteenth':1;'Thirty-second':2}]", 1, 0, 2, 1);
low       = hslider("[3]low [unit:Hz] [scale:log]", 250, 40, 2000, 1);
range     = hslider("[4]range [unit:oct]", 4, 0, 6, 0.01);
resonance = hslider("[5]resonance", 0.5, 0, 1, 0.01) : glide(0.02);
slide     = hslider("[6]glide [unit:ms]", 8, 1, 200, 0.1);
mix       = hslider("[7]mix", 1, 0, 1, 0.01) : glide(0.02);

// The eight patterns one after another, sixteen heights each.
heights = waveform{
    0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3, 4, 5, 6, 7,
    7, 6, 5, 4, 3, 2, 1, 0, 7, 6, 5, 4, 3, 2, 1, 0,
    0, 2, 4, 6, 7, 6, 4, 2, 0, 2, 4, 6, 7, 6, 4, 2,
    0, 7, 0, 7, 0, 7, 0, 7, 0, 7, 0, 7, 0, 7, 0, 7,
    0, 4, 1, 5, 2, 6, 3, 7, 0, 4, 1, 5, 2, 6, 3, 7,
    7, 0, 0, 5, 0, 0, 7, 0, 7, 0, 0, 5, 0, 0, 7, 0,
    3, 5, 2, 6, 1, 4, 7, 2, 5, 0, 6, 3, 1, 7, 4, 2,
    0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7
};

// All sixteen steps last this many quarters.
quarters = 16 * ba.selectn(3, size, 0.5, 0.25, 0.125);

// Where in the sixteen steps we are, 0 to 1. The clock's position arrives
// once a block; each time it moves, the cycle is put where the clock says,
// and in between (and while the clock stands still) it runs on at the tempo.
tick = max(bpm, 1) / 60 / quarters / ma.SR;
cycle = turn ~ _
with {
    turn(was) = select2((beat != beat') * (apart > 0.002), was + tick, there) : ma.frac
    with {
        there = beat / quarters;
        apart = abs(ma.frac(there - was - tick + 0.5) - 0.5);
    };
};

now = int(cycle * 16) % 16;
height = heights, int(pattern) * 16 + now : rdtable;

// The filter moves in pitch, so every height is the same musical distance
// from the next, and takes `glide` to get there.
place = height / 7 * range : si.smooth(ba.tau2pole(slide * 0.001 / 3));
cutoff = low * pow(2, place) : min(ma.SR * 0.45);
q = 0.7 + resonance * resonance * 9;

// A ringing filter is louder at the place it rings; some of that is taken
// back so turning resonance up does not turn the sound up.
side(x) = x * (1 - mix) + (x : fi.resonlp(cutoff, q, 1 / sqrt(q / 0.7))) * mix;
process = side, side;
