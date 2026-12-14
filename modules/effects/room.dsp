// Signalbox Room
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The walls of a room, without the reverb. A sound in a room reaches you
// first directly and then, within a few hundredths of a second, off the
// floor, the walls and the ceiling. Those first few bounces are what tell
// the ear that a sound is in a place and how big the place is; the long
// tail that follows only says how hard the walls are. This gives the
// bounces and no tail, so a dry voice, a drum machine or a synth plugged
// straight in sits in a space and the mix stays clear.
//
//   size     how big the room is: a booth, a living room, a studio, a small hall
//   soften   how blurred the bounces are; 0 is hard walls you can hear one by one
//   damp     how much of the top the walls take
//   width    0 = the same bounces on both sides, 1 = each side its own
//   mix      how much of the room against the sound itself

declare name "Room";
declare category "Delay and reverb";
declare description "The first bounces off the walls of a room and no tail: puts a dry sound in a place, from a booth to a small hall, and keeps the mix clear";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

size   = hslider("[1]size", 0.4, 0, 1, 0.01);
soften = hslider("[2]soften", 0.5, 0, 1, 0.01) : glide(0.02);
damp   = hslider("[3]damp [unit:Hz] [scale:log]", 6000, 1000, 18000, 1) : glide(0.02);
width  = hslider("[4]width", 1, 0, 1, 0.01) : glide(0.02);
mix    = hslider("[5]mix", 0.3, 0, 1, 0.01) : glide(0.02);

// The room is 0.3 to 2.5 times the one the bounce times below are for.
scale = 0.3 * pow(8.33, size);
// The softening below takes two short loops' worth of time, so every
// bounce leaves that much early and lands when it says.
short = int(0.0006 * ma.SR);
long  = int(0.0014 * ma.SR);
tap(x, ms, level) = x@(min(16000, max(0, int(ms * 0.001 * scale * ma.SR) - short - long))) * level;

// Six bounces for each side, at times with no simple pattern between
// them, each quieter than the last, some turned over as a wall does.
bouncesA(x) = tap(x, 7.1, 0.80) - tap(x, 11.3, 0.66) + tap(x, 17.9, 0.52) + tap(x, 23.3, 0.41) - tap(x, 31.7, 0.31) + tap(x, 41.9, 0.22);
bouncesB(x) = tap(x, 8.3, 0.78) + tap(x, 13.7, 0.63) - tap(x, 19.1, 0.50) + tap(x, 26.9, 0.39) + tap(x, 34.3, 0.29) - tap(x, 44.3, 0.21);

// Softening smears each bounce over a few milliseconds, and the walls take
// some of the top.
blur = fi.allpass_comb(256, short, 0.6 * soften) : fi.allpass_comb(512, long, 0.5 * soften);
wall = blur : fi.lowpass(1, min(damp, ma.SR * 0.45));

process(l, r) = l * (1 - 0.25 * mix) + wetL * mix, r * (1 - 0.25 * mix) + wetR * mix
with {
    a = bouncesA(l) : wall;
    b = bouncesB(r) : wall;
    both = (a + b) * 0.5;
    wetL = both * (1 - width) + a * width;
    wetR = both * (1 - width) + b * width;
};
