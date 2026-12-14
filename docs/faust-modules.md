# Starter instruments and effects

Signalbox ships with a set of sound modules so the free core can make music on its own. They are plain
[Faust](https://faust.grame.fr) files in the `modules/` folder: open one in a text editor, change it, save,
and Signalbox reloads it while it plays. They are meant to be read and taken apart.

| Module | File | What it is |
| --- | --- | --- |
| Simple Synth | `modules/instruments/synth.dsp` | Two-oscillator subtractive synth, 8 voices |
| Simple Sampler | `modules/instruments/sampler.dsp` | Plays a WAV file at the pitch of each note, 8 voices |
| Drums | `modules/instruments/drums.dsp` | Eight synthesized drums on the General MIDI drum notes (36 kick, 38 snare, 42 hat ...); Track > New Drum Track uses it |
| Piano | `modules/instruments/piano.dsp` | A piano made of strings: a felt hammer on three strings a hair apart, from a soft felted upright to a bright grand or a bar-room piano, 16 voices |
| Electric Piano | `modules/instruments/keys.dsp` | FM electric piano: round when played softly, barking when played hard, with a bell at the start of each note and a sway between the sides, 12 voices |
| Clav | `modules/instruments/clav.dsp` | Electric clavichord for funk: short struck strings through two pickups that pull together or against each other, stopped dead on key up, 10 voices |
| Harpsichord | `modules/instruments/harpsichord.dsp` | Quill-plucked strings from a keyboard, with an octave set, a lute stop and the knock of the dampers, 12 voices |
| Organ | `modules/instruments/organ.dsp` | Drawbar organ: nine drawbars, percussion, key click, vibrato and chorus, a turning speaker and drive, 16 voices |
| Pipe Organ | `modules/instruments/pipeorgan.dsp` | A church organ: seven stops from a soft flute to the full organ with mixture and trumpet, a tremulant, and the church it stands in, 12 voices |
| Bass | `modules/instruments/bass.dsp` | One note at a time with a slide between held notes, a filter that snaps shut and accents: acid lines and sub basses |
| 808 Bass | `modules/instruments/bass808.dsp` | The long booming bass of hip-hop: a sine that drops onto its note like a kick and rings for seconds, with drive for small speakers and slides between notes |
| Wobble | `modules/instruments/wobble.dsp` | A bass whose filter opens and shuts in time with the track, so many times to the beat: the wub of dubstep and the rolling basses of drum and bass, one note at a time |
| Bass Guitar | `modules/instruments/bassguitar.dsp` | Electric bass: fingered or picked, neck or bridge pickup, a tone knob, palm mutes and an amp that growls, 4 voices |
| Upright Bass | `modules/instruments/uprightbass.dsp` | A double bass played with the fingers: thump, a deep woody note, growl when pulled hard, steel or gut strings, 4 voices |
| Strings | `modules/instruments/strings.dsp` | String machine pad: slow swell, long release and an ensemble that turns plain waves into a section, 12 voices |
| Drone | `modules/instruments/drone.dsp` | Long, slowly moving pure tones for beds and swells: each tone wanders in pitch and level, attacks up to 20 seconds, 8 voices |
| Bells | `modules/instruments/bells.dsp` | Struck metal that rings on: church bell, tubular chimes, handbells and a singing bowl, each pitch slowly warbling, 8 voices |
| Mallets | `modules/instruments/mallet.dsp` | Struck bars and tines: marimba, vibraphone (with its motor), glockenspiel and kalimba, from a soft mallet to a hard one, 12 voices |
| FM | `modules/instruments/fm.dsp` | Two-sine FM synth: glassy bells, basses, clavs and brass, brighter the harder it is played, 8 voices |
| Supersaw | `modules/instruments/super.dsp` | Seven sawtooth waves a note, apart in pitch and spread left to right, through a filter that can pluck or swell: trance leads and big chords, 8 voices |
| Waves | `modules/instruments/waves.dsp` | One oscillator whose wave moves between sine, triangle, sawtooth, square and pulse while a note sounds: glassy pads, snarling basses, 8 voices |
| Sync | `modules/instruments/sync.dsp` | Oscillator sync: a tearing, vocal lead whose colour sweeps while the pitch stays put, 6 voices |
| Phase | `modules/instruments/phase.dsp` | Phase distortion: a pure tone bent toward a sawtooth, a square or a pulse with no filter, the glassy digital sound of the eighties, 8 voices |
| West Coast | `modules/instruments/westcoast.dsp` | A sine pushed by a second sine, folded back on itself and let through a gate that closes darker as it gets quieter: woody, hollow plucks and growling drones, 6 voices |
| Pulse | `modules/instruments/pulse.dsp` | A warm polysynth of the early eighties: a pulse wave whose width keeps moving, a square below, one filter and a chorus, for soft pads, string machines and round basses, 8 voices |
| Harmonics | `modules/instruments/harmonics.dsp` | Built up from eight harmonics instead of carved from a bright wave: how fast they fall away, odd against even, and a peak that moves through them like a mouth, 6 voices |
| Choir | `modules/instruments/choir.dsp` | Sung vowels from ah to oo: three singers a note with breath and vibrato, for pads, choirs and talking leads, 8 voices |
| Guitar | `modules/instruments/guitar.dsp` | Plucked strings: nylon and steel guitar, harp, koto and banjo, from where and how hard the string is picked, 12 voices |
| Sitar | `modules/instruments/sitar.dsp` | A buzzing plucked string with strings beside it that ring in sympathy: sitar and tanpura, 8 voices |
| Tanpura | `modules/instruments/tanpura.dsp` | The drone of Indian classical music: four buzzing strings plucked in turn for as long as a key is held, tuned around the note played, 2 voices |
| Pizzicato | `modules/instruments/pizzicato.dsp` | Orchestral strings plucked with the finger, on the body of violins, violas, cellos or basses, with a second player a touch late and out of tune, 8 voices |
| Mandolin | `modules/instruments/mandolin.dsp` | Strings in pairs, picked hard: mandolin, bouzouki and twelve-string, with a tremolo that starts by itself on held notes, 8 voices |
| Slide Guitar | `modules/instruments/slideguitar.dsp` | One steel string under a slide: lap steel and bottleneck guitar, with scoops into notes, slides between held ones and a bar that shakes, one note at a time |
| Electric Guitar | `modules/instruments/electricguitar.dsp` | A solid electric guitar plugged straight in: neck or bridge pickup, a tone knob, palm mutes and a little crunch, ready for the Amp, 8 voices |
| Lead | `modules/instruments/lead.dsp` | Mono lead synth for melodies: two oscillators, glide between held notes and a vibrato that comes in on long notes |
| Flute | `modules/instruments/flute.dsp` | Blown pipes: flute, recorder, pan pipes, ocarina and whistle, with breath, a puff at the start of each note and a vibrato on long ones, 6 voices |
| Sax | `modules/instruments/sax.dsp` | A saxophone, soprano to baritone: an edgy reed tone that scoops into notes, growls when blown hard and takes a vibrato on long ones, 4 voices |
| Woodwinds | `modules/instruments/woodwind.dsp` | Reed instruments: clarinet, oboe, English horn and bassoon, hollow or nasal, small or big, 4 voices |
| Air | `modules/instruments/air.dsp` | A pad made of air: noise that rings at the note you play, from a wide rush of wind to a thin glassy whistle, 8 voices |
| Weather | `modules/instruments/weather.dsp` | Wind, rain, surf and fire made from noise: hold a key and the weather stays, in gusts and waves, a little different on each side, 4 voices |
| Glass | `modules/instruments/glass.dsp` | Singing glass and bowls: pure notes that swell in, waver between the sides and ring on, with a finger on the rim or a tap to start, 8 voices |
| Bow | `modules/instruments/bow.dsp` | A single bowed string on the body of a violin, viola, cello or double bass, with bow pressure, rosin scratch and a vibrato on long notes, 4 voices |
| Steel Pan | `modules/instruments/steelpan.dsp` | The steel drum of Trinidad: sweet, singing notes that bite when hit hard, with a roll for long notes, 10 voices |
| Kalimba | `modules/instruments/kalimba.dsp` | A thumb piano: round steel notes with a glassy chime, a knock on the box and caps that rattle, 10 voices |
| Music Box | `modules/instruments/musicbox.dsp` | The steel comb of a music box: tiny bell-like teeth in pairs that shimmer, the click of the pins and a wooden case that sings along, 10 voices |
| Timpani | `modules/instruments/timpani.dsp` | Orchestral kettledrums that sing a note: soft felt or hard wood, edge or middle of the head, with a roll for held keys, 6 voices |
| Gong | `modules/instruments/gong.dsp` | A big sheet of metal hit with a mallet: gongs, tam-tams and singing bowls, with a boom first, a bloom after it and a bend as it settles, 4 voices |
| Hand Drum | `modules/instruments/handdrum.dsp` | Congas, bongos, djembe and tabla tuned to each key: a round open tone, a slap on hard hits, a muting hand and a skin that bends, 8 voices |
| Shakers | `modules/instruments/shakers.dsp` | A maraca, a cabasa, a tambourine and sleigh bells, made from beads thrown against a shell: every key is one shake, with the hand coming back if wanted, 8 voices |
| Chimes | `modules/instruments/chimes.dsp` | A row of small metal bars struck in a run: bar chimes swept down or up, or scattered like wind chimes, across both sides, 4 voices |
| Synth Pluck | `modules/instruments/synthpluck.dsp` | The short, bright synth note of arpeggios and trance leads: a filter that opens wide for an instant and snaps shut, 10 voices |
| Chip | `modules/instruments/chip.dsp` | An 8-bit sound chip: raw squares, a stepped triangle and pitched noise, volume in sixteen steps, fast-run chords, swoops and late vibrato, 6 voices |
| Riser | `modules/instruments/riser.dsp` | The sweep into a drop: noise and a tone that climb for a set number of beats, louder, brighter and faster, or fall away after it, 4 voices |
| Brass | `modules/instruments/brass.dsp` | Horns that get brighter as they get louder: trumpet, trombone, french horn and sections, with scoop, growl, mute and vibrato, 8 voices |
| Reeds | `modules/instruments/reeds.dsp` | Free reeds: accordion with a beating musette, harmonica with bends, melodica and harmonium, 8 voices |
| EQ | `modules/effects/eq.dsp` | Low cut, low shelf, mid bell, high shelf, high cut |
| Tilt | `modules/effects/tilt.dsp` | One knob for brighter or darker: tips the sound around a pivot (tilt, pivot) |
| Graphic EQ | `modules/effects/graphiceq.dsp` | Ten bands an octave apart, each up or down by itself (31 Hz to 16 kHz, level) |
| Dynamic EQ | `modules/effects/dynamiceq.dsp` | An EQ band that only moves when that part of the sound is loud: tames a harsh note or a boom when it happens and leaves the rest alone (frequency, sharp, threshold, amount, attack, release, listen) |
| Compressor | `modules/effects/compressor.dsp` | Stereo-linked compressor with soft knee and mix |
| Leveler | `modules/effects/leveler.dsp` | Rides the volume slowly toward one level, like a hand on a fader, and waits through silence (target, speed, range, wait) |
| Tempo Delay | `modules/effects/delay.dsp` | Ping-pong echo synced to the track's own clock |
| Dub Echo | `modules/effects/dub.dsp` | Tape-style echo whose repeats get thinner, dirtier and less steady, and build into a howl with feedback past 1 |
| Duck Delay | `modules/effects/duckdelay.dsp` | Echo that stays out of the way while you play and comes up in the gaps (duck, recover, spread, level) |
| Taps | `modules/effects/taps.dsp` | Rhythm delay: echoes fall on a pattern of eight steps of the clock, a tresillo or a gallop, bouncing from side to side |
| Reverb | `modules/effects/reverb.dsp` | Stereo hall/room reverb (zita-rev1 design) |
| Plate | `modules/effects/plate.dsp` | Plate reverb: a dense, bright tail with no room in it, for voices and snares |
| Spring | `modules/effects/spring.dsp` | Spring reverb: the short, splashy, dripping tail of a guitar amplifier's tank |
| Shimmer | `modules/effects/shimmer.dsp` | Reverb whose tail climbs: what rings comes back an octave or a fifth higher, or an octave lower, again and again |
| Crystals | `modules/effects/crystals.dsp` | An echo that climbs: every repeat is moved in pitch before it goes round again (sync, division, time, pitch, feedback, wide, tone, mix) |
| Grains | `modules/effects/grains.dsp` | Granular delay: the sound comes back as overlapping grains taken from different moments, pitched, reversed and spread |
| Amp | `modules/effects/amp.dsp` | Guitar amplifier and speaker cabinet: clean to a roar, with bass, middle and treble and a choice of cabinet |
| Stutter | `modules/effects/stutter.dsp` | Beat repeat: while switched on, the last slice of sound repeats on the track's clock |
| Tape | `modules/effects/tape.dsp` | Saturation, a slow wow in pitch and a softer top end (drive, wow, tone) |
| Vinyl | `modules/effects/vinyl.dsp` | An old record: crackle and pops, hiss, a worn, narrow sound and the slow pitch sway of a warped disc, for lo-fi |
| Erode | `modules/effects/erode.dsp` | Wears a sound away: a very short delay shaken by noise or a tone, so every hit grows a halo of grit made out of itself (amount, shake, pitch, focus, mix) |
| Radio | `modules/effects/radio.dsp` | A small speaker: telephone, transistor radio, megaphone or intercom, with a narrow band, a honk, drive and static |
| Chorus | `modules/effects/chorus.dsp` | Two drifting copies a side that thicken a sound (rate, depth, spread, mix) |
| Ensemble | `modules/effects/ensemble.dsp` | The three-voice chorus of a 1970s string machine: a slow drift and a fast shimmer, thick and wide (drift, shimmer, speed, width, mix) |
| Vibrato | `modules/effects/vibrato.dsp` | The pitch rises and falls like a singer's or a violinist's, and can wait for long notes (depth, rate, onset, spread) |
| Doubler | `modules/effects/doubler.dsp` | Double tracking: two copies follow a few hundredths of a second behind, one to each side, wandering in time and pitch like second takes |
| Phaser | `modules/effects/phaser.dsp` | Six all-pass stages whose notches sweep up and down (rate, depth, centre, feedback, spread, mix) |
| Filter | `modules/effects/filter.dsp` | Resonant low-pass, band-pass or high-pass with a sweep that keeps time with the track's own clock and starts on its beats |
| Vowel | `modules/effects/vowel.dsp` | Filter shaped like a mouth: the sound says ah, eh, ee, oh or oo, and talks when the vowel moves with the clock or the playing |
| Tune | `modules/effects/tune.dsp` | Pitch correction: pulls a voice or any one-note sound onto the notes of the clock's key or chord, gently or as a hard robot step |
| Harmony | `modules/effects/harmony.dsp` | Adds one or two voices that sing along a third, a fifth or any number of notes away, staying in the clock's key |
| Frequency Shifter | `modules/effects/freqshift.dsp` | Moves every pitch up or down by the same number of Hz, for beating, hollow or bell-like sounds (shift, fine, feedback, spread, mix) |
| Sub | `modules/effects/sub.dsp` | Octaver: adds a round tone one and two octaves below the note being played, for weight under a bass, a guitar or a kick |
| Gated Room | `modules/effects/gatedroom.dsp` | Gated reverb: every hit opens a big room that is cut off a moment later, the 1980s drum sound |
| Room | `modules/effects/room.dsp` | The first bounces off the walls of a room and no tail: puts a dry sound in a place, from a booth to a small hall, and keeps the mix clear (size, soften, damp, width, mix) |
| Reverse | `modules/effects/reverse.dsp` | Backwards echo: plays each beat of what just went by the wrong way round, so plucks swell up to their attack |
| Chop | `modules/effects/chop.dsp` | Rhythmic gate: chops a held sound into sixteen-step patterns in time with the track's clock, for trance pads and gallops |
| DJ Filter | `modules/effects/djfilter.dsp` | One knob as on a DJ mixer: left takes the highs away, right takes the lows away, and the middle leaves the sound alone |
| Step Filter | `modules/effects/stepfilter.dsp` | A low-pass filter that jumps through sixteen-step patterns in time with the track's clock, for bubbling chords and loops that open and shut |
| Brake | `modules/effects/brake.dsp` | Tape stop: the sound slows down and falls in pitch to a standstill, then spins back up, like a record brought to a halt |
| Limiter | `modules/effects/limiter.dsp` | Look-ahead limiter for the end of a group: gain, ceiling, release. Nothing passes the ceiling |
| Clipper | `modules/effects/clipper.dsp` | Cuts the tops off peaks so drums and whole mixes can go louder with no pumping and no delay |
| Tremolo | `modules/effects/tremolo.dsp` | The level rises and falls in time with the track's own clock, smooth or chopped; `pan` makes the sides take turns (auto-pan) |
| Harmonic Tremolo | `modules/effects/harmtrem.dsp` | The lows and the highs rise and fall in turn, so the colour throbs while the loudness stays (depth, rate or division, split, spread) |
| Pump | `modules/effects/pump.dsp` | Ducks the sound on every beat of the track's own clock and lets it swell back: sidechain pumping with no routing |
| Overdrive | `modules/effects/overdrive.dsp` | Warmth to fuzz: drive into a soft ceiling, `bite` for a buzzier, lopsided edge, tone, level, mix |
| Fuzz | `modules/effects/fuzz.dsp` | Fuzz box: a nearly square, buzzing wall of sound with an octave above on top, a sputter that cuts quiet notes out, and a scooped tone |
| Fold | `modules/effects/fold.dsp` | Wavefolder: folds the tops of the wave back down for glassy, bell-like overtones that move with how loud you play |
| Gate | `modules/effects/gate.dsp` | Shuts the sound off while it is under a threshold: threshold, range, attack, hold, release |
| Expander | `modules/effects/expander.dsp` | Turns quiet sound down, more the quieter it is: breaths, spill and hiss sink away without the on and off of a gate (threshold, ratio, range, attack, release) |
| Swell | `modules/effects/swell.dsp` | Fades in every note, like riding a volume pedal: plucked and struck sounds lose their attack and come up like bowed strings |
| Utility | `modules/effects/utility.dsp` | Gain, balance, stereo width, mono for the lows, and flip or swap the sides |
| Mid Side | `modules/effects/midside.dsp` | Sets the middle and the sides of a stereo sound apart: their levels, the lows and the air of the sides, and a listen to either alone |
| Align | `modules/effects/align.dsp` | Lines one recording up with another: delays a track by milliseconds and samples, each side by itself if wanted, and flips it over (delay, fine, left, right, flip) |
| Test Tone | `modules/effects/testtone.dsp` | A steady tone, pink or white noise or a sweep for checking outputs, speakers, levels and anything that reacts to sound |
| Widen | `modules/effects/widen.dsp` | Makes a narrow sound wide in a way that vanishes in mono, with the bass left in the middle (amount, size, bass) |
| Dehum | `modules/effects/dehum.dsp` | Takes 50 or 60 Hz mains hum and the buzz above it out with narrow notches (mains, tune, notches, narrow) |
| Dehiss | `modules/effects/dehiss.dsp` | Takes tape and amp hiss down by closing a filter over the top whenever there is nothing but hiss up there |
| Flanger | `modules/effects/flanger.dsp` | The jet-plane sweep: a short, moving delay added to the original (rate, depth, delay, feedback, spread, mix) |
| Crush | `modules/effects/crush.dsp` | Fewer bits and fewer samples a second, like an old sampler (bits, rate, mix) |
| Auto Wah | `modules/effects/autowah.dsp` | A resonant filter that opens when you play harder (sensitivity, low, range, resonance, attack, release, direction, mix) |
| Wah | `modules/effects/wah.dsp` | A wah pedal you move yourself, with a knob, an expression pedal or automation (pedal, heel, toe, sharp, mix) |
| Transient Shaper | `modules/effects/transient.dsp` | Turns the start and the tail of each hit up or down separately, with no threshold (attack, sustain, gain) |
| Drum Bus | `modules/effects/drumbus.dsp` | One effect for a drum group: drive, crunch on the top, snap for the start of each hit and a tuned boom under the kick (drive, crunch, snap, boom, tune, decay, damp, level) |
| Voice Strip | `modules/effects/voicestrip.dsp` | What a recorded voice needs, one knob each: low cut, body, presence, de-ess, a squeeze that evens out the level, and air (low cut, body, presence, de-ess, squeeze, air, level) |
| Mix Bus | `modules/effects/mixbus.dsp` | The last thing on a whole song: glue, a tip of the tone, width, and loudness pushed up against a ceiling nothing goes over (glue, tone, width, loud, ceiling, release) |
| De-esser | `modules/effects/deesser.dsp` | Turns down sharp "s" sounds and cymbal fizz, and nothing else: frequency, threshold, range, release, listen |
| Multiband | `modules/effects/multiband.dsp` | Three compressors, one each for the lows, the middle and the top, with a meter per part |
| Rotary | `modules/effects/rotary.dsp` | A cabinet with a turning horn and drum: stop, slow or fast, with the wind-up between them, drive and two microphones |
| Exciter | `modules/effects/exciter.dsp` | Adds overtones above the top of the sound, for air and presence an EQ cannot give: frequency, drive, amount, listen |
| Bass Enhancer | `modules/effects/bassenhancer.dsp` | Adds overtones above the bass so it is heard on small speakers that cannot play the bottom itself |
| Body | `modules/effects/body.dsp` | Puts a sound inside a guitar, violin, cello, piano, drum shell, tin can or cardboard box by ringing at the pitches that body has |
| Ring Mod | `modules/effects/ringmod.dsp` | Ring modulator and frequency shifter: bells, robots, shimmer and metal (mode, frequency, spread, mix) |
| Resonator | `modules/effects/resonator.dsp` | Four tuned strings that ring a chord when sound passes through (note, chord, decay, tone, spread, mix) |
| Pitch Shifter | `modules/effects/pitch.dsp` | Moves the sound up or down in pitch without changing its length (pitch, fine, grain, feedback, mix) |
| Vocoder | `modules/effects/vocoder.dsp` | Makes the track talk: sixteen bands of the track, each as loud as the same band of a key track, usually a voice (response, shift, noise, gain, mix) |
| Freeze | `modules/effects/freeze.dsp` | Holds the last moment of sound for as long as `freeze` is on (freeze, length, fade, live, level) |

The instruments and most of the effects come with presets, and you can save your own for any
module: see [PRESETS.md](PRESETS.md).

Want to hear them before opening the app? The Mac download has short renders of each one in
`modules/renders/` (the same files the automated tests compare against).

## Trying them in today's build

The current build is the spike test bench (see [RUNNING-ON-MAC.md](RUNNING-ON-MAC.md)), so loading is basic:

1. Press **Play**.
2. On a track, click **Faust...** and pick a file from the `modules` folder next to `Signalbox.app`.
3. **Instruments** need notes, so use a track that plays a melody: **A-bass** or **B-arp**. Today the track's
   built-in sound keeps playing underneath; tracks you create yourself (the next milestone) will let the synth
   or sampler be the only sound.
4. **Effects** work on any track. Try the Tempo Delay on **A-click** and on **B-click**: the echoes land an
   eighth note later at 120 BPM on A and at 90 BPM on B. Move B's tempo slider and B's echoes follow.
5. To change a setting, open the file, edit the **first number** of a parameter's `hslider(...)` (its starting
   value), and save. For example in `delay.dsp`, change `feedback` from `0.45` to `0.7`. A parameter panel and
   the public API will move the same parameters live later; the names below are what they will show.

Each track has one Faust slot for now, so one module per track.

## Parameters

### Simple Synth

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| shape | 0 to 1 | 0 | 0 = sawtooth (bright), 1 = square (hollow), in between blends |
| detune | 0 to 50 cents | 7 | Pitch offset of the second oscillator, for a thicker sound |
| sub | 0 to 1 | 0.3 | Level of a sine one octave below |
| cutoff | 40 to 16000 Hz | 1200 | Low-pass filter frequency |
| resonance | 0.7 to 12 | 2 | Filter peak (Q) |
| filter env | 0 to 6 octaves | 2.5 | How far each note's envelope opens the filter |
| attack, decay, sustain, release | seconds; sustain 0 to 1 | 0.005, 0.3, 0.6, 0.4 | Amplitude envelope (the filter envelope follows it) |
| volume | -60 to +6 dB | -12 | Output level; a soft clip after the voices keeps chords in range |

### Simple Sampler

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| root note | MIDI 0 to 127 | 60 (middle C) | The note that plays the file at its original speed |
| tune | -100 to +100 cents | 0 | Fine tuning |
| one shot | off/on | off | On: play to the end even after the key is released (drums) |
| start | 0 to 0.99 | 0 | Where in the file to start, as a fraction of its length |
| attack, release | seconds | 0.002, 0.3 | Fade in, and fade out after the key is released |
| volume | -60 to +6 dB | -6 | Output level |

The default sample is `modules/samples/bell-c4.wav`, a short bell synthesized for Signalbox. To use your own,
put a WAV (mono or stereo; 16-bit, 24-bit or 32-bit float) in `modules/samples` or next to `sampler.dsp`, change
`'bell-c4.wav'` in the `soundfile(...)` line to its name (or a full path), save, and set `root note`.

### FM

Two sines, one pushing the timing of the other. With `ratio` at a whole number the sound is a bright, tuned
tone; in between (1.41, 3.5) it clangs like a bell. The push has its own envelope, so a note can start
bright and settle, and a harder hit pushes harder.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| ratio | 0.5 to 16 | 2 | The second sine's pitch, as a multiple of the note |
| depth | 0 to 10 | 3 | How hard it pushes: 0 is a plain sine, more is brighter |
| bite | 0.01 to 8 s | 0.4 | How long the brightness at the start of a note takes to settle |
| settle | 0 to 1 | 0.3 | How much of the brightness stays while the note is held |
| feedback | 0 to 1 | 0 | The second sine pushing itself: from pure towards buzzing |
| attack, decay, release | seconds | 0.003, 1.5, 0.3 | The loudness of each note |
| sustain | 0 to 1 | 0.5 | The level a held note settles at |
| touch | 0 to 1 | 0.6 | How much a harder hit brightens the sound |
| volume | -60 to 6 dB | -9 | Output level |

Pressure and timbre on a note (MPE) push that note harder.

### Supersaw

Seven sawtooth waves for every note, a little apart in pitch and spread between the sides, which is what makes
one key sound like a wall of synths. A low-pass filter with its own envelope shapes each note: `sweep` at 0
leaves it where `cutoff` is, more opens it at the start of the note and lets it fall back, for plucks.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| detune | 0 to 60 cents | 18 | How far apart in pitch the seven waves are |
| blend | 0 to 1 | 0.7 | How loud the six outer waves are beside the one in the middle; 0 is a single sawtooth |
| spread | 0 to 1 | 0.8 | How far the waves sit from the centre; 0 is mono |
| cutoff | 40 to 18000 Hz | 8000 | Where the filter closes |
| resonance | 0 to 1 | 0.15 | How much the filter rings at the cutoff |
| sweep | 0 to 7 octaves | 0 | How far the filter opens at the start of a note |
| snap | 0.01 to 8 s | 0.8 | How long it takes to fall back to the cutoff |
| attack, decay, release | seconds | 0.005, 0.5, 0.25 | The loudness of each note |
| sustain | 0 to 1 | 0.8 | The level a held note settles at |
| volume | -60 to 6 dB | -9 | Output level |

Pressure and timbre on a note (MPE) open that note's filter.

### Waves

One oscillator whose wave can sit anywhere on a line from a sine through a triangle, a sawtooth and a square
to a thin pulse, and can move along it while a note sounds. `motion` pushes each note up (or, below zero,
down) the line at its start and lets it settle; `wobble` sways it slowly for as long as it is held.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| shape | 0 to 1 | 0.3 | Where on the line the wave is: 0 sine, 0.25 triangle, 0.5 sawtooth, 0.75 square, 1 thin pulse |
| motion | -1 to 1 | 0.3 | How far along the line each note starts from there before it settles |
| settle | 0.01 to 12 s | 1.5 | How long the settling takes |
| wobble | 0 to 1 | 0.1 | How far a slow sway moves the wave |
| rate | 0.02 to 12 Hz | 0.3 | How fast the sway is |
| sub | 0 to 1 | 0 | A sine an octave below |
| attack, decay, release | seconds | 0.01, 1, 0.4 | The loudness of each note |
| sustain | 0 to 1 | 0.8 | The level a held note settles at |
| volume | -60 to 6 dB | -9 | Output level |

Pressure and timbre on a note (MPE) move that note along the line.

### Sync

The tearing, vocal lead of oscillator sync. A second oscillator runs faster than the note and is thrown back
to its start every time the note's own cycle comes round. The pitch you hear stays the note, and the second
oscillator's speed only changes the colour: sweep it and a peak moves up and down through the sound like a
mouth opening. Up to 6 notes at once.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| pitch | 0 to 4 oct | 1.3 | How much faster the second oscillator runs, in octaves above the note |
| motion | -3 to 3 oct | 1.2 | How far each note starts above (or below) that |
| settle | 0.01 to 8 s | 0.6 | How long the sweep takes to arrive |
| edge | 0 to 1 | 0.3 | The second oscillator's wave: 0 = sine (round), 1 = sawtooth (rasping) |
| smooth | 0 to 1 | 0.7 | Fades the second oscillator toward the end of each cycle so the throw back is not a jump |
| wobble | 0 to 1 | 0 | How far a slow wobble sways the second oscillator, in octaves |
| rate | 0.02 to 12 Hz | 0.5 | How fast the wobble is |
| attack, decay, sustain, release | | 0.005 s, 0.8 s, 0.8, 0.2 s | The loudness envelope |
| volume | -60 to 6 dB | -9 | Output level |

Pressing harder on a key, or sliding up it, pushes that note's second oscillator higher on a controller that
sends those. Automate `pitch` for the classic sweep by hand.

### Phase

Phase distortion, the way some digital synths of the eighties made bright sounds with no filter. A cosine is
read out at an uneven speed. Read evenly it is a pure tone; hurry through the first part of each cycle and
dawdle through the rest and it bends toward a sawtooth, a square or a narrow pulse. How uneven the reading is
has its own envelope, so a note can start bright and settle as if a filter were closing. Up to 8 notes at once.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| wave | Sawtooth, Square, Pulse | Sawtooth | What the tone bends toward |
| depth | 0 to 1 | 0.5 | How far it is bent; 0 is a pure tone with any wave |
| bite | -1 to 1 | 0.4 | How much further each note starts (under 0, how much less far, so the note opens up) |
| settle | 0.01 to 8 s | 0.5 | How long that takes to pass |
| touch | 0 to 1 | 0.5 | How much playing harder bends it further |
| detune | 0 to 50 cents | 6 | How far apart the two lines of each note are tuned |
| attack, decay, sustain, release | | 0.003 s, 1 s, 0.7, 0.3 s | The loudness envelope |
| volume | -60 to 6 dB | -9 | Output level |

Pressing harder on a key, or sliding up it, bends that note further on a controller that sends those.

### West Coast

The other way to build a synth, from the American west coast of the sixties. Instead of a bright wave with
the top filtered off, it starts with a sine and adds to it. A second sine pushes the first one's timing for a
metallic edge, a wavefolder turns the peaks of the wave back on themselves so it grows harmonics, and a
low-pass gate lets the sound through the way a struck thing sounds: it opens bright and loud and closes darker
as it gets quieter. The plucks are woody, hollow and bongo-like; held open it drones and growls. Up to 6 notes
at once.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| fold | 0 to 1 | 0.4 | How far the peaks of the wave are folded back; it folds further while the gate is wide and for hard notes |
| ratio | 0.25 to 8 | 2 | The second sine's pitch as a multiple of the note; whole numbers stay in tune, others clang |
| push | 0 to 1 | 0.2 | How hard the second sine pushes the first |
| ring | 0.02 to 8 s | 0.5 | How long the gate takes to close after each note starts |
| hold | 0 to 1 | 0 | How far open the gate stays while a key is held: 0 is a pluck, 1 stays wide open |
| tone | 0 to 1 | 0.7 | How bright the gate is when it is wide open |
| release | 0.01 to 8 s | 0.3 | How fast the gate closes when the key comes up |
| volume | -60 to 6 dB | -9 | Output level |

With fold and push at 0 it is a sine. Pressing harder on a key, or sliding up it, folds that note further on a
controller that sends those. For folding any sound, there is the [Fold](#fold) effect.

### Pulse

The warm polysynth of the early eighties. A pulse wave whose width a slow wobble keeps moving sounds like
several oscillators drifting past each other. Under it is a square an octave below, after it one low-pass
filter, and around everything a chorus that spreads it across both sides. Soft pads, string machines, round
basses and hollow leads. Up to 8 notes at once.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| width | 0.05 to 0.95 | 0.5 | How wide the pulse is: 0.5 is a square (hollow), narrow is thin and reedy |
| sweep | 0 to 1 | 0.5 | How far the wobble moves the width |
| rate | 0.02 to 12 Hz | 0.7 | How fast the wobble is |
| sub | 0 to 1 | 0.3 | The square an octave below |
| cutoff | 40 to 18000 Hz | 2500 | Where the filter starts to take the top off |
| resonance | 0 to 1 | 0.15 | How much the filter rings at that point |
| envelope | 0 to 6 oct | 1.5 | How far each note opens the filter |
| attack, decay, sustain, release | | 0.02 s, 0.8 s, 0.7, 0.5 s | The envelope, for loudness and the filter both |
| chorus | Off, I, II | I | I is slow and wide, II faster and deeper |
| volume | -60 to 6 dB | -9 | Output level |

The wobble is the same for every note, as one slow dial would be, so a chord moves together. Pressing harder
on a key, or sliding up it, opens that note's filter on a controller that sends those.

### Harmonics

A sound built up from its harmonics instead of carved out of a bright wave: eight sine waves at one, two,
three and so on up to eight times the note, each with its own loudness. Three things set those loudnesses:
how fast they fall away going up, a lean toward the odd ones (hollow, like a clarinet) or the even ones (an
octave brighter, like an organ stop), and a peak that can sit on any of them and move while a note sounds,
which is what a mouth does to a voice. Clean, glassy, organ-like sounds with no buzz in them. Up to 6 notes at
once.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| bright | 0 to 1 | 0.5 | How slowly the harmonics fall away going up: 0 is nearly a sine, 1 is all eight alike |
| odd | -1 to 1 | 0 | Over 0 takes the even harmonics away, under 0 the odd ones above the first |
| peak | 1 to 8 | 3 | Which harmonic the peak sits on |
| lift | 0 to 1 | 0.3 | How strong the peak is: at 1 its harmonic is seven times as loud |
| sweep | -7 to 7 | 2 | How many harmonics above (or below) that the peak starts on each note |
| settle | 0.01 to 8 s | 0.5 | How long it takes to arrive |
| attack, decay, sustain, release | | 0.01 s, 1 s, 0.8, 0.3 s | The loudness envelope |
| volume | -60 to 6 dB | -9 | Output level |

The level stays about the same however the harmonics are set. Pressing harder on a key, or sliding up it,
moves that note's peak up on a controller that sends those. Automate `peak` with `lift` high to make it talk.

### Choir

Sung vowels. Each note is a buzz like a throat's, passed through four resonances placed where a mouth puts
them for a vowel. Three singers share each note, a little apart in tune.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| vowel | 0 to 1 | 0 | Which vowel: 0 ah, 0.25 eh, 0.5 ee, 0.75 oh, 1 oo, or anywhere between two |
| drift | 0 to 1 | 0.1 | How far the vowel wanders slowly while a note is held; each note at its own pace |
| size | -1 to 1 | 0 | How big the singers are: under 0 larger and darker, over 0 smaller and brighter |
| breath | 0 to 1 | 0.2 | How much air there is in the voice |
| vibrato | 0 to 1 | 0.3 | How deep the vibrato is; it comes in over the first half second of a note |
| singers | 0 to 1 | 0.4 | How far apart in tune the three singers are, and how far they spread between the sides. 0 is one steady voice in the middle |
| attack, release | seconds | 0.15, 0.6 | How a note swells in and dies away |
| volume | -60 to 6 dB | -6 | Output level |

Automate `vowel` to make a held chord talk. Pressure on a note (MPE) sings it louder, and timbre moves its
vowel.

### Guitar

A plucked string. Each note is a short burst from the pick going round a delay as long as one swing of the
string and losing a little of its top on every trip, which is what a string does. A box of two low resonances
stands for the body.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| pick | 0 to 1 | 0.25 | Where the string is picked: 0 by the bridge (thin, twangy), 1 in the middle (round, hollow) |
| bright | 0 to 1 | 0.6 | How hard and sharp the pick is |
| decay | 0.2 to 12 s | 3 | How long a middle C rings; higher notes ring for less |
| damping | 0 to 1 | 0.3 | How fast the string loses its top as it rings: low is steel, high is nylon or gut |
| mute | 0 to 1 | 0 | The side of a hand on the strings: shorter and duller |
| body | 0 to 1 | 0.4 | How much of the wooden box is heard |
| release | 0.01 to 3 s | 0.25 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -6 | Output level |

Playing harder picks brighter as well as louder. Sliding a note up (MPE timbre) picks it brighter, and pressing
on it damps it like a finger laid on the string. Automate `mute` for palm-muted and open passages in one part.

### Sitar

A plucked string that buzzes, with four more strings beside it that nobody plays. The buzz comes from a wide,
curved bridge: on every swing the string touches the curve and the tip of the swing is knocked flat, which
keeps putting back the top of the sound as the note dies. The strings beside it are tuned to one note, its
fifth, its octave and the fifth above that. They ring when the playing lands on a note they share and carry
on after it stops, so set `tuning` to the home note of the piece.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| buzz | 0 to 1 | 0.6 | How much the bridge buzzes; at 0 it is a dry lute |
| bright | 0 to 1 | 0.6 | How hard and sharp the pluck is |
| decay | 0.2 to 12 s | 4 | How long a middle C rings; higher notes ring for less |
| strings | 0 to 1 | 0.5 | How loud the strings that ring in sympathy are |
| tuning | C to B | C | The note those strings are tuned to |
| ring | 0.5 to 12 s | 4 | How long they carry on |
| release | 0.01 to 3 s | 0.4 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -6 | Output level |

Sliding up on a note (MPE timbre) makes that note buzz more. Kind: Plucked.

### Slide Guitar

One steel string under a slide: the cry of a lap steel, a bottleneck blues guitar, a Hawaiian guitar. It plays
one note at a time. Each picked note is scooped up into from a little below, the way a slide arrives. Play a new
key while the last is still down and the bar slides there without picking again; hold a note and the bar starts
to shake. The string rings for as long as the key is held.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| glide | 0 to 1.5 s | 0.15 | How long the bar takes to slide to the next note |
| scoop | 0 to 7 st | 1 | How far below a picked note starts. It is on the note in about a fifth of a second |
| vibrato | 0 to 1 | 0.4 | How far the bar shakes on a held note, up to a third of a semitone. Pressure adds to it |
| wait | 0 to 2 s | 0.3 | How long a note is held before the shaking starts |
| bright | 0 to 1 | 0.6 | How bright the pick and the pickup are |
| ring | 0.5 to 20 s | 8 | How long the string rings while the key is held |
| bar | 0 to 1 | 0.3 | How much of the hiss of steel on string is heard while the bar moves |
| drive | 0 to 1 | 0.2 | Pushes the sound into a soft ceiling, as a small amp would. 0 is clean |
| release | 0.01 to 3 s | 0.3 | How fast the note stops when the key comes up |
| volume | -60 to 6 dB | -6 | Output level |

What is ringing bends with the bar, so a slide between two overlapping keys carries the note along and gets
quieter as a real one does. Let go between notes to pick again. Amp and Spring after it are the classic chain.

### Mandolin

Strings in pairs, picked hard. Every key plays two strings tuned almost alike, and the small difference between
them is the shimmer of a mandolin, a bouzouki or a twelve-string. A short note is one stroke of the pick; hold a
key and the pick starts going back and forth on it, the tremolo that lets these instruments sing a long note.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| bright | 0 to 1 | 0.7 | How bright the pick is. Harder notes and sliding up are brighter |
| ring | 0.1 to 10 s | 2.5 | How long a stroke rings. High notes ring for less time than low ones |
| pair | 0 to 25 cents | 5 | How far apart the two strings of a pair are tuned |
| tremolo | 0 to 20 Hz | 12 | How many strokes a second on a held key. 0 is one stroke and no more |
| wait | 0 to 2 s | 0.3 | How long a key is held before the tremolo starts, so quick notes stay single strokes |
| body | 0 to 1 | 0.5 | How much of the small wooden box there is |
| release | 0.01 to 3 s | 0.2 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -6 | Output level |

Play melodies with short keys for single strokes and lean on the long notes for tremolo. The tremolo is not on
the clock; for strokes in time, set tremolo to 0 and play the notes, or put Ratchet in front.

### Pizzicato

Orchestral strings plucked with the finger: the short, round "plink" of violins and the "pom" of cellos and
basses. Each key is a string on the body you choose, and a second player can pluck along, a touch late and a
touch out of tune, which is what makes a section sound like a section.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| body | Violins, Violas, Cellos, Basses | Violins | Whose body the strings sit on. The body rings at the same pitches on every note, lower for the bigger instruments |
| ring | 0.1 to 5 s | 0.7 | How long a note rings. High notes ring for less time than low ones |
| bright | 0 to 1 | 0.45 | How bright the pluck is. Harder notes and sliding up are brighter |
| section | 0 to 1 | 0.7 | How much of a second player there is; 0 is one player alone |
| apart | 0 to 30 cents | 7 | How far out of tune the second player is |
| loose | 0 to 40 ms | 12 | How late the second player is |
| snap | 0 to 1 | 0 | How much hard notes slap the fingerboard (a snap or Bartók pizzicato). Soft notes never do |
| release | 0.01 to 3 s | 0.12 | How fast a finger stops the string when the key comes up |
| volume | -60 to 6 dB | -6 | Output level |

For the same players with a bow, use Bow or Strings; for a plucked string with a pick, Guitar.

### Tanpura

The drone behind Indian classical music. Hold a key and four long strings are plucked one after another, over
and over. The key played is the home note (Sa): the first string is the fifth below it, the next two are the
home note itself, a hair apart so that they shimmer, and the last is an octave below. A curved bridge makes the
strings buzz, and the place they touch it wanders, so the overtones rise and fall. It plays well under Sitar
and the tabla of Hand Drum. Up to 2 at once.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| first | Fifth (Pa), Fourth (Ma), Seventh (Ni) | Fifth | What the first string is tuned to, for ragas without a fifth |
| pace | 0.25 to 3 s | 0.9 | How long between one pluck and the next |
| buzz | 0 to 1 | 0.8 | How much the bridge makes the strings buzz and bloom |
| bright | 0 to 1 | 0.5 | How hard the strings are plucked: soft and round to clear |
| ring | 1 to 15 s | 7 | How long a string rings |
| release | 0.05 to 8 s | 2 | How long the strings take to die away when the key comes up |
| volume | -60 to 6 dB | -9 | Output level |

### Electric Guitar

A solid electric guitar plugged straight in: steel strings heard through a pickup, with no wooden box to
speak for them. It is made to go into the Amp, Overdrive and Fuzz effects, which is where an electric guitar
gets most of its sound; `crunch` is a small amp of its own for when there is nothing after it.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| pick | 0 to 1 | 0.6 | From a soft thumb (0) to a hard pick (1) |
| pickup | 0 to 1 | 0.5 | Where the string is heard: 0 by the neck (round, warm), 1 by the bridge (thin, biting) |
| tone | 0 to 1 | 0.7 | The tone knob: how much of the top is let through |
| sustain | 0.3 to 30 s | 8 | How long an open A string rings; higher notes ring for less |
| mute | 0 to 1 | 0 | The side of the hand resting on the strings: the short chug of rhythm parts |
| crunch | 0 to 1 | 0.15 | How hard the amp is pushed: it holds notes up and makes chords grind |
| release | 0.01 to 3 s | 0.15 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -6 | Output level |

Sliding up on a note (MPE timbre) picks that note harder, and pressing on it damps it. For a strummed chord,
put the Strum MIDI effect in front. Kind: Plucked.

### Lead

A synth for melodies that plays one note at a time. Two oscillators go through a filter that follows the keys.
Play a new note while the last is held and the pitch slides there; hold a note and a vibrato comes in after a
moment.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| shape | 0 to 1 | 0 | 0 is a sawtooth (bright), 1 a square (hollow) |
| detune | 0 to 50 cents | 8 | How far apart in tune the two oscillators are |
| second | -12 to 12 st | 0 | Where the second oscillator sits: 7 is a fifth up, 12 an octave up |
| glide | 0 to 1 s | 0.08 | How long the pitch takes to slide to the next note |
| vibrato | 0 to 1 | 0.3 | How deep the vibrato on a held note is; 1 is a semitone either way |
| wait | 0 to 2 s | 0.3 | How long a note is held before the vibrato comes in |
| cutoff | 100 to 12000 Hz | 1800 | Where the filter rests for a middle C; it follows the keys up and down |
| resonance | 0 to 1 | 0.3 | A peak at the cutoff; high values whistle |
| envelope | 0 to 5 oct | 1.5 | How far each note opens the filter; harder notes open it further |
| attack | 0.001 to 1 s | 0.005 | How fast a note starts |
| release | 0.005 to 3 s | 0.12 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -9 | Output level |

Pressure on a note (MPE or aftertouch) deepens the vibrato and opens the filter, and timbre opens the filter.
For a bass line use Bass, which is built the same way around a filter that snaps shut.

### Chip

The sound chip of an 8-bit games console or home computer. It has the few raw waves those chips had and the
tricks composers used to get more out of three voices.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| wave | Square, Pulse 25%, Pulse 12.5%, Triangle, Noise | Square | The narrower pulses are thinner and more nasal. The triangle goes up and down in sixteen steps, which gives it a faint buzz. Noise takes a new random level sixteen times in each cycle of the note, so low keys rumble and high keys hiss |
| chord | Off, Octaves, Major, Minor, Fifth | Off | Plays each key as a very fast run of three notes, which the ear hears as a chord from one voice |
| speed | 8 to 120 Hz | 50 | How many notes of that run a second. 50 and 60 are the classic ones; slow it down and it is an arpeggio |
| swoop | -24 to 24 st | 0 | How far off the pitch starts. It is on the note in about 70 ms: jumps, lasers and drum hits |
| wobble | 0 to 1 | 0 | How much the width of the square moves, for a phasing sound |
| vibrato | 0 to 1 | 0.3 | How deep the vibrato is. It waits a quarter of a second, so short notes have none |
| decay | 0.01 to 4 s | 0.3 | How fast the volume steps down to `hold` |
| hold | 0 to 1 | 0.6 | The volume a held note settles at. 0 makes every note a blip |
| release | 0.005 to 3 s | 0.08 | How fast a note steps away when the key comes up |
| volume | -60 to 6 dB | -12 | Output level |

The volume always moves in sixteen steps, as it did on the chips, and the waves are left raw: the roughness high
up is part of the sound. For drums use the noise presets on their own track. The chord run starts again on every
key, so it does not follow the clock; for a run in time use the Arpeggiator in front of it.

### Synth Pluck

The short, bright synth note that arpeggios and trance leads are made of. Each note opens its filter wide for an
instant and snaps it shut, so it starts with a bright tick and settles into a dark, fading tail. Put the
Arpeggiator in front of it and a delay behind it. Up to 10 notes at once.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| shape | 0 to 1 | 0 | 0 = sawtooth (bright, buzzy), 1 = square (hollow) |
| fat | 0 to 40 cents | 8 | How far apart the two waves are tuned, which also spreads them left and right |
| cutoff | 60 to 8000 Hz | 500 | Where the filter rests once the note has settled |
| pluck | 0 to 7 oct | 4 | How far above that the filter opens as the note starts; a hard note opens it all the way, a soft one half |
| snap | 0.02 to 2 s | 0.18 | How long the filter takes to shut again |
| resonance | 0 to 1 | 0.25 | How much the filter rings where it cuts |
| length | 0.05 to 8 s | 1.2 | How long a held note takes to fade |
| sub | 0 to 1 | 0.2 | A sine an octave below, for weight |
| release | 0.01 to 4 s | 0.2 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -9 | Output level |

Pressing harder on a key (pressure) or sliding up (timbre) opens that note's filter.

### Riser

The sweep that leads into a drop. Hold a key and noise and a tone climb for a set number of beats, getting
louder, brighter and more restless, and stay at the top until the key comes up. The climb is counted in beats
of the track's own tempo, so a note that starts four bars before a section arrives exactly on it. The key
played sets the pitch the tone starts from. Up to 4 at once.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| direction | Up, Down | Up | Up to the top, or down from it (the fall after a drop) |
| length | 1 to 64 beats | 16 | How long the climb takes at the track's tempo |
| noise | 0 to 1 | 0.8 | How much rushing noise there is |
| tone | 0 to 1 | 0.4 | How much of a pitched tone there is |
| range | 1 to 8 octaves | 6 | How far the noise sweeps, starting from 150 Hz |
| bend | 0 to 3 octaves | 1 | How far the tone climbs above the note played |
| resonance | 0 to 1 | 0.4 | How much the noise whistles at the place it has got to |
| pump | 0 to 1 | 0.3 | A throb in the level that speeds up from twice a second to sixteen times |
| release | 0.01 to 5 s | 0.3 | How fast it stops when the key comes up |
| volume | -60 to 6 dB | -9 | Output level |

### Steel Pan

The steel drum of Trinidad. Each note rings at its own pitch, an octave above and a twelfth above, which gives
the pan its sweet tone; hit harder and the steel bends, the upper pitches jump out and the note bites. Up to 10
notes at once.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| stick | 0 to 1 | 0.5 | How hard the rubber of the stick is: soft is round, hard is bright |
| ring | 0.1 to 6 s | 1.2 | How long a note rings; high notes ring for less time than low ones |
| bite | 0 to 1 | 0.5 | How much a hard hit bends the steel: more pitches above while the note is loud, and a pitch that sags a hair as it settles |
| roll | 0 to 16 Hz | 0 | Holding a key hits the note again this many times a second, the players' tremolo for long notes; 0 = one hit |
| pan | 0 to 1 | 0.3 | Which drum: 0 a lead pan (bright and short), 1 bass pans (round and long) |
| release | 0.01 to 3 s | 0.3 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -9 | Output level |

Pressing harder on a key (pressure) or sliding up (timbre) brightens that note.

### Kalimba

The thumb piano: steel tines on a small wooden box, plucked with the thumbs. A tine is a bar held at one end,
so above its note it rings at about 6.3 and 17.5 times the pitch, a glassy chime that is gone in a moment and
leaves a soft, round note. The thumb leaving the tine knocks on the box, and bottle caps on the box rattle
along while a note is loud, as on an mbira. Up to 10 notes at once.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| tine | 0 to 1 | 0.5 | How bright the pluck is: how much of the chime above the note |
| ring | 0.1 to 6 s | 1.4 | How long a note rings; high tines ring for less time than low ones |
| buzz | 0 to 1 | 0.15 | How much the caps on the box rattle while a note is loud; 0 takes them off |
| box | 0 to 1 | 0.5 | How much of the wooden box is heard as the thumb lets go |
| waver | 0 to 10 Hz | 0 | Covering and uncovering the holes in the box this many times a second, which makes the note waver; 0 = left open |
| release | 0.01 to 3 s | 0.8 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -9 | Output level |

Pressing harder on a key (pressure) or sliding up (timbre) brightens that note.

### Music Box

The steel comb of a music box. A pin on the turning drum lifts a tooth and lets it go, and the tooth rings like
a tiny bell. Each note is two teeth tuned a hair apart, so held notes shimmer. A tooth is a bar held at one
end, so above its note it chimes at about 6.3 times the pitch for a moment. The pin clicks as it leaves, and
the wooden case sings along. Up to 10 notes at once; play it high, where music boxes live.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| tooth | 0 to 1 | 0.5 | How bright the chime of each tooth is |
| ring | 0.2 to 8 s | 2.2 | How long the A above middle C rings; high teeth ring for less time, low ones for more |
| pair | 0 to 8 Hz | 1.2 | How far apart the two teeth of a note are tuned, as beats a second; 0 is a single tooth |
| pin | 0 to 1 | 0.3 | The click of the pin leaving the tooth |
| case | 0 to 1 | 0.4 | How much the wooden case sings along (it rings near 480 and 1150 Hz) |
| release | 0.01 to 6 s | 1.5 | How fast a note stops when the key comes up; long lets it ring as a box does |
| volume | -60 to 6 dB | -9 | Output level |

Pressing harder on a key, or sliding up it, brightens that note on a controller that sends those.

### Timpani

Kettledrums, the tuned drums at the back of an orchestra. A drum head alone has no clear pitch, but the air
in the kettle under it pulls the ways the head moves into line: the note, one a fifth above (1.5 times), one
close to the octave (1.99) and two more above (2.44 and 2.89), which is why a timpani sings a note. Each is
its own sine with its own fade; a short thud below the note and a puff of noise make the stroke.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| mallet | 0 to 1 | 0.4 | From soft felt (round, no attack) to wood (hard and bright) |
| ring | 0.2 to 10 s | 3 | How long a low A rings; higher drums ring for less |
| strike | 0 to 1 | 0.15 | Where the head is hit: 0 near the edge (sings), 1 in the middle (thuds and is gone) |
| roll | 0 to 16 Hz | 0 | Holding a key repeats the stroke this fast; 0 is one stroke |
| release | 0.02 to 5 s | 0.6 | How fast a hand stops the head when the key comes up |
| volume | -60 to 6 dB | -6 | Output level |

Real timpani play from about D2 to A3 (keys 38 to 57); outside that it is a drum no orchestra has. Sliding
up on a note (MPE timbre) makes that stroke harder. Kind: Percussion.

### Gong

A big sheet of metal hit with a mallet. The note you play is the lowest thing it sings; above it sit eight
partials that are not in tune with it or with each other, which is what makes metal sound like metal. Play it
low for a gong or a tam-tam and high for a singing bowl or a small opera gong.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| mallet | 0 to 1 | 0.35 | Soft felt (mostly boom) to hard wood (bright and clangy). Harder notes and sliding up on a pad do the same |
| bloom | 0 to 1 | 0.5 | How much the upper partials swell in after the stroke, as a real gong answers late |
| wash | 0 to 1 | 0.3 | How much of a tam-tam's hissing shimmer there is; it comes in after the boom |
| shimmer | 0 to 1 | 0.4 | How much the partials slowly waver, each at its own speed |
| bend | -1 to 1 | 0 | The pitch starts up to 3 semitones below (negative) or above (positive) and settles in about half a second; harder strokes bend further |
| ring | 0.3 to 20 s | 6 | How long it rings. High notes ring for less time than low ones |
| release | 0.02 to 10 s | 2.5 | How fast a hand stops it when the key comes up |
| volume | -60 to 6 dB | -6 | Output level |

Hold the key for as long as the gong should ring: letting go is the hand on the metal.

### Hand Drum

Drums played with the hands. Every key is the same drum tuned to that note, so a few keys side by side are a
set of congas and an octave is a row of tuned tabla. A skin on a shell rings at pitches that are not whole
multiples of its note (1.59, 2.14 and 2.65 times it for a conga); the paste on a tabla's head pulls them into
line at 2, 3 and 4 times, which is why a tabla sings. A soft touch gives the open tone and a hard hit slaps. Up
to 8 notes at once.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| drum | Conga, Bongo, Djembe, Tabla | Conga | Which drum: the pitches of the skin, how long it rings and where its slap sits |
| tone | 0 to 1 | 0.5 | Where the hand lands: 0 the middle (round and deep), 1 the edge (bright and ringing) |
| slap | 0 to 1 | 0.5 | How much a hard hit slaps: a crack as it lands and a shorter ring. Soft hits never slap |
| bend | 0 to 1 | 0.15 | How far above the note the pitch starts (up to three semitones) before it settles |
| ring | 0.05 to 4 s | 0.6 | How long a hit rings; high notes ring for less time than low ones |
| mute | 0 to 1 | 0 | How much of a hand is left resting on the head, which cuts the ring short |
| release | 0.01 to 3 s | 0.4 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -6 | Output level |

Sliding up on a key (timbre) moves that hit toward the edge.

### Shakers

Things that are shaken: a maraca, a cabasa, a tambourine and sleigh bells. Nothing is recorded. Each key is
one shake: beads or jingles are thrown against their shell, many at first and fewer as they settle, and every
hit rings the shell for a moment. Seeds in a gourd make a hiss with a pitch; metal jingles ring at their own
notes. How long a key is held does not matter. Up to 8 shakes at once.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| shaker | Maraca, Cabasa, Tambourine, Sleigh bells | Maraca | What is shaken |
| beads | 0 to 1 | 0.6 | How many beads or jingles there are; few are heard one by one |
| length | 0.02 to 2 s | 0.15 | How long a shake takes to settle (metal takes longer than seeds at the same setting) |
| size | -1 to 1 oct | 0 | Smaller and higher, or bigger and lower |
| back | 0 to 400 ms | 0 | The hand coming back: a second, softer shake this long after the first; 0 is none |
| volume | -60 to 6 dB | -9 | Output level |

Higher keys shake a smaller one: an octave of keys is half an octave of pitch, so a row of keys is a set of sizes. For steady
sixteenths, play one key on every other sixteenth with `back` set to the length of a sixteenth, or play every
one with `back` at 0. Playing harder shakes harder.

### Chimes

A row of small metal bars hung side by side, the sparkle a percussionist runs a finger along at the top of a
chorus. Each key is one run: up to ten bars struck one after another from the highest down, from the lowest
up, or scattered as wind would do it. The key sets the pitch of the highest bar, two octaves above the key, so
the middle of the keyboard sparkles. How long a key is held does not matter. Up to 4 runs at once.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| order | Down, Up, Wind | Down | Wind scatters the bars through the sweep and strikes each with a different strength |
| bars | 2 to 10 | 10 | How many bars are struck |
| sweep | 0.05 to 6 s | 0.7 | How long the run takes from the first bar to the last |
| span | 0.25 to 3 oct | 1.5 | How far below the highest bar the lowest is |
| tuning | Even, Pentatonic | Even | Even steps, or each bar moved to a note of a five-note scale so any run is sweet |
| ring | 0.1 to 8 s | 1.8 | How long each bar rings (the high ones ring longest) |
| wide | 0 to 1 | 0.8 | How far across the two sides the bars hang: the highest on the left, the lowest on the right |
| volume | -60 to 6 dB | -9 | Output level |

For wind chimes pick Wind, a few bars, a long sweep and Pentatonic, and play a key now and then.

### Bow

A single bowed string: violin, viola, cello or double bass. The bow drags the string into a buzzing wave, and
the body rings at its own pitches whatever note is played. For a whole section use Strings; this is one player.
Up to 4 notes at once.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| body | Violin, Viola, Cello, Double bass | Cello | Which instrument's body the string sits on |
| bow | 0 to 1 | 0.5 | How hard the bow is pressed: 0 soft and flute-like, 1 hard and edgy. Harder notes lean harder |
| scratch | 0 to 1 | 0.3 | How much of the bow's own noise is heard, most as a note starts |
| vibrato | 0 to 1 | 0.5 | How deep the vibrato on a held note is, up to a third of a semitone each way |
| wait | 0 to 2 s | 0.3 | How long a note is held before the vibrato comes in |
| attack | 0.005 to 2 s | 0.08 | How fast the bow gets the string going |
| release | 0.01 to 4 s | 0.25 | How long the string rings when the key comes up |
| volume | -60 to 6 dB | -9 | Output level |

Pressing harder on a key (pressure) leans on the bow and deepens the vibrato; sliding up (timbre) moves the bow
toward the bridge, where the sound is edgier. The body does not follow the keys, so play each one in its own
range: a double bass body under high notes is a different, hollow sound.

### Air

A pad made of nothing but air: noise that is made to ring at the note you play. Wide open it is wind and surf
with a hint of pitch; focused it narrows to a glassy whistle, like a wet finger on the rim of a glass. Up to 8
notes at once.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| focus | 0 to 1 | 0.5 | 0 = a wide rush of air around the note, 1 = a thin whistle exactly on it |
| octave | 0 to 1 | 0.3 | How much of the same an octave up |
| fifth | 0 to 1 | 0 | How much an octave and a fifth up |
| drift | 0 to 1 | 0.3 | How much each note wanders around its pitch, up to a third of a semitone |
| width | 0 to 1 | 1 | 0 = the same air on both sides, 1 = different air left and right |
| attack | 0.005 to 4 s | 0.4 | How fast a note comes in |
| release | 0.02 to 8 s | 1.2 | How long it takes to go when the key comes up |
| volume | -60 to 6 dB | -9 | Output level |

Pressing harder on a key (pressure) blows harder, and sliding up (timbre) focuses the note.

### Weather

Wind, rain, surf and fire, made from noise and nothing recorded. Hold a key and the weather is there for as
long as it is held, a little different on each side. Wind rises and falls in gusts and whistles higher as it
rises, rain is thousands of small drops, surf comes in, breaks and draws back, and fire rumbles and crackles.
Up to 4 at once, so a chord can be a storm.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| scene | Wind, Rain, Surf, Fire | Wind | What the weather is |
| strength | 0 to 1 | 0.5 | A breeze or a gale, a drizzle or a downpour, embers or a blaze |
| gusts | 0 to 1 | 0.6 | How much it comes and goes; for surf, how far the waves rise and fall |
| pace | 0.02 to 2 Hz | 0.12 | How fast the gusts or the waves come; surf breaks once every turn |
| tone | -1 to 1 | 0 | Darker or brighter |
| wide | 0 to 1 | 1 | 0 = the same on both sides, 1 = each side its own |
| attack | 0.005 to 10 s | 0.5 | How long it takes to arrive |
| release | 0.01 to 10 s | 1.5 | How long it takes to go |
| volume | -60 to 6 dB | -9 | Output level |

Higher keys are brighter and smaller, lower keys bigger and further off: an octave of keys is half an octave of
tone. Each key starts its own gusts, so two keys a moment apart never rise together.

### Glass

Glass and metal made to sing: a wet finger round the rim of a wine glass, a glass harmonica, a singing bowl.
The note is nearly pure, with a little at 2.32 and 4.25 times its pitch, the places a glass rings. The left and
right sides are a hair apart in pitch, so the note wavers between them. Up to 8 notes at once.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| swell | 0.02 to 4 s | 0.5 | How long the note takes to come in under the finger |
| ring | 0.05 to 12 s | 3 | How long it rings on after the key comes up |
| shimmer | 0 to 1 | 0.4 | How fast the note wavers between the two sides: up to four times a second; 0 = still |
| rub | 0 to 1 | 0.3 | How much of the finger on the rim is heard: a hiss around the note that comes and goes |
| strike | 0 to 1 | 0.15 | How hard the glass is tapped as the note starts, as a singing bowl is struck before it is rubbed |
| bright | 0 to 1 | 0.3 | How much of the glass's higher pitches there is |
| volume | -60 to 6 dB | -9 | Output level |

Pressing harder on a key (pressure) rubs harder: louder, with more of the finger. Sliding up (timbre) brings out
the higher pitches.

### Flute

Blown pipes. A pipe gives a nearly pure tone with a few partials above it, and with it the sound of the breath:
air hissing at the pitch of the note, and a puff as each note starts.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| bright | 0 to 1 | 0.4 | How much there is above the note itself: 0 is an ocarina, 1 a metal flute blown hard |
| hollow | 0 to 1 | 0 | Which partials: 0 all of them (flute), 1 only the odd ones (recorder, pan pipe) |
| breath | 0 to 1 | 0.3 | How much air is heard along with the note |
| chiff | 0 to 1 | 0.4 | How strong the puff at the start of each note is |
| vibrato | 0 to 1 | 0.3 | How deep the vibrato on a held note is |
| wait | 0 to 2 s | 0.35 | How long a note is held before the vibrato comes in |
| attack | 0.005 to 1 s | 0.05 | How fast a note starts |
| release | 0.01 to 3 s | 0.15 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -9 | Output level |

Harder notes are louder and brighter. Pressure on a note (MPE or aftertouch) blows harder: louder, more air and
a deeper vibrato. Timbre brightens the note.

### Woodwinds

The reed instruments of the orchestra. A clarinet's straight tube lets through only the odd partials, which is
its hollow, woody sound. An oboe's or a bassoon's cone lets through all of them and adds a nasal ring of its own
that stays put whatever note is played: high for the small oboe, low for the big bassoon. The presets are the
instruments; the knobs take you between them.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| hollow | 0 to 1 | 1 | 0 is every partial (oboe, bassoon); 1 is only the odd ones (clarinet) |
| bright | 0 to 1 | 0.4 | How much there is high above the note. Harder notes, pressure and sliding up add more |
| nasal | 0 to 1 | 0.15 | How strong the ring of the tube is: the honk of an oboe |
| size | 0 to 1 | 0.5 | How big the instrument is. The ring sits near 2200 Hz at 0, 1100 Hz at 0.5 and 550 Hz at 1 |
| breath | 0 to 1 | 0.15 | How much air is heard along with the note |
| vibrato | 0 to 1 | 0.15 | How deep the vibrato on a held note is |
| wait | 0 to 2 s | 0.4 | How long a note is held before the vibrato comes in |
| attack | 0.005 to 1 s | 0.04 | How fast a note starts |
| release | 0.01 to 3 s | 0.12 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -9 | Output level |

Play a clarinet from about E3 up, an oboe from B♭3, a bassoon from B♭1: the sound is right at any pitch, but the
instrument is recognised by its range as much as its tone.

### Sax

A saxophone: a reed buzzing into a brass cone. The reed gives an edgy tone with every partial in it, and the
horn's body puts its own stamp on that, lower for a big horn and higher for a small one. Notes scoop up from
under their pitch, long ones take a vibrato, and hard ones growl. Up to 4 notes at once.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| horn | Soprano, Alto, Tenor, Baritone | Alto | Which sax: where the body of the horn rings |
| bright | 0 to 1 | 0.5 | How hard the reed is driven: mellow to edgy. Hard notes are edgier than soft ones |
| breath | 0 to 1 | 0.25 | How much air is heard along with the note, most of it as the note starts |
| growl | 0 to 1 | 0.15 | A rough flutter in the tone, as when the player hums into the horn; stronger on hard notes |
| scoop | 0 to 1 | 0.3 | How far under the pitch each note starts (up to a semitone) before it slides up |
| vibrato | 0 to 1 | 0.35 | How deep the vibrato on a held note is |
| wait | 0 to 2 s | 0.3 | How long a note is held before the vibrato comes in |
| attack | 0.005 to 1 s | 0.035 | How fast a note starts |
| release | 0.01 to 3 s | 0.12 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -9 | Output level |

Pressing harder on a key (pressure) blows harder: louder, rougher and with more vibrato. Sliding up (timbre)
brightens the note.

### Reeds

Accordion, harmonica, melodica and harmonium. A reed holds one steady, buzzing tone for as long as the key is
down, and the character comes from how many reeds sound on each key.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| tone | 0 to 1 | 0.6 | How bright the reeds are |
| musette | 0 to 1 | 0.4 | A second reed a little sharp, which beats against the first; further up it is sharper and beats faster |
| low | 0 to 1 | 0.3 | A reed an octave below, for body |
| high | 0 to 1 | 0 | A reed an octave above, for bite |
| speak | 0.005 to 0.5 s | 0.04 | How long a reed takes to start sounding |
| bend | 0 to 1 | 0 | How far under the pitch each note starts, up to a semitone and a half, as on a harmonica |
| shake | 0 to 1 | 0 | A tremolo: the bellows shaken, or a hand opening and closing over a harmonica |
| nasal | 0 to 1 | 0 | A small, boxy body: harmonica and melodica |
| release | 0.01 to 2 s | 0.08 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -9 | Output level |

A harder key is more air: louder and a little brighter. With note expression, pressure does the same while a
note is held. Up to 8 notes at once.

### Brass

Horns. What makes brass sound like brass is that it gets brighter as it gets louder: each note swells open
after it starts, and a hard note opens much further than a soft one.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| bright | 0 to 1 | 0.5 | How far a note opens: low is a french horn, high a trumpet blown hard |
| swell | 0.005 to 1.5 s | 0.07 | How long a note takes to open up |
| section | 0 to 1 | 0.3 | How many players and how far apart in tune: 0 is one, 1 is three well apart |
| scoop | 0 to 1 | 0.2 | How far under the pitch each note starts; 1 is a semitone |
| growl | 0 to 1 | 0 | A rough flutter in the sound |
| mute | 0 to 1 | 0 | A mute in the bell: thin and nasal |
| vibrato | 0 to 1 | 0.25 | How deep the vibrato on a held note is |
| wait | 0 to 2 s | 0.4 | How long a note is held before the vibrato comes in |
| release | 0.01 to 3 s | 0.12 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -9 | Output level |

Play soft and hard notes in one line and it phrases like a horn player. Pressure on a note (MPE or aftertouch)
blows harder: brighter, louder and with more vibrato, which makes a held chord swell. Timbre brightens a note.

### Bells

Struck metal that rings on. A bell rings at several fixed pitches at once that are not a plain harmonic series,
and each of them slowly warbles, a little differently on the two sides. Eight pitches per note, the high ones
dying first, and a clank from the clapper.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| bell | Church bell, Tubular chimes, Handbell, Bowl | Church bell | What is struck |
| strike | 0 to 1 | 0.5 | A soft strike is round, a hard one is bright with a clank |
| decay | 0.3 to 30 s | 6 | How long a middle C rings; high notes ring for less, a bowl for twice as long |
| shimmer | 0 to 1 | 0.3 | How much each pitch warbles, and how far apart the two sides are |
| hum | 0 to 1 | 0.6 | How loud the lowest pitch is (a church bell's is an octave under the note) |
| release | 0.02 to 20 s | 4 | How long a note rings on after the key comes up |
| volume | -60 to 6 dB | -9 | Output level |

A church bell has its hum an octave under the note played, a minor third and a fifth above it and the octave,
which is why bells sound minor whatever is played on them. Playing harder, pressing or sliding up brightens a
note. For wooden and metal bars use Mallets.

### Mallets

Marimba, vibraphone, glockenspiel and kalimba. Each note is four pure tones at the pitches that kind of bar
rings at, the high ones fading first, with a short knock from the mallet. High notes ring for less time than
low ones, and a harder hit is brighter.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| bar | Marimba, Vibraphone, Glockenspiel, Kalimba | Marimba | What is struck: which pitches ring above the note and how long they last |
| hardness | 0 to 1 | 0.5 | A soft mallet is round; a hard one is bright, with a click |
| decay | 0.1 to 8 s | 1.2 | How long a middle C rings. Metal rings longer than wood at the same setting (vibraphone six times, glockenspiel four) |
| release | 0.01 to 4 s | 0.4 | How fast a note stops when the key comes up |
| tremolo | 0 to 1 | 0 | The vibraphone's motor: how deeply the sound pulses |
| speed | 0.5 to 12 Hz | 5 | How fast it pulses |
| volume | -60 to 6 dB | -9 | Output level |

Pressure and timbre on a note (MPE) make that note brighter, like a harder mallet.

### Piano

A piano made of strings. Each note is a felt hammer hitting three strings tuned a hair apart, which drift in
and out of step and give the note its slow shimmer and long fade. A hard hit is bright and a soft one round,
and lifting the key drops the damper.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| hammer | 0 to 1 | 0.5 | How hard the felt is: soft and round, or hard and bright |
| decay | 1 to 30 s | 9 | How long a middle C rings while the key is held; high notes ring for less |
| felt | 0 to 1 | 0.2 | How fast the strings lose their top: more for a muffled, felted piano |
| detune | 0 to 1 | 0.15 | How far apart the three strings of a note are tuned: a little is alive, a lot is a bar-room piano |
| width | 0 to 1 | 0.6 | How far the strings of a note are spread between the sides |
| body | 0 to 1 | 0.5 | How much of the wooden soundboard is heard |
| release | 0.02 to 3 s | 0.18 | How fast the damper stops a note when the key comes up |
| volume | -60 to 6 dB | -6 | Output level |

The sustain pedal holds notes, as on every instrument in this list. It is a model, not a recording of a piano: light on the computer and playable across the whole keyboard, and
plainer than a sampled grand. For a sampled one, load piano samples into the Simple Sampler.

### Electric Piano

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| bark | 0 to 1 | 0.5 | How much the sound brightens, most of all on hard notes |
| bell | 0 to 1 | 0.4 | The chime at the start of each note |
| decay | 0.2 to 12 s | 6 | How long a held middle C takes to fade away; notes two octaves up take half as long |
| release | 0.01 to 2 s | 0.15 | How fast a note stops when the key comes up |
| tremolo | 0 to 1 | 0.3 | How far the sound sways between left and right |
| speed | 0.1 to 12 Hz | 4.5 | How fast it sways |
| volume | -60 to 6 dB | -9 | Output level |

Each note's own pressure and timbre (from an MPE controller or a clip's note lanes) brighten that note.

### Clav

An electric clavichord, the funk keyboard: short strings hit near one end, heard through two pickups and
stopped dead by a strip of yarn when the key comes up.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| pickup | Neck, Bridge, Both, Against each other | Both | Which pickups are heard. Neck is round, Bridge thin and sharp; against each other they cancel much of the note and leave a hollow, nasal top |
| tone | Full, Brilliant, Medium, Soft | Full | The rocker switches: Brilliant thins the bottom, Soft takes the top, Medium both |
| bite | 0 to 1 | 0.7 | How hard the string is hit |
| decay | 0.2 to 6 s | 1.5 | How long a middle C rings while the key is held |
| mute | 0 to 1 | 0 | The mute slider: shorter and duller |
| drive | 0 to 1 | 0.2 | How hard the amplifier is pushed |
| release | 0.01 to 1 s | 0.04 | How fast the yarn stops a note when the key comes up |
| volume | -60 to 6 dB | -6 | Output level |

Play it short and rhythmic. Auto Wah after it is the classic pairing, and Phaser the other one. Sliding up on
a note hits it harder and pressing on it damps it.

### Harpsichord

Strings plucked by quills from a keyboard. Every key plucks up to two strings: one at the pitch of the key
(the eight foot set) and one an octave above it (the four foot set), which a player pulls in and out with
stops. A key plucks as hard however it is pressed, as on the real thing, unless `touch` is turned up. When a
key comes up its damper stops the strings and falls back with a small knock.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| eight | 0 to 1 | 1 | How loud the strings at the pitch of the key are |
| four | 0 to 1 | 0.5 | How loud the strings an octave above are |
| lute | 0 to 1 | 0 | Felt on the strings: shorter and duller, the lute stop |
| bright | 0 to 1 | 0.7 | How sharp the quills are |
| decay | 0.2 to 10 s | 3 | How long a middle C rings; higher notes ring for less |
| touch | 0 to 1 | 0 | How much a harder press plays louder: 0 not at all, as on a harpsichord |
| knock | 0 to 1 | 0.3 | How loud the damper is when a key comes up |
| volume | -60 to 6 dB | -8 | Output level |

Kind: Keys.

### Organ

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| drawbar 16, 5 1-3, 8, 4, 2 2-3, 2, 1 3-5, 1 1-3, 1 | 0 to 8 | 8, 8, 8, then 0 | How loud each of the nine tones is. 8 is the note itself, 16 an octave below, 4 an octave above, 2 2-3 an octave and a fifth above, and so on up |
| percussion | 0 to 1 | 0 | A short ping at the start of each note |
| perc pitch | 0 or 1 | 0 | 0 = the ping is an octave up, 1 = an octave and a fifth |
| click | 0 to 1 | 0.2 | The click of the key contact |
| vibrato | 0 to 1 | 0 | Wobble in pitch |
| chorus | 0 or 1 | 0 | 1 = the plain sound is mixed back in beside the wobble |
| rotary | 0 to 2 | 0 | 0 = still, 1 = a speaker turning slowly, 2 = fast. It takes a moment to speed up and slow down |
| drive | 0 to 1 | 0.2 | Pushes the organ into its amplifier |
| volume | -60 to 6 dB | -9 | Output level |

An organ note holds its level for as long as the key is down, and velocity only sets how loud the click and
the percussion are. Automate `rotary` between 1 and 2 for the classic speed change.

### Pipe Organ

A church organ. Each stop is a rank of pipes with its own voice, named by the length of its longest pipe: an 8
sounds the note played, a 16 an octave below, a 4 an octave above and a 2 two octaves above. A pipe does not
care how hard the key is pressed and sounds until the key is let go. For the drawbar organ of jazz and rock use
Organ. Up to 12 notes at once.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| sub 16 | 0 to 1 | 0 | A stopped wooden pipe an octave below: soft and hollow |
| principal 8 | 0 to 1 | 1 | The organ's own voice: full and singing |
| flute 8 | 0 to 1 | 0.5 | A wide pipe: round and nearly pure |
| octave 4 | 0 to 1 | 0.6 | A principal an octave above |
| fifteenth 2 | 0 to 1 | 0.3 | A principal two octaves above |
| mixture | 0 to 1 | 0 | Three ranks high above (a twelfth over the octave, two octaves, and a fifth over that) that make the full organ blaze |
| trumpet 8 | 0 to 1 | 0 | A reed pipe: bright and brassy |
| chiff | 0 to 1 | 0.4 | How strong the puff of wind is as each pipe speaks |
| tremulant | 0 to 1 | 0 | Shakes the wind, so the sound wavers |
| space | 0 to 1 | 0.5 | How large the church is; 0 = no room at all |
| volume | -60 to 6 dB | -9 | Output level |

Each stop's slider is how far it is drawn. More stops are louder, but not in proportion, as on a real organ.

### Bass

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| shape | 0 to 1 | 0 | 0 = sawtooth, 1 = square |
| sub | 0 to 1 | 0.4 | A sine an octave below, for weight |
| glide | 0 to 1 s | 0.06 | How long the pitch takes to slide to the next note |
| cutoff | 30 to 8000 Hz | 180 | Where the filter rests |
| resonance | 0 to 1 | 0.5 | A peak at the cutoff; high values squelch |
| envelope | 0 to 7 octaves | 3.5 | How far each note opens the filter |
| decay | 0.02 to 4 s | 0.25 | How fast the filter closes again |
| accent | 0 to 1 | 0.5 | How much harder notes open the filter further and play louder; at 0 velocity changes nothing |
| release | 0.005 to 2 s | 0.05 | How fast a note stops when the key comes up |
| drive | 0 to 1 | 0.3 | Pushes the sound into a soft ceiling |
| volume | -60 to 6 dB | -9 | Output level |

The Bass plays one note at a time. Write notes that overlap in the piano roll and the pitch slides from one
to the next; leave a gap and each note starts on its own pitch.

### Bass Guitar

An electric bass: a heavy string, plucked with a finger or a pick and heard through a pickup.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| pluck | 0 to 1 | 0.3 | From the soft pad of a finger to a hard pick, which is brighter and has a click |
| pickup | 0 to 1 | 0.3 | Where the string is heard: by the neck it is round and deep, by the bridge thin and growling |
| tone | 0 to 1 | 0.6 | The tone knob: how much of the top is let through |
| decay | 0.3 to 30 s | 10 | How long an open A rings; higher notes ring shorter |
| mute | 0 to 1 | 0 | A palm resting on the strings: a short, dull thud |
| growl | 0 to 1 | 0.2 | How hard the amp is pushed; it flattens the pluck and holds the note up |
| release | 0.01 to 3 s | 0.12 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -6 | Output level |

A harder key is louder and brighter. With note expression, pressing on a held note damps it like a finger laid
on the string. Up to 4 notes at once, so a note can ring on under the next as it does across two strings.

### Upright Bass

A double bass played with the fingers, as in jazz, folk and old soul records. There is the thump of the
finger and the string landing on the fingerboard, then a deep note that dies away sooner than a bass guitar's
would. Pulled hard, the string rattles against the fingerboard as it rings, which players call growl: the tip
of each swing is knocked flat, and that keeps the overtones coming while the note lasts.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| pull | 0 to 1 | 0.5 | How far the string is pulled: soft and round to hard and woody |
| growl | 0 to 1 | 0.3 | How much the string rattles against the fingerboard |
| thump | 0 to 1 | 0.5 | How loud the finger and the fingerboard are at the start of a note |
| decay | 0.3 to 15 s | 4 | How long an open A string rings; higher notes ring for less |
| gut | 0 to 1 | 0.3 | 0 steel strings (long, clear), 1 gut strings (short, dark, thuddy) |
| body | 0 to 1 | 0.6 | How much of the hollow body is heard |
| release | 0.01 to 3 s | 0.15 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -6 | Output level |

Sliding up on a note (MPE timbre) pulls that note harder, and pressing on it damps it. Kind: Bass.

### 808 Bass

The long, booming bass of hip-hop and trap: a sine that starts a little high and drops onto its note like a
kick drum, then rings for seconds. One note at a time; a new note over a held one slides there.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| decay | 0.1 to 10 s | 2.5 | How long a note rings while the key is held |
| drop | 0 to 36 st | 12 | How far above the note it starts |
| drop time | 5 to 300 ms | 40 | How long the drop takes |
| punch | 0 to 1 | 0.4 | A click at the very start, like the beater of a kick |
| drive | 0 to 1 | 0.35 | Pushes the sine into a soft ceiling: more overtones, more level |
| glide | 0 to 1 s | 0.08 | How long the pitch takes to slide to the next held note |
| release | 0.01 to 3 s | 0.12 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -6 | Output level |

A pure sine this low is felt on big speakers and missing on small ones; drive adds the overtones a phone or
laptop can play. Short decay with a long drop makes a kick or a tom of it.

### Wobble

A bass whose filter opens and shuts in time with the track: the "wub" of dubstep and the rolling basses of
drum and bass. Two sawtooth waves a little apart and a square below them go through a low-pass filter that a
steady wobble sweeps, a set number of times to the beat. The wobble goes by the track's own clock, so it is
shut on the beat and open half way to the next wherever playback starts. One note at a time; a new note played
while the last is held slides there.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| division | Bar, Half, Quarter, Eighth, Eighth triplet, Sixteenth, Thirty-second | Eighth | One wobble every so long |
| depth | 0 to 7 oct | 4 | How far the wobble opens the filter |
| floor | 40 to 4000 Hz | 120 | Where the filter sits when it is shut |
| curve | 0 to 1 | 0.3 | 0 = a smooth swell, 1 = snaps open and shut |
| resonance | 0 to 1 | 0.4 | How much the filter rings |
| shape | 0 to 1 | 0 | 0 = sawtooth, 1 = square |
| detune | 0 to 50 cents | 12 | How far apart the two waves are |
| sub | 0 to 1 | 0.5 | The square an octave below, which the filter leaves alone |
| drive | 0 to 1 | 0.3 | How hard the sound is pushed after the filter |
| glide | 0 to 1 s | 0.05 | How long a slide to a new note takes |
| sync | Off, On | On | On goes with the clock, Off uses `rate` |
| rate | 0.05 to 30 Hz | 4 | Wobbles a second when not synced |
| release | 0.005 to 2 s | 0.08 | How fast a note stops when the key comes up |
| volume | -60 to 6 dB | -9 | Output level |

A bass line of this kind is written by changing the division from note to note: automate `division`, or keep
a few copies of the track's clip with different settings. With depth at 0 it is a plain filtered bass.

### Strings

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| attack | 0.005 to 4 s | 0.25 | How slowly a note swells in |
| release | 0.01 to 8 s | 0.8 | How long it lingers after the key comes up |
| brightness | 0 to 1 | 0.5 | 0 = dark and soft, 1 = bright and buzzy |
| octave | 0 to 1 | 0.3 | How much of the octave above is mixed in |
| detune | 0 to 40 cents | 8 | How far apart the two waves of a note are |
| ensemble | 0 to 1 | 0.8 | 0 = the plain waves, 1 = the full section |
| volume | -60 to 6 dB | -12 | Output level |

Each note's own pressure swells and brightens that note; timbre brightens or darkens it.

### Drone

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| attack | 0.01 to 20 s | 3 | How slowly a note swells in |
| release | 0.01 to 30 s | 5 | How long it takes to go after the key comes up |
| harmonics | 0 to 1 | 0.5 | 0 = the pure note alone, 1 = the octave, the fifth above it and the next octave as well |
| sub | 0 to 1 | 0.2 | How much of the octave below is added |
| drift | 0 to 30 cents | 6 | How far each tone wanders in pitch |
| motion | 0 to 1 | 0.5 | How much the tones swell and fade against each other |
| air | 0 to 1 | 0.1 | Breath: noise around the note |
| width | 0 to 1 | 0.7 | 0 = the same on both sides, 1 = wide |
| volume | -60 to 6 dB | -12 | Output level |

Every note moves at speeds of its own, so a held chord never stands still. Each note's own pressure and
timbre bring in the upper tones.

### EQ

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| low cut | 20 to 1000 Hz | 20 (off) | High-pass filter against rumble |
| low gain / low freq | ±18 dB / 30 to 1000 Hz | 0 / 120 | Low shelf |
| mid gain / mid freq / mid Q | ±18 dB / 100 to 10000 Hz / 0.2 to 10 | 0 / 1000 / 0.7 | Bell band; higher Q is narrower |
| high gain / high freq | ±18 dB / 1000 to 16000 Hz | 0 / 6000 | High shelf |
| high cut | 1000 to 20000 Hz | 20000 (off) | Low-pass filter against fizz |

At its starting values the EQ leaves levels unchanged at every frequency.

### Compressor

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| threshold | -60 to 0 dB | -18 | Level above which it starts turning down |
| ratio | 1 to 20 | 4 | 4 means every 4 dB over the threshold comes out as 1 dB |
| knee | 0 to 24 dB | 6 | Softens the corner at the threshold |
| attack / release | 0.1 to 200 ms / 5 to 2000 ms | 10 / 120 | How fast it clamps down and lets go |
| makeup | 0 to 24 dB | 0 | Turns the result back up |
| mix | 0 to 1 | 1 | Below 1 blends in the uncompressed sound (parallel compression) |
| gain reduction | meter | | How much it is turning down right now, on the device card and from `mixer.readouts` |

The compressor takes a **sidechain**: pick another track on its card and it turns this track down whenever
that one plays ([Mixing: Sidechain](MIXING.md#sidechain)).

### Tempo Delay

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| sync | 0 or 1 | 1 | 1 = echo time follows the track's clock, 0 = use `time` |
| division | 0 to 5 | 2 | 0 = 1/4, 1 = dotted 1/8, 2 = 1/8, 3 = 1/8 triplet, 4 = 1/16, 5 = 1/2 |
| time | 1 to 2000 ms | 350 | Echo time when sync is 0 |
| feedback | 0 to 0.95 | 0.45 | How many repeats |
| ping pong | 0 to 1 | 1 | 1 bounces repeats left and right, 0 keeps them in place |
| tone | 500 to 18000 Hz | 4500 | Each repeat gets darker |
| mix | 0 to 1 | 0.3 | Echo level added to the dry sound |

### Taps

A delay that answers with a rhythm. Eight steps of the track's own clock follow every sound, and the pattern
says on which of them an echo falls. One hit on a snare comes back as a tresillo or a gallop.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| pattern | Tresillo, Gallop, Off beats, Swung pairs, Long short short, Two, Scatter, Every step | Tresillo | On which of the eight steps an echo falls |
| step | Sixteenth, Eighth triplet, Eighth, Dotted eighth, Quarter | Sixteenth | How long a step is, as a note of the track's clock |
| shape | -1 to 1 | -0.4 | Below 0 the echoes die away, above 0 they build up, 0 keeps them even |
| spread | 0 to 1 | 1 | How far the echoes bounce between left and right; every other echo goes to the other side |
| feedback | 0 to 0.9 | 0.3 | How much of the whole figure comes round again after the eighth step |
| tone | 500 to 18000 Hz | 6000 | Echoes above this are taken off, and more so on each round |
| mix | 0 to 1 | 0.3 | How loud the echoes are beside the sound itself |

Both sides go into the echoes as one. A change of tempo moves the echoes at once, without bending their pitch.

### Leveler

Rides the volume slowly toward one level, like a hand on a fader: quiet passages come up and loud ones come
down, over seconds, so the playing inside a phrase keeps its shape. The Compressor works on single notes; this
works on whole lines, such as a singer who moves around the microphone or takes recorded on different days.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| target | -36 to -6 dB | -18 | The level it rides toward (measured over about a tenth of a second, on the louder side) |
| speed | 0.2 to 8 s | 1.5 | How long it takes to get most of the way there |
| range | 0 to 18 dB | 9 | The most it will turn up or down; 0 leaves the sound alone |
| wait | -80 to -30 dB | -50 | Below this level it holds still, so silence and room noise are not turned up |

It also holds still in the moment a sound stops or starts, so a gap does not send the fader up. Both sides get
the same turn. It starts with the fader in the middle, so the first seconds of a project are as they came.

### Dehiss

Takes tape hiss, amp hiss and preamp noise down. Hiss is steady and quiet, and it is only heard when nothing
louder is playing up where it lives. So a filter closes over the top of the sound whenever the top has nothing
but hiss in it, and opens the moment a cymbal, a consonant or a pick comes along. Both sides are heard together
and move together. A low note does not open the filter, so the hiss over a bass or a kick comes down too.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| threshold | -80 to -20 dB | -50 | A top quieter than this is taken to be hiss |
| amount | 0 to 1 | 0.8 | How much of the hiss is taken out; 0 leaves the sound exactly as it came |
| down to | 500 to 8000 Hz | 2500 | How far down the filter comes when it closes |
| release | 20 to 1000 ms | 120 | How fast the filter closes again after a sound |
| listen | Off, On | Off | On plays only what is being taken out |

Find a moment with nothing but hiss, turn `listen` on and raise `threshold` until the hiss is heard, then play
the music: if cymbal tails or breaths show up in what is taken out, lower the threshold or raise `down to`.
For mains hum use Dehum.

### Dehum

Takes mains hum out of a recording: the low drone from a guitar pickup, a ground loop or a cheap power supply.
Hum sits at the pitch of the mains and at whole multiples of it, so narrow notches cut it and leave the music
between them alone.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| mains | 50 Hz, 60 Hz | 50 Hz | The mains where the recording was made: 50 Hz in most of the world, 60 Hz in the Americas |
| tune | -2 to 2 Hz | 0 | A little above or below, for a recording that runs off speed |
| notches | 1 to 8 | 4 | How many multiples are cut: 1 is the hum alone, 8 reaches the buzz above it |
| narrow | 0 to 1 | 0.5 | How narrow each cut is, from 12 Hz down to 1 Hz. Narrower takes less of the music but needs `tune` to be right |

The settings are not glided, so moving one while sound plays can click; set them and leave them. A note that
sits exactly on a notch (G1 at 49 Hz is close to 50) loses some of its bottom at the wider settings.

### Widen

Makes a narrow sound wide. A copy of the middle, a few milliseconds late, is added to the left and taken from
the right. What one side gains the other loses, so the two sides added together are exactly the sound that came
in, and a system that plays in mono loses nothing. Utility's `width` can only spread a sound that already
differs between its sides; Widen also works on one that is the same on both.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| amount | 0 to 1 | 0.5 | How wide; 0 leaves the sound as it is |
| size | 3 to 30 ms | 12 | How late the copy is: longer is roomier, shorter is tighter |
| bass | 20 to 600 Hz | 150 | Below this pitch the sound stays in the middle |

### Harmonic Tremolo

The tremolo of early-1960s guitar amplifiers. The sound is split into its bottom and its top, and the two rise
and fall in turn: when the lows are up the highs are down. The loudness stays put and the colour moves, a slow
chewy throb somewhere between Tremolo and Phaser.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| depth | 0 to 1 | 0.8 | How far each half goes down; 0 leaves the sound as it is |
| sync | Off, On | Off | On: one cycle is a note length on the track's own clock, with the lows up on the beat. Off: the speed is `rate` |
| division | Bar, Half, Quarter, Eighth, Eighth triplet, Sixteenth | Quarter | The note length when `sync` is on |
| rate | 0.05 to 15 Hz | 4 | The speed when `sync` is off |
| split | 200 to 3000 Hz | 800 | Where the bottom ends and the top begins |
| spread | 0 to 1 | 0 | How far the right side is behind the left, up to half a cycle: at 1 the lows are on one side while the highs are on the other |

The two halves cross at equal power, so a full sound is as loud all the way round the cycle (3 dB under what
came in at depth 1, since one half is always down).

### Tilt

One knob for brighter or darker. The sound is tipped like a seesaw around the pivot: turning up lifts what is
above it and lowers what is below by the same number of dB, and turning down does the opposite. Quicker than the
EQ when a sound is right but sits too dull or too thin.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| tilt | -12 to 12 dB | 0 | How far the top goes up and the bottom down; negative is darker. 0 leaves the sound as it is |
| pivot | 200 to 3000 Hz | 700 | The pitch that stays as loud as it was |

The slope is gentle (6 dB an octave at its steepest, around the pivot), and the full amount is reached about
three octaves either side.

### Dynamic EQ

An EQ band that only moves when there is something there to move. An ordinary cut at 3 kHz dulls a voice all
the time to tame the few words that are harsh. This one listens to the band, leaves it alone while it is quiet
and turns it down as it gets loud. Turned the other way it lifts a band only when the playing is strong there,
so a kick's thump grows with the hard hits.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| frequency | 30 to 16000 Hz | 3000 | The middle of the band |
| sharp | 0.5 to 10 | 2 | How narrow the band is |
| threshold | -70 to 0 dB | -30 | How loud the band must be before anything happens |
| amount | -18 to 18 dB | -6 | The most the band is moved: under 0 cuts it, over 0 lifts it. It gets there when the band is 12 dB over the threshold |
| attack | 0.1 to 100 ms | 5 | How fast the band moves when it gets loud |
| release | 5 to 2000 ms | 120 | How fast it comes back |
| listen | Everything, The band | Everything | The band by itself, to find the place |

The card shows how far the band is moved at the moment. To set it up, choose "The band" under listen and move
the frequency until the trouble is all you hear, switch back to Everything, and lower the threshold until the
band moves only on the notes that need it. With the amount at 0, or while the band is under the threshold, the
sound passes exactly as it came. Both sides move together. For several bands that are always squeezed, use
Multiband; for esses alone, the De-esser.

### Graphic EQ

Ten bands an octave apart, each with its own amount up or down, like the row of sliders on a hi-fi or a stage
rack. The bands sit at fixed pitches, so there is nothing to tune: pull down the one that booms and push up the
one that is missing. For a band you can move, use the EQ.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| 31 Hz, 63 Hz, 125 Hz, 250 Hz, 500 Hz, 1 kHz, 2 kHz, 4 kHz, 8 kHz, 16 kHz | -12 to 12 dB | 0 | How far that band goes up or down |
| level | -12 to 12 dB | 0 | The level after the bands, to make up for what they did |

Each band is a bell about an octave wide, so two neighbours pushed the same way join into one smooth rise. With
every band at 0 the sound is what came in.

### Duck Delay

An echo that stays out of the way while you play and comes up in the gaps. The echoes keep repeating underneath
and only how loud you hear them follows the playing, so a busy phrase stays clear and its last note trails off
into repeats. Good on a voice or a lead, where a plain echo would blur the words.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| sync | Off, On | On | On: the echo time is a note length on the track's own clock. Off: it is `time` |
| division | Quarter, Dotted eighth, Eighth, Eighth triplet, Sixteenth, Half | Dotted eighth | The note length when `sync` is on |
| time | 20 to 2000 ms | 350 | The echo time when `sync` is off |
| feedback | 0 to 0.95 | 0.5 | How much of each repeat goes round again |
| tone | 500 to 16000 Hz | 5000 | How much top each repeat keeps |
| duck | 0 to 1 | 0.8 | How far the echoes are turned down while there is playing; 0 is a plain echo, 1 silences them |
| recover | 30 to 1500 ms | 250 | How long the echoes take to come back up after the playing stops |
| spread | 0 to 1 | 0.5 | 0 = echoes in the middle, 1 = they bounce between the sides |
| level | 0 to 1 | 0.5 | How loud the echoes are beside the sound, which always passes as it is |

Playing counts in full from a tenth of full level (-20 dB) up, and quieter sound ducks the echoes in proportion.

### Dub Echo

An echo that wears out as it repeats, like a tape echo on a desk send. Each time round, a repeat loses some
bottom and some top, picks up a little grit and drifts a little in pitch. For clean repeats that bounce between
the sides use Tempo Delay.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| sync | Off, On | On | On: the echo time is a note length on the track's own clock. Off: it is `time` |
| division | Quarter, Dotted eighth, Eighth, Eighth triplet, Sixteenth, Half | Dotted eighth | The note length when `sync` is on |
| time | 20 to 2000 ms | 350 | The echo time when `sync` is off |
| feedback | 0 to 1.1 | 0.6 | How much of each repeat goes round again. At 1 repeats neither grow nor fade; past 1 they build into a howl that stays under full scale |
| low cut | 20 to 1000 Hz | 250 | What each repeat loses at the bottom |
| high cut | 500 to 12000 Hz | 3000 | What each repeat loses at the top |
| drive | 0 to 1 | 0.3 | How hard the sound hits the tape |
| wobble | 0 to 1 | 0.3 | How unsteady the tape is: the pitch of the repeats drifts |
| width | 0 to 1 | 0.3 | How much later the right side's echo is than the left's, up to 4% |
| mix | 0 to 1 | 0.35 | 0 is the sound as it came, 1 only the echoes (for use on a group fed by sends) |

The time takes a fifth of a second to reach a new value, so changing `time` or `division` while echoes ring
bends their pitch. Automate `feedback` up past 1 at the end of a phrase and back down to throw a word or a snare
hit into a build.

### Reverb

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| decay | 0.2 to 12 s | 2.2 | Time for the middle frequencies to fade by 60 dB |
| low decay ratio | 0.3 to 3 | 1.3 | Low end decays this many times longer (or shorter) |
| damping | 1500 to 20000 Hz | 6000 | Above this the tail dies fast; lower is a softer room |
| predelay | 20 to 100 ms | 20 | Gap before the reverb starts |
| mix | 0 to 1 | 0.25 | Wet level; the dry level drops as it rises |

### Gated Room

The big drum sound of the 1980s: a loud room that is cut off before it can ring out. Every hit opens a gate on
the room's sound; the room roars for the hold and is then shut, so the drums are huge and the gaps between
them stay clean.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| threshold | -60 to 0 dB | -30 | How loud the playing must be to open the gate |
| hold | 20 to 1000 ms | 180 | How long the room is heard after the playing drops under the threshold |
| fade | 2 to 400 ms | 25 | How fast the gate shuts |
| size | 0 to 1 | 0.6 | How big and dense the room is |
| tone | 1500 to 18000 Hz | 7000 | How bright the room is |
| mix | 0 to 1 | 0.35 | 0 = only the playing, 1 = only the room |

Put it on a snare or toms, or on a drum group with the threshold set so only the hard hits open it. The gate
listens to the playing, never to the room, so a long room cannot hold itself open.

### Room

The walls of a room without the reverb. A sound in a room reaches you directly and then, within a few
hundredths of a second, off the floor, the walls and the ceiling. Those first bounces tell the ear that a
sound is in a place and how big the place is. Room gives six of them for each side and no tail after them,
so a dry voice, a drum machine or a synth plugged straight in sits in a space and the mix stays clear.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| size | 0 to 1 | 0.4 | How big the room is: the first bounce comes about 2 ms after the sound in a booth and about 18 ms after it in a small hall |
| soften | 0 to 1 | 0.5 | How blurred the bounces are; at 0 the walls are hard and each bounce is heard by itself |
| damp | 1000 to 18000 Hz | 6000 | How much of the top the walls take |
| width | 0 to 1 | 1 | 0 = the same bounces on both sides, 1 = each side has its own |
| mix | 0 to 1 | 0.3 | How much of the room is added; at 1 the sound itself is a quarter quieter |

With mix at 0 the sound passes exactly as it came. The last bounce comes about 13 ms after the sound in the
smallest room and about 110 ms after it in the biggest, and nothing sounds after that. For a long tail use
Reverb or Shimmer after it; for a send, pick the preset "All room, for a send".

### Vowel

A filter shaped like a mouth: three resonances placed where a mouth puts them for a vowel, so a synth or a
guitar seems to say it. Move the vowel by hand, with the track's clock or with how loud the playing is, and
the sound talks.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| vowel | 0 to 1 | 0 | Which vowel: 0 ah, 0.25 eh, 0.5 ee, 0.75 oh, 1 oo, or anywhere between two |
| move | 0 to 1 | 0 | How far a cycle carries the vowel to either side; 1 is half the line each way |
| sync | Off, On | On | On: a cycle is a note length on the track's own clock and sits on its beats. Off: it is `rate` |
| division | 4 bars, 2 bars, Bar, Half, Quarter, Eighth | Bar | The length of a cycle when `sync` is on |
| rate | 0.02 to 10 Hz | 0.5 | Cycles a second when `sync` is off |
| follow | -1 to 1 | 0 | Louder playing moves the vowel: over 0 towards oo, under 0 towards ah |
| size | -1 to 1 | 0 | How big the mouth is: under 0 larger and darker, over 0 smaller and brighter |
| sharpness | 0 to 1 | 0.5 | How narrow the resonances are: low is a gentle colour, high a clear voice |
| mix | 0 to 1 | 1 | 0 is the sound as it came, 1 only the vowel |

It works best on sounds with plenty of overtones: a sawtooth, a distorted guitar, a full chord. For a voice
made from scratch use the Choir instrument.

### Tune

Pitch correction. It listens for the pitch of what comes in, finds the nearest note that is allowed and moves
the sound there. The allowed notes come from the track's own clock: its key, or the chord of the moment from
the chord lane. A clock with no key, or a moment with no chord, allows every semitone. The clock's concert
pitch is followed too.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| notes | Key, Chord, Every semitone | Key | Which notes the sound may land on |
| amount | 0 to 1 | 1 | How much of the way to the note the sound is moved |
| speed | 0 to 400 ms | 40 | How long it takes to get there: 0 jumps (the robot voice), longer glides |
| shift | -12 to 12 st | 0 | Moves everything by semitones on top, for a harmony when mixed with the original |
| mix | 0 to 1 | 1 | 0 is the sound as it came, 1 only the tuned sound |

It follows one note at a time, so a voice, a bass or a lead works and a chord does not. While the sound is too
quiet to have a pitch it keeps its last answer, so tails are not thrown about. The pitch is read from the
`[signalbox:key]`, `[signalbox:chord]` and `[signalbox:a4]` controls described under the clock tags.

### Harmony

Sings along. It listens for the pitch of a voice or any one-note sound and adds up to two more voices a number
of notes of the clock's key above or below. Because it counts notes of the key, two notes up is a major third
over some notes and a minor third over others, as the key asks, and the added voices land on the notes of the
key even when the singer is a little off. A clock with no key makes a voice move by semitones.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| first | -7 to 7 notes | 2 | The first voice: how many notes of the key above (or below) the sound; 0 is off |
| second | -7 to 7 notes | 0 | The second voice, the same way |
| speed | 0 to 400 ms | 30 | How long a voice takes to reach a new note: 0 jumps, longer glides |
| wide | 0 to 1 | 0.5 | How far apart the two voices sit, left and right |
| mix | 0 to 1 | 0.5 | 0 is the sound as it came, 1 only the added voices |

In a seven-note key, 2 is a third, 4 a fifth and 7 an octave. Like Tune it follows one note at a time. Put Tune
before it to tidy the lead as well.

### Frequency Shifter

Moves every pitch in the sound up or down by the same number of Hz. That is different from transposing with
Pitch: a note and its overtones stop being whole multiples of each other, so a small shift makes a slow, hollow
beating and a large one turns a chord into a bell or a clang.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| shift | -1000 to 1000 Hz | 0 | How far everything moves; negative is down |
| fine | -10 to 10 Hz | 0 | A small extra shift, for slow beating against the sound that came in |
| feedback | 0 to 0.9 | 0 | How much of the shifted sound goes round and is shifted again, so it climbs or falls in steps |
| spread | 0 to 1 | 0 | 0 moves both sides the same way; 1 sends the right side the other way |
| mix | 0 to 1 | 1 | How much of the shifted sound against the sound that came in |

The sound goes through two chains of all-pass filters whose outputs are a quarter turn apart from about 20 Hz
up, and that pair is turned by a steady angle. Nothing is left where the sound was: the test checks that a tone
moved 100 Hz is under a fiftieth of its level at the old pitch and at the mirror pitch. A sound moved down past
0 Hz comes back up, as on any frequency shifter.

### Sub

An octaver. It follows the lowest note of what comes in and adds a round tone one octave below it, and if asked
another two octaves below, each as loud as the playing.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| sub | 0 to 1 | 0.7 | How loud the tone one octave below is |
| deep | 0 to 1 | 0 | How loud the tone two octaves below is |
| tone | 40 to 800 Hz | 150 | How round the added tones are: low is a pure hum, high has an edge |
| range | 60 to 1000 Hz | 300 | The highest note that is followed; what is above is left alone |
| dry | 0 to 1 | 1 | How loud the sound as it came is |

It follows one note at a time. Under a chord it follows the lowest note it can find below `range`, so lower
`range` when it jumps about.

### Brake

A tape or a record brought to a stop. Switch `stop` on and the sound slows down, falling in pitch until it
stands still and is silent. Switch it off and it spins back up from where the tape stood, and once it is at
speed the sound is again the one coming in.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| stop | Off, On | Off | On: the sound slows to a halt. Off: it spins back up |
| time | 0.05 to 4 s | 0.8 | How long it takes to come to a stop |
| start | 0.02 to 2 s | 0.3 | How long it takes to get back up to speed |

Draw `stop` in an automation lane for a stop at the end of a section, or put it on a controller's button with
MIDI learn. Put it on a group to stop the whole band.

### Reverse

A backwards echo. The sound is taken a piece at a time and each piece comes back out the wrong way round
straight after it was played, so a pluck swells up to its attack. When synced the pieces start on the clock's
beats wherever playback starts.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| sync | Off, On | On | On: a piece is a note length of the track's clock. Off: `time` |
| division | Sixteenth, Eighth, Quarter, Half, Bar | Quarter | How long a piece is when synced (never more than 2 seconds) |
| time | 20 to 2000 ms | 500 | How long a piece is when not synced |
| soft | 0 to 1 | 0.1 | How gently each piece fades in and out: 0 is a short fade, 1 a swell over the whole piece |
| feedback | 0 to 0.9 | 0 | How much of the backwards sound goes round again |
| tone | 500 to 18000 Hz | 12000 | Takes the top off the backwards sound |
| stagger | 0 to 1 | 0 | At 1 the right side's pieces start halfway through the left's |
| mix | 0 to 1 | 0.5 | 0 = only the playing, 1 = only the backwards sound |

The backwards sound of a piece is heard during the next one, so it is always between one and two pieces late.
For repeats that play backwards at a chosen pitch use Grains, and for a caught moment played again use Stutter.

### Step Filter

A low-pass filter that jumps from one setting to the next in a rhythm. Sixteen steps go by in time with the
track's own clock, and each step puts the filter at one of eight heights between `low` and `range` octaves
above it. The steps sit on the clock's grid wherever playback starts. For a filter that sweeps smoothly use
Filter, and for steps that open and shut the sound itself use Chop.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| pattern | see below | Zigzag | The height of the filter on each of the sixteen steps |
| step | Eighth, Sixteenth, Thirty-second | Sixteenth | How long a step is |
| low | 40 to 2000 Hz | 250 | Where the filter is on the lowest step |
| range | 0 to 6 octaves | 4 | How far above `low` the highest step is; 0 holds the filter still |
| resonance | 0 to 1 | 0.5 | How much the filter rings at the place it is |
| glide | 1 to 200 ms | 8 | How long the filter takes to get to each new step |
| mix | 0 to 1 | 1 | 1 = only the filtered sound |

The patterns, with each step's height from 0 (at `low`) to 7 (at the top of the range):

| Pattern | Steps |
| --- | --- |
| Up | `0123 4567 0123 4567` |
| Down | `7654 3210 7654 3210` |
| Up and down | `0246 7642 0246 7642` |
| High and low | `0707 0707 0707 0707` |
| Zigzag | `0415 2637 0415 2637` |
| Tresillo | `7005 0070 7005 0070` |
| Wander | `3526 1472 5063 1742` |
| Long climb | `0011 2233 4455 6677` |

### DJ Filter

One knob, as on a DJ mixer, made to be moved while the music plays. Put it on a group, learn `sweep` to a
controller knob (right-click the knob), and sweep into and out of a section. In the middle the sound passes
exactly as it came.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| sweep | -1 to 1 | 0 | Left of the middle is a low-pass that closes from 20 kHz down to 80 Hz; right of it is a high-pass that opens from 20 Hz up to 8 kHz. Equal turns are equal musical distances |
| resonance | 0 to 1 | 0.3 | How much the filter rings at the place it is, which makes the sweep whistle |

### Chop

A rhythmic gate. Sixteen steps go by in time with the track's own clock, and the sound is let through on some
and shut off on the others. The steps sit on the clock's grid wherever playback starts.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| pattern | see below | Trance | Which of the sixteen steps are open |
| step | Eighth, Sixteenth, Thirty-second | Sixteenth | How long a step is |
| length | 0.05 to 1 | 0.8 | How much of each open step the sound is let through for |
| smooth | 1 to 60 ms | 4 | How soft the edges are |
| depth | 0 to 1 | 1 | How far down a shut step goes: 1 is silence |
| sides | 0 to 1 | 0 | At 1 the open steps take turns left and right |

The patterns, with `x` for an open step and `.` for a shut one:

| Pattern | Steps |
| --- | --- |
| Every step | `xxxx xxxx xxxx xxxx` |
| Offbeats | `..x. ..x. ..x. ..x.` |
| Gallop | `x.xx x.xx x.xx x.xx` |
| Trance | `x.xx .xx. x.xx .xx.` |
| Tresillo | `x..x ..x. x..x ..x.` |
| Roll at the end | `x... x... x... xxxx` |
| Pushes | `x..x ..x. .x.. x.x.` |
| Broken | `xx.x ..xx .x.x ..x.` |

Put it after a pad or a held chord. For a level that swells back after each beat use Pump, and for a smooth
rise and fall use Tremolo.

### Tremolo

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| depth | 0 to 1 | 0.6 | How far the level drops at the bottom of each cycle; 1 reaches silence |
| shape | 0 to 1 | 0 | 0 = smooth, 1 = hard on and off (a chopper) |
| pan | 0 to 1 | 0 | 0 = both sides move together, 1 = the sides take turns, so the sound moves left and right |
| sync | 0 or 1 | 1 | 1 = the cycle follows the track's clock, 0 = use `rate` |
| division | 0 to 5 | 3 | One cycle every: 0 = bar of 4/4, 1 = half, 2 = quarter, 3 = eighth, 4 = eighth triplet, 5 = sixteenth |
| rate | 0.05 to 20 Hz | 5 | Cycles a second when sync is 0 |

Each cycle starts open, so a synced tremolo lets the beat itself through and dips between beats.

With `sync` on, the cycle goes by where the track's clock is: it is open on the beat wherever playback starts
and after every jump.

### Pump

Ducks the sound on every beat and lets it swell back, so pads and bass get out of a kick drum's way. It goes by
where the track's own clock is instead of listening to the kick, so it needs no routing and lands in the same
place every time, also while the clock stands still. To duck under a sound that is not on the grid, use the
Compressor with a key.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| division | Bar, Half, Quarter, Eighth, Sixteenth | Quarter | How often it ducks |
| depth | 0 to 1 | 0.7 | How far the level drops; 1 is to silence |
| hold | 0 to 0.5 | 0.05 | How long it stays down, as a part of the cycle |
| release | 0.05 to 1 | 0.6 | How long it takes to come back, as a part of the cycle |
| curve | 0 to 1 | 0.35 | How it comes back: 0 fast at first, 1 slow at first and then all at once |

### Radio

The sound of a small speaker: a telephone, a transistor radio, a megaphone, a voice over an intercom.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| low | 80 to 2000 Hz | 400 | Nothing under this gets through |
| high | 800 to 12000 Hz | 3200 | Nothing over this gets through; it never goes under one and a half times `low` |
| honk | 0 to 1 | 0.3 | A boxy peak in the middle of the band, the horn of a megaphone |
| drive | 0 to 1 | 0.3 | How hard the small speaker is pushed; quiet sounds come up and loud ones rattle |
| static | 0 to 1 | 0 | Hiss from the air, heard through the same speaker |
| mono | 0 to 1 | 1 | 1 is one speaker, as these things are; 0 keeps left and right apart |
| level | -24 to 12 dB | 0 | Output level of the speaker's sound |
| mix | 0 to 1 | 1 | The speaker's sound against the original |

The static is made by the effect, so it is there when the track is silent too. Automate `mix` from 1 to 0 for
the moment a song opens up from a radio into the full band.

### Erode

Wears a sound away. The sound goes through a very short delay whose length is shaken by noise or by a tone,
thousands of times a second, so every pitch in it is smeared into a halo of hash around itself. It is made out
of the sound, so silence stays silent and the grit follows every hit, which is how it differs from the noise
that Vinyl lays over the top.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| amount | 0 to 1 | 0.3 | How far the delay is shaken. 0 leaves the sound as it came |
| shake | Noise, Wide noise, Tone | Noise | What shakes it. Noise is the same on both sides; wide noise gives each side its own, which spreads the grit; a tone gives exact, metallic neighbours |
| pitch | 200 to 16000 Hz | 5000 | Where the noise is centred, or the pitch of the tone. The grit lands this far above and below each pitch in the sound |
| focus | 0 to 1 | 0.3 | How narrow the band of noise is: low is a broad hiss, high whistles |
| mix | 0 to 1 | 1 | How much of the worn sound against the sound that came in |

A little on hats and snares adds dirt that sits inside the sound. With a tone and a lot of amount it is the buzz
of a bad digital connection.

### Vinyl

Makes a track sound as if it is playing from a record. The crackle and hiss are there whether or not anything
is playing, as on a real turntable: turn the device off, or automate `mix`, where the needle should lift.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| crackle | 0 to 1 | 0.3 | How many ticks and pops there are, and how loud. A little of the dust is on one side only |
| hiss | 0 to 1 | 0.2 | How much surface noise and turntable rumble there is |
| wear | 0 to 1 | 0.3 | How much top and bottom the record has lost, with a little grit |
| warp | 0 to 1 | 0.2 | How far the pitch sways once per turn of the record |
| speed | 33, 45, 78 | 33 | How fast the record turns, which is how fast the warp sways |
| mix | 0 to 1 | 1 | 0 is the sound as it came, 1 the record |

For the saturation and wow of tape without the dust use Tape.

### Overdrive

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| drive | 0 to 48 dB | 18 | How hard the sound is pushed into the ceiling. The level is brought back down, so more drive is more grit and about the same volume |
| bite | 0 to 1 | 0.2 | 0 = round and even, 1 = lopsided and buzzy (adds the octave above each note) |
| tone | 0 to 1 | 0.6 | A low-pass after the ceiling: 0 = dark (700 Hz), 1 = bright (16 kHz) |
| level | -24 to 12 dB | 0 | Output level |
| mix | 0 to 1 | 1 | 0 = the original only, 1 = the driven sound only |

Lows under 120 Hz are trimmed before the ceiling so bass notes stay clear. For a bass that keeps its bottom,
turn `mix` down so the original comes through beside the driven sound.

### Fuzz

A fuzz box. The sound is pushed so far into a hard ceiling that it comes out nearly square, thick and buzzing,
and holds its level as a note fades.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| fuzz | 6 to 60 dB | 36 | How hard the sound is pushed |
| octave | 0 to 1 | 0 | How much of the folded-over wave is mixed in, which sings an octave above the note |
| sputter | 0 to 1 | 0 | Notes quieter than this break up and cut out, like a pedal on a dying battery |
| tone | 0 to 1 | 0.5 | 0 = dark, 0.5 = the middle scooped out, 1 = thin and bright |
| level | -30 to 12 dB | -6 | Output level of the fuzz |
| mix | 0 to 1 | 1 | 0 = the original only, 1 = the fuzz only |

The octave is clearest on single notes high up the neck; chords turn to a ring-modulated clang, which is
its own sound. Overdrive is the gentler one: it keeps the playing's dynamics, and Fuzz flattens them.

### Fold

A wavefolder. A fuzz flattens the top of a wave; Fold turns it back down, and a louder wave is folded again
and again. A plain tone grows glassy, bell-like overtones that change as the playing gets louder and softer.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| fold | 0 to 1 | 0.4 | How hard the sound is pushed into the folds; at 0 it is only rounded |
| symmetry | -1 to 1 | 0 | Off centre, the two halves fold differently and the octave above appears |
| tone | 200 to 18000 Hz | 9000 | Overtones above this are taken off |
| level | -24 to 12 dB | 0 | Output level of the folded sound |
| mix | 0 to 1 | 1 | Folded sound against the original |

It suits simple sounds best: a sine or triangle from Waves, a bass, an electric piano. Chords turn to noise
quickly. Automate `fold`, or put a modulator on it, for a sweep no filter makes.

### Expander

Turns quiet sound down, more the quieter it is. A gate is either open or shut, and on a voice or a guitar the
shutting can be heard. An expander leans on the quiet parts instead, so the breath between words, the spill in
a drum microphone and the hiss under a held note sink away and the playing itself is not touched.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| threshold | -80 to 0 dB | -40 | Sound louder than this passes as it is |
| ratio | 1 to 8 | 2 | How hard quieter sound is pushed down: at 2, every dB under the threshold becomes two; 1 does nothing |
| range | 0 to 80 dB | 40 | The most it ever turns the sound down |
| attack | 0.1 to 100 ms | 2 | How fast it lets the sound back up |
| release | 5 to 2000 ms | 150 | How fast it turns the sound down |

The card shows how far the sound is turned down at the moment. Both sides move together. Set the threshold just
under the quietest playing you want to keep, then raise the ratio until the gaps are as quiet as you want; a
small range (6 to 12 dB) is the hardest to hear working. For a hard on and off use [Gate](#gate).

### Gate

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| threshold | -80 to 0 dB | -40 | The gate opens when the sound is louder than this, and closes 3 dB lower |
| range | -80 to 0 dB | -80 | How far a shut gate turns the sound down; -80 is silence |
| attack | 0.1 to 50 ms | 1 | How fast it opens |
| hold | 0 to 500 ms | 50 | How long it stays open after the sound drops under the threshold |
| release | 5 to 2000 ms | 120 | How fast it closes after that |

Both sides open and close together, from the louder of the two.

### Swell

Takes the start off every note and fades it in, the way a guitarist rides a volume pedal. A guitar, a piano or
a plucked synth comes up like a bowed string. The effect listens to the playing to find the notes: a note
starts when the sound comes back after a gap, or when the level jumps while the last note is still ringing.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| attack | 10 to 3000 ms | 250 | How long each note takes to come up |
| threshold | -70 to -10 dB | -45 | How loud the playing must be to count as a note; the note is over at half of that |
| retrigger | 0 to 1 | 0.6 | How easily a louder note over a ringing one starts a new fade; 0 means only after a gap |
| depth | 0 to 1 | 1 | How far down a note starts: 1 is from silence, 0.5 leaves half the attack in |

Put it before a delay or a reverb, so the echoes of the last note ring on under the next fade. Both sides fade
together, from the louder of the two.

### Multiband

Three compressors in one. The sound is split at two frequencies, each part is evened out on its own and the
parts are added back together, so a loud kick turns down only the lows and a harsh top is tamed without
dulling the rest. With the thresholds at 0 and the gains at 0 the sound passes at its level at every pitch.
The card shows a gain reduction meter for each part.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| low split | 60 to 1000 Hz | 200 | Where the lows end and the middle begins |
| high split | 1200 to 12000 Hz | 3000 | Where the middle ends and the top begins |
| low threshold, mid threshold, high threshold | -60 to 0 dB | -24 | The level above which that part is turned down; 0 leaves it alone |
| ratio | 1 to 10 | 3 | How hard: above the threshold, this many dB in become 1 dB out |
| attack | 0.1 to 200 ms | 15 | How fast every part is turned down |
| release | 5 to 2000 ms | 150 | How fast it comes back |
| low gain, mid gain, high gain | -12 to 12 dB | 0 | Each part's level afterwards |
| mix | 0 to 1 | 1 | 1 is the compressed sound, 0 the sound as it came |

The splits do not glide, so turning one while sound plays can tick; set them, then work the thresholds.

### Rotary

A cabinet with turning speakers, for organs, guitars, electric pianos and voices. The top of the sound goes to
a horn and the bottom to a drum; each gets louder and a touch sharp as it comes round. Changing speed takes a
moment (the drum longer than the horn), and Stop holds both where they are.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| speed | Stop, Slow, Fast | Slow | Slow is under one turn a second, Fast nearly seven |
| drive | 0 to 1 | 0.2 | How hard the cabinet's amplifier is pushed |
| depth | 0 to 1 | 0.8 | How much the turning is heard |
| spread | 0 to 1 | 1 | How far apart the two microphones are; 0 is mono |
| mix | 0 to 1 | 1 | 1 is only the cabinet, 0 the sound as it came |

Automate `speed` (or put it on a controller) to ride between slow and fast as an organist does.

### Exciter

Takes the top of the sound aside, pushes it until it grows new overtones above itself, and adds a little of
only those back. It opens up a dull voice or an old sample where an EQ has nothing to turn up.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| frequency | 1000 to 10000 Hz | 3000 | Only what is above this is used to make overtones |
| drive | 0 to 1 | 0.5 | How hard that part is pushed: more drive, more overtones |
| amount | 0 to 1 | 0.3 | How much of the new overtones is added; 0 leaves the sound exactly as it came |
| listen | Off, On | Off | On plays only what is being added |

Turn `listen` on, set `frequency` and `drive` until what you hear is bright but not gritty, turn it off and
bring `amount` up from zero until you miss it when the effect is bypassed.

### Bass Enhancer

Makes bass heard on speakers that cannot play it. The bottom of the sound is taken aside, pushed until it
grows overtones above itself, and those are added back. A phone cannot play a 50 Hz note, but it plays the
note's overtones at 100 and 150 Hz and the ear fills in the note under them. On big speakers the same
overtones make a bass line easier to follow.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| frequency | 40 to 250 Hz | 90 | Only what is below this is used to make overtones |
| drive | 0 to 1 | 0.5 | How hard that part is pushed: more drive, more overtones |
| amount | 0 to 1 | 0.4 | How much of the new overtones is added |
| low | 0 to 1 | 1 | How much of the real bottom stays: 1 all of it, 0 none, which gives headroom back |
| listen | Off, On | Off | On plays only what is being added |

With `amount` at 0 and `low` at 1 the sound passes exactly as it came. Turn `listen` on to hear what is being
added, set `frequency` just above the lowest notes of the part, and check the result on the smallest speaker
you have. The Sub effect does the opposite job: it adds a tone below the note.

### Clipper

Cuts the tops off peaks. A limiter turns the whole sound down for a moment when a peak comes; a clipper
leaves everything alone except the peak itself, which it flattens. On drums that is often the better trade:
the hit loses a tip nobody hears, nothing pumps, and the track can go louder. It adds no delay, and anything
under the ceiling passes exactly as it came. Pushed hard it is a distortion.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| gain | 0 to 24 dB | 0 | Turns the sound up into the clipper |
| ceiling | -24 to 0 dB | -3 | The level nothing gets past |
| soft | 0 to 1 | 0.3 | 0 cuts flat at the ceiling; higher starts rounding the peak off below it, which sounds smoother |
| level | -24 to 12 dB | 0 | Turns the result up or down afterwards |
| listen | Off, On | Off | On plays only what is being cut off |

Turn `listen` on and bring `gain` up until you hear short ticks on the hits and nothing between them, then turn
it off. If what you hear with `listen` on has pitch or words in it, it is cutting too much.

### Body

Puts a sound inside something. Every hollow thing rings at a handful of pitches of its own, and those are
what make a string sound like an instrument and not like a wire. Each body here is five such rings, a little
of the sound itself and a roof over the top. A plain synth or the Electric Guitar gets wood around it; a drum
loop through the tin can is a different thing altogether.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| body | Guitar, Violin, Cello, Piano, Drum shell, Tin can, Cardboard box | Guitar | What the sound is put inside |
| size | 0.5 to 2 | 1 | How big it is: at 2 every ring is an octave lower, at 0.5 an octave higher |
| ring | 0 to 1 | 0.5 | How long its pitches ring on |
| amount | 0 to 1 | 0.6 | 0 the sound exactly as it came, 1 only what comes out of the body |

The rings are fixed pitches and do not follow the notes played, as on a real instrument, so some notes come
out stronger than others. If one note booms, change `size` a little.

### Plate

A plate reverb: no room and no early echoes, just a dense tail that starts at once and fades evenly. Use it on
voices and snares; for a room or a hall use Reverb.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| predelay | 0 to 150 ms | 10 | A gap before the tail starts, which keeps a voice in front of it |
| length | 0 to 1 | 0.5 | How long the tail rings: 0 is a short splash, 1 goes on for many seconds |
| damping | 0 to 1 | 0.3 | How fast the top of the tail dies; more is darker |
| tone | 0 to 1 | 0.8 | How bright the sound going into the plate is |
| low cut | 20 to 800 Hz | 120 | Takes the bottom out of the tail so it does not cloud the mix |
| mix | 0 to 1 | 0.25 | 0 is the sound as it came, 1 only the plate (for use on a group fed by sends) |

### Spring

A spring reverb, the kind in a guitar amplifier: two springs, one a side, that turn a plucked note or a snare
into a splash with a "drip" in it. The splash comes back a few times, further apart the bigger the springs.
For a smooth tail use Plate or Reverb.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| decay | 0.5 to 8 s | 2.5 | How long the springs ring |
| drip | 0 to 1 | 0.6 | How much each pass smears a hit into a chirp; 0 is nearly a plain echo |
| size | 0 to 1 | 0.5 | How long the springs are: the gap before the first splash and between one and the next |
| tone | 1000 to 8000 Hz | 4000 | How bright the springs are; a real tank has little above 4 kHz |
| mix | 0 to 1 | 0.25 | 0 is the sound as it came, 1 only the springs (for use on a group fed by sends) |

### Crystals

An echo that climbs. Every repeat is moved in pitch before it goes round again, so one note answers itself an
octave up, then two, then three; set `pitch` below 0 and the echoes sink. With 7 the repeats walk up by fifths,
with 1 or 2 they creep. The sound you play always passes as it is.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| sync | Off, On | On | Whether the echo time follows the clock or `time` |
| division | Quarter, Dotted eighth, Eighth, Eighth triplet, Sixteenth, Half | Quarter | The note length of one echo when synced |
| time | 80 to 2000 ms | 400 | The echo time when not synced |
| pitch | -12 to 12 st | 12 | How far each repeat is moved; the second repeat is moved twice, and so on |
| feedback | 0 to 0.9 | 0.5 | How many repeats. 0 is one answer |
| wide | 0 to 1 | 0.5 | 0 echoes both sides together; at 1 the right side takes half as long again, so the repeats cross |
| tone | 500 to 18000 Hz | 6000 | Each repeat gets darker above this, which keeps a long climb from turning shrill |
| mix | 0 to 1 | 0.35 | How loud the echoes are against the sound |

It works best on single notes and short phrases with space after them. Shimmer does the same to a reverb's tail.

### Shimmer

A reverb whose tail climbs. What comes out of the reverb is moved up an octave and sent back in, so a note is
followed by the same note an octave higher, then two octaves, each more blurred than the last. With `shimmer`
at 0 it is a plain reverb.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| length | 0 to 1 | 0.7 | How long the reverb rings |
| shimmer | 0 to 1 | 0.5 | How much of the tail comes back at the interval |
| interval | Octave up, Fifth up, Octave down | Octave up | Where it comes back. Fifths stack into open chords; an octave down grows a floor under the sound |
| damping | 0 to 1 | 0.4 | How fast the top of the reverb dies |
| glow | 1000 to 12000 Hz | 5000 | How bright the part that comes back is; lower keeps the climb from getting shrill |
| low cut | 20 to 800 Hz | 150 | Takes the bottom out of the tail |
| mix | 0 to 1 | 0.35 | 0 is the sound as it came, 1 only the reverb (for use on a group fed by sends) |

The part that comes back is held under a ceiling, so the tail stays in bounds even with `shimmer` and `length`
both at 1, and it always dies away once the sound going in stops.

### Grains

A granular delay. The last few seconds are kept and played back as six overlapping grains, short slices that
fade in and out. With everything at zero the grains join up into a clean echo; scatter, pitch, reverse and
spread each pull them apart in their own way, and feedback sends the result round again.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| size | 20 to 500 ms | 120 | How long each grain is: short ones buzz and stutter, long ones keep words and notes whole |
| delay | 0 to 2000 ms | 250 | How far back the grains are taken from |
| scatter | 0 to 1 | 0 | How much further back, at random, each grain may reach (up to a second) |
| pitch | -12 to 12 semitones | 0 | Grains play this much higher or lower |
| reverse | 0 to 1 | 0 | The chance that a grain plays backwards |
| feedback | 0 to 0.95 | 0 | How much of the grains goes back in, to be cut up again; with pitch, each round climbs or sinks |
| spread | 0 to 1 | 0.5 | How far from the centre each grain may land |
| mix | 0 to 1 | 0.35 | 0 is the sound as it came, 1 only the grains |

With `pitch` away from 0 and no scatter, a long steady tone can flutter or thin out at some sizes, because
the grains line up against each other. A little scatter cures it.

### Amp

A guitar amplifier and its speaker cabinet. Two stages overdrive one after the other, the tone knobs work as
on an amp, and the cabinet takes away the fizz a bare overdrive leaves. Plug a guitar or bass straight in, or
put it on an organ, an electric piano, drums or a voice to make them sound as if they came out of a box in a
room. More gain adds grit and not much volume. In a guitar chain it goes after Auto Wah and Overdrive and
before Spring and Rotary.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| gain | 0 to 1 | 0.4 | How hard the amp is pushed: clean, crunch, then a full roar |
| bass | 0 to 1 | 0.5 | Below 140 Hz; 0.5 leaves it alone, the ends are 12 dB down and up |
| middle | 0 to 1 | 0.5 | Around 650 Hz, the same way: down for a scooped sound, up to cut through |
| treble | 0 to 1 | 0.5 | Above 2.8 kHz, the same way |
| presence | 0 to 1 | 0.3 | An edge at the very top of the speaker's range |
| cabinet | Small, open back; Big, closed back; None | Small, open back | The speaker. None sends the amp out bare, for a cabinet of your own after it |
| level | -24 to 12 dB | 0 | Output level |

### Stutter

Beat repeat. Switch `repeat` on and the slice of sound that just played, one note length on the track's own
clock, plays again and again; switch it off and the sound carries on. Change `length` while it runs for a
build-up (eighths, sixteenths, thirty-seconds). It is made to be switched while playing: right-click
`repeat` on the device card and pick MIDI learn to put it on a pad or a foot switch, or draw it as an
automation lane.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| repeat | Off, On | Off | On while the slice should repeat |
| length | Quarter, Eighth, Eighth triplet, Sixteenth, Thirty-second, Sixty-fourth | Sixteenth | How long the slice is; a sixty-fourth is a buzz with a pitch of its own |
| direction | Forward, Backward | Forward | Which way the slice plays |
| gate | 0.05 to 1 | 1 | How much of each slice sounds; less than 1 leaves gaps |
| decay | 0 to 1 | 0 | Each repeat is this much quieter than the one before, so a held repeat fades like an echo |
| mix | 0 to 1 | 1 | 1 is only the repeats while on; less lets the sound through under them |

### De-esser

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| frequency | 2000 to 12000 Hz | 6000 | Where the sound is split; only what is above can be turned down |
| threshold | -60 to 0 dB | -30 | The top part is turned down when it is louder than this |
| range | 0 to 24 dB | 12 | The most it is ever turned down |
| release | 10 to 500 ms | 60 | How fast it comes back |
| listen | 0 or 1 | 0 | 1 plays only the top part, to find the right frequency |

The device card shows how far the top is being turned down. Set `listen` to 1, move `frequency` until the
"s" sounds are all you hear, set it back to 0, then lower `threshold` until they sit with the rest.

### Ring Mod

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| mode | 0 to 2 | 0 | 0 ring modulator, 1 shift up, 2 shift down |
| frequency | 0.1 to 5000 Hz | 200 | The pitch of the sine wave the sound is multiplied by |
| spread | 0 to 1 | 0 | Moves the right side's sine up to a fifth of the frequency above the left's |
| mix | 0 to 1 | 1 | 0 is the original only, 1 the changed sound only |

A ring modulator puts every pitch in the sound out twice, `frequency` above and below where it was; under
20 Hz it is a tremolo. A shifter moves every pitch one way by the same number of Hz, which is not a musical
interval: a shift of a few Hz mixed with the original shimmers, a large one turns chords into metal.

### Resonator

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| note | 24 to 84 | 48 | The chord's lowest note as a key number (60 is middle C) |
| chord | 0 to 6 | 2 | 0 octaves, 1 fifths, 2 major, 3 minor, 4 fourth and fifth, 5 seventh, 6 minor seventh |
| decay | 0.1 to 10 s | 2 | How long the strings ring |
| tone | 0 to 1 | 0.6 | 0 is dull strings whose top fades first, 1 bright |
| spread | 0 to 1 | 0.7 | 0 puts all four strings in the middle, 1 two a side |
| mix | 0 to 1 | 0.5 | 0 is the original only, 1 the strings only |

Put it after drums, noise or speech and they come out singing the chord. Automate `note` and `chord` to
follow a song's changes.

### Pitch Shifter

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| pitch | -24 to 24 semitones | 7 | How far to move the sound |
| fine | -100 to 100 cents | 0 | A further small move, for detuning and doubling |
| grain | 20 to 200 ms | 60 | The length of each grain: short follows fast playing, long is smoother on low notes |
| feedback | 0 to 0.9 | 0 | Sends the result round again, so each repeat climbs or sinks further |
| mix | 0 to 1 | 0.5 | 0 is the original only, 1 the moved sound only |

The moved sound arrives up to one grain late. It works best on single notes and voices; chords and drums
pick up a flutter at the grain's rate.

### Vocoder

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| response | 5 to 200 ms | 30 | How quickly each band follows the key: short is crisp, long is smooth |
| shift | -12 to 12 semitones | 0 | Moves the track's bands against the key's: up is smaller and brighter, down larger and darker |
| noise | 0 to 1 | 0.1 | Hiss added to the track's sound so "s" and "t" come through |
| gain | 0 to 36 dB | 18 | Makes up the level the bands take away |
| mix | 0 to 1 | 1 | 0 is the track only, 1 the vocoder only |

Put it on the track with the notes (a synth chord, a pad), then pick the track with the voice in the key
menu on the device, the same way a compressor's sidechain is picked. The words come from the key and the
notes from the track. A bright, full sound on the track works best; with no key picked the track only
shapes itself.

### Freeze

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| freeze | 0 or 1 | 0 | 1 holds what was just heard, 0 lets it go |
| length | 50 to 1000 ms | 300 | How much of the sound is held |
| fade | 5 to 5000 ms | 100 | How long the held sound takes to come in and to go |
| live | 0 to 1 | 1 | How loud the live sound stays while frozen |
| level | -24 to 6 dB | 0 | How loud the held sound is |

Learn `freeze` to a controller button or draw it in an automation lane. The held sound goes round in two
overlapping grains, so there is no seam; play over it, or set `live` to 0 to stop on the moment.

### Ensemble

The chorus of a 1970s string machine, the thing that turns one plain sawtooth into a string section. Three
copies of the sound go through short delays that move a third of a cycle apart, and each is moved by two cycles
at once: a slow one that drifts and a fast one that shimmers. Because the three are spread evenly, the wobble of
any one is covered by the other two, so it sounds thick where one deep chorus would sound seasick. Put it after
Strings, Supersaw, Organ or Electric Piano.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| drift | 0 to 1 | 0.6 | How far the slow cycle (0.63 Hz) moves the copies |
| shimmer | 0 to 1 | 0.5 | How far the fast cycle (6.1 Hz) moves them |
| speed | 0.25 to 4 | 1 | How fast both cycles go; 1 is the classic setting |
| width | 0 to 1 | 1 | 0 is the same on both sides; 1 deals the copies out left and right |
| mix | 0 to 1 | 1 | 0 is the original only; 1 is the copies only, as on a string machine |

The copies are made from both sides together, so a wide sound comes out as wide as `width` says and no wider.
The Chorus keeps each side to itself and has one cycle; use that for a lighter touch.

### Doubler

Makes one take sound like it was sung or played twice more. Two copies follow the original, one to each side,
and each wanders a little in time and pitch the way a second take does, never in a regular cycle.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| delay | 5 to 80 ms | 22 | How far behind the first copy is; the second is a third later |
| drift | 0 to 1 | 0.4 | How much the copies wander in time and pitch (up to 4 ms either way) |
| spread | 0 to 1 | 1 | 0 = both copies in the middle, 1 = one hard left and one hard right |
| tone | 1000 to 18000 Hz | 9000 | Takes the top off the copies so the original stays in front |
| level | 0 to 1 | 0.7 | How loud the copies are next to the original, which always passes as it is |

Chorus moves its copies in a steady cycle and close behind, which is heard as a shimmer; Doubler's copies are
far enough behind and irregular enough to be heard as more players.

### Vibrato

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| depth | 0 to 100 cents | 25 | How far the pitch moves each way; 100 is a semitone |
| rate | 0.5 to 12 Hz | 5.5 | How many times a second it rises and falls |
| onset | 0 to 2 s | 0 | How long a note is held before the vibrato comes in, growing over a quarter of a second; 0 = always on |
| spread | 0 to 1 | 0 | How far apart in the cycle the two sides are; 1 is a quarter of a cycle, for width |

There is no plain sound underneath, so the whole sound moves in pitch, where Chorus mixes moving copies with the
original. The sound comes out 21.5 ms later than it went in, which the module declares so Signalbox lines the track up again. With `onset` the effect listens to the level: a note
counts as held from when the sound comes up until it has died away, so short notes stay plain and long ones get
the vibrato, the way players add it. Notes that run into each other without a gap count as one.

### Flanger

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| rate | 0.02 to 8 Hz | 0.25 | How fast the comb sweeps |
| depth | 0 to 1 | 0.7 | How far the delay swings: up to 6 ms more than `delay` |
| delay | 0.1 to 5 ms | 0.5 | The shortest delay; shorter sweeps higher |
| feedback | -0.95 to 0.95 | 0.5 | Sends the result back in for a ringing, metallic sweep; negative values ring on the pitches in between |
| spread | 0 to 1 | 0.5 | How far the right side trails the left; 0 = mono |
| mix | 0 to 1 | 1 | 0 = the original only, 1 = the deepest comb |

### Crush

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| bits | 1 to 16 | 8 | How many bits each sample keeps: 16 is clean, 8 is gritty, 2 is a buzz |
| rate | 200 to 48000 Hz | 12000 | Samples a second; lower gives the ringing tones of an old sampler |
| mix | 0 to 1 | 1 | 0 = the original only, 1 = the crushed sound only |

### Wah

A wah pedal you move yourself. One narrow band of the sound is let through, and `pedal` says where it sits:
heel down is a dull "oo", toe down a sharp "ee". Give `pedal` to a knob or an expression pedal with MIDI learn,
draw it as automation, or put a modulator on it. Left in one place it is the "parked wah" lead sound. For a wah
that follows how hard you play, use the Auto Wah below.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| pedal | 0 to 1 | 0.5 | Where the pedal is, from heel to toe. Equal steps are equal musical steps |
| heel | 150 to 1000 Hz | 380 | The pitch of the band with the heel down |
| toe | 1000 to 5000 Hz | 2300 | The pitch of the band with the toe down |
| sharp | 1.5 to 12 | 4 | How narrow the band is |
| mix | 0 to 1 | 1 | How much of the wah against the sound that came in |

The middle of the band comes out about 18 dB up however narrow it is, as on a real pedal, and some of the low
end stays underneath so a bass keeps its weight. Turn the track down a little if a parked wah is too loud.

### Auto Wah

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| sensitivity | -12 to 36 dB | 12 | How easily the filter opens; turn up for quiet sounds |
| low | 80 to 2000 Hz | 300 | Where the peak rests while it is quiet |
| range | 0 to 5 octaves | 3 | How far it can open |
| resonance | 0 to 1 | 0.6 | How sharp the peak is |
| attack | 1 to 200 ms | 10 | How fast it opens |
| release | 10 to 2000 ms | 150 | How fast it falls back |
| direction | 0 or 1 | 0 | 0 = opens when louder, 1 = closes when louder |
| mix | 0 to 1 | 1 | 0 = the original only, 1 = the filtered sound only |

### Mix Bus

The last thing on a whole song. Put it on the Main group, after everything else, and it does the four things a
finished mix usually wants.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| glue | 0 to 1 | 0.3 | How much the whole mix is held together: a slow, gentle hold on both sides at once that lets the start of each hit through. Quiet passages come up with it |
| tone | -1 to 1 | 0 | Tips the whole mix darker or brighter around 700 Hz, up to 6 dB at the ends |
| width | 0 to 1.5 | 1 | 0 is mono (a quick check of how the song sounds on one speaker), 1 is as it is, more is wider |
| loud | 0 to 12 dB | 0 | How far the mix is pushed up against the ceiling. The first few dB are free; past that the loudest moments are held down and the song gets denser |
| ceiling | -6 to 0 dB | -1 | The level nothing goes over. -1 leaves room for the file formats that streaming uses |
| release | 20 to 500 ms | 120 | How fast the ceiling lets go after a peak: shorter is louder and rougher |

The ceiling follows the louder of the two sides, at once on the way up, and turns both down together, so no
sample is ever over it and the picture does not lean when one side peaks. The test pushes music and a full-level
tone 12 dB into it at three ceilings and checks every sample. It adds no delay. For a ceiling that looks ahead
and so treats sharp peaks more gently, use the Limiter; watch the Loudness view while you turn `loud`.

### Voice Strip

What a recorded voice usually needs, in the order it needs it, with one knob for each. It works on spoken word
and on singing, and on any one-voice instrument.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| low cut | 20 to 300 Hz | 80 | Takes away rumble, pops and handling noise below this. 20 leaves it out |
| body | -9 to 9 dB | 0 | The warmth of the voice, around 220 Hz. Down for a boomy room, up for a thin voice |
| presence | -9 to 9 dB | 0 | How forward the words are, around 3.5 kHz |
| de-ess | 0 to 1 | 0.3 | How firmly harsh "s" and "t" sounds are held down. The louder the top of the voice, the further it is pulled down, up to 20 dB; quiet ones are left |
| squeeze | 0 to 1 | 0.4 | How much the level is evened out. Quiet words come up and loud ones are held, so turning it up also sounds louder |
| air | 0 to 9 dB | 0 | A lift at the very top, above about 9 kHz |
| level | -24 to 12 dB | 0 | Output level |

The order inside is low cut, body, presence, de-ess, squeeze, air. A stage whose knob is at rest is left out, so
the "Nothing" preset passes the sound as it came. For more control over one stage use the EQ, De-esser or
Compressor by themselves.

### Drum Bus

Everything a drum group usually wants, in one place. Put the drums in a group and this on the group.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| drive | 0 to 1 | 0.2 | How hard the whole kit is pushed into a soft ceiling. It glues and thickens, and loud hits are held back more than quiet ones. 0 leaves the sound untouched |
| crunch | 0 to 1 | 0 | Grit on what is above about 1.5 kHz (snare wires, hats); the kick's body stays clean |
| snap | -1 to 1 | 0 | The start of each hit: up to 9 dB forward (punchier) or back (softer) |
| boom | 0 to 1 | 0 | How much of a low ring there is under the kick |
| tune | 30 to 120 Hz | 55 | The pitch of the boom. Set it to the key of the song: 55 Hz is A, 43.7 is F, 49 is G |
| decay | 0 to 1 | 0.5 | How long the boom rings on after each kick |
| damp | 2000 to 20000 Hz | 20000 | Takes the very top off, after everything else. Fully open it is left out |
| level | -24 to 12 dB | 0 | Output level |

The order inside is snap, boom, drive, crunch, damp, so the drive also holds the boom in. For more control over
any one of these use Transient Shaper, Overdrive or the EQ by themselves.

### Transient Shaper

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| attack | -15 to 15 dB | 0 | How much louder or quieter the start of each hit is |
| sustain | -15 to 15 dB | 0 | How much louder or quieter the tail of each hit is |
| gain | -24 to 12 dB | 0 | Output level |

It compares how fast the level is rising and falling, so it treats quiet and loud hits the same.

### Test Tone

Makes a steady sound to check things with: whether an output is plugged in, which speaker is left, whether a
light that follows a group reacts, where a room booms. Put it on any audio track or group; it needs nothing
playing.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| sound | Tone, Pink noise, White noise, Sweep | Tone | Pink noise is even across the octaves, the usual choice for setting levels by ear; the sweep goes from 20 Hz to 20 kHz and starts again |
| pitch | 20 to 20000 Hz | 1000 | The pitch of the tone |
| level | -60 to -12 dB | -18 | The peak of the tone and the sweep. The noises are as strong as the tone at the same setting, so changing the sound does not jump; their own peaks are some 10 dB higher, which is why the level stops at -12 |
| side | Both, Left, Right, Take turns | Both | Which side it comes out of; "Take turns" gives a second on the left, then a second on the right |
| sweep | 1 to 60 s | 10 | How long one sweep takes |
| through | Off, On | On | On lets the track's own sound pass as well; Off leaves only the test sound |

### Align

Lines one recording up with another. Two microphones on one instrument hear it at slightly different times: the
one further away is late, and mixed together the two thin each other out. Put Align on the nearer one and delay
it until they agree, about a millisecond for every 34 cm between them, and flip it over if one of them was
pointing the other way, as under a snare. The same goes for a bass recorded through a pickup and a microphone.

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| delay | 0 to 100 ms | 0 | How late the whole sound is made |
| fine | 0 to 64 samples | 0 | A few more samples on top, for the last little bit |
| left | 0 to 20 ms | 0 | Extra delay for the left side only |
| right | 0 to 20 ms | 0 | Extra delay for the right side only |
| flip | Off, On | Off | Turns the sound upside down |

Listen to the two tracks together and move `delay` until the low end is fullest; if it only ever gets thinner,
try `flip`. A side delayed by under a millisecond leans the sound to the other side without changing its level.
At rest the sound passes exactly as it came. Align makes its track late on purpose, so it reports no latency
for Signalbox to make up.

### Mid Side

Splits a stereo sound into its middle (what the two sides share: usually the voice, the bass, the kick) and its
sides (what differs between them: the room, the width), and sets each by itself. With nothing turned the sound
passes exactly as it came. For plain width and mono lows in one knob use Utility; for making a narrow sound
wider use Widen.

| Parameter | Range | Default | What it does |
| --- | --- | --- | --- |
| mid | -24 to 12 dB | 0 | Level of the middle |
| side | -24 to 12 dB | 0 | Level of the sides: up is wider, down is narrower |
| side low cut | 20 to 1000 Hz | 20 | Takes the lows out of the sides below this pitch, so the bass sits still in the middle; 20 = off |
| side air | -12 to 12 dB | 0 | Lifts or lowers the top of the sides (above about 6 kHz) |
| listen | Everything, Middle, Sides | Everything | Hear the middle alone, or the sides alone (in both ears) |

### Utility

| Parameter | Range | Start | What it does |
| --- | --- | --- | --- |
| gain | -60 to 24 dB | 0 | Level |
| balance | -1 to 1 | 0 | -1 = only the left side, 1 = only the right. Turning towards one side only turns the other down |
| width | 0 to 2 | 1 | 0 = mono, 1 = as it came, 2 = twice as wide |
| mono below | 0 to 500 Hz | 0 | The lows under this pitch are made mono; 0 = off |
| flip left, flip right | 0 or 1 | 0 | Turns that side upside down, for a recording whose sides cancel in mono |
| swap | 0 or 1 | 0 | Left and right change places |

## Writing your own

The quick start is `signalbox ext new my-effect --kind effect` (or `--kind instrument`): it writes a small
extension with a working Faust module, its presets and notes for a coding agent, ready to install and
change. See [Build an extension](guides/build-an-extension.md).

Any `.dsp` file works with **Faust...**. Three Signalbox conventions turn a Faust program into an instrument
or a clock-aware effect:

- **Say what it is.** The first sentence of the comment at the top of the file (after a title line), or
  `declare description "...";` if you would rather, is the module's description. The Library shows it when
  the pointer rests on the module, a device card shows it when the pointer rests on its title, and the
  Library's search looks in it, so a module that calls itself "a spring
  reverb" is found by typing "reverb". `library.list` returns it as `description`.
- **Give it a name.** `declare name "Tempo Delay";` is what the module is called in the menus, in the Library
  and on its device card. Without it, it goes by its file's name.
- **Say what kind it is.** `declare category "Modulation";` puts an effect in that submenu of the effect
  menus instead of at the top level, shows the kind beside its name in the Library, and lets the Library's
  search find it by it. The bundled effects use Dynamics, EQ and filter, Distortion, Delay and reverb,
  Modulation, Pitch and voice, Performance and Utility; use one of those or a name of your own.
  An instrument can say its kind the same way: it shows in the Library and is found by search ("pad" finds
  Strings, Drone and Choir). With more than eight instruments turned on, the instrument menus group them by
  kind as well; up to eight stay one list. The bundled instruments use Synth, Keys, Bass, Pad, Plucked, Wind,
  Bowed, Percussion and Sampler. In either menu a kind with a single sound in it is listed as that sound, with no
  submenu to open.
  `library.list` returns it as `category`.
  The last five sounds picked from a menu or dropped from the Library are also listed under "Recently used"
  at the foot of the instrument and effect menus, and under Recent in the Library.
- **Instruments.** Add `declare options "[midi:on][nvoices:8]";` and name three controls `freq` (Hz), `gain`
  (0 to 1, from velocity) and `gate` (a `button`, 1 while the key is held). Signalbox then plays one copy of
  `process` per note, mixes them, and runs `effect = ...;` (if you define one) once on the mix. If `effect` does not
  compile, the instrument loads without it and says so in its warnings. An instrument
  must have no audio inputs. Notes start on the exact sample they are scheduled for. Each voice's `freq`
  follows the pitch bend of its note's channel, so [tunings](TUNING.md) and [note bends](MPE.md) work with
  no code in the module.
- **The sustain pedal works by itself.** While the pedal (controller 64) is down, the notes of an instrument
  ring on after their keys are let go, and end when the pedal comes up; a key struck again under the pedal
  starts its note afresh. Nothing is needed in the module: its `gate` simply stays on. The pedal of channel 1
  holds the notes of every channel. The engine's `SustainPedal` (engine/include/signalbox/SustainPedal.h) does
  this for the built-in synth and sampler too.
- **Pressure and timbre per note.** In an instrument, tag a control `[signalbox:pressure]` or
  `[signalbox:timbre]` and each voice gets its own note's value, from an MPE controller or a clip's note
  lanes: `pressure = hslider("pressure [signalbox:pressure]", 0, 0, 1, 0.001);`. Both run 0 to 1; pressure
  rests at 0 and timbre at 0.5. Tagged controls are not listed as parameters. See `synth.dsp`, where both
  move the filter.
- **Sidechain.** An effect whose `process` has more than two inputs takes a key on inputs 3 and 4:
  `process(l, r, keyL, keyR) = ...`. The device card then shows a sidechain button to pick the track it
  listens to. Until one is picked, the key inputs carry the track's own audio. See `compressor.dsp`.
- **The track's clock.** Put a tag in a control's label and Signalbox sets it before every block from the
  track's own clock: `[signalbox:bpm]` (tempo), `[signalbox:playing]` (0 or 1), `[signalbox:beat]` (position
  in quarter notes) and `[signalbox:barbeat]` (quarter notes since the last bar line). The clock's
  [key](KEYS.md) and chord arrive as the notes they hold, one bit a note whatever the octave: `[signalbox:key]`
  and `[signalbox:chord]` are numbers from 0 to 4095 where bit 0 is C, bit 1 C sharp and so on up to bit 11
  for B, and 0 means the clock has none (`(int(key) >> 9) & 1` is 1 when A is in the key).
  `[signalbox:a4]` is the clock's concert pitch in Hz. See `bpm` in
  `delay.dsp`. A cycle that should sit on the beat wherever playback starts goes by `[signalbox:beat]`: see `cycle`
  in `tremolo.dsp`, `filter.dsp` and `pump.dsp`. Modules written with the older `[mainspring:...]` tags still work. Add `[hidden:1]` so it does not show up as a knob.
- **Choices with names.** A control that picks one of a few things gets a drop-down on the device card when
  it names them, the way Faust itself does:
  `mode = nentry("mode [style:menu{'Low-pass':0;'Band-pass':1;'High-pass':2}]", 0, 0, 2, 1);`. There must be
  a name for every whole number from 0 to the control's top. A `checkbox` is "Off" and "On" without being
  told. The names come back as `choices` from `mixer.parameters`; presets and automation still use the
  numbers. See `filter.dsp`.
- **Units and knobs that turn by ratio.** `[unit:Hz]` (or dB, ms, s, cents...) in a control's label is shown
  after its value on the device card and in automation lanes, and comes back as `unit` from
  `mixer.parameters`; a frequency from 1000 up reads in kHz. `[scale:log]` on a control whose range is above
  zero puts the geometric middle of the range at the middle of the knob (632 Hz for 20 Hz to 20 kHz), so a
  cutoff turns by octaves. That middle comes back as `mid`, and a pinned control, a learned MIDI or OSC
  controller and an automation lane all follow it. Example:
  `cutoff = hslider("cutoff [unit:Hz] [scale:log]", 1200, 30, 18000, 1);`.
- **Latency.** A module that delays its output on purpose (a look-ahead limiter) says by how much with
  `declare latency_sec "0.005";` or `declare latency_frames "240";`. Signalbox then lines the other tracks
  up with it, as it does for plugins. See `limiter.dsp`.
- **Meters.** A `hbargraph` or `vbargraph` becomes a readout on the device card: a small bar with the value
  above it, read through `mixer.readouts`. Give it a range and, if it has one, a unit:
  `hbargraph("gain reduction [unit:dB]", -40, 0)`. A range that ends at zero is drawn from the right, the way
  a gain reduction meter moves. Bargraphs inside an instrument's voices are left out (there would be one per
  voice); put a meter in `effect = ...;` instead. See `compressor.dsp`.
- **Samples.** `soundfile("name [url:{'file.wav'}]", 2)` loads WAV files from the `.dsp` file's folder, then
  from `modules/samples`. A file that cannot be found plays silence; the build will report it once the app
  shows module warnings.

Two habits from the starter modules worth copying: pass parameters through `glide(...)` (defined at the top of
each file) so moving them never clicks, and keep heavy things out of instruments, because each voice runs the
whole `process`.

## How fast are they?

Today's Faust modules run in libfaust's interpreter, which is several times slower than compiled code. On the
Linux CI machine an 8-note chord on the synth uses about 16% of real time and every other module under 5%. The
tests fail if any module needs more than half of real time. If a module is too slow on your Mac, the track
bypasses it and says so, as in the M3 demo.

## Tests

`ctest -R faust.modules` compiles every file in `modules/` and checks each module the way a listener would:
the synth plays the right pitch, layers chords and releases; the sampler follows the keyboard and stops at the
end of the file; each EQ band boosts and cuts by the right amount; the compressor follows its ratio; the delay's
echoes land one note later at 120 and at 90 BPM and ping-pong between sides; the reverb's tail decays at its
set rate. Each module's render is also compared with `tests/references/modules/<name>.wav`. After changing a
module's sound on purpose:

```sh
SIGNALBOX_UPDATE_REFERENCES=1 ctest --test-dir build -R faust.modules
```

then listen to the new files before committing them.

The bundled instruments are also kept about as loud as each other, so swapping one for another on a track does
not jump in level. One held note at velocity 100 (middle C, or the E below the bass clef for a bass) has to
peak between -18.5 and -8 dBFS with the instrument's own settings, and four notes at once have to stay under
-1 dBFS. A new instrument in `modules/instruments/` is checked the same way; set its level inside the voice and
leave `volume` near -6 to -9 dB so the knob has room both ways.

Effects are held to a similar rule, so adding one to a track does not make the track jump. With the settings an
effect starts with, a played phrase has to come out within 5 dB of the level it went in at (Vowel, a narrow
filter, may take away more, and Test Tone is left out because it is there to make a sound of its own). A new effect in `modules/effects/` is checked the same way; make up for what a
drive or a filter does to the level inside the effect and leave its `level` or `mix` knob where it would
naturally sit.

## Licences

The modules are AGPL-3.0-or-later like the rest of Signalbox. They use these Faust library functions, all
under licences compatible with it: `fi.resonlp`, `fi.lowpass`, `fi.highpass`, `fi.low_shelf`,
`fi.high_shelf`, `fi.peak_eq_cq` and `re.zita_rev1_stereo` (MIT-style STK-4.3); `os.sawtooth`, `os.square`,
`os.osc`, `en.adsr`, `en.asr`, `de.fdelay`, `si.smooth`, `ba.*` and `ma.*` (LGPL-2.1-or-later), and the library functions those build on (also STK-4.3 or LGPL). The bell sample
was synthesized for Signalbox and is covered by the same AGPL licence.
