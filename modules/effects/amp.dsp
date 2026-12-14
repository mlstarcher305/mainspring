// Signalbox Amp
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A guitar amplifier and its speaker cabinet: two stages that overdrive one
// after the other, the bass, middle and treble knobs of an amp, and a
// cabinet that takes away the fizz a bare overdrive leaves. For a guitar or
// bass plugged straight in, and for anything that should sound as if it came
// out of a box in a room: organs, electric pianos, drums, a voice.
//
//   gain      how hard the amp is pushed: clean, crunch, then a full roar
//   bass, middle, treble   the amp's tone knobs; 0.5 leaves each alone
//   presence  an edge at the very top of the speaker's range
//   cabinet   the speaker: a small open one, a big closed one, or none
//   level     output level in dB

declare name "Amp";
declare category "Distortion";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

gain     = hslider("[1]gain", 0.4, 0, 1, 0.01) : glide(0.02);
bass     = hslider("[2]bass", 0.5, 0, 1, 0.01) : glide(0.03);
middle   = hslider("[3]middle", 0.5, 0, 1, 0.01) : glide(0.03);
treble   = hslider("[4]treble", 0.5, 0, 1, 0.01) : glide(0.03);
presence = hslider("[5]presence", 0.3, 0, 1, 0.01) : glide(0.03);
cabinet  = nentry("[6]cabinet [style:menu{'Small, open back':0;'Big, closed back':1;'None':2}]", 0, 0, 2, 1);
level    = hslider("[7]level [unit:dB]", 0, -24, 12, 0.1) : ba.db2linear : glide(0.02);

// A valve stage: the two halves of the wave meet the ceiling at different
// heights, which adds the octave as well as the odd overtones.
valve(lean, x) = ma.tanh(x + lean) - ma.tanh(lean);

// The first stage hears less bass, so low notes stay tight when pushed; what
// it throws off centre is removed before the second stage.
first  = fi.highpass(1, 140) : *(ba.db2linear(gain * 34)) : valve(0.25) : fi.dcblockerat(30);
second = *(ba.db2linear(3 + gain * 18)) : valve(0.1) : fi.dcblockerat(30);

knob(k) = (k - 0.5) * 24;  // a tone knob in dB
stack = fi.low_shelf(knob(bass), 140) : fi.peak_eq(knob(middle), 650, 500) : fi.high_shelf(knob(treble), 2800);
edge = fi.high_shelf(presence * 9, 3800);

// The power stage: however far the tone knobs are turned up, the amp has a ceiling.
power(x) = ma.tanh(x * 0.5) * 2;

// The speaker: nothing below its lowest note, a thump where the box rings,
// a dip in the middle and nothing much above 5 kHz. The big closed box
// reaches lower and is darker than the small open one.
pick(small, big) = ba.if(cabinet < 0.5, small, big);
speaker = fi.highpass(2, pick(95, 70)) : fi.peak_eq(pick(4, 6), pick(150, 105), pick(90, 60))
        : fi.peak_eq(pick(-3, -5), pick(450, 550), pick(300, 400))
        : fi.peak_eq(pick(4, 3), pick(2600, 2200), pick(1800, 1500)) : fi.lowpass(4, pick(5200, 4300));
box(x) = ba.if(cabinet > 1.5, x, speaker(x));

// More gain is more grit, not more volume.
even = 0.42 / (1 + gain * 2.2);

side = first : second : stack : edge : power : box : *(even * level);

process = side, side;
