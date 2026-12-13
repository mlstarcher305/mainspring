// Signalbox Shimmer
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A reverb whose tail climbs. What comes out of the reverb is moved up an
// octave and sent back in, so a note is followed by the same note an octave
// higher, then two octaves, each one more blurred than the last:
// the glassy, organ-like halo of ambient guitar records. The interval can
// also be a fifth up, which stacks into wide open chords, or an octave down,
// which grows a floor under the sound.
//
//   length     how long the reverb rings
//   shimmer    how much of the tail comes back at the interval
//   interval   where it comes back: an octave up, a fifth up or an octave down
//   damping    how fast the top of the reverb dies
//   glow       how bright the part that comes back is
//   low cut    takes the bottom out of the tail
//   mix        0 is the sound as it came, 1 only the reverb

declare name "Shimmer";
declare category "Delay and reverb";
declare description "Reverb whose tail climbs: what rings comes back an octave or a fifth higher, or an octave lower, again and again";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

length   = hslider("[1]length", 0.7, 0, 1, 0.01) : glide(0.05);
shimmer  = hslider("[2]shimmer", 0.5, 0, 1, 0.01) : glide(0.05);
interval = nentry("[3]interval [style:menu{'Octave up':0;'Fifth up':1;'Octave down':2}]", 0, 0, 2, 1);
damping  = hslider("[4]damping", 0.4, 0, 1, 0.01) : glide(0.05);
glow     = hslider("[5]glow [unit:Hz] [scale:log]", 5000, 1000, 12000, 1) : glide(0.05);
lowCut   = hslider("[6]low cut [unit:Hz] [scale:log]", 150, 20, 800, 1) : glide(0.05);
mix      = hslider("[7]mix", 0.35, 0, 1, 0.01) : glide(0.02);

semitones = ba.selectn(3, interval, 12, 7, -12);

back = 0.4 + 0.55 * length;
reverb = re.dattorro_rev(0, 0.9995, 0.75, 0.625, back, 0.7, 0.5, damping * 0.85);

// The way back in: moved by the interval, kept between the low cut and the
// glow so neither end piles up, and held under a ceiling so that even at
// full shimmer and full length the tail cannot run away.
moved = ef.transpose(ma.SR * 0.085, ma.SR * 0.04, semitones)
        : fi.highpass(1, max(lowCut, 80)) : fi.lowpass(2, glow)
        : *(shimmer * 0.9) : ma.tanh;

wet = (\(fl, fr, l, r).(l + fl, r + fr) : reverb : fi.highpass(1, lowCut), fi.highpass(1, lowCut)) ~ (moved, moved);

process = _, _ <: (wet, _, _) : (\(wl, wr, l, r).(l * (1 - mix) + wl * mix, r * (1 - mix) + wr * mix));
