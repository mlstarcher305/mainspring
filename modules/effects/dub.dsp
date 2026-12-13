// Signalbox Dub Echo
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// An echo that wears out as it repeats, like a tape echo on a mixing desk
// send. Every time round, the repeat loses some bottom and some top, picks up
// a little grit and drifts a little in pitch. Turn `feedback` past 1 and the
// echoes build on themselves into a howl that never gets louder than the
// tape can take; bring it back down and they die away again. Changing the
// time while echoes ring bends their pitch, as moving a tape head would.
//
//   sync, division, time   the echo time: on the track's own clock, or free
//   feedback   how much of each repeat goes round again; past 1 it builds
//   low cut    what each repeat loses at the bottom
//   high cut   what each repeat loses at the top
//   drive      how hard the sound hits the tape
//   wobble     how unsteady the tape is
//   width      how much later the right side's echo is than the left's
//   mix        0 is the sound as it came, 1 only the echoes

declare name "Dub Echo";
declare category "Delay and reverb";
declare description "Tape-style echo whose repeats get thinner, dirtier and less steady, and build into a howl with feedback past 1";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

bpm = hslider("bpm [signalbox:bpm] [hidden:1]", 120, 20, 400, 0.01);

sync = nentry("[1]sync [style:menu{'Off':0;'On':1}]", 1, 0, 1, 1);
division = nentry("[2]division [style:menu{'Quarter':0;'Dotted eighth':1;'Eighth':2;'Eighth triplet':3;'Sixteenth':4;'Half':5}]", 1, 0, 5, 1);
freeMs   = hslider("[3]time [unit:ms]", 350, 20, 2000, 1);
feedback = hslider("[4]feedback", 0.6, 0, 1.1, 0.01) : glide(0.02);
lowCut   = hslider("[5]low cut [unit:Hz] [scale:log]", 250, 20, 1000, 1) : glide(0.02);
highCut  = hslider("[6]high cut [unit:Hz] [scale:log]", 3000, 500, 12000, 1) : glide(0.02);
drive    = hslider("[7]drive", 0.3, 0, 1, 0.01) : glide(0.02);
wobble   = hslider("[8]wobble", 0.3, 0, 1, 0.01) : glide(0.05);
width    = hslider("[9]width", 0.3, 0, 1, 0.01) : glide(0.05);
mix      = hslider("[10]mix", 0.35, 0, 1, 0.01) : glide(0.02);

quarters = ba.selectn(6, division, 1, 0.75, 0.5, 1/3, 0.25, 2);
maxSeconds = 4;
maxSamples = 192000 * maxSeconds + 8192;
seconds = select2(sync, freeMs / 1000, quarters * 60 / max(bpm, 1)) : min(maxSeconds);

// The time moves to a new value over a fifth of a second, so the echoes
// that are ringing slide in pitch instead of clicking.
base = seconds * ma.SR : glide(0.2);

// Two slow sines at unrelated rates, different for each side.
drift(a, b) = 0.65 * os.osc(a) + 0.35 * os.osc(b);

// How hard the input hits the tape. The feedback path is not pushed, so
// `feedback` 1 stays the point where repeats neither grow nor fade.
push = 1 + drive * 5;

// One side: in and what comes round are added, delayed, thinned and pressed
// against the ceiling of the tape.
side(late, wob) = (+ : de.fdelay(maxSamples, time) : fi.highpass(1, lowCut) : fi.lowpass(1, min(highCut, ma.SR * 0.45)) : *(even) : ma.tanh) ~ *(feedback)
with {
    // The two cuts take a little from even the part they leave alone. This
    // gives it back, so `feedback` 1 is where repeats neither grow nor fade.
    even = 1 + lowCut / highCut;
    time = base * (1 + late) * (1 + wobble * 0.004 * wob) : max(1);
};

wet(l, r) = (l * push : side(0, drift(0.47, 1.31))) / sqrt(push),
            (r * push : side(width * 0.04, drift(0.39, 1.13))) / sqrt(push);

process = _, _ <: (wet, _, _) : (\(wl, wr, l, r).(l * (1 - mix) + wl * mix, r * (1 - mix) + wr * mix));
