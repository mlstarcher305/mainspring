// Signalbox Brake
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A tape or a record brought to a stop. Switch `stop` on and the sound
// slows down, falling in pitch until it stands still and is silent;
// switch it off and it spins back up to speed. For the end of a section,
// a drop, or the last note of a song. Automate `stop` or put it on a
// button of a controller.
//
//   stop    on: the sound slows to a halt. Off: it spins back up
//   time    how long it takes to come to a stop
//   start   how long it takes to get back up to speed

declare name "Brake";
declare category "Performance";
declare description "Tape stop: the sound slows down and falls in pitch to a standstill, then spins back up, like a record brought to a halt";

import("stdfaust.lib");

stop  = checkbox("[1]stop");
time  = hslider("[2]time [unit:s]", 0.8, 0.05, 4, 0.01);
start = hslider("[3]start [unit:s]", 0.3, 0.02, 2, 0.01);

// How fast the tape runs, 1 down to 0 and back.
speed = run ~ _
with {
    run(was) = was' * 0 + select2(stop, was + 1 / (start * ma.SR), was - 1 / (time * ma.SR)) : max(0) : min(1) : first;
    // At full speed before anything has happened.
    first(x) = select2(1', 1, x);
};

// Moving: 1 while the tape is not at full speed, with soft edges, so going
// back to the sound as it comes is a short crossfade and not a jump.
moving = (speed < 1) : si.smooth(ba.tau2pole(0.008));

// How far behind the sound we are, in samples. A tape running slow falls
// behind by what it lacks in speed, and stays that far behind when it is
// back at speed. Only when `stop` comes on with the tape at full speed and
// the crossfade over does it start again from the sound of that moment.
lag = fall ~ _
with {
    fall(was) = select2((stop > stop') * (moving' < 0.01), was + (1 - speed), 0) : min(262000);
};

// Silent at a standstill.
level = min(1, speed * 5);

side(x) = x * (1 - moving) + de.fdelay(262144, lag, x) * level * moving;

process = side, side;
