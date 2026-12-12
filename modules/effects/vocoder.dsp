// Signalbox Vocoder
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Makes the track talk. The track's own sound (a synth chord, a pad, noise)
// is cut into sixteen bands from low to high, and each band is only as loud
// as the same band of a second sound, the key: usually a voice. The words
// come from the key and the notes from the track.
//
// The key arrives on inputs 3 and 4. Pick the track with the voice in the
// key menu on the device. With no key picked the track shapes itself, which
// only thins it out.
//
//   response  how quickly each band follows the key: short is crisp, long is smooth
//   shift     moves the bands the track is cut into up or down against the key's,
//             in semitones: up sounds smaller and brighter, down larger and darker
//   noise     adds hiss to the track's sound, so "s" and "t" come through
//             even when the track has no top end
//   gain      makes up the level the bands take away
//   mix       0 = the track only, 1 = the vocoder only

declare name "Vocoder";
declare category "Pitch and voice";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

response = hslider("[1]response [unit:ms]", 30, 5, 200, 1) * 0.001;
shift    = hslider("[2]shift [unit:st]", 0, -12, 12, 0.1);
noise    = hslider("[3]noise", 0.1, 0, 1, 0.01) : glide(0.02);
gain     = hslider("[4]gain [unit:dB]", 18, 0, 36, 0.1) : ba.db2linear : glide(0.02);
mix      = hslider("[5]mix", 1, 0, 1, 0.01) : glide(0.02);

bands = 16;
// Band centres from 100 Hz to 8 kHz, the same distance apart in pitch.
centre(i) = 100 * pow(80, i / (bands - 1));
sharp = 5;
// One band: what is at its centre passes at the level it came in.
band(hz) = fi.resonbp(hz, sharp, 1 / sharp);

// How loud band i of the key is right now. Each band is filtered twice so
// the bands stay apart.
level(i) = band(centre(i)) : band(centre(i)) : an.amp_follower_ar(0.002, response);

// Band i of the track's sound, filtered twice as well.
moved(i) = centre(i) * pow(2, shift / 12) : min(ma.SR * 0.45);
cut(i) = band(moved(i)) : band(moved(i));

// One side: every band of the carrier at the level of the key's band.
voiced(key, carrier) = sum(i, bands, (carrier : cut(i)) * (key : level(i)));

process(l, r, keyL, keyR) = out(l, no.noise), out(r, no.noise : mem)
with {
    key = (keyL + keyR) * 0.5;
    out(x, hiss) = x * (1 - mix) + voiced(key, x + hiss * noise * 0.3) * gain * mix;
};
