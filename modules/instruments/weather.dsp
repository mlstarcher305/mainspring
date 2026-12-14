// Signalbox Weather
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Wind, rain, surf and fire, made from noise and nothing recorded. Hold a
// key and the weather is there for as long as it is held, a little
// different on each side; higher keys are brighter and smaller, lower keys
// bigger and further off. Wind rises and falls in gusts and whistles higher
// as it rises, rain is thousands of small drops, surf comes in, breaks and
// draws back, and fire rumbles and crackles. Up to 4 at once, so a chord
// can be a storm.
//
//   scene     Wind, Rain, Surf or Fire
//   strength  a breeze or a gale, a drizzle or a downpour
//   gusts     how much it comes and goes (for surf, how far the waves rise and fall)
//   pace      how fast the gusts or the waves come
//   tone      darker or brighter
//   wide      0 = the same on both sides, 1 = each side its own
//   attack    how long it takes to arrive
//   release   how long it takes to go
//   volume    output level in dB

declare name "Weather";
declare category "Pad";
declare description "Wind, rain, surf and fire made from noise: hold a key and the weather stays, in gusts and waves, a little different on each side";
declare options "[midi:on][nvoices:4]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 261.63, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

scene    = nentry("[1]scene [style:menu{'Wind':0;'Rain':1;'Surf':2;'Fire':3}]", 0, 0, 3, 1);
strength = hslider("[2]strength", 0.5, 0, 1, 0.01) : glide(0.05);
gusts    = hslider("[3]gusts", 0.6, 0, 1, 0.01) : glide(0.05);
pace     = hslider("[4]pace [unit:Hz] [scale:log]", 0.12, 0.02, 2, 0.01);
tone     = hslider("[5]tone", 0, -1, 1, 0.01) : glide(0.05);
wide     = hslider("[6]wide", 1, 0, 1, 0.01) : glide(0.02);
attack   = hslider("[7]attack [unit:s]", 0.5, 0.005, 10, 0.001);
release  = hslider("[8]release [unit:s]", 1.5, 0.01, 10, 0.001);
volume   = hslider("[9]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

of(wind, rain, surf, fire) = ba.selectn(4, scene, wind, rain, surf, fire);

// Brighter and smaller for high keys and a high tone; an octave of keys is half an octave of this.
up = pow(2, log(max(freq, 20) / 261.63) / log(2) / 2 + tone * 1.5);

// One slow turn at the pace of the gusts, started by the key.
struck = gate > gate';
turn = (+(pace / ma.SR) : \(x).(x - (x >= 1))) ~ *(1 - struck);

// A low-pass whose corner can move every sample.
soft(hz) = *(1 - lean) : + ~ *(lean)
with { lean = exp(0 - 2 * ma.PI * min(hz, ma.SR * 0.45) / ma.SR); };

// One side of the sky. Each side has its own noise and its gusts come at their own moments.
side(s) = (air + drops) * (0.4 + 0.6 * gain)
with {
    // Gusts: three slow swings that never line up twice the same way, 0 to 1.
    swing = 0.5 + (sin(2 * ma.PI * turn + s) + sin(2 * ma.PI * 2.3 * turn + 1 + 2 * s) + sin(2 * ma.PI * 3.7 * turn + 2 + 3 * s)) / 6;
    // A wave: it comes in faster and faster, breaks, and draws back.
    wave = select2(turn < 0.7, (1 - turn) / 0.3, (turn / 0.7) * (turn / 0.7));
    comes = 1 - gusts + gusts * of(swing * 1.5, swing * 1.5, wave, 0.6 + 0.6 * swing);

    // Wind, surf and the rumble of a fire are noise under a moving low-pass.
    corner = up * of(350 * pow(2, 1.3 * swing * gusts + 0.6 * strength),
                     6000,
                     250 * pow(2, 3.5 * wave * gusts + strength),
                     170);
    under = no.noises(6, s) : soft(corner) : soft(corner);
    // Wind has its bottom taken off too, so it whistles where the corner is.
    air = of(under - (under : soft(corner / 2.5)), under * 0.02, under, under)
        * of(3.1, 1, 3.3, 2.6) * (0.25 + 0.75 * strength) * comes;

    // Rain drops and the crackle of a fire are ticks, so many a second.
    many = of(0, 150 + 7000 * strength * strength, 0, 2 + 50 * strength * strength) * comes;
    tick = (abs(no.noises(6, 2 + s)) > 1 - many / ma.SR) * no.noises(6, 4 + s);
    drops = tick : fi.highpass(2, min(of(1000, 1800, 1000, 700) * up, ma.SR * 0.4))
                 : fi.lowpass(1, min(of(5000, 9000, 5000, 3500) * up, ma.SR * 0.45))
                 : *(of(0, 1.15, 0, 2.2));
};

held = en.asr(attack, 1, release, gate);
process = side(0) * held, side(1) * held;

// Runs once after all voices are mixed: how far apart the sides are, the volume and a soft ceiling.
effect = \(l, r).(((l * (0.5 + 0.5 * wide) + r * (0.5 - 0.5 * wide)) * volume : ma.tanh),
                  ((r * (0.5 + 0.5 * wide) + l * (0.5 - 0.5 * wide)) * volume : ma.tanh));
