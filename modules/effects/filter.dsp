// Signalbox Filter
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A resonant filter with a sweep that can follow the track's own clock.
//
//   mode       0 = low-pass (keeps the lows), 1 = band-pass, 2 = high-pass
//   cutoff     where the filter turns
//   resonance  a peak at the cutoff; high values whistle
//   sweep      how far the cutoff moves up and down, in octaves
//   sync       1 = the sweep keeps time with the clock, 0 = use `rate`
//   division   one sweep every: 0 = 4 bars of 4/4 (16 quarters), 1 = 8, 2 = 4,
//              3 = 2, 4 = 1 quarter, 5 = an eighth
//   rate       sweeps a second when not synced

declare name "Filter";
declare category "EQ and filter";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// Filled in by Signalbox before every block with the track's tempo.
bpm = hslider("bpm [signalbox:bpm] [hidden:1]", 120, 20, 400, 0.01);

mode      = nentry("[1]mode [style:menu{'Low-pass':0;'Band-pass':1;'High-pass':2}]", 0, 0, 2, 1);
cutoff    = hslider("[2]cutoff [unit:Hz] [scale:log]", 1200, 30, 18000, 1) : glide(0.03);
resonance = hslider("[3]resonance", 0.3, 0, 1, 0.01) : glide(0.03);
sweep     = hslider("[4]sweep [unit:oct]", 0, 0, 4, 0.01) : glide(0.05);
sync      = nentry("[5]sync [style:menu{'Off':0;'On':1}]", 1, 0, 1, 1);
division  = nentry("[6]division [style:menu{'4 bars':0;'2 bars':1;'Bar':2;'Half':3;'Quarter':4;'Eighth':5}]", 2, 0, 5, 1);
freeHz    = hslider("[7]rate [unit:Hz]", 0.5, 0.02, 10, 0.01);

quarters = ba.selectn(6, division, 16, 8, 4, 2, 1, 0.5);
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
lfo = sin(2 * ma.PI * cycle);

turn = cutoff * pow(2, sweep * lfo) : max(20) : min(ma.SR * 0.45);
// Resonance 0 is the flattest response (Q 0.707); 1 rings hard (Q 12).
q = 0.707 * pow(17, resonance);

// All three run; `mode` picks one.
filtered = _ <: fi.resonlp(turn, q, 1), fi.resonbp(turn, q, 1), fi.resonhp(turn, q, 1) : ba.selectn(3, mode);

// A soft ceiling, because a ringing filter can add a lot of level.
tame = ma.tanh;

process = (filtered : tame), (filtered : tame);
