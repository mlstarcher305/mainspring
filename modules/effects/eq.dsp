// Signalbox EQ
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A stereo tone-shaping EQ: a low cut, a low shelf, one bell-shaped middle
// band, a high shelf and a high cut. Gains of 0 dB and the cuts at their
// extremes leave the sound untouched.
//
// Every hslider is a parameter: the first number is the value it starts at,
// then min, max and step. Edit a starting value and save to hear the change.

declare name "EQ";
declare category "EQ and filter";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
// (1' is 0 on the very first sample and 1 after that.)
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// Low cut (high-pass): removes rumble below this frequency. 20 Hz = off.
lowCut   = hslider("[1]low cut [unit:Hz] [scale:log]", 20, 20, 1000, 1) : glide(0.02);

// Low shelf: raises or lowers everything below its frequency.
lowGain  = hslider("[2]low gain [unit:dB]", 0, -18, 18, 0.1) : glide(0.02);
lowFreq  = hslider("[3]low freq [unit:Hz] [scale:log]", 120, 30, 1000, 1) : glide(0.02);

// Middle bell: raises or lowers a band around its frequency. Higher Q makes
// the band narrower.
midGain  = hslider("[4]mid gain [unit:dB]", 0, -18, 18, 0.1) : glide(0.02);
midFreq  = hslider("[5]mid freq [unit:Hz] [scale:log]", 1000, 100, 10000, 1) : glide(0.02);
midQ     = hslider("[6]mid Q", 0.7, 0.2, 10, 0.01) : glide(0.02);

// High shelf: raises or lowers everything above its frequency.
highGain = hslider("[7]high gain [unit:dB]", 0, -18, 18, 0.1) : glide(0.02);
highFreq = hslider("[8]high freq [unit:Hz] [scale:log]", 6000, 1000, 16000, 1) : glide(0.02);

// High cut (low-pass): removes fizz above this frequency. 20 kHz = off.
highCut  = hslider("[9]high cut [unit:Hz] [scale:log]", 20000, 1000, 20000, 1) : glide(0.02);

// Each cut is bypassed exactly at its "off" end, so the default EQ is a
// perfect pass-through.
lowCutStage  = _ <: select2(lowCut > 20.5, _, fi.highpass(2, lowCut));
highCutStage = _ <: select2(highCut < 19999.5, _, fi.lowpass(2, min(highCut, ma.SR * 0.45)));

channel = lowCutStage
        : fi.low_shelf(lowGain, lowFreq)
        : fi.peak_eq_cq(midGain, midFreq, midQ)
        : fi.high_shelf(highGain, min(highFreq, ma.SR * 0.45))
        : highCutStage;

process = par(i, 2, channel);
