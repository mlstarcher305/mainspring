// Signalbox Clav
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// An electric clavichord, the funk keyboard: short strings hit near one end,
// heard through two pickups, and stopped dead by a strip of yarn when the
// key comes up. Each note is a burst going round a delay one swing of the
// string long. Which pickups are on, and whether they pull together or
// against each other, changes the sound the most. Up to 10 notes at once.
//
//   pickup    Neck (round), Bridge (thin and sharp), Both, or Against each other (hollow, nasal)
//   tone      the rocker switches: Full, Brilliant, Medium or Soft
//   bite      how hard the string is hit
//   decay     how long a middle C rings while the key is held, in seconds
//   mute      the mute slider: shorter and duller
//   drive     how hard the amplifier is pushed
//   release   how fast the yarn stops a note when the key comes up
//   volume    output level in dB

declare name "Clav";
declare category "Keys";
declare description "Electric clavichord for funk: short struck strings through two pickups that pull together or against each other, stopped dead on key up";
declare options "[midi:on][nvoices:10]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: sliding up hits that note harder, and
// pressing on it damps it.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

pickup  = nentry("[1]pickup [style:menu{'Neck':0;'Bridge':1;'Both':2;'Against each other':3}]", 2, 0, 3, 1);
tone    = nentry("[2]tone [style:menu{'Full':0;'Brilliant':1;'Medium':2;'Soft':3}]", 0, 0, 3, 1);
bite    = hslider("[3]bite", 0.7, 0, 1, 0.01);
decay   = hslider("[4]decay [unit:s]", 1.5, 0.2, 6, 0.01);
mute    = hslider("[5]mute", 0, 0, 1, 0.01);
drive   = hslider("[6]drive", 0.2, 0, 1, 0.01) : glide(0.02);
release = hslider("[7]release [unit:s]", 0.04, 0.01, 1, 0.001);
volume  = hslider("[8]volume [unit:dB]", -6, -60, 6, 0.1) : ba.db2linear : glide(0.02);

f = max(20, min(freq, ma.SR * 0.2));
swing = ma.SR / f;                       // one swing of the string, in samples
hand = max(0, min(1, mute + pressure));

// What each trip round the string takes away: a little of the top, and
// enough of the level that the note has faded to a thousandth after `decay`
// seconds at middle C, sooner the higher the note, under the mute, and
// almost at once when the key comes up.
blend = 0.5 * max(0, min(1, 0.12 + hand * 0.5));
lasts = select2(gate, release, decay * (1 - 0.9 * hand) * pow(2, 0 - log(f / 261.63) / log(2) / 3)) : max(0.01);
keep  = pow(0.001, 1 / (f * lasts)) : min(0.9999);
trip  = (_ <: _, mem : *(1 - blend), *(blend) :> _) : *(keep);

// The hit: one swing's worth of noise, its top set against the note and
// lower for a soft hit, made up in level for what that took.
hit = no.noise * en.ar(0.0005, 1 / f + 0.001, gate) : fi.lowpass(1, top) : *(made)
with {
    hard = max(0, min(1, bite + timbre));
    top = f * (2 + 30 * hard * (0.3 + 0.7 * gain)) : min(ma.SR * 0.45);
    made = sqrt(6000 / top) : max(0.7) : min(4);
};

string = (+ : de.fdelay4(8192, max(2, swing - 1 - blend)) : trip) ~ _;

// A pickup hears the string at one place along it: the wave on its way out
// and the same wave on its way back, turned over. That takes out the
// partials that stand still there: every fourth under the neck pickup, and
// only far higher ones under the bridge pickup.
under(place) = _ <: de.fdelay(4096, place * 0.5 * swing), de.fdelay(4096, (1 - place * 0.5) * swing) : -;
pickups = _ <: under(0.25), under(0.09) <: ba.selectn(4, pickup, neck, bridge, both, against)
with {
    neck(a, b) = a;
    bridge(a, b) = b;
    both(a, b) = (a + b) * 0.6;
    against(a, b) = a - b;
};

process = hit : string : pickups : *(gain);

// Runs once after all voices are mixed: the rocker switches, the amplifier,
// the volume, and a soft ceiling so big chords never hard-clip.
effect = switches : amp : *(volume) : ma.tanh <: _, _
with {
    switches = _ <: ba.selectn(4, tone, _, brilliant, medium, soft);
    brilliant = fi.highpass(1, 900) : *(1.6);
    medium = fi.highpass(1, 350) : fi.lowpass(1, 2200) : *(1.5);
    soft = fi.lowpass(2, 1100);
    amp = *(1 + drive * 7) : ma.tanh : *(1 / (1 + drive * 2.5));
};
