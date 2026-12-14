// Signalbox Graphic EQ
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Ten bands an octave apart, each with its own amount up or down, the way
// the row of sliders on a hi-fi or a stage rack works. Every band sits at a
// fixed pitch, so there is nothing to tune: pull down the band that booms,
// push up the one that is missing. With every band at 0 the sound is what
// came in.
//
//   31 Hz to 16 kHz   how many dB each band goes up or down
//   level             the level after the bands, to make up for what they did

declare name "Graphic EQ";
declare category "EQ and filter";
declare description "Ten bands an octave apart from 31 Hz to 16 kHz, each turned up or down by itself, with a level to make up for it";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

b31  = hslider("[1]31 Hz [unit:dB]", 0, -12, 12, 0.1) : glide(0.03);
b63  = hslider("[2]63 Hz [unit:dB]", 0, -12, 12, 0.1) : glide(0.03);
b125 = hslider("[3]125 Hz [unit:dB]", 0, -12, 12, 0.1) : glide(0.03);
b250 = hslider("[4]250 Hz [unit:dB]", 0, -12, 12, 0.1) : glide(0.03);
b500 = hslider("[5]500 Hz [unit:dB]", 0, -12, 12, 0.1) : glide(0.03);
b1k  = hslider("[6]1 kHz [unit:dB]", 0, -12, 12, 0.1) : glide(0.03);
b2k  = hslider("[7]2 kHz [unit:dB]", 0, -12, 12, 0.1) : glide(0.03);
b4k  = hslider("[8]4 kHz [unit:dB]", 0, -12, 12, 0.1) : glide(0.03);
b8k  = hslider("[9]8 kHz [unit:dB]", 0, -12, 12, 0.1) : glide(0.03);
b16k = hslider("[10]16 kHz [unit:dB]", 0, -12, 12, 0.1) : glide(0.03);
level = hslider("[11]level [unit:dB]", 0, -12, 12, 0.1) : glide(0.03) : ba.db2linear;

// One bell per band, about an octave wide, so two neighbours pushed the
// same way join into one smooth rise. The top band is kept under half the
// sample rate.
bell(db, hz) = fi.peak_eq(db, f, f / 1.3) with { f = min(hz, ma.SR * 0.42); };

side = bell(b31, 31.25) : bell(b63, 62.5) : bell(b125, 125) : bell(b250, 250) : bell(b500, 500)
     : bell(b1k, 1000) : bell(b2k, 2000) : bell(b4k, 4000) : bell(b8k, 8000) : bell(b16k, 16000)
     : *(level);

process = side, side;
