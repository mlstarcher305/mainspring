// Signalbox Duck Delay
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// An echo that stays out of the way while you play and comes up in the
// gaps. The echoes keep repeating underneath; only how loud you hear them
// follows the playing, so a busy phrase stays clear and its last note
// trails off into repeats. Good on a voice or a lead, where a plain echo
// would blur the words.
//
//   sync, division, time   the echo time: on the track's own clock, or free
//   feedback   how much of each repeat goes round again
//   tone       how much top each repeat keeps
//   duck       how far the echoes are turned down while there is playing
//   recover    how long the echoes take to come back up afterwards
//   spread     0 = echoes in the middle, 1 = they bounce between the sides
//   level      how loud the echoes are beside the sound, which passes as it is

declare name "Duck Delay";
declare category "Delay and reverb";
declare description "Echo that stays out of the way while you play and comes up in the gaps, so phrases stay clear and their ends trail off";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

bpm = hslider("bpm [signalbox:bpm] [hidden:1]", 120, 20, 400, 0.01);

sync = nentry("[1]sync [style:menu{'Off':0;'On':1}]", 1, 0, 1, 1);
division = nentry("[2]division [style:menu{'Quarter':0;'Dotted eighth':1;'Eighth':2;'Eighth triplet':3;'Sixteenth':4;'Half':5}]", 1, 0, 5, 1);
freeMs   = hslider("[3]time [unit:ms]", 350, 20, 2000, 1);
feedback = hslider("[4]feedback", 0.5, 0, 0.95, 0.01) : glide(0.02);
tone     = hslider("[5]tone [unit:Hz] [scale:log]", 5000, 500, 16000, 1) : glide(0.02);
duck     = hslider("[6]duck", 0.8, 0, 1, 0.01) : glide(0.02);
recover  = hslider("[7]recover [unit:ms]", 250, 30, 1500, 1);
spread   = hslider("[8]spread", 0.5, 0, 1, 0.01) : glide(0.02);
level    = hslider("[9]level", 0.5, 0, 1, 0.01) : glide(0.02);

quarters = ba.selectn(6, division, 1, 0.75, 0.5, 1/3, 0.25, 2);
maxSeconds = 4;
maxSamples = 192000 * maxSeconds + 8192;
seconds = select2(sync, freeMs / 1000, quarters * 60 / max(bpm, 1)) : min(maxSeconds);
time = seconds * ma.SR : glide(0.05) : max(1);

// Two lines with crossed feedback. With spread the sound goes into the
// left line only and each repeat crosses to the other side.
echoes(l, r) = (cross : line, line) ~ (*(feedback), *(feedback))
with {
    line = de.fdelay(maxSamples, time) : fi.lowpass(1, min(tone, ma.SR * 0.45));
    mono = (l + r) * 0.5;
    cross(fbL, fbR) = l * (1 - spread) + mono * spread + fbL * (1 - spread) + fbR * spread,
                      r * (1 - spread) + fbR * (1 - spread) + fbL * spread;
};

// How much playing there is, from nothing to 1: all the way from a tenth
// of full level up. It rises in a few milliseconds and falls as `recover`
// says.
playing(l, r) = max(abs(l), abs(r)) : an.amp_follower_ar(0.005, recover / 1000) : *(10) : min(1);

process(l, r) = echoes(l, r) : (\(el, er).(l + el * heard, r + er * heard))
with {
    heard = level * (1 - duck * playing(l, r));
};
