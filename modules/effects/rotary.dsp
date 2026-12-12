// Signalbox Rotary
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A cabinet with turning speakers, the kind made for organs and loved on
// guitars, electric pianos and voices. The top of the sound goes to a horn
// that spins, the bottom to a drum that spins a little slower; as each comes
// round it gets louder and a touch sharp, then quieter and flat. Two
// microphones, one for each side, hear it from different places. Switching
// between slow and fast takes a moment, the heavy drum longer than the horn,
// and that change of speed is half the sound. Stop holds them where they are.
//
//   speed   Stop, Slow or Fast
//   drive   how hard the cabinet's amplifier is pushed
//   depth   how much the turning is heard
//   spread  how far apart the two microphones are: 0 is mono
//   mix     1 = only the cabinet, 0 = the sound as it came

declare name "Rotary";
declare category "Modulation";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

speed  = nentry("[1]speed [style:menu{'Stop':0;'Slow':1;'Fast':2}]", 1, 0, 2, 1);
drive  = hslider("[2]drive", 0.2, 0, 1, 0.01) : glide(0.02);
depth  = hslider("[3]depth", 0.8, 0, 1, 0.01) : glide(0.02);
spread = hslider("[4]spread", 1, 0, 1, 0.01) : glide(0.02);
mix    = hslider("[5]mix", 1, 0, 1, 0.01) : glide(0.02);

// Turns a second. The horn is light and changes speed in under a second; the
// drum is heavy and takes several.
hornTurns = ba.selectn(3, speed, 0, 0.8, 6.7) : si.smooth(ba.tau2pole(0.7));
drumTurns = ba.selectn(3, speed, 0, 0.7, 5.9) : si.smooth(ba.tau2pole(2));
hornAngle = os.phasor(1, hornTurns);
drumAngle = os.phasor(1, drumTurns);

// More drive pushes harder into a soft ceiling and is turned back down by about as much.
amp = *(1 + drive * 9) : ma.tanh : *(1 / (1 + drive * 3));

// What a microphone `place` of a turn round the cabinet hears of the horn:
// nearer is louder and, while it approaches, a little sharp.
horn(place) = de.fdelay(512, (0.0012 + 0.0005 * depth * sin(2 * ma.PI * (hornAngle + place))) * ma.SR)
              : *(1 - 0.6 * depth * (0.5 - 0.5 * cos(2 * ma.PI * (hornAngle + place))));
// The drum only turns the bass towards and away from the microphone.
drum(place) = *(1 - 0.35 * depth * (0.5 - 0.5 * cos(2 * ma.PI * (drumAngle + place))));

cabinet = amp <: fi.highpassLR4(800), fi.lowpassLR4(800) <: (horn(0), drum(0) :> _), (horn(far), drum(far) :> _)
with {
    far = spread * 0.5;
};

process(l, r) = (l + r) * 0.5 : cabinet : out(l), out(r)
with {
    out(dry, wet) = wet * mix + dry * (1 - mix);
};
