// Signalbox Taps
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A delay that answers with a rhythm instead of a row of even echoes. Eight
// steps of the track's clock follow every sound, and a pattern says on which
// of them an echo falls: a tresillo, a gallop, the off beats. The echoes can
// bounce from side to side and die away or build up, and feedback sends the
// whole figure round again.
//
//   pattern   on which of the eight steps an echo falls
//   step      how long a step is, as a note of the track's clock
//   shape     below 0 the echoes die away, above 0 they build up
//   spread    how far the echoes bounce between left and right
//   feedback  how much of the figure comes round again after the eighth step
//   tone      echoes above this are taken off
//   mix       how loud the echoes are beside the sound itself

declare name "Taps";
declare category "Delay and reverb";
declare description "Rhythm delay: echoes fall on a pattern of eight steps of the clock, a tresillo or a gallop, bouncing from side to side";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

bpm = hslider("bpm [signalbox:bpm] [hidden:1]", 120, 20, 400, 0.01);

pattern  = nentry("[1]pattern [style:menu{'Tresillo':0;'Gallop':1;'Off beats':2;'Swung pairs':3;'Long, short, short':4;'Two':5;'Scatter':6;'Every step':7}]", 0, 0, 7, 1);
size     = nentry("[2]step [style:menu{'Sixteenth':0;'Eighth triplet':1;'Eighth':2;'Dotted eighth':3;'Quarter':4}]", 0, 0, 4, 1);
shape    = hslider("[3]shape", -0.4, -1, 1, 0.01) : glide(0.02);
spread   = hslider("[4]spread", 1, 0, 1, 0.01) : glide(0.02);
feedback = hslider("[5]feedback", 0.3, 0, 0.9, 0.01) : glide(0.02);
tone     = hslider("[6]tone [unit:Hz] [scale:log]", 6000, 500, 18000, 1) : glide(0.02);
mix      = hslider("[7]mix", 0.3, 0, 1, 0.01) : glide(0.02);

// The steps with an echo on them as eight bits, the first step lowest.
mask = ba.selectn(8, pattern, 164, 238, 85, 204, 168, 136, 89, 255) : int;
on(k) = (mask >> (k - 1)) & 1;
// How many echoes come before step k: every other one goes to the other side.
before(k) = sum(i, 8, on(i + 1) * (i + 1 < k));
side(k) = before(k) % 2;

// One line holds everything; the eight echoes are read from it at whole
// samples, so they share its memory.
most = 1 << 19;
quarters = ba.selectn(5, size, 0.25, 1 / 3, 0.5, 0.75, 1);
stepSamples = quarters * 60 / max(bpm, 1) * ma.SR : min((most - 1) / 8) : int;

dark = fi.lowpass(1, min(tone, ma.SR * 0.45));

// Step 1 is loudest when the echoes die away, step 8 when they build up.
level(k) = 1 - 0.85 * (max(0, 0 - shape) * (k - 1) / 7 + max(0, shape) * (8 - k) / 7);

heard(k, x) = x @ (k * stepSamples) * on(k) * level(k);

process(l, r) = l + wl * mix, r + wr * mix
with {
    x = ((l + r) * 0.5 : + ~ (@(8 * stepSamples - 1) : dark : *(feedback)));
    left(k) = 1 - spread * side(k);
    right(k) = 1 - spread * (1 - side(k));
    wl = sum(i, 8, heard(i + 1, x) * left(i + 1)) : dark;
    wr = sum(i, 8, heard(i + 1, x) * right(i + 1)) : dark;
};
