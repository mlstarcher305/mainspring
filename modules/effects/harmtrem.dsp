// Signalbox Harmonic Tremolo
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The tremolo of early-1960s guitar amplifiers. The sound is split into
// its bottom and its top, and the two rise and fall in turn: when the lows
// are up the highs are down. The loudness hardly moves; what moves is the
// colour, a slow chewy throb somewhere between a tremolo and a phaser.
//
//   depth      how far each half goes down
//   sync, division, rate   the speed: on the track's own clock, or free
//   split      where the bottom ends and the top begins
//   spread     how far the right side is behind the left, up to half a cycle

declare name "Harmonic Tremolo";
declare category "Modulation";
declare description "The lows and the highs rise and fall in turn, so the colour throbs while the loudness stays: the tremolo of early-1960s guitar amps";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

bpm = hslider("bpm [signalbox:bpm] [hidden:1]", 120, 20, 400, 0.01);

depth    = hslider("[1]depth", 0.8, 0, 1, 0.01) : glide(0.02);
sync     = nentry("[2]sync [style:menu{'Off':0;'On':1}]", 0, 0, 1, 1);
division = nentry("[3]division [style:menu{'Bar':0;'Half':1;'Quarter':2;'Eighth':3;'Eighth triplet':4;'Sixteenth':5}]", 2, 0, 5, 1);
freeHz   = hslider("[4]rate [unit:Hz]", 4, 0.05, 15, 0.01);
split    = hslider("[5]split [unit:Hz] [scale:log]", 800, 200, 3000, 1) : glide(0.02);
spread   = hslider("[6]spread", 0, 0, 1, 0.01) : glide(0.02);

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

// The level of one half through the cycle: up at `offset`, down by
// `depth` half a cycle later. The square root makes the two halves cross
// at equal power, so together they stay as loud all the way round.
level(offset) = 1 - depth * (0.5 - 0.5 * cos(2 * ma.PI * (cycle + offset))) : max(0) : sqrt;

// One side. The cycle starts with the lows up and the highs down.
side(offset, x) = low * level(offset) + (x - low) * level(offset + 0.5)
with {
    low = x : fi.lowpass(1, split);
};

process = side(0), side(0.5 * spread);
