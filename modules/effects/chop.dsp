// Signalbox Chop
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Chops a held sound into a rhythm. Sixteen steps go by in time with the
// track's own clock, and the sound is let through on some and shut off on
// the others: a pad becomes a pulsing trance line, a chord a gallop. The
// steps sit on the clock's grid wherever playback starts.
//
//   pattern   which of the sixteen steps are open (x open, . shut):
//   Every step       xxxxxxxxxxxxxxxx
//   Offbeats         ..x...x...x...x.
//   Gallop           x.xxx.xxx.xxx.xx
//   Trance           x.xx.xx.x.xx.xx.
//   Tresillo         x..x..x.x..x..x.
//   Roll at the end  x...x...x...xxxx
//   Pushes           x..x..x..x..x.x.
//   Broken           xx.x..xx.x.x..x.
//   step      how long a step is: an eighth, a sixteenth or a thirty-second
//   length    how much of each open step the sound is let through for
//   smooth    how soft the edges are, in milliseconds
//   depth     how far down a shut step goes: 1 is silence
//   sides     at 1 the open steps take turns left and right

declare name "Chop";
declare category "Performance";
declare description "Rhythmic gate: chops a held sound into sixteen-step patterns in time with the track's clock, for trance pads and gallops";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// Filled in by Signalbox before every block from the track's own clock.
bpm  = hslider("bpm [signalbox:bpm] [hidden:1]", 120, 20, 400, 0.01);
beat = hslider("beat [signalbox:beat] [hidden:1]", 0, 0, 100000000, 0.0001);

pattern = nentry("[1]pattern [style:menu{'Every step':0;'Offbeats':1;'Gallop':2;'Trance':3;'Tresillo':4;'Roll at the end':5;'Pushes':6;'Broken':7}]", 3, 0, 7, 1);
size    = nentry("[2]step [style:menu{'Eighth':0;'Sixteenth':1;'Thirty-second':2}]", 1, 0, 2, 1);
length  = hslider("[3]length", 0.8, 0.05, 1, 0.01);
smooth  = hslider("[4]smooth [unit:ms]", 4, 1, 60, 0.1);
depth   = hslider("[5]depth", 1, 0, 1, 0.01) : glide(0.02);
sides   = hslider("[6]sides", 0, 0, 1, 0.01) : glide(0.02);

// The open steps of each pattern as sixteen bits, the first step lowest.
steps = ba.selectn(8, pattern, 65535, 17476, 56797, 28013, 18761, 61713, 21065, 19147) : int;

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

at = cycle * 16;
now = int(at) % 16;                    // the step we are in
open = ((steps >> now) & 1) * (ma.frac(at) < length);
// Open steps counted from the start of the pattern take turns on the sides.
turnOf = sum(i, 16, ((steps >> i) & 1) * (i < now)) % 2;

soft = si.smooth(ba.tau2pole(smooth * 0.001 / 3));
level(mine) = 1 - depth * (1 - open * (1 - sides * (turnOf != mine))) : soft;

process = *(level(0)), *(level(1));
