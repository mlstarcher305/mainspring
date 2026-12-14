# Presets for instruments and effects

A preset is a named set of parameter values for a sound module: "Jazz" for the Organ, "Acid" for the Bass.
Picking one sets every knob of the module at once. The Faust and WebAssembly modules that come with
Signalbox, and the ones you write, all take presets. (Plugins keep their own presets, see
[PLUGINS.md](PLUGINS.md); drum kits and racks have theirs in [DRUMS.md](DRUMS.md) and [RACKS.md](RACKS.md).)

## Using them

Open the menu of the slot that holds the module: the instrument button on a track's header, or an effect
slot's menu on a track or a group. **Presets** lists the module's presets. Picking one is a single undo step.
The preset the sound is on has a tick and is written beside the device's name on its card in the Devices view, until a knob is turned. Click that name on the card and the presets open right there. The two small arrows after the name step to the preset before and the one after. **Next preset** and **Previous preset** at the top step
through the list from there, so a few clicks audition every preset of a sound. Presets that hold the same
values count as one place in the list.

**Save preset...** keeps the current values under a name of your choice, for every project on this
computer. **Remove** takes one of your own presets away; its file moves to `~/.signalbox/removed`, so a slip
can be undone by moving it back.

A preset sets every parameter of the module: the ones it names get its values, and the rest go back to where
the module starts. The same preset therefore always gives the same sound, whatever the knobs were before.

**Back to how it starts** puts every knob of the module back to its default, also one undo step.

**Halfway to** lists the same presets, and picking one moves every knob half of the way from where it is to
that preset: a sound between the two. Pick it again to go half of what is left. Switches and lists change
over to the preset's.

**Vary a little** moves every knob a small random way from where it is, for a variation of the sound you
have; **Surprise me** moves them anywhere, for a new one. Each is one undo step, so a roll you do not like is
one Cmd-Z away. Switches and lists stay as they are, and so do the knobs for loudness (volume, level, gain,
output, mix), so the level never jumps.

### Finding a preset in the Library

Type in the Library's search box, in **Instruments** or **Effects**, and a **Presets** group lists every
preset whose own name or whose sound's name matches: "organ" shows the Organ and all its presets, "jazz"
finds the one. A preset there is a thing of its own. Double-click it or drag it onto a track, a slot or a
group, and its sound loads with the preset already set, as one undo step. Presets can be starred and tagged
like anything else in the Library. They only show while you are searching, because there are a lot of them.

The search also looks at what each sound is, in the sentence its tip shows: "reverb" finds Plate, Spring and
Reverb and their presets, "guitar" finds Amp and Rotary.

## What comes with Signalbox

| Module | Presets |
| --- | --- |
| Clav | Funk clav, Nasal, Round neck, Sharp bridge, Muted, Driven, Soft and held, Harpsichord |
| Harpsichord | Eight and four, Single eight, Four foot alone, Lute stop, Full and bright, Soft quills, With touch, Old and clattery |
| Organ | Jazz, Gospel, Rock, Ballad, Whistle, Reggae bubble, Church, Bass pedals |
| Pipe Organ | Principal chorus, Full organ, Soft flute, Flutes 8 and 4, tremulant, Trumpet tune, Pedal bass, Bright and clear, Small chapel, dry, Cathedral |
| Piano | Grand, Bright grand, Soft upright, Felt piano, Bar-room, Ballad, Short and dry, One string |
| Electric Piano | Classic, Mellow, Bark, Bell ballad, Dry, Wide sway, Short clav-like |
| Bass | Acid, Square acid, Sub, Round, Pluck, Growl, Long slide |
| 808 Bass | Long 808, Clean sub, Distorted, Short and punchy, Kick drum, Sliding, Very long, Tom |
| Wobble | Wub, Slow yawn, Rolling sixteenths, Triplet growl, Snapping gate, Buzz saw, Sub with a shimmer, Free and slow, Still |
| Bass Guitar | Fingers, Picked, Motown thump, Bridge pickup growl, Deep and round, Palm muted pick, Rock, driven, Reggae, Long notes |
| Upright Bass | Walking bass, Gut strings, old record, Steel, long notes, Growling, Soft ballad, Rockabilly slap, All body, Dry, close microphone |
| Strings | Section, Slow pad, Bright ensemble, Solo line, Dark cellos, Glass |
| Simple Synth | Start, Soft pad, Pluck, Hollow lead, Brass, Fat bass, Squelch |
| Drone | Slow bed, Pure, Deep hum, Glass organ, Breath, Unsteady, Twenty second swell |
| Bells | Church bell, Clock tower, Carillon, Tubular chimes, Handbells, Glass, Singing bowl, Struck bowl |
| Mallets | Marimba, Soft marimba, Xylophone, Vibraphone, Motor vibraphone, Glockenspiel, Music box, Kalimba |
| FM | Start, Bell, Tubular, Electric bass, Slap bass, Clav, Brass, Glass pad, Buzz lead |
| Supersaw | Start, Trance lead, Pluck, Big chords, Slow swell, Hoover-ish, Dark pad, Bass, one voice wide, Thin and mono |
| Waves | Start, Glass pad, Opening pad, Snarl bass, Hollow lead, Reedy, Pluck, Slow sweep, Pure with a floor |
| Sync | Sync lead, Tearing, Talking, Rising, Hard pluck, Glass organ, Slow growl, Plain sine |
| Phase | Digital brass, Glass keys, Hollow lead, Snap bass, Opening pad, Thin reed, Bell tone, Pure tone |
| West Coast | Wooden pluck, Bongo, Metal bar, Growling drone, Hollow organ, Folded bass, Glass drops, Pure sine |
| Pulse | Warm pad, String machine, Round bass, Hollow lead, Thin reed, Brass stab, Slow sweep, Plucked keys |
| Harmonics | Glass voice, Hollow pipe, Octave stop, Talking, Opening up, Soft keys, Bright and even, Nearly a sine |
| Choir | Ah, Ooh pad, Boys' choir, Monks, Wandering vowels, Breathy and close, Solo voice, Ee lead |
| Guitar | Steel string, Nylon, By the bridge, Palm mute, Harp, Koto, Banjo, Twelve feet of wire |
| Sitar | Sitar, Tanpura drone, Dry lute, All sympathy, Hard and bright, Soft buzz, Tuned to D, Short and dry |
| Tanpura | Pa tuning, Ma tuning, Ni tuning, Slow and deep, Quick and bright, Soft, little buzz, Full bloom |
| Pizzicato | Violins, Violas, Cellos, Basses, One violin, Jazz bass, plucked, Big loose section, Tight and dry, Snap pizzicato, Soft and dark |
| Mandolin | Mandolin, No tremolo, Fast tremolo, at once, Slow Italian tremolo, Bouzouki, Twelve-string, Honky pair, Soft thumb, Dry and short |
| Slide Guitar | Lap steel, Hawaiian, Bottleneck blues, Country cry, Long slow slides, Clean, no scoop, Dirty and dark, Dobro |
| Electric Guitar | Clean, both pickups, Neck, warm, Bridge, bright, Palm muted chug, Crunch chords, Jazz box, Funk scratch, Long singing lead |
| Lead | Singing saw, Hollow square, Fifths, Octave whistle, Slow slide, Soft flute-like, Fat and wide apart, No vibrato, no glide |
| Synth Pluck | Pluck, Trance arp, Soft bell pluck, Tight sequence, Acid tick, Hollow marimba, Wide and long, Deep stab |
| Chip | Square lead, Thin lead, Nasal lead, Triangle bass, Major chord run, Minor chord run, Octave run, slow, Blip, Jump, Laser, Phasing pad, Noise hat, Noise snare, Explosion |
| Riser | Four bars up, Eight bars, slow build, One bar whoosh, Fall after the drop, Siren tone, Whistling wind, Two beats in, Throbbing build |
| Steel Pan | Tenor pan, Lead, bright, Double seconds, Bass pans, Rolled, for long notes, Slow roll, Soft sticks, Hammered |
| Kalimba | Thumb piano, Mbira with caps, Clean and round, Glassy, Hand on the holes, Slow waver, Short and woody, Long tines |
| Music Box | Music box, Lullaby, Old and worn, Jewellery box, Glass bells, Single teeth, Big case, Stops with the key |
| Timpani | Felt mallets, Wooden sticks, Soft and far away, Roll for held keys, Slow funeral roll, Middle of the head, Damped by hand, Long hall notes |
| Gong | Gong, Tam-tam, Soft boom, Opera gong, falling, Opera gong, rising, Singing bowl, Hard and clangy, Slow swell, Stopped by hand |
| Hand Drum | Congas, Bongos, Djembe, Tabla, singing, Tabla bass, bending, Muted congas, All slaps, Deep and round |
| Shakers | Maraca, Maracas there and back, Egg shaker, Cabasa, Tambourine, Tambourine roll, Sleigh bells, One small bell, Rain on a roof |
| Chimes | Bar chimes down, Bar chimes up, Slow shimmer, Quick flick, Wind chimes, Breeze, Three bells down, Pentatonic run, In the middle |
| Bow | Cello, Violin, Viola, warm, Double bass, bowed, Soft and far, Digging in, Fiddle, No vibrato, early music |
| Air | Air, Glass rim, Blown bottle, Wind in the wires, Surf, Whisper choir, Thin whistle, Breath hits |
| Weather | Wind, Gale, Draught under a door, Steady rain, Drizzle, Downpour in gusts, Surf, Small waves on a lake, Campfire, Embers |
| Glass | Wine glasses, Glass harmonica, Singing bowl, struck, Bowl, rubbed, Pure and still, Slow drift, Tapped glasses, Fast flutter |
| Flute | Flute, Recorder, Pan pipes, Ocarina, Tin whistle, Bamboo, slow breath, Breath pad, Plain and steady |
| Sax | Alto, Smoky tenor, Rock and roll tenor, Soprano, clear, Baritone honk, Section, no vibrato, Ballad alto, Soft and breathy |
| Woodwinds | Clarinet, Clarinet, soft and low, Bass clarinet, Oboe, English horn, Bassoon, Folk shawm, Klezmer clarinet, Chalumeau, breathy |
| Brass | Horn section, Trumpet, French horn, Trombones, Stabs, Slow swell, Muted trumpet, Growling, Synth brass |
| Reeds | Accordion, Musette, Bandoneon, Harmonica, Blues harp, Melodica, Harmonium, Reed organ, full, Bellows shake |

The bundled effects have them too:

| Effect | Presets |
| --- | --- |
| Auto Wah | Funk guitar, Quack, Slow and vocal, Bass bubble, Closes when loud |
| Wah | Pedal in the middle, Heel down, Toe down, Parked for a solo, Narrow and vocal, Wide and gentle, Bass wah, Clav funk, Half under the sound |
| Doubler | Double tracked, Tight double, Loose second take, Thicker, not wider, Wide guitars, Soft behind, Slap either side |
| Vibrato | Gentle, Singer, on long notes, Violin, Wide and slow, Nervous, Warped tape, Wide stereo, Seasick |
| Chorus | Classic, Subtle width, Thick, Fast shimmer, Mono wobble |
| Ensemble | String machine, Slow and deep, All shimmer, Gentle, under the sound, Electric piano, Organ swirl, Seasick, Thick and mono |
| Leveler | Hand on the fader, Voice, steady, Slow and gentle, Bass, even, Quiet takes up, Only a nudge, Quick catch |
| Compressor | Gentle glue, Vocal, Bass hold, Drum punch, Smash, mixed in, Catch the peaks |
| Crush | Old sampler, Eight bit, Game console, Ringing, Buzz, A little dirt |
| De-esser | Voice, Deep voice, Bright voice, Heavy, Tame the cymbals, Soften a harsh guitar |
| Multiband | Gentle glue, Tight lows, Tame the top, Voice forward, Drum bus, Loud master, Parallel squash |
| Rotary | Slow, Fast, Brake, Overdriven, Guitar swirl, Gentle keys, Mono cabinet |
| Exciter | Air, Presence, Open a dull voice, Wake an old sample, Crisp drums, Just a touch |
| Bass Enhancer | Heard on a phone, Small speakers only, Follow the bass line, 808 that carries, Kick with a knock, Headroom back, Just a touch |
| Body | Guitar box, Violin, Cello, Piano soundboard, Inside a drum, Tin can telephone, Cardboard box, Double bass, big, Ukulele, small |
| Clipper | Shave the peaks, Drum group, louder, Snare crack, Soft knee on a mix, Hard and flat, 808 into the red, Square it off |
| Plate | Vocal plate, Snare plate, Short splash, Long and dark, Bright shimmer, Drum room stand-in, Wash |
| Delay | Eighth ping pong, Dotted eighth, Quarter note, Slapback, Dub, Triplet shimmer, Doubler |
| Dehum | 50 Hz hum, 60 Hz hum, 50 Hz, hum only, 60 Hz, hum only, 50 Hz, buzz too, 60 Hz, buzz too, Wide and safe |
| Test Tone | 1 kHz at -18, Pink noise, Which side is which, Left only, Right only, Slow sweep, Tuning A, Low rumble check, White noise, quiet |
| Mid Side | As it came, Bass in the middle, Air on the sides, Wider, Narrower, Bring out the room, Hear the middle, Hear the sides |
| Align | Nothing, Flipped over, Microphone 34 cm nearer, Microphone a metre nearer, Top of the snare against the bottom, Pickup against the microphone, Nudged to the left, Nudged to the right, Wide by delay |
| Dehiss | Tape hiss, Guitar amp between notes, Gentle, Noisy preamp on a voice, Old cassette, Only the very top |
| Widen | Wider, Just a little, Mono synth, wide, Tight, for guitar, Roomy, Top only, All of it, bass too |
| Harmonic Tremolo | Brown amp, Slow throb, Fast shimmer, On the quarter, Eighths, wide, Barely there, Low split, for bass, Side to side |
| Tilt | Flat, A little brighter, A little darker, Open up, Warm and round, Thin, for behind a voice, Dark and far away, Telephone bright |
| Graphic EQ | Flat, Smile, Less boom, Less mud, Voice forward, Small speaker, Soft top, Air, Big low end |
| Dynamic EQ | Tame the harsh notes, Boom on some notes, Boxy when loud, Sibilance, Thump on the hard hits, Snap on the hard hits, Cymbals back when they wash, One ringing note |
| Duck Delay | Out of the way, Vocal throw, Lead trail, Quick answer, Long tail after, Slap, tucked under, Half ducked, Plain echo |
| Dub Echo | Dotted eighth dub, Snare throw, Runaway, Worn tape slap, Thin and far, Clean and steady, Triplet skank, All wet, for a send |
| Taps | Tresillo, Gallop behind the beat, Off beat skank, Swung pairs, Building up, Two slow answers, Scattered wide, Rain, Middle only |
| EQ | Flat, Rumble cut, Vocal presence, Warm, Bright, Telephone, Scoop the mids, Kick, thump and click |
| Filter | Low-pass, Slow sweep over four bars, Wobble on the quarter, Eighth note chop, Thin it out, Radio, Whistling peak |
| Flanger | Jet, Slow metal, Hollow, Fast warble, Thicken |
| Freeze | Hold the chord, Slow pad underneath, Stop on a moment, Buzzing drone, Long wash |
| Grains | Clean echo, Cloud, Shimmer, Backwards, Half and half, Sinking, Stutter, Fifths climbing, Smear, all wet |
| Amp | Clean, Edge of breakup, Crunch, Roar, Scooped metal, Jazz box, Bass amp, Dirty organ, Straight to the desk |
| Gate | Quiet the gaps, Tight drum, Turn down, not off, Chop the tail |
| Expander | Gentle, Breaths between words, Spill in a tom microphone, Hiss under a guitar, Room out of a snare, Nearly a gate, Only a little |
| Swell | Volume pedal, Bowed, Just the pick off, Slow pad from chords, Half swell, Only after a gap |
| Fuzz | Wall of fuzz, Octave up, Dying battery, Dark and thick, Thin rasp, Just a little hair, Synth shredder |
| Fold | Glass, Just rounded, Bell tones from a sine, Leaning, Torn, Dark growl, A little on top |
| Overdrive | Warm it up, Crunch, Fuzz, Bright edge, Bass grit, Dark and heavy |
| Phaser | Slow sweep, Deep and ringing, Fast swirl, Barely there, Low growl |
| Pitch Shifter | Fifth above, Octave up, Octave down, Two octaves down, Doubler, Climbing octaves, Sinking fifths, Chipmunk |
| Resonator | Major chord on drums, Minor, long, Open fifths, Deep octaves, Glass, Short and tuned, Seventh, strings only, Dark drone |
| Shimmer | Halo, Cathedral organ, Open fifths, Floor underneath, Just a glint, Dark and slow, Plain reverb, All wet, for a send |
| Crystals | Octaves up, Fifths up, Sinking, Fast sparkle, Slow staircase, Semitone creep, Falling by steps, Wide and bright, One answer, an octave up |
| Spring | Amp tank, Surf, Dub snare, Short and dark, Tight slap, Long drip, All wet, for a send |
| Pump | Four on the floor, Deep house pad, Just a nudge, Offbeat bass, Eighth note throb, Slow breath, every bar, Sixteenth flutter |
| Reverb | Small room, Hall, Plate, Cathedral, Dark and long, Drum room, All wet, for a send |
| Ring Mod | Bell, Robot voice, Tremolo, Shimmer, Slow beating, Metal, shifted up, Sinking, Wide clang |
| Stutter | Sixteenths, Eighths, Buzz, Triplets, fading, Chopped, Backward eighths, Echo out, Under the band |
| Tape | Light, Warm, Worn cassette, Hot, Wobble only |
| Transient | Punch, Tight, Punch and tight, Soften, Bring up the room |
| Drum Bus | A little glue, Punchy kit, Fat and low, 808 under the kick, Crunchy top, Smashed room, Soft and round, Tight and dry, Clean |
| Voice Strip | Start here, Spoken word, Lead vocal, Soft and close, Thin voice, more body, Boomy room, cleaned up, Backing vocals, Podcast, phone guest, Nothing |
| Mix Bus | A little glue, Louder, Loud, As loud as it goes, Brighter and wider, Warm and close, Check in mono, Only the ceiling, Quiet master, lots of room |
| Tremolo | Eighths, Slow swell, Chopper, Triplet throb, Auto-pan, Fast pan, Amp tremolo |
| Vowel | Ah, Talk box, Wow on the bar, Yoy yoy, every quarter, Small radio voice, Giant, Gentle colour, Slow drift, free |
| Tune | In key, gently, Robot, Just a helping hand, Follow the chords, Every semitone, Harmony a third up, Octave below, in tune |
| Harmony | A third above, Third and fifth, A third below, A sixth below, Fifth and octave, Octave below, Robot choir, Only the harmony |
| Frequency Shifter | Nothing moved, Slow beating, Wide and drifting, Hollow, Barber pole up, Barber pole down, Bell from a chord, Clang, Sinking, Robot radio |
| Sub | Octave below, Weight under a bass, Bass player for a guitar, Floor under a kick, Two octaves down, Organ pedal, Buzzing octaver, Only the sub |
| Chop | Trance pad, Gallop, Offbeat pump, Tresillo, Fast stutter, Ping-pong chop, Roll into the next bar, Half down, broken |
| DJ Filter | Off, ready to sweep, Under water, Next room, Thin, before the drop, Telephone hiss, Whistling sweep, Smooth, no ring |
| Step Filter | Zigzag, Bubbling chord, Opening over the bar, High and low, Tresillo on a loop, Acid steps, Fast ripple, Falling, half mixed |
| Gated Room | Big snare, Stadium toms, Short crack, Dark thud, Only the hard hits, Slow close, Room only |
| Room | Living room, Vocal booth, Tiled bathroom, Studio live room, Small hall, Drums in a garage, Just a hint, Hard slap, All room, for a send |
| Reverse | A beat backwards, Only backwards, Swells, Backwards eighths, Round and round, Wide, Whole bar, Ghost behind |
| Brake | Tape stop, Record brought to a halt, Quick drop, Long wind down, Hiccup, Slow start |
| Vinyl | Played a few times, Lo-fi beat, Found in the attic, Clean pressing, Warped, Crackle only, Seven inch single |
| Erode | A little dirt, Dusty hats, Worn tape edge, Bad connection, Metal buzz, Fizz on top, Whistling band, Torn |
| Radio | Telephone, Transistor radio, Megaphone, Intercom, Far station, Laptop speaker, Next room, Half and half |
| Vocoder | Robot, Clear words, Smooth choir, Small and bright, Giant, Whisper, Under the track |

## Where they are kept

**Presets that come with a module** sit in one file beside it with the same name: for `organ.dsp` that is
`organ.presets.json`. Whoever writes a module ships its sounds this way, in the modules folder or inside an
extension:

```json
{
  "format": "signalbox-presets",
  "presets": [
    { "name": "Jazz", "values": { "drawbar 16": 8, "drawbar 8": 8, "percussion": 0.7, "rotary": 1 } },
    { "name": "As it starts", "values": {} }
  ]
}
```

`values` maps parameter ids (what `mixer.parameters` lists) to numbers. Ids the module does not have are
skipped and values outside a parameter's range are brought inside it, so a preset file written for an older
version of a module still loads.

**Presets you save** are one file each in `~/.signalbox/presets/MODULE/NAME.json`, where MODULE is the
module's file name without its ending (`organ`). A saved preset with the same name as one of the module's own
is shown in its place; the module's file is never changed. A preset's name is also its file's name, so it
cannot hold `/ \ : * ? " < > |`.

## From a program

| Call | Does |
| --- | --- |
| `mixer.presets {strip, slot}` | Lists the presets (`name`, `source`: `module` or `user`, and `current: true` on the one the parameters sit on now) and says whether the slot can save any (`canSave`) |
| `mixer.applyPreset {strip, slot, name, amount}` | Sets the parameters, one undo step; answers how many values the module took. With `amount` under 1 every knob goes only that part of the way from where it is to the preset |
| `mixer.stepPreset {strip, slot, by}` | Applies the next preset (or the previous with `by` -1) from the one the sound is on, round the ends of the list; one undo step. For a controller's button or a key |
| `mixer.savePreset {strip, slot, name}` | Writes the current values to the presets folder |
| `mixer.removePreset {strip, slot, name}` | Moves one of your own presets to `~/.signalbox/removed` |
| `mixer.resetParameters {strip, slot}` | Puts every parameter back to its default, one undo step. Works for any device with parameters, plugins and built-ins included |
| `mixer.varyParameters {strip, slot, amount, seed}` | Moves every knob a random way by at most `amount` of its travel (default 0.15), one undo step. Switches, lists and the loudness knobs (volume, level, gain, output, mix) stay where they are. The same `seed` gives the same moves |

```sh
signalbox mixer presets t2 0
signalbox mixer apply-preset t2 0 Gospel
signalbox mixer step-preset t2 0
```

A slot that holds something other than a module file (a built-in, a plugin, Faust code typed in) lists no
presets and cannot save one.

A module loads in the background, but a program does not have to wait for it: `slots.set` followed at once
by `mixer.applyPreset` works. The values are kept with the slot and are there when the module arrives.

```sh
signalbox slots set t2 0 faust --path modules/instruments/organ.dsp
signalbox mixer apply-preset t2 0 Jazz
```

## Presets for MIDI effects

MIDI effects, the ones in front of a track's instrument, keep presets the same way. Open the **...** menu on
a MIDI effect's card in the Devices view and choose **Presets**: the effect's own are listed with a tick on
the one it is on, **Save preset...** keeps the settings as they are under a name, and **Remove** takes one
of your own away. Choosing a preset is one undo step.

| Effect | Presets |
| --- | --- |
| Arpeggiator | Up in sixteenths, Up and down, two octaves, Slow thumb, Triplet rise, Sparkle, Pulsing chord, Swung and short, Latched, as played, From the outside in |
| Chord | Major, Minor, Power chord, Octaves, Triads of the key, Sevenths of the key, Minor seventh, first inversion, Sus4 |
| Scale | C major, A minor, D dorian, Blues in E, Black keys, The clock's key, The chord of the moment, The clock's key, others left out |
| Note length | Eighths, Short stabs, Quarter notes, Whole bars |
| Note echo (MIDI effects pack) | Three eighths, Dotted eighths, fading, Rising fifths, Falling octaves, One answer, a beat later, Triplet tumble |
| Ratchet (pack) | Doubles, Triplet threes, Buzz roll, Now and then, Eighths, dying away |
| Velocity (pack) | As played, Soft touch, Even, Loose hands, Hard |
| Strum (pack) | Strum up, Quick flick, Slow harp, Down, Up, then down |
| Lay back (pack) | A little behind, Dragging backbeat, Loose hands, Sloppy on purpose, On time |
| Euclid (pack) | Tresillo, Cinquillo, Bossa nova, Bell, seven over twelve, Four on the floor, Off beats, Five over thirteen, Fast and tight |
| Accent (pack) | On the beat, Backbeat, Offbeat eighths, Six eight lilt, Threes over fours, Downbeat only, Ghost the rest |
| Swing (pack) | Light swing, Straight, Triplet swing, Hard shuffle, Sixteenths, a touch, Sixteenths, drum machine, Sixteenths, triplet |
| In key (pack) | A third above, A third below, A sixth below, Thirds and fifths, A tenth above, Octaves, Only the harmony, Fourths, both ways |
| Legato (pack) | Joined up, Glide every note, End to end, no overlap, Long pedal notes, Short breath |
| Pedal (pack) | Root underneath, Deep root, Soft, an octave up, Drone on D, Drone on A, High shimmer on the root |
| Mirror (pack) | Upside down around D, Upside down, in the key, With the notes played, Both, in the key, Around middle C, Around a low D |
| Bounce (pack) | Dropped ball, Ping pong ball, Heavy ball, Coin spinning down, One late knock, Flam |
| Trill (pack) | Trill, Fast trill, From the note above, Mordent below, Tremolo in thirds, Octave shake, Slow rocking fifth |
| Grace (pack) | From below, From above, Scoop into the phrase, Piper's cut, Quick flick, Slow lean, From a third below |
| Voices (pack) | Four voices, Six voices, Eight voices, Two voices, keep the bass, Three voices, keep the top, First four keys only, Sixteen, to spare the computer |
| Run (pack) | Run up to it, Harp sweep, Two-note lead in, Only when joined, Slow walk, Triplet run, Light flourish |

Where they are kept:

- A **WebAssembly MIDI effect** brings its presets in a `NAME.presets.json` beside its `.wasm` file, in the
  format above. `values` maps the ids of its parameters (what `midifx.list` shows) to numbers.
- The **built-in effects** have no file of their own, so theirs are in the modules that come with Signalbox:
  `modules/midi-effects/arpeggiator.presets.json`, `chord.presets.json`, `scale.presets.json` and
  `note-length.presets.json`.
- **Presets you save** go to `~/.signalbox/presets/midi-effects/EFFECT/NAME.json`, apart from the presets of
  sounds, so an effect and a sound with the same name do not share a folder.
- A **plugin** used as a MIDI effect keeps its own presets; it lists none here and cannot save one.

| Call | Does |
| --- | --- |
| `midifx.presets {track, index}` | Lists the presets (`name`, `source`, `current: true` on the one the effect is on) and says whether it can save any (`canSave`) |
| `midifx.applyPreset {track, index, name}` | Sets the parameters the preset names and puts the rest back to how they start, one undo step; answers how many values the effect took |
| `midifx.savePreset {track, index, name}` | Writes the current values to the presets folder |
| `midifx.removePreset {track, index, name}` | Moves one of your own presets to `~/.signalbox/removed` |

```sh
signalbox midifx add t2 builtin --name arpeggiator
signalbox midifx presets t2 0
signalbox midifx apply-preset t2 0 Sparkle
```

## For people changing the code

`Session::setMidiEffectParameters` sets several of a MIDI effect's parameters as one undo step, and
`midiEffectModule` in `server/src/ApiHostPresets.cpp` says which file an effect's presets hang on.


`api::currentPreset(presets, parameters)` in `ApiHost.h` is the one place that decides which preset a sound is on;
`mixer.presets` and the device cards both ask it.

`Session::setParameters` (engine) sets a preset's values as one undo step. The calls live in
`server/src/ApiHostPresets.cpp`; the app's menu (`MainComponent::addModulePresetItems`) uses the same calls.
`api::modulePresets` lists a module file's presets for anyone who needs them without a slot; the Library uses
it to make a `LibraryItem` of each preset (`LibraryItem::presetOf`), and a drop of one goes through
`Session::pasteDevice` so the sound and its values arrive as one step.
Tests: `tests/contract/presets.test.mjs`, the engine test "a preset sets several parameters as one undo
step", and the modules test that checks every `.presets.json` beside a bundled module against the module's
real parameters.
