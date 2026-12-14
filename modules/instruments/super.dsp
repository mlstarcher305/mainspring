// Signalbox Supersaw
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Seven sawtooth waves a note, a little apart in pitch and spread from left
// to right: the huge, bright wall of sound of trance leads and big chords.
// A low-pass filter with its own envelope makes it pluck, swell or stay open.
// Up to 8 notes.
//
//   detune     how far apart in pitch the seven waves are, in cents
//   blend      how loud the six outer waves are beside the one in the middle
//   spread     how far the waves sit from the centre: 0 is mono
//   cutoff     where the filter closes
//   resonance  how much the filter rings at the cutoff
//   sweep      how many octaves the filter opens at the start of a note
//   snap       how fast it falls back to the cutoff
//   attack, decay, sustain, release   the loudness of each note
//   volume     output level in dB

declare name "Supersaw";
declare category "Synth";
declare options "[midi:on][nvoices:8]";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder or sliding up opens that note's filter.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

detune    = hslider("[01]detune [unit:cents]", 18, 0, 60, 0.1);
blend     = hslider("[02]blend", 0.7, 0, 1, 0.01);
spread    = hslider("[03]spread", 0.8, 0, 1, 0.01);
cutoff    = hslider("[04]cutoff [unit:Hz] [scale:log]", 8000, 40, 18000, 1) : glide(0.02);
resonance = hslider("[05]resonance", 0.15, 0, 1, 0.01);
sweep     = hslider("[06]sweep [unit:oct]", 0, 0, 7, 0.01);
snap      = hslider("[07]snap [unit:s]", 0.8, 0.01, 8, 0.01);
attack    = hslider("[08]attack [unit:s]", 0.005, 0.001, 4, 0.001);
decay     = hslider("[09]decay [unit:s]", 0.5, 0.01, 12, 0.01);
sustain   = hslider("[10]sustain", 0.8, 0, 1, 0.01);
release   = hslider("[11]release [unit:s]", 0.25, 0.01, 8, 0.01);
volume    = hslider("[12]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// A sawtooth that starts `start` of the way through its cycle, with the jump
// rounded over two samples so it does not fold back as rough, untuned tones.
saw(f, start) = 2 * t - 1 - corner
with {
    dt = min(f, ma.SR * 0.45) / ma.SR;
    t = (+(dt) : ma.frac) ~ _ : +(start) : ma.frac;
    corner = ba.if(t < dt, (t / dt) : (\(x).(x + x - x * x - 1)),
             ba.if(t > 1 - dt, ((t - 1) / dt) : (\(x).(x * x + x + x + 1)), 0));
};

// Where each of the seven sits: how far off pitch (as a part of `detune`),
// which side, and where in its cycle it starts.
off(i)   = ba.take(i + 1, (0, -1, 1, -0.57, 0.57, -0.18, 0.18));
side(i)  = ba.take(i + 1, (0, -1, 1, 0.66, -0.66, -0.33, 0.33));
start(i) = ba.take(i + 1, (0, 0.05, 0.37, 0.11, 0.29, 0.17, 0.23));
level(i) = ba.if(i == 0, 1, blend);
wave(i)  = saw(freq * ba.cent2ratio(detune * off(i)), start(i)) * level(i);
pan(i, to) = sqrt(0.5 * (1 + to * spread * side(i)));
waves = par(i, 7, wave(i) <: *(pan(i, -1)), *(pan(i, 1))) :> _, _;

// The filter: at the cutoff, lifted by the sweep at the start of each note and by a press or a slide.
open = sweep * en.adsre(0.001, snap, 0, snap, gate) + (pressure + timbre) * 3;
fc = cutoff * pow(2, open) : max(20) : min(ma.SR * 0.42);
q = 0.7 + resonance * resonance * 12;
shape = fi.resonlp(fc, q, 1);

loud = en.adsre(attack, decay, sustain, release, gate) * (0.4 + 0.6 * gain) * 0.38 / (1 + blend * 1.6);
process = waves : shape, shape : *(loud), *(loud);

// Runs once after all voices are mixed: the volume and a soft ceiling so big
// chords never hard-clip the track.
effect = par(i, 2, *(volume) : ma.tanh);
