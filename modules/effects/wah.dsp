// Signalbox Wah
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A wah pedal you move yourself. One narrow band of the sound is let
// through and the pedal says where it sits: heel down is a dull "oo", toe
// down a sharp "ee", and rocking between them is the "wah". Give the pedal
// to a knob or an expression pedal with MIDI learn, draw it as automation,
// or put a modulator on it. For a wah that follows how hard you play, use
// the Auto Wah.
//
//   pedal   where the pedal is, from heel (0) to toe (1)
//   heel    the pitch of the band with the heel down
//   toe     the pitch of the band with the toe down
//   sharp   how narrow the band is
//   mix     how much of the wah against the sound that came in

declare name "Wah";
declare category "EQ and filter";
declare description "A wah pedal you move yourself: one narrow band from a dull oo at the heel to a sharp ee at the toe, for a knob, an expression pedal or automation";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

pedal = hslider("[1]pedal", 0.5, 0, 1, 0.001) : glide(0.02);
heel  = hslider("[2]heel [unit:Hz] [scale:log]", 380, 150, 1000, 1) : glide(0.02);
toe   = hslider("[3]toe [unit:Hz] [scale:log]", 2300, 1000, 5000, 1) : glide(0.02);
sharp = hslider("[4]sharp", 4, 1.5, 12, 0.1) : glide(0.02);
mix   = hslider("[5]mix", 1, 0, 1, 0.01) : glide(0.02);

// The pedal moves the band by pitch, so equal steps of the pedal are equal
// musical steps. A band-pass lets through `sharp` times what it is given
// at its middle, so it is turned down by that and up by a fixed amount: the
// middle of the band comes out about 18 dB up however narrow it is, as on a real pedal. Some
// of the low end stays underneath so a bass or a full mix keeps its weight.
middle = heel * pow(toe / max(heel, 1), pedal) : min(ma.SR * 0.4);
band(x) = x : fi.resonbp(middle, sharp, 8 / sharp);
under(x) = x : fi.lowpass(1, 120) : *(0.8);

side(x) = x * (1 - mix) + (band(x) + under(x)) * mix;

process = side, side;
