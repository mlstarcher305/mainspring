// Signalbox Leveler
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Rides the volume slowly toward one level, like a hand on a fader: quiet
// passages come up and loud ones come down, over seconds, so the playing
// inside a phrase keeps its shape. A compressor works on single notes; this
// works on whole lines, a singer who moves around the microphone or takes
// recorded on different days. Through silence it waits where it was and
// does not turn the room noise up.
//
//   target   the level it rides toward
//   speed    how long it takes to get most of the way there
//   range    the most it will turn up or down
//   wait     below this level it holds still

declare name "Leveler";
declare category "Dynamics";
declare description "Rides the volume slowly toward one level, like a hand on a fader: quiet passages come up, loud ones come down, and it waits through silence";

import("stdfaust.lib");

target = hslider("[1]target [unit:dB]", -18, -36, -6, 0.1);
speed  = hslider("[2]speed [unit:s] [scale:log]", 1.5, 0.2, 8, 0.01);
range  = hslider("[3]range [unit:dB]", 9, 0, 18, 0.1);
wait   = hslider("[4]wait [unit:dB]", -50, -80, -30, 0.1);

// How loud the sound is, in dB, taken from the louder side and averaged
// over so many seconds.
loudness(t, l, r) = max(l * l, r * r) : si.smooth(ba.tau2pole(t)) : sqrt : max(0.000001) : ba.linear2db;

// The turn of the fader in dB. While there is sound it moves toward what
// would bring the sound to the target, never further than `range`. It
// stays where it is while there is none, and also in the moment a sound
// stops or starts, when the slow reading has not caught up with the quick
// one and would send the fader the wrong way.
ride(l, r) = (\(now).(now + (wanted - now) * step * steady)) ~ _
with {
    heard = loudness(0.1, l, r);
    quick = loudness(0.01, l, r);
    steady = (heard > wait) & (quick > wait) & (abs(quick - heard) < 6);
    wanted = target - heard : max(0 - range) : min(range);
    step = 1 - exp(-1 / (speed * ma.SR));
};

process(l, r) = l * turn, r * turn
with {
    turn = ride(l, r) : ba.db2linear;
};
