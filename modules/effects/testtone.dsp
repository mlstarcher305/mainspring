// Signalbox Test Tone
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Makes a steady sound to check things with: is this output plugged in,
// which speaker is left, does the light that follows this group react,
// where does this room boom. A pure tone, pink noise (even across the
// octaves, the usual choice for setting levels by ear), white noise, or a
// sweep from the bottom of hearing to the top. Every sound is as strong as
// the others at the same `level`, so switching between them does not jump.
//
//   sound     tone, pink noise, white noise or sweep
//   pitch     the pitch of the tone
//   level     how strong it is: the peak of the tone, with the noises as strong as
//             that (their own peaks are some 10 dB higher, which is why it stops at -12)
//   side      both sides, left only, right only, or the two taking turns each second
//   sweep     how long one sweep from 20 Hz to 20 kHz takes
//   through   On = the track's own sound passes as well; Off = only the test sound

declare name "Test Tone";
declare category "Utility";
declare description "A steady tone, pink or white noise or a sweep for checking outputs, speakers, levels and anything that reacts to sound";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

sound   = nentry("[1]sound [style:menu{'Tone':0;'Pink noise':1;'White noise':2;'Sweep':3}]", 0, 0, 3, 1);
pitch   = hslider("[2]pitch [unit:Hz] [scale:log]", 1000, 20, 20000, 1) : glide(0.02);
level   = hslider("[3]level [unit:dB]", -18, -60, -12, 0.1) : ba.db2linear : glide(0.02);
side    = nentry("[4]side [style:menu{'Both':0;'Left':1;'Right':2;'Take turns':3}]", 0, 0, 3, 1);
sweep   = hslider("[5]sweep [unit:s]", 10, 1, 60, 0.1);
through = nentry("[6]through [style:menu{'Off':0;'On':1}]", 1, 0, 1, 1);

turn(hz) = (+(hz / ma.SR) : \(x).(x - (x >= 1))) ~ _;
tone = sin(2 * ma.PI * turn(min(pitch, ma.SR * 0.45)));

// The noises are scaled to be as strong as the tone (0.707 of its peak).
white = no.noise * 1.2247;
pink = no.pink_noise * 14.1;

// The sweep climbs by equal musical steps: ten octaves in `sweep` seconds,
// then starts again.
place = turn(1 / sweep);
swept = sin(2 * ma.PI * turn(min(20 * pow(1000, place), ma.SR * 0.45)));

made = ba.selectn(4, sound, tone, pink, white, swept) * level;

// Taking turns: a second on the left, a second on the right.
second = turn(0.5) < 0.5;
onLeft = ba.selectn(4, side, 1, 1, 0, second) : si.smooth(0.995);
onRight = ba.selectn(4, side, 1, 0, 1, 1 - second) : si.smooth(0.995);

process(l, r) = l * through + made * onLeft, r * through + made * onRight;
