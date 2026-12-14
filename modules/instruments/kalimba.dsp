// Signalbox Kalimba
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// The thumb piano: steel tines on a small wooden box, plucked with the
// thumbs. Each tine gives a soft, round note with a glassy chime far above
// it that is gone in a moment, and the thumb leaving the tine knocks on the
// box. Bottle caps or beads on the box rattle along while a note is loud,
// and covering and uncovering the holes in the box makes the note waver.
// Up to 10 notes at once.
//
//   tine      how bright the pluck is: the chime above the note
//   ring      how long a note rings
//   buzz      how much the caps on the box rattle while a note is loud
//   box       how much of the wooden box is heard: the knock and the warmth
//   waver     covering the holes this many times a second; 0 = left open
//   release   how fast a note stops when the key comes up
//   volume    output level in dB

declare name "Kalimba";
declare category "Plucked";
declare description "A thumb piano: round steel notes with a glassy chime, a knock on the box and caps that rattle";
declare options "[midi:on][nvoices:10]";

import("stdfaust.lib");

glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 440, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

// ---- Each note's own expression: pressing harder or sliding up brightens that note.
pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001) : si.smoo;
timbre   = hslider("timbre [signalbox:timbre]", 0.5, 0, 1, 0.001) - 0.5 : si.smoo;

tine    = hslider("[1]tine", 0.5, 0, 1, 0.01);
ring    = hslider("[2]ring [unit:s]", 1.4, 0.1, 6, 0.01);
buzz    = hslider("[3]buzz", 0.15, 0, 1, 0.01);
box     = hslider("[4]box", 0.5, 0, 1, 0.01);
waver   = hslider("[5]waver [unit:Hz]", 0, 0, 10, 0.1);
release = hslider("[6]release [unit:s]", 0.8, 0.01, 3, 0.001);
volume  = hslider("[7]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

struck = gate > gate';
since = (+(1 / ma.SR) : *(1 - struck)) ~ _;
played = gate : max ~ _;

force = (0.3 + 0.7 * gain) * (1 + 0.4 * pressure);
bright = tine + timbre + 0.3 * pressure : max(0) : min(1);

// High tines are short and ring for less time than low ones.
length = ring * pow(2, 0 - log(max(freq, 20) / 440) / log(2) / 2) : max(0.03) : min(20);
fade(t) = exp(0 - since * 6.9 / max(t, 0.01)) * (since > 0) * (1 - exp(0 - since * 2500)) * played;

// A tine is a bar held at one end: above its note it rings at about 6.3
// and 17.5 times the pitch, not at whole multiples, and those die fast.
f = max(20, min(freq, ma.SR * 0.2));
turn(hz) = ((+(min(hz, ma.SR * 0.45) / ma.SR) : \(x).(x - (x >= 1))) ~ *(1 - struck))';
part(n) = sin(2 * ma.PI * turn(f * n)) * (f * n < ma.SR * 0.45);
tone = part(1) * fade(length)
     + part(6.27) * (0.08 + 0.4 * bright) * force * fade(length * 0.09)
     + part(17.55) * 0.12 * bright * force * fade(length * 0.025);

// The thumb leaving the tine knocks on the box, which has a pitch of its own.
knock = no.noises(2, 0) * exp(0 - since * 110) * (since > 0) * played : fi.lowpass(2, 1800)
      : fi.resonbp(330, 4, 1) : *(box * 2.5);

// Caps on the box: they jump and land while the tine swings far enough.
caps(x) = (x > 0.3) : si.smooth(0.8) : *(no.noises(2, 1)) : fi.highpass(2, 2600) : fi.lowpass(1, 9000) : *(buzz * 0.3);

// A hand over the holes takes some of the sound away, and gives it back.
hole = (+(waver / ma.SR) : \(x).(x - (x >= 1))) ~ _;
covered = 1 - (waver > 0) * 0.3 * (1 - cos(2 * ma.PI * hole));

held = en.asr(0.001, 1, release, gate);
voice = tone <: _, caps :> +(knock) : *(force * held * 0.23);
process = voice : *(covered);
