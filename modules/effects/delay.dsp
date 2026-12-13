// Signalbox Tempo Delay
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// A stereo echo whose time follows the track's own clock. On a 90 BPM track
// an eighth-note echo lands an eighth note later at 90 BPM, even if the track
// next to it runs at 120.
//
// Set `sync` to 0 to use a free time in milliseconds instead.

declare name "Tempo Delay";
declare category "Delay and reverb";

import("stdfaust.lib");

// Moves a parameter to a new value over about `t` seconds so changes never
// click, but starts right at its value instead of fading in from zero.
// (1' is 0 on the very first sample and 1 after that.)
glide(t) = si.smooth(ba.tau2pole(t) * 1');

// Filled in by Signalbox before every block with the track's tempo. You do
// not set this one; [signalbox:bpm] is what connects it to the clock.
bpm = hslider("bpm [signalbox:bpm] [hidden:1]", 120, 20, 400, 0.01);

// 1 = echo time follows the clock, 0 = use `time` in milliseconds.
sync = nentry("[1]sync [style:menu{'Off':0;'On':1}]", 1, 0, 1, 1);
// Note length of one echo when synced:
//   0 = 1/4, 1 = dotted 1/8, 2 = 1/8, 3 = 1/8 triplet, 4 = 1/16, 5 = 1/2
division = nentry("[2]division [style:menu{'Quarter':0;'Dotted eighth':1;'Eighth':2;'Eighth triplet':3;'Sixteenth':4;'Half':5}]", 2, 0, 5, 1);
freeMs   = hslider("[3]time [unit:ms]", 350, 1, 2000, 1);

feedback = hslider("[4]feedback", 0.45, 0, 0.95, 0.01) : glide(0.02);  // how many repeats
// Bounce the echoes between left and right (1) or keep them in place (0).
pingPong = hslider("[5]ping pong", 1, 0, 1, 0.01) : glide(0.02);
// Each repeat gets darker: a low-pass inside the feedback loop.
tone     = hslider("[6]tone [unit:Hz] [scale:log]", 4500, 500, 18000, 1) : glide(0.02);
mix      = hslider("[7]mix", 0.3, 0, 1, 0.01) : glide(0.02);

quarters = ba.selectn(6, division, 1, 0.75, 0.5, 1/3, 0.25, 2);
syncedSeconds = quarters * 60 / max(bpm, 1);
seconds = select2(sync, freeMs / 1000, syncedSeconds) : min(maxSeconds);

maxSeconds = 4;
maxSamples = 192000 * maxSeconds;   // enough for 4 s at up to 192 kHz

// Glide to a new delay time over about 50 ms instead of jumping, so tempo
// changes bend the echoes rather than click.
delaySamples = seconds * ma.SR : glide(0.05);

echo = de.fdelay(maxSamples, delaySamples) : fi.lowpass(1, min(tone, ma.SR * 0.45));

// Two delay lines with crossed feedback. With pingPong at 1 each channel's
// echo feeds the other channel's line, so repeats alternate sides.
loop(fbL, fbR, inL, inR) = outL, outR
with {
    mono = (inL + inR) * 0.5;
    // Ping-pong sends the summed input into the left line only.
    srcL = inL * (1 - pingPong) + mono * pingPong;
    srcR = inR * (1 - pingPong);
    toL = fbL * (1 - pingPong) + fbR * pingPong;
    toR = fbR * (1 - pingPong) + fbL * pingPong;
    outL = (srcL + toL * feedback) : echo;
    outR = (srcR + toR * feedback) : echo;
};

wet = loop ~ (_, _);

process = _, _ <: (wet, _, _) : (\(wl, wr, l, r).(l + wl * mix, r + wr * mix));
