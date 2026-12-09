// A sound source rather than an effect: it has no inputs, so its output is
// added to the track. Change the pitch or the detune, save, and listen.
import("stdfaust.lib");

pitch = 55;     // Hz
detune = 0.4;   // Hz between the two voices
level = 0.08;

voice(f) = os.sawtooth(f) : fi.lowpass(2, 900);
process = (voice(pitch) + voice(pitch + detune)) * level <: _, _;
