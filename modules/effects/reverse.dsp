// Signalbox Reverse
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Plays what just went by backwards. The sound is taken a piece at a time,
// a beat long by default, and each piece comes back out the wrong way round
// straight after it was played: plucks swell up to their attack, words run
// backwards. When synced the pieces start on the clock's beats wherever
// playback starts.
//
//   sync       1 = a piece is a note length of the track's clock, 0 = `time`
//   division   how long a piece is when synced
//   time       how long a piece is when not synced, in milliseconds
//   soft       how gently each piece fades in and out: 0 is a short fade,
//              1 a swell over the whole piece
//   feedback   how much of the backwards sound goes round again
//   tone       takes the top off the backwards sound
//   stagger    at 1 the right side's pieces start halfway through the left's
//   mix        0 = only the playing, 1 = only the backwards sound

declare name "Reverse";
declare category "Delay and reverb";
declare description "Backwards echo: plays each beat of what just went by the wrong way round, so plucks swell up to their attack";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// Filled in by Signalbox before every block from the track's own clock.
bpm  = hslider("bpm [signalbox:bpm] [hidden:1]", 120, 20, 400, 0.01);
beat = hslider("beat [signalbox:beat] [hidden:1]", 0, 0, 100000000, 0.0001);

sync     = nentry("[1]sync [style:menu{'Off':0;'On':1}]", 1, 0, 1, 1);
division = nentry("[2]division [style:menu{'Sixteenth':0;'Eighth':1;'Quarter':2;'Half':3;'Bar':4}]", 2, 0, 4, 1);
freeMs   = hslider("[3]time [unit:ms]", 500, 20, 2000, 1);
soft     = hslider("[4]soft", 0.1, 0, 1, 0.01);
feedback = hslider("[5]feedback", 0, 0, 0.9, 0.01) : glide(0.02);
tone     = hslider("[6]tone [unit:Hz] [scale:log]", 12000, 500, 18000, 1) : glide(0.02);
stagger  = hslider("[7]stagger", 0, 0, 1, 0.01);
mix      = hslider("[8]mix", 0.5, 0, 1, 0.01) : glide(0.02);

maxSeconds = 2;                          // the longest piece
maxSamples = 192000 * maxSeconds * 2;    // a piece is read up to twice its length back

quarters = ba.selectn(5, division, 0.25, 0.5, 1, 2, 4);
seconds = select2(sync, freeMs / 1000, quarters * 60 / max(bpm, 1)) : min(maxSeconds) : max(0.02);
size = seconds * ma.SR;                  // a piece in samples

// Where in the piece we are, 0 to 1. When synced the clock's position, which
// arrives once a block, puts it in place whenever the two are apart; in
// between, and when not synced, it runs on by itself.
tick = 1 / size;
cycle = turn ~ _
with {
    turn(was) = select2(sync * (beat != beat') * (apart > 0.002), was + tick, there) : ma.frac
    with {
        there = beat * 60 / max(bpm, 1) / seconds;
        apart = abs(ma.frac(there - was - tick + 0.5) - 0.5);
    };
};

// Reading further back by two samples for every sample that goes by plays
// the piece before this one backwards. Each piece fades in and out so the
// joins never click.
backwards(shift) = de.fdelay(maxSamples, 2 * at * size) : *(fade) : fi.lowpass(1, min(tone, ma.SR * 0.45))
with {
    at = ma.frac(cycle + shift);
    edge = 0.01 + 0.49 * soft;
    up = min(1, min(at, 1 - at) / edge);
    fade = sin(up * ma.PI / 2) ^ 2;
};

side(shift) = _ <: (((+ : backwards(shift)) ~ *(feedback)), _) : (\(wet, dry).(dry * (1 - mix) + wet * mix));

process = side(0), side(stagger * 0.5);
