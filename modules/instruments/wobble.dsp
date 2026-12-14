// Signalbox Wobble
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A bass whose filter opens and shuts in time with the track: the "wub" of
// dubstep and the rolling basses of drum and bass. Two sawtooth waves a
// little apart and a square below them go through a low-pass filter that a
// steady wobble sweeps, a set number of times to the beat. The wobble goes
// by the track's own clock, so it sits on the beat wherever playback
// starts, and changing the division between notes is how a bass line of
// this kind is written. One note at a time; a new note played while the
// last is held slides there.
//
//   division   one wobble every: bar, half, quarter, eighth, eighth triplet, sixteenth or thirty-second
//   depth      how far the wobble opens the filter, in octaves
//   floor      where the filter sits when it is shut
//   curve      0 = a smooth swell, 1 = snaps open and shut
//   resonance  how much the filter rings
//   shape      0 = sawtooth, 1 = square
//   detune     how far apart the two waves are, in cents
//   sub        the square an octave below, which the filter leaves alone
//   drive      how hard the sound is pushed after the filter
//   glide      how long a slide to a new note takes
//   sync       On = with the clock, Off = use `rate`
//   rate       wobbles a second when not synced
//   release    how fast a note stops when the key comes up
//   volume     output level in dB

declare name "Wobble";
declare category "Bass";
declare description "A bass whose filter opens and shuts in time with the track, so many times to the beat: the wub of dubstep and the rolling basses of drum and bass";
declare options "[midi:on][nvoices:1]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 55, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Set by the track's clock.
bpm  = hslider("bpm [signalbox:bpm] [hidden:1]", 120, 20, 400, 0.01);
beat = hslider("beat [signalbox:beat] [hidden:1]", 0, 0, 100000000, 0.0001);

division  = nentry("[01]division [style:menu{'Bar':0;'Half':1;'Quarter':2;'Eighth':3;'Eighth triplet':4;'Sixteenth':5;'Thirty-second':6}]", 3, 0, 6, 1);
depth     = hslider("[02]depth [unit:oct]", 4, 0, 7, 0.01) : glide(0.02);
floor_    = hslider("[03]floor [unit:Hz] [scale:log]", 120, 40, 4000, 1) : glide(0.02);
curve     = hslider("[04]curve", 0.3, 0, 1, 0.01) : glide(0.02);
resonance = hslider("[05]resonance", 0.4, 0, 1, 0.01) : glide(0.03);
shape     = hslider("[06]shape", 0, 0, 1, 0.01) : glide(0.02);
detune    = hslider("[07]detune [unit:cents]", 12, 0, 50, 0.1);
sub       = hslider("[08]sub", 0.5, 0, 1, 0.01) : glide(0.02);
drive     = hslider("[09]drive", 0.3, 0, 1, 0.01) : glide(0.03);
slide     = hslider("[10]glide [unit:s]", 0.05, 0, 1, 0.001);
sync      = nentry("[11]sync [style:menu{'Off':0;'On':1}]", 1, 0, 1, 1);
freeHz    = hslider("[12]rate [unit:Hz]", 4, 0.05, 30, 0.01);
release   = hslider("[13]release [unit:s]", 0.08, 0.005, 2, 0.001);
volume    = hslider("[14]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// Where in the wobble we are, 0 to 1. Synced, it goes by where the track's
// clock is. The clock's position arrives once a block: the wobble runs on at
// the tempo by itself and is only put right when it is more than a
// hundredth of a turn from where the clock says.
quarters = ba.selectn(7, division, 4, 2, 1, 0.5, 1 / 3, 0.25, 0.125);
cycle = follow ~ _
with {
    step = select2(sync, freeHz, max(bpm, 1) / 60 / quarters) / ma.SR;
    follow(was) = select2(sync * (beat != beat') * (apart > 0.01), was + step, there) : ma.frac
    with {
        there = beat / quarters;
        apart = abs(ma.frac(there - was - step + 0.5) - 0.5);
    };
};

// How far open the filter is, 0 to 1: shut on the beat, open half way to
// the next. The curve squares it off so it snaps.
swell = 0.5 - 0.5 * cos(2 * ma.PI * cycle);
snapped = (swell - 0.5) * (1 + 12 * curve * curve) : max(-0.5) : min(0.5) : +(0.5);
open = swell * (1 - curve) + snapped * curve;

// The pitch slides in octaves. The very first note starts on its pitch.
pitch = freq : max(20) : log : glide(slide / 3) : exp : min(ma.SR * 0.2);
wrap(x) = x - (x >= 1);
turn(hz) = (+(hz / ma.SR) : wrap) ~ _;
wave(hz) = (2 * p - 1) * (1 - shape) + ((p < 0.5) * 2 - 1) * shape * 0.7
with { p = turn(hz); };
apart = pow(2, detune / 2400);
top = (wave(pitch / apart) + wave(pitch * apart)) * 0.5;
under = (turn(pitch / 2) < 0.5) * 2 - 1 : fi.lowpass(2, 300);

corner = floor_ * pow(2, depth * open) : max(30) : min(ma.SR * 0.4);
q = 0.707 * pow(12, resonance);
held = en.asr(0.003, 1, release, gate);
force = 0.4 + 0.6 * gain;

push = 1 + drive * 6;
voice = top : fi.resonlp(corner, q, 1) : fi.lowpass(1, corner * 2) : *(push) : ma.tanh : /(1 + drive * 1.5);
process = (voice * 0.5 + under * sub * 0.4) * held * force * volume;
