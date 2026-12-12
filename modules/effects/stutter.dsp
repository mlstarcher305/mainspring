// Signalbox Stutter
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Beat repeat. Switch `repeat` on and the last slice of sound, a note length
// on the track's own clock, plays again and again until you switch it off;
// then the sound carries on as if nothing had happened. Change the length
// while it runs for the classic build-up: eighths, sixteenths, thirty-seconds.
// Made to be switched from a pad or a foot switch (right-click the control,
// MIDI learn) or drawn as automation.
//
//   repeat     on while the slice should repeat
//   length     how long the slice is, as a note length
//   direction  the slice plays forward or backward
//   gate       how much of each slice sounds: less than 1 leaves gaps
//   decay      each repeat is this much quieter than the one before
//   mix        1 = only the repeats while on, less lets the sound through under them

declare name "Stutter";
declare category "Performance";

import("stdfaust.lib");

// The tempo of the track's own clock, kept up to date by Signalbox. You do
// not set this one; [signalbox:bpm] is what connects it to the clock.
bpm = hslider("bpm [signalbox:bpm] [hidden:1]", 120, 20, 400, 0.01);

repeat    = nentry("[1]repeat [style:menu{'Off':0;'On':1}]", 0, 0, 1, 1);
length    = nentry("[2]length [style:menu{'Quarter':0;'Eighth':1;'Eighth triplet':2;'Sixteenth':3;'Thirty-second':4;'Sixty-fourth':5}]", 3, 0, 5, 1);
direction = nentry("[3]direction [style:menu{'Forward':0;'Backward':1}]", 0, 0, 1, 1);
gate      = hslider("[4]gate", 1, 0.05, 1, 0.01);
decay     = hslider("[5]decay", 0, 0, 1, 0.01);
mix       = hslider("[6]mix", 1, 0, 1, 0.01) : si.smoo;

// Room for a quarter note at 20 beats a minute at 48 kHz, and for any
// sensible tempo at higher rates.
size = 262144;

// How much of the repeats is heard, 0 to 1: a 3 ms ramp each way, so
// switching never clicks.
amount = (\(was).(was + max(0 - step, min(step, (repeat > 0.5) - was)))) ~ _
with {
    step = 1 / (0.003 * ma.SR);
};

// Recording stops while a repeat can still be heard.
holding = (repeat > 0.5) | (amount > 0);
head = (+(1 - holding) : %(size)) ~ _ : int;

// The slice in samples, where the playback is in it, and which repeat this is.
quarters = ba.selectn(6, length, 1, 0.5, 1 / 3, 0.25, 0.125, 0.0625);
slice = int(quarters * 60 / max(bpm, 20) * ma.SR) : max(64) : min(size / 2);
count = (\(c).((c + 1) * holding)) ~ _ : -(1) : max(0);
at = count % slice;
turn = int(count / slice);

// Each slice fades in and out over a moment so its ends never click, and
// ends early when the gate is short.
edge = min(0.002 * ma.SR, slice / 8);
shape = min(1, at / edge) * min(1, (gate * slice - at) / edge) : max(0);
loudness = pow(1 - decay, turn);

// Each side keeps a recording of itself; while holding, what comes in is
// written to a spare place at the end instead.
again(x) = rwtable(size + 1, 0.0, select2(holding, head, size), x, from) * shape * loudness
with {
    from = (head - slice + select2(direction > 0.5, at, slice - 1 - at) + size) % size;
};

side(x) = x * (1 - amount * mix) + again(x) * amount * mix;

process = side, side;
