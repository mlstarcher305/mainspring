// Signalbox Synth Pluck
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The short, bright synth note that arpeggios and trance leads are made
// of. Each note opens its filter wide for an instant and snaps it shut
// again, so the note starts with a bright tick and settles into a dark,
// fading tail. Play it hard and it opens further. Meant for fast lines and
// arpeggiators, with an echo behind it. Up to 10 notes at once.
//
//   shape      0 = sawtooth (bright, buzzy), 1 = square (hollow)
//   fat        how far apart the two waves are tuned, which also spreads them left and right
//   cutoff     where the filter rests once the note has settled
//   pluck      how many octaves above that the filter opens as the note starts
//   snap       how fast the filter shuts again
//   resonance  how much the filter rings where it cuts
//   length     how long a held note takes to fade
//   sub        a sine an octave below, for weight
//   release    how fast a note stops when the key comes up
//   volume     output level in dB

declare name "Synth Pluck";
declare category "Synth";
declare description "The short, bright synth note of arpeggios and trance leads: a filter that opens wide for an instant and snaps shut";
declare options "[midi:on][nvoices:10]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder or sliding up opens that note's filter.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

shape     = hslider("[01]shape", 0, 0, 1, 0.01);
fat       = hslider("[02]fat [unit:cents]", 8, 0, 40, 0.1);
cutoff    = hslider("[03]cutoff [unit:Hz] [scale:log]", 500, 60, 8000, 1) : glide(0.02);
pluck     = hslider("[04]pluck [unit:oct]", 4, 0, 7, 0.01);
snap      = hslider("[05]snap [unit:s]", 0.18, 0.02, 2, 0.001);
resonance = hslider("[06]resonance", 0.25, 0, 1, 0.01);
length    = hslider("[07]length [unit:s]", 1.2, 0.05, 8, 0.01);
sub       = hslider("[08]sub", 0.2, 0, 1, 0.01);
release   = hslider("[09]release [unit:s]", 0.2, 0.01, 4, 0.01);
volume    = hslider("[10]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// A count from 0 to 1 at one pitch, starting `start` of the way through.
turn(f, start) = (+(min(f, ma.SR * 0.45) / ma.SR) : \(x).(x - (x >= 1))) ~ _ : +(start) : \(x).(x - (x >= 1));
// The jump of a wave at `t`, rounded over two samples so it does not fold
// back as rough, untuned tones.
corner(t, dt) = ba.if(t < dt, (t / dt) : (\(x).(x + x - x * x - 1)),
                ba.if(t > 1 - dt, ((t - 1) / dt) : (\(x).(x * x + x + x + 1)), 0));
saw(t, dt) = 2 * t - 1 - corner(t, dt);
// A square is a saw less the same saw half a cycle on.
wave(f, start) = saw(t, dt) * (1 - shape) + (saw(t, dt) - saw(half, dt)) * shape
with {
    dt = min(f, ma.SR * 0.45) / ma.SR;
    t = turn(f, start);
    half = t + 0.5 : \(x).(x - (x >= 1));
};

low  = wave(freq * ba.cent2ratio(0 - fat), 0);
high = wave(freq * ba.cent2ratio(fat), 0.37);
under = sin(2 * ma.PI * turn(freq * 0.5, 0)) * sub;
// The two waves lean to opposite sides, more the further apart they are tuned.
lean = min(1, fat / 20) * 0.7;
waves = low * (1 + lean) * 0.5 + high * (1 - lean) * 0.5 + under,
        low * (1 - lean) * 0.5 + high * (1 + lean) * 0.5 + under;

// The filter: wide open as the note starts, more for a hard note, then
// shut to the cutoff. Two in a row for a steep cut.
open = pluck * (0.5 + 0.5 * gain) * en.adsre(0.001, snap, 0, snap, gate) + (pressure + timbre) * 3;
fc = cutoff * pow(2, open) : max(20) : min(ma.SR * 0.42);
q = 0.6 + resonance * resonance * 6;
cut = fi.resonlp(fc, q, 1) : fi.resonlp(fc, 0.6, 1);

loud = en.adsre(0.001, length, 0, release, gate) * (0.4 + 0.6 * gain) * 0.6;
process = waves : cut, cut : *(loud), *(loud);

// Runs once after all voices are mixed: the volume and a soft ceiling.
effect = par(i, 2, *(volume) : ma.tanh);
