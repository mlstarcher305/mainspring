// Signalbox Crystals
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// An echo that climbs. Every repeat is moved in pitch before it goes round
// again, so one note answers itself an octave up, then two, then three,
// like light breaking up in glass; set it downwards and the echoes sink
// instead. With a fifth the repeats walk up through the key. The sound
// you play always passes as it is.
//
//   sync       echo time follows the clock (On) or `time` (Off)
//   division   the note length of one echo when synced
//   time       the echo time in milliseconds when not synced
//   pitch      how many semitones each repeat is moved; negative sinks
//   feedback   how many repeats
//   wide       0 = both sides echo together, 1 = the right side takes half as long again
//   tone       each repeat gets darker above this
//   mix        how loud the echoes are against the sound

declare name "Crystals";
declare category "Delay and reverb";
declare description "An echo that climbs: every repeat is moved in pitch before it goes round again, up an octave or a fifth at a time, or sinking";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// Filled in by Signalbox before every block with the track's tempo.
bpm = hslider("bpm [signalbox:bpm] [hidden:1]", 120, 20, 400, 0.01);

sync     = nentry("[1]sync [style:menu{'Off':0;'On':1}]", 1, 0, 1, 1);
division = nentry("[2]division [style:menu{'Quarter':0;'Dotted eighth':1;'Eighth':2;'Eighth triplet':3;'Sixteenth':4;'Half':5}]", 0, 0, 5, 1);
freeMs   = hslider("[3]time [unit:ms]", 400, 80, 2000, 1);
pitch    = hslider("[4]pitch [unit:st]", 12, -12, 12, 1);
feedback = hslider("[5]feedback", 0.5, 0, 0.9, 0.01) : glide(0.02);
wide     = hslider("[6]wide", 0.5, 0, 1, 0.01) : glide(0.02);
tone     = hslider("[7]tone [unit:Hz] [scale:log]", 6000, 500, 18000, 1) : glide(0.02);
mix      = hslider("[8]mix", 0.35, 0, 1, 0.01) : glide(0.02);

quarters = ba.selectn(6, division, 1, 0.75, 0.5, 1/3, 0.25, 2);
seconds = select2(sync, freeMs / 1000, quarters * 60 / max(bpm, 1)) : min(3);

// Moving the pitch takes a moment itself (about 30 ms on average), which
// is taken off the echo time so the repeats still land where they should.
window = 0.06;
moved = ef.transpose(ma.SR * window, ma.SR * window * 0.5, pitch);
line(longer) = de.fdelay(192000 * 5, max(64, (seconds * longer - window * 0.5) * ma.SR) : glide(0.05));

// One side: what comes in and what comes round are moved in pitch, wait
// one echo time and are dulled a little. A soft ceiling keeps a long
// climb from running away.
side(longer, x) = x + mix * wet
with {
    wet = (+(x) : moved : line(longer) : fi.lowpass(1, min(tone, ma.SR * 0.45)) : ma.tanh) ~ *(feedback);
};

process = side(1), side(1 + 0.5 * wide);
