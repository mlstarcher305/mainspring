// Signalbox Pump
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Ducks the sound on every beat and lets it swell back, the breathing of a
// dance track whose pads and bass get out of the kick drum's way. It follows
// the track's own clock instead of listening to the kick, so it needs no
// routing and lands in the same place every time. (To duck under a sound that
// is not on the grid, use the Compressor with a key.)
//
//   division  one duck every bar, half, quarter, eighth or sixteenth
//   depth     how far the level drops (1 = to silence)
//   hold      how long it stays down, as a part of the cycle
//   release   how long it takes to come back, as a part of the cycle
//   curve     how it comes back: 0 fast at first, 1 slow at first and then all at once

declare name "Pump";
declare category "Dynamics";
declare description "Ducks the sound on every beat of the track's clock and lets it swell back: sidechain pumping with no routing";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// Filled in by Signalbox before every block from the track's own clock.
bpm  = hslider("bpm [signalbox:bpm] [hidden:1]", 120, 20, 400, 0.01);
beat = hslider("beat [signalbox:beat] [hidden:1]", 0, 0, 100000000, 0.0001);

division = nentry("[1]division [style:menu{'Bar':0;'Half':1;'Quarter':2;'Eighth':3;'Sixteenth':4}]", 2, 0, 4, 1);
depth    = hslider("[2]depth", 0.7, 0, 1, 0.01) : glide(0.02);
hold     = hslider("[3]hold", 0.05, 0, 0.5, 0.01);
release  = hslider("[4]release", 0.6, 0.05, 1, 0.01);
curve    = hslider("[5]curve", 0.35, 0, 1, 0.01);

quarters = ba.selectn(5, division, 4, 2, 1, 0.5, 0.25);

// Where in the cycle we are, 0 to 1. The clock's position arrives once a
// block; each time it moves, the cycle is put where the clock says, and in
// between (and while the clock stands still) it runs on at the tempo.
step = max(bpm, 1) / 60 / quarters / ma.SR;
cycle = turn ~ _
with {
    turn(was) = select2((beat != beat') * (apart > 0.01), was + step, there) : ma.frac
    with {
        there = beat / quarters;
        // How far the cycle is from where the clock says, in cycles. Small
        // differences are left alone, so the level never jumps for nothing.
        apart = abs(ma.frac(there - was - step + 0.5) - 0.5);
    };
};

// The level through one cycle: down at the start, held, then back up.
back = (cycle - hold) / max(release, 0.01) : max(0) : min(1) : pow(_, 0.4 + curve * 3.6);
// A two millisecond glide takes the click out of the drop.
level = 1 - depth * (1 - back) : si.smooth(ba.tau2pole(0.002));

process = *(level), *(level);
