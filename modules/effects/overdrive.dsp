// Signalbox Overdrive
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Pushes a sound into a soft ceiling so it grows harmonics and grit, from a
// little warmth to a fuzz. The lows are trimmed before the ceiling, as guitar
// pedals do, so bass notes do not turn to mud, and the level is brought back
// down afterwards so more drive means more grit instead of more volume.
//
//   drive  how hard the sound is pushed, in dB
//   bite   0 = round and even, 1 = lopsided and buzzy (adds the octave)
//   tone   0 = dark, 1 = bright: a low-pass after the ceiling
//   level  output level in dB
//   mix    0 = the original only, 1 = the driven sound only

declare name "Overdrive";
declare category "Distortion";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

drive = hslider("[1]drive [unit:dB]", 18, 0, 48, 0.1) : glide(0.02);
bite  = hslider("[2]bite", 0.2, 0, 1, 0.01) : glide(0.02);
tone  = hslider("[3]tone", 0.6, 0, 1, 0.01) : glide(0.03);
level = hslider("[4]level [unit:dB]", 0, -24, 12, 0.1) : glide(0.02);
mix   = hslider("[5]mix", 1, 0, 1, 0.01) : glide(0.02);

push = ba.db2linear(drive);

// The ceiling. `bite` leans the signal to one side before it, which makes
// the two halves of the wave clip differently; the lean itself is taken out
// again and the DC blocker removes what is left.
ceiling(x) = ma.tanh(x + lean) - ma.tanh(lean)
with {
    lean = 0.6 * bite;
};

// Brings the level back: a full-scale sine comes out near the level it went in at.
makeup = 1 / max(ma.tanh(push), 0.1) * (1 - 0.5 * min(drive / 48, 1)) * 0.36;

top = 700 * pow(2, 4.5 * tone) : min(ma.SR * 0.45);

driven = fi.highpass(1, 120) : *(push) : ceiling : fi.dcblocker : fi.lowpass(2, top) : *(makeup);

side = _ <: _, driven : mixed
with {
    mixed(dry, wet) = (dry * (1 - mix) + wet * mix) * ba.db2linear(level);
};

process = side, side;
