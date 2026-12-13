// Signalbox Organ
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A drawbar organ. Each note is a stack of nine pure tones, and each drawbar
// sets how loud one of them is, from 0 (pushed in) to 8 (pulled out). The
// names are the pipe lengths organists know them by: 8 is the note itself,
// 16 an octave below, 4 an octave above, and so on. An organ note does not
// fade and does not care how hard you play; velocity only sets how loud the
// click and the percussion are. Up to 16 notes at once.
//
//   drawbar 16 ... drawbar 1   the nine tones
//   percussion  a short ping at the start of each note
//   perc pitch  0 = the ping is an octave up, 1 = an octave and a fifth
//   click       the click of the key contact
//   vibrato     wobble in pitch
//   chorus      1 = the plain sound is mixed back in beside the wobble
//   rotary      0 = still, 1 = a speaker turning slowly, 2 = fast
//   drive       pushes the organ into its amplifier
//   volume      output level in dB

declare name "Organ";
declare category "Keys";
declare options "[midi:on][nvoices:16]";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// ---- Set by each MIDI note (do not rename: Signalbox looks for these) ----
freq = hslider("freq", 220, 20, 20000, 0.01);
gain = hslider("gain", 0.8, 0, 1, 0.01);
gate = button("gate");

bar16 = hslider("[01]drawbar 16", 8, 0, 8, 1);
bar5  = hslider("[02]drawbar 5 1-3", 8, 0, 8, 1);
bar8  = hslider("[03]drawbar 8", 8, 0, 8, 1);
bar4  = hslider("[04]drawbar 4", 0, 0, 8, 1);
bar2f = hslider("[05]drawbar 2 2-3", 0, 0, 8, 1);
bar2  = hslider("[06]drawbar 2", 0, 0, 8, 1);
bar1t = hslider("[07]drawbar 1 3-5", 0, 0, 8, 1);
bar1f = hslider("[08]drawbar 1 1-3", 0, 0, 8, 1);
bar1  = hslider("[09]drawbar 1", 0, 0, 8, 1);

percussion = hslider("[10]percussion", 0, 0, 1, 0.01);
percPitch  = nentry("[11]perc pitch [style:menu{'Octave':0;'Octave and fifth':1}]", 0, 0, 1, 1);
click      = hslider("[12]click", 0.2, 0, 1, 0.01);
vibrato    = hslider("[13]vibrato", 0, 0, 1, 0.01) : glide(0.05);
chorus     = nentry("[14]chorus [style:menu{'Off':0;'On':1}]", 0, 0, 1, 1) : glide(0.05);
rotary     = nentry("[15]rotary [style:menu{'Still':0;'Slow':1;'Fast':2}]", 0, 0, 2, 1);
drive      = hslider("[16]drive", 0.2, 0, 1, 0.01) : glide(0.03);
volume     = hslider("[17]volume [unit:dB]", -9, -60, 6, 0.1) : ba.db2linear : glide(0.02);

// All nine tones are read from one sine table by one counter that turns at
// the pitch of the 16 (half the note), so they stay locked together as an
// organ's tonewheels are. `m` is how many times a tone turns for each turn of
// the 16; a tone the sample rate cannot hold is silent.
turn = os.phasor(1, freq * 0.5);
tone(m) = rdtable(4096, os.sinwaveform(4096), int(ma.frac(turn * m) * 4096)) * (freq * 0.5 * m < ma.SR * 0.45);

stack = (bar16 * tone(1) + bar5 * tone(3) + bar8 * tone(2) + bar4 * tone(4) + bar2f * tone(6) + bar2 * tone(8)
         + bar1t * tone(10) + bar1f * tone(12) + bar1 * tone(16)) / 8;

held = en.asr(0.004, 1, 0.012, gate);
ping = select2(percPitch, tone(4), tone(6)) * en.adsre(0.001, 0.3, 0, 0.03, gate) * percussion * (0.4 + 0.6 * gain) * 1.5;
tick = no.noise : fi.bandpass(1, 1500, 5000) : *(en.adsre(0.0005, 0.006, 0, 0.004, gate) * click * (0.4 + 0.6 * gain) * 0.8);

process = (stack * held + ping + tick) * 0.12;

// Runs once after all voices are mixed: amplifier, vibrato, turning speaker.
effect = amp : wobble <: horn(0), horn(0.5)
with {
    // More drive pushes harder into a soft ceiling and is turned back down by about as much.
    push = 1 + drive * 9;
    amp = *(push) : ma.tanh : *(1 / (1 + drive * 3));

    // A short delay whose length swings makes the pitch wobble.
    swing = os.osc(6.9);
    wobbled = de.fdelay(512, (0.002 + 0.0006 * vibrato * swing) * ma.SR);
    wobble = _ <: _, wobbled : mixed
    with {
        mixed(dry, wet) = dry * 0.5 * chorus + wet * (1 - 0.5 * chorus);
    };

    // The speaker takes a moment to speed up and slow down.
    turns = ba.selectn(3, rotary, 0, 0.8, 6.7) : si.smooth(ba.tau2pole(0.7));
    on = (rotary > 0.5) : si.smooth(ba.tau2pole(0.3));
    angle = os.phasor(1, turns);
    // Each side hears the horn come and go half a turn apart: nearer is louder and a little sharp.
    horn(offset) = de.fdelay(256, (0.0008 + 0.0004 * on * sin(2 * ma.PI * (angle + offset))) * ma.SR)
                   : *(1 - 0.4 * on * (0.5 + 0.5 * cos(2 * ma.PI * (angle + offset)))) : *(volume);
};
