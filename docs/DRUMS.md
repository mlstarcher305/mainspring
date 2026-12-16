# Drums: the drum machine, pads and step sequencer

Signalbox has a built-in drum machine. It is an instrument (slot kind
`drums`) that holds pads, and every pad plays either a synthesized drum
voice or a sample. Load it on any MIDI track from the instrument menu
(Drum Machine > a kit) or from Library > Instruments, like any other
instrument or plugin. Its pads and step sequencer are the instrument's own
window, like a plugin's editor: double-click its card in Devices, click the
card's window button, or press K (View > Instrument Window) for the selected
track.

Track > New Drum Track (Cmd-Shift-D) adds a **trigger track** with the
Drum Machine (Boom kit) and shows it in Devices.

## Trigger tracks

A trigger track (bundled kind `trigger`) holds MIDI like a MIDI track, but
its editor shows one named lane per trigger instead of piano keys: hits,
velocity and length, nothing else. The lanes come from the instrument when
it names its notes (the Drum Machine's pads, coloured like the pads), from
triggers you add (right-click a lane name: add, rename, remove) and from
any other note the clip plays. They run from the lowest note at the top to
the highest. Drag a lane's name up or down to put the lanes in your own
order; the project keeps it per track (ui JSON `"laneOrder": {track:
[note, ...]}`), new lanes slot in by note, and right-click a lane name >
Sort lanes by note goes back to low to high. The track is not
tied to drums: swap in any instrument or plugin and name its notes, and
later the same lanes can fire light cues or OSC. The Lanes button in the
piano roll switches between lanes and piano keys on any track.

Projects saved with the earlier drum tracks (a MIDI track playing the
starter Faust drums) open as trigger tracks with the Drum Machine; the
same General MIDI notes play the same drums.

## Starting from a stock beat

Right-click an empty part of a drum track's lane and choose **Add a beat here**: Four on the floor, Backbeat,
Half-time, Boom bap, Shuffle, Breakbeat, Trap, Bossa nova, One drop, Disco, Dembow, Motown, Two-step,
Twelve-eight or Ride swing. A one-bar clip with that beat lands on
the bar clicked, or fills the time selection when there is one, looping the bar. Under the beats are four one-bar fills (a snare roll, a tom run, a
build-up, and a beat with a fill on its last beat) for the bar before a new section. A marker's menu has the
same four under **Add a drum fill before this section**, which puts the fill in the bar before that marker. A drum clip's own menu has **Change the beat to** with the same
list: the clip keeps its place and length and plays the other beat, in one undo step, which is the quick way
to try beats under a song. The beat is a
[pattern clip](PATTERNS.md): open it and Tools > Write as pattern text shows it as a line of text
(`bd ~ [bd bd] ~, ~ sn ~ sn, hh*8`) to change, or edit the hits in the lanes like any clip. The beats use the
General MIDI drum notes, so they play on every kit. The menu is on trigger tracks and on MIDI tracks that hold
the Drum Machine. The list is `engine/include/signalbox/StarterBeats.h`; from the API, `clips.addMidi` and
then `clips.setPattern` with a text of your own do the same.

**A fill every** (2, 4 or 8 bars), on the menu of a drum clip that is written as a pattern, makes the clip
play one of the four fills in place of its beat in every second, fourth or eighth bar, so a long loop stops
sounding like one bar on repeat. **No fills** takes it out again. The clip's text shows how: the beat and the
fill become turns, `<[beat] [beat] [beat] [fill]>`, one of them each bar. Fills are counted from the clip's
start, so start the clip on the first bar of a section and the fill lands on the section's last bar. Choosing
another beat under **Change the beat to** keeps the fill and how often it plays. From the
API, send the same text with `clips.setPattern`.

The four fills are written again for bars that are not in four. On a clock in 3/4, 5/4, 6/8, 7/8 or 12/8 every menu
that writes a fill (**Add a beat here**, **Change the beat to**, **A fill every**, and **Add a drum fill**
on a marker) writes the one for that meter: three beats long in a waltz, in triplets in a slow blues.

The beats themselves are counted in four, except Waltz (three beats, for 3/4), Five four (for 5/4), Six eight
(for 6/8), Seven eight (for 7/8) and Twelve-eight and Slow blues (for 12/8). **Add a beat here** and **Change the beat to** grey out the beats
that are counted another way than the bar they would go in, so a clock in 6/8 offers Six eight and the
fills, and a bar in four offers everything but those six.

## A count-in

**Start the song with a count-in**, on the timeline's right-click menu, puts one bar or two in front of
the song and writes a clip named Count-in on the first drum track: rim clicks on every beat for **One bar**,
and for **Two bars** a click on every other beat and then on every beat ("one, two, one two three four").
Everything else (clips, markers, chords, key changes, automation) moves later by that much, so nothing else
changes. The clip is an
ordinary pattern clip (`rim*4` in 4/4): edit its text, mute it or delete it. The clicks are the meter's own
beats: three in 3/4, seven eighths in 7/8, the four dotted beats of 12/8. In 6/8 one bar counts the six
eighths, and two bars count the two dotted beats and then the eighths. It is one undo step, and it is
refused when the clock has no drum track.

```js
await sb.clips.addCountIn({ clock: 'A', bars: 2 });   // returns {clock, track, clip}
```

With `bars: 2` the count is "one, two, one two three four": every other beat in the first bar and every
beat in the second.

## The Drum Machine window

- **Pads** (left): a 4 by 4 grid, pad 1 at the bottom left like most
  hardware. Click to play (higher on the pad is harder). Keys `1234`,
  `QWER`, `ASDF` and `ZXCV` play the rows from the top. Drag WAV files from
  the Library or the Finder onto a pad to load them; several files fill the
  pads in order. Right-click a pad for its voice, choke group, note and the
  rest. Banks A to H hold 16 pads each (`+` adds one).
- **Steps** (right): one row per pad of the bank, one column per step, one
  page per bar. Click to set a step, drag to paint, Shift-click for an
  accent, Alt-click to cycle its chance (100, 75, 50, 25 %). The lane under
  the grid sets the selected row's velocity or chance per step. Bars and
  steps per bar (8, 12, 16, 24, 32) are set in the header, Swing sets the
  track's 1/16 swing.
- **The same clip as the piano roll.** The steps write the notes of a MIDI
  clip on the track (the pattern menu lists the clips, or makes a new 1, 2
  or 4 bar one). The Piano roll button opens that clip in the piano roll;
  edits in either show up in the other.
- **Loop** loops the transport over the pattern's clip and plays it, so the
  machine cycles while you tweak pads, steps or the clip in the piano roll.
  **Follow** turns the page with the playhead.
- **Pad editor** (bottom): what the pad plays (synth voice and character,
  or a sample), choke group, MIDI note, one shot or gate, and ten knobs:
  tune, decay, tone, snap, noise, drive, pan, level, velocity (how much
  velocity changes the level) and start (sample start). The knobs are the
  rack's parameters (`pN.tune` and so on), so they automate and MIDI-learn.

## Voices and kits

Eighteen synth voices: kick, snare, rim, clap, closed hat, pedal hat, open
hat, low/mid/high tom, cowbell, shaker, crash, ride, clave, conga,
tambourine and zap. Each can be voiced in five characters, which follow the
broad families of classic drum machines:

| Character | Sound |
| --- | --- |
| analog | deep, round, long (early-80s analog machines) |
| punch | harder, clicky kick, brighter snare (late-80s house and techno) |
| tight | short and thin (small analog boxes) |
| digital | short, clean, 8-bit edge (early sampling machines) |
| vintage | soft, woody, hissy (1970s preset rhythm boxes) |

Built-in kits: Boom (analog), Punch, Tiny (tight), Pixel (digital), Parlour
(vintage), Hybrid, and Empty pads. All voices are our own synthesis; no
samples or panel art from any hardware are used.

Every kit lays pads out on the General MIDI drum notes (kick 36, snare 38,
closed hat 42 ...), so MIDI from any controller or file plays the right
drums. The three hats share choke group 1.

Kits save as JSON (`format: "signalbox-drums"`) into
`~/.signalbox/drum-kits/` from the Kit menu, which also loads a folder of
samples as a kit.

## API

`drums.get`, `drums.set` (a preset, a folder or a whole kit),
`drums.setPad`, `drums.hit`, `drums.lights` and `drums.catalog`, plus the
`drums.pads` event. See [the API reference](api/reference.md).

Each pad in the API carries its place on a 4 by 4 grid (`bank`, `row` with
0 at the bottom, `column`), its `note`, `name`, `colour` and a `light`
(`empty`, `ready`, `playing`, `muted` or `error`). `drums.pads` sends only
the pads whose light changed, so a hardware pad controller (or a web page,
or an OSC device) can mirror the pads and light them without polling:
subscribe to `drums.pads`, send `drums.hit` when a pad is struck.

Notes in clips have a `chance` (0 to 1): the probability that the note
plays each time the clip passes it.

## Effects on one pad

A pad can have effects of its own: up to eight, in order. Only that pad's
sound goes through them, after its pan and level and before it joins the
other pads and the rack's volume. So the snare can have a reverb and the kick
a compressor while both stay on one track.

In the Drum Machine window, right-click a pad and choose **Effects on this
pad**: add an effect (the same choice as for a rack: plugin effects, Faust and
WebAssembly effects), open one's settings, move it up, or remove it. A pad
with effects shows "fx" beside its name in the step grid.

Over the API a pad's `effects` is a list of what `slots.set` would load, and
`drums.setPad` replaces the list:

```json
{"method": "drums.setPad", "params": {"track": "drums", "pad": 1,
  "change": {"effects": [{"kind": "faust", "path": "modules/effects/reverb.dsp"},
                          {"kind": "builtin", "name": "tuner"}]}}}
```

- The parameters of effect K on pad N (both from 1) are parameters of the drum
  rack's slot, with ids `pN.fxK.<id>` (`p2.fx1.mix`). They come after every
  pad's own in `mixer.parameters`; set them with `mixer.setParameter`, automate
  them, MIDI-learn them or pin them to the mix strip like any other.
- An effect that stays in the list when the kit changes is kept loaded with its
  values and its sound; so is one that moves up because the one before it was
  removed. Changing a pad's voice keeps its effects. Two identical effects on
  one pad can't be told apart when one is removed, and values follow the place
  (`fx1`, `fx2`), so set them again after reordering.
- The effects go on running after the pad's sound ends, until three seconds
  have passed with nothing going in or coming out, so echoes and reverbs ring
  out. Choke groups stop the pad's sound, not what is already in its effects.
- Only audio effects load: an instrument, a MIDI effect or a drum rack on a
  pad is left out, and the pad's `error` says which effect and why (the pad
  still plays). Each effect passes the same checks as a slot (file paths only
  from programs on this computer, CLAP by path never from an extension).
- An effect's latency is not compensated inside the rack, and effects on a pad
  take no sidechain key.
- A kit file saved from the kit menu carries its pads' effects.

## Not yet

- Controller profiles that light Launchpad-, Push- or MPC-style pads over
  MIDI directly from the app. Today a controller is driven through the API
  (`drums.pads` and `drums.hit`).
