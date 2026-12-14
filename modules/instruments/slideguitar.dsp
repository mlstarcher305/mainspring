// Signalbox Slide Guitar
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// One steel string under a slide: the cry of a lap steel, a bottleneck
// blues guitar, a Hawaiian guitar. It plays one note at a time. Each note
// is scooped up into from a little below, the way a slide arrives; play a
// new key while the last is still down and the bar slides there without
// picking again, with the hiss of steel on string; hold a note and the bar
// starts to shake. The string rings for as long as the key is held.
//
//   glide     how long the bar takes to slide to the next note, in seconds
//   scoop     how many semitones below a picked note starts
//   vibrato   how far the bar shakes on a held note
//   wait      how long a note is held before the shaking starts
//   bright    how bright the pick and the pickup are
//   ring      how long the string rings, in seconds
//   bar       how much of the hiss of the bar on the string is heard while it moves
//   drive     pushes the sound into a soft ceiling, as a small amp would
//   release   how fast the note stops when the key comes up
//   volume    output level in dB

declare name "Slide Guitar";
declare category "Plucked";
declare description "One steel string under a slide: lap steel and bottleneck guitar, with scoops into notes, slides between held ones and a bar that shakes";
declare options "[midi:on][nvoices:1]";   // one voice: a new note takes over the old one

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- The note's own expression: pressing harder shakes the bar further.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;

slide   = hslider("[01]glide [unit:s]", 0.15, 0, 1.5, 0.001);
scoop   = hslider("[02]scoop [unit:st]", 1, 0, 7, 0.1);
vibrato = hslider("[03]vibrato", 0.4, 0, 1, 0.01);
wait    = hslider("[04]wait [unit:s]", 0.3, 0, 2, 0.01);
bright  = hslider("[05]bright", 0.6, 0, 1, 0.01);
ring    = hslider("[06]ring [unit:s]", 8, 0.5, 20, 0.01);
bar     = hslider("[07]bar", 0.3, 0, 1, 0.01);
drive   = hslider("[08]drive", 0.2, 0, 1, 0.01) : glide(0.02);
release = hslider("[09]release [unit:s]", 0.3, 0.01, 3, 0.001);
volume  = hslider("[10]volume [unit:dB]", -6, -60, 6, 0.1) : ba.db2linear : glide(0.02);

picked = gate > gate';
since = (+(1 / ma.SR) : *(1 - picked)) ~ _;

// The bar shakes after `wait`, up to a third of a semitone either way.
grown = en.asr(max(0.02, wait), 1, 0.03, gate) : *(2) : -(1) : max(0);
wobble = os.osc(5.4) * (vibrato * grown + 0.5 * pressure) * 0.35;

// Where the bar is, in octaves: it slides to each new note, a picked note
// is come up to from `scoop` below, and the shake is added.
arrive = 0 - scoop * exp(0 - since * 14);
pitch = freq : max(20) : min(ma.SR * 0.1) : log : glide(slide / 3) : exp : *(pow(2, (arrive + wobble) / 12));

// How fast the bar is moving, in octaves a second, for the hiss.
moving = (log(pitch) - log(pitch')) * ma.SR / log(2) : abs : min(30) : si.smooth(ba.tau2pole(0.02));

// The string: a pick's worth of noise into a loop one swing long. The
// loop follows the bar, so what is ringing bends with it.
swing = ma.SR / pitch;
lasts = select2(gate, release, ring) : max(0.01);
keep = pow(0.001, 1 / (pitch * lasts)) : min(0.99995);
blend = 0.08 + 0.2 * (1 - bright);
trip = (_ <: _, mem : *(1 - blend), *(blend) :> _) : *(keep);
top = pitch * (2 + 20 * bright * (0.3 + 0.7 * gain)) : min(ma.SR * 0.45);
pluck = no.noise * en.ar(0.0005, 1 / pitch + 0.001, gate) : fi.lowpass(1, top) : *(sqrt(6000 / top) : max(0.7) : min(4))
      <: _, de.fdelay(8192, 0.15 * swing) : -;
string = (+ : de.fdelay4(8192, max(2, swing - 1 - blend)) : trip) ~ _;

// Steel on string: a hiss as loud as the bar is fast.
hiss = no.noises(2, 1) : fi.resonbp(2500, 1.2, 1) : *(bar * 0.02 * moving * (gate : si.smooth(ba.tau2pole(0.05))));

// The pickup rolls the top off, and the amp leans into its ceiling.
amp(x) = x * (1 - w) + ma.tanh(x * k) / pow(k, 0.6) * w
with {
    k = 1 + 9 * drive;
    w = min(1, drive * 10);
};

process = (pluck : string) * gain * 0.5 + hiss : fi.lowpass(1, 1500 + 6500 * bright) : amp;

effect = *(volume) : ma.tanh <: _, _;
