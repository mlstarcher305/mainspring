// Signalbox Bass
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A bass synth that plays one note at a time. Play a new note while the last
// one is still held and the pitch slides there instead of jumping, which is
// how squelchy acid lines and smooth sub basses are played. A filter snaps
// shut after the start of each note; hard notes open it further.
//
//   shape      0 = sawtooth (bright, buzzy), 1 = square (hollow)
//   sub        a sine an octave below, for weight
//   glide      how long the pitch takes to slide to the next note, in seconds
//   cutoff     where the filter rests
//   resonance  a peak at the cutoff; high values squelch
//   envelope   how far each note opens the filter, in octaves
//   decay      how fast the filter closes again, in seconds
//   accent     how much harder notes open the filter further and play louder
//   release    how fast a note stops when the key comes up
//   drive      pushes the sound into a soft ceiling
//   volume     output level in dB

declare name "Bass";
declare category "Bass";
declare options "[midi:on][nvoices:1]";   // one voice: a new note takes over the old one

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 55, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

shape     = hslider("[01]shape", 0, 0, 1, 0.01);
sub       = hslider("[02]sub", 0.4, 0, 1, 0.01);
slide     = hslider("[03]glide [unit:s]", 0.06, 0, 1, 0.001);
cutoff    = hslider("[04]cutoff [unit:Hz] [scale:log]", 180, 30, 8000, 1) : glide(0.03);
resonance = hslider("[05]resonance", 0.5, 0, 1, 0.01) : glide(0.03);
envelope  = hslider("[06]envelope [unit:oct]", 3.5, 0, 7, 0.01);
decay     = hslider("[07]decay [unit:s]", 0.25, 0.02, 4, 0.001);
accent    = hslider("[08]accent", 0.5, 0, 1, 0.01);
release   = hslider("[09]release [unit:s]", 0.05, 0.005, 2, 0.001);
drive     = hslider("[10]drive", 0.3, 0, 1, 0.01) : glide(0.03);
volume    = hslider("[11]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// The pitch slides in octaves, so a slide sounds even from any note to any
// other. The very first note starts on its pitch.
pitch = freq : max(20) : log : glide(slide / 3) : exp;

osc = os.sawtooth(pitch) * (1 - shape) + os.square(pitch) * shape + os.osc(pitch / 2) * sub;

// How hard this note was hit, as far as `accent` lets it count: 1 at full velocity.
hit = 1 - accent * (1 - gain);

snap = en.adsre(0.002, decay, 0, release, gate);
turn = cutoff * pow(2, envelope * snap * (1 - 0.6 * accent + 0.6 * accent * gain)) : max(20) : min(ma.SR * 0.45);
q = 0.707 * pow(14, resonance);

held = en.asr(0.003, 1, release, gate);

// Two filters in a row fall away steeply, as a ladder filter does.
voice = osc * 0.5 : fi.resonlp(turn, q, 1) : fi.lowpass(2, turn) : *(held * hit);

push = 1 + drive * 7;
process = voice : *(push) : ma.tanh : *(volume / (1 + drive * 2));
