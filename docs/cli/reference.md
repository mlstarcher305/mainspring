<!-- Generated from api/signalbox.openrpc.json by tools/apigen (gen-cli.mjs). Do not edit: change the schema and run npm run generate. -->

# signalbox command reference

Every API method as a command (API 0.1.0). Required parameters are positional, in the order shown; optional ones are flags. Lists and objects are JSON (or `@file.json`, or `-` for stdin). Output is JSON unless you pass `--human`. See [the CLI guide](../guides/command-line.md) for options, exit codes and the extra commands (`watch`, `call`, `eval`, `run`, `ext new`, `ext logs`, `project diff`, `project merge`, `daemon`, `render`, `mcp`).

## session

### signalbox session hello

Identify the server and list what it can do.

```
signalbox session hello [--client <string>]
```

- `--client` (string): A short name for your program, shown in Signalbox's log.

Example, say hello:

```sh
signalbox session hello --client my-script
```

## transport

### signalbox transport play

Start playback.

```
signalbox transport play
```

Example, play:

```sh
signalbox transport play
```

### signalbox transport stop

Stop playback and return to the start.

```
signalbox transport stop
```

Example, stop:

```sh
signalbox transport stop
```

### signalbox transport get

Read the transport state.

```
signalbox transport get
```

Example, read the transport:

```sh
signalbox transport get
```

### signalbox transport record

Start or stop recording.

```
signalbox transport record <on>
```

- `<on>` (boolean): True to record into every armed track, false to stop recording and keep playing.

Example, record:

```sh
signalbox transport record true
```

### signalbox transport locate

Move the playhead.

```
signalbox transport locate <seconds>
```

- `<seconds>` (number): Where to go, in seconds from the start of the timeline.

Example, go to 2 seconds:

```sh
signalbox transport locate 2
```

### signalbox transport set-loop

Turn the loop on or off and set its range.

```
signalbox transport set-loop <enabled> [--start-seconds <number>] [--end-seconds <number>]
```

- `<enabled>` (boolean): True to loop.
- `--start-seconds` (number): Loop start in seconds. Defaults to the current loop start.
- `--end-seconds` (number): Loop end in seconds; must be after the start. Defaults to the current loop end.

Example, loop the first 4 seconds:

```sh
signalbox transport set-loop true --start-seconds 0 --end-seconds 4
```

### signalbox transport set-punch

Turn punch in/out on or off and set its range.

```
signalbox transport set-punch <enabled> [--in-seconds <number>] [--out-seconds <number>]
```

- `<enabled>` (boolean): True to punch.
- `--in-seconds` (number): Where recording starts, in seconds. Defaults to the current punch-in point.
- `--out-seconds` (number): Where recording ends, in seconds; must be after inSeconds. Defaults to the current punch-out point.

Example, record only bars 3 and 4 (at 120 BPM):

```sh
signalbox transport set-punch true --in-seconds 4 --out-seconds 8
```

### signalbox transport set-count-in

Set how many bars are counted in before recording.

```
signalbox transport set-count-in <bars>
```

- `<bars>` (integer): Bars to count, 0 to 8; 0 turns the count-in off.

Example, count one bar in:

```sh
signalbox transport set-count-in 1
```

### signalbox transport set-metronome

Turn the metronome on or off, and say where it clicks.

```
signalbox transport set-metronome <on> [--output <integer>] [--level-db <number>] [--clock <string>]
```

- `<on>` (boolean): True to click.
- `--output` (integer): The left output of the pair to click on: 1, 3, 5 and so on.
- `--level-db` (number): The click's level in dB, -60 to 12. 0 is the usual level.
- `--clock` (string): The clock the metronome follows.

Example, metronome on:

```sh
signalbox transport set-metronome true
```

## clocks

### signalbox clocks list

List every clock with its tempo, meter, link and position.

```
signalbox clocks list
```

Example, list clocks:

```sh
signalbox clocks list
```

### signalbox clocks get

Read one clock.

```
signalbox clocks get <clock>
```

- `<clock>` (string): The clock's id.

Example, read clock a:

```sh
signalbox clocks get a
```

### signalbox clocks add

Add a clock.

```
signalbox clocks add [--bpm <number>] [--numerator <integer>] [--denominator <integer>] [--id <string>]
```

- `--bpm` (number): Starting tempo. Default 120.
- `--numerator` (integer): Beats per bar. Default 4.
- `--denominator` (1 | 2 | 4 | 8 | 16 | 32): Beat unit. Default 4.
- `--id` (string): The id you want. If it is taken or left out, Signalbox picks one.

Example, add a 5/4 clock at 100 BPM:

```sh
signalbox clocks add --bpm 100 --numerator 5 --denominator 4 --id c
```

### signalbox clocks set-tempo

Change a clock's tempo.

```
signalbox clocks set-tempo <clock> <bpm>
```

- `<clock>` (string): The clock's id.
- `<bpm>` (number): Quarter notes per minute.

Example, set clock a to 132 BPM:

```sh
signalbox clocks set-tempo a 132
```

### signalbox clocks set-meter

Change a clock's meter.

```
signalbox clocks set-meter <clock> <numerator> <denominator>
```

- `<clock>` (string): The clock's id.
- `<numerator>` (integer): Beats per bar.
- `<denominator>` (1 | 2 | 4 | 8 | 16 | 32): The note value of one beat: 4 for quarters, 8 for eighths.

Example, put clock b in 5/8:

```sh
signalbox clocks set-meter b 5 8
```

### signalbox clocks set-key

Set or clear the key of a clock.

```
signalbox clocks set-key <clock> [--root <integer>] [--scale <string>]
```

- `<clock>` (string): The clock's id.
- `--root` (integer): The root note: 0 is C, 1 is C sharp, up to 11 for B. Ignored when the key is cleared.
- `--scale` ("major" | "minor" | "dorian" | "phrygian" | "lydian" | "mixolydian" | "harmonicMinor" | "majorPentatonic" | "minorPentatonic" | "blues" | "wholeTone" | "chromatic" | "melodicMinor" | "locrian"): The scale. Without it the clock has no key.

Example, put clock a in D minor:

```sh
signalbox clocks set-key a --root 2 --scale minor
```

### signalbox clocks key-chords

List the chords a clock's key offers: one on each step of its scale.

```
signalbox clocks key-chords <clock> [--at <number>] [--sevenths]
```

- `<clock>` (string): The clock's id.
- `--at` (number): The quarter of the clock whose key is meant, for a clock with key changes. Default 0.
- `--sevenths` (boolean): Four-note chords in place of triads. Default false.

Example, the chords of D minor:

```sh
signalbox clocks key-chords a
```

### signalbox clocks progressions

List stock chord progressions spelled in a clock's key.

```
signalbox clocks progressions <clock> [--at <number>]
```

- `<clock>` (string): The clock's id.
- `--at` (number): The quarter of the clock whose key is meant, for a clock with key changes. Default 0.

Example, in A minor:

```sh
signalbox clocks progressions a
```

### signalbox clocks chord-numerals

Read a clock's chords as Roman numerals in its key.

```
signalbox clocks chord-numerals <clock>
```

- `<clock>` (string): The clock's id.

Example, four chords in C major:

```sh
signalbox clocks chord-numerals a
```

### signalbox clocks chord-chart

Read the song's chords as a chart: sections, bars and bar lines.

```
signalbox clocks chord-chart <clock> [--numerals]
```

- `<clock>` (string): The clock's id.
- `--numerals` (boolean): Write each chord by its place in the key instead of by name. Default false.

Example, eight bars in C major:

```sh
signalbox clocks chord-chart a
```

### signalbox clocks write-chart

Write a whole chord chart: rows of chords and the names of the sections.

```
signalbox clocks write-chart <clock> <text> [--at <number>]
```

- `<clock>` (string): The clock's id.
- `<text>` (string): The chart, a row or a section name per line.
- `--at` (number): The quarter of the clock where the first bar starts. Default 0.

Example, a verse and a chorus:

```sh
signalbox clocks write-chart a 'Verse
| C | % | F G | G7 |

Chorus
| Am | F | C | G |'
```

### signalbox clocks set-tuning

Set or clear the tuning of a clock.

```
signalbox clocks set-tuning <clock> [--preset <string>] [--cents <json>] [--scala <string>] [--root <integer>] [--a4 <number>] [--kbm <string>] [--keys <json>] [--keys-octave <integer>] [--first-key <integer>] [--last-key <integer>] [--name <string>]
```

- `<clock>` (string): The clock's id.
- `--preset` (string): The id of a tuning from clocks.tunings, such as just, meantone, 19equal or bohlen-pierce.
- `--cents` (json): The steps of one period above the root, in cents, rising; the last is the period. [100, 200, ... 1200] is twelve equal steps.
- `--scala` (string): The text of a Scala scale file (.scl).
- `--root` (integer): The key that keeps its usual pitch; the tuning is laid out from it in both directions. 60 is middle C, 69 is the A at 440 Hz.
- `--a4` (number): Concert pitch: what the A above middle C sounds at, in Hz. Every key moves with it.
- `--kbm` (string): The text of a Scala keyboard mapping (.kbm), to go with the scale: the key it starts on becomes `root`, its reference key and frequency set `a4`, its first and last key become `firstKey` and `lastKey`, and a map that skips or reorders keys becomes `keys` and `keysOctave`.
- `--keys` (json): A keyboard map: for each key of a round starting at `root`, the note of the scale it plays (0 is the root's own note), or -1 for a key that stays silent. After the last entry the map starts again `keysOctave` notes higher. Not together with `kbm`.
- `--keys-octave` (integer): How many notes of the scale higher each round of `keys` starts. Left out, one period of the scale (12 without a scale).
- `--first-key` (integer): The lowest key that plays; the keys below it stay silent.
- `--last-key` (integer): The highest key that plays; the keys above it stay silent.
- `--name` (string): A name to show for `cents`. A preset is shown by its own name and a Scala file by its description.

Example, put clock a in quarter tones around A 440:

```sh
signalbox clocks set-tuning a --preset 24equal --root 69
```

### signalbox clocks tunings

List the tunings that come with Signalbox.

```
signalbox clocks tunings
```

Example, just intonation comes first:

```sh
signalbox clocks tunings
```

### signalbox clocks set-key-changes

Set the key changes along a clock.

```
signalbox clocks set-key-changes <clock> <changes>
```

- `<clock>` (string): The clock's id.
- `<changes>` (json): The key changes, in any order.

Example, go up a tone at bar 9 of clock a:

```sh
signalbox clocks set-key-changes a '[{"at":32,"root":2,"scale":"major"}]'
```

### signalbox clocks set-chords

Set the chords along a clock.

```
signalbox clocks set-chords <clock> <chords>
```

- `<clock>` (string): The clock's id.
- `<chords>` (json): Every chord along the clock.

Example, four bars: C, A minor, F major seventh, G seventh:

```sh
signalbox clocks set-chords a '[{"at":0,"root":0,"type":"maj"},{"at":4,"root":9,"type":"min"},{"at":8,"root":5,"type":"maj7"},{"at":12,"root":7,"type":"7"}]'
```

### signalbox clocks colour-chords

Make a clock's chords plainer or richer: triads, sevenths or ninths.

```
signalbox clocks colour-chords <clock> [--colour <string>] [--from <number>] [--to <number>]
```

- `<clock>` (string): The clock's id.
- `--colour` ("triads" | "sevenths" | "ninths"): `triads`, `sevenths` (the default) or `ninths`.
- `--from` (number): The quarter the change starts at. Default 0.
- `--to` (number): The quarter it stops before. Default: the end.

Example, c G Am F with the sevenths of C major:

```sh
signalbox clocks colour-chords a
```

### signalbox clocks step-bass

Put thirds and fifths in the bass where that makes the bass line move by step.

```
signalbox clocks step-bass <clock> [--roots] [--from <number>] [--to <number>]
```

- `<clock>` (string): The clock's id.
- `--roots` (boolean): True to take the bass notes away instead. Default false.
- `--from` (number): The quarter the change starts at. Default 0.
- `--to` (number): The quarter it stops before. Default: the end.

Example, c G Am F with the bass walking down:

```sh
signalbox clocks step-bass a
```

### signalbox clocks fit-parts

Fit every part to the clock's chords, after the chords changed.

```
signalbox clocks fit-parts <clock> [--from <number>] [--to <number>]
```

- `<clock>` (string): The clock whose chords and tracks are meant.
- `--from` (number): Only clips that overlap the stretch from here, in quarters of the clock. Default: every clip.
- `--to` (number): The end of that stretch.

Example, the bells follow a new chord:

```sh
signalbox clocks fit-parts b
```

### signalbox clocks pace-chords

Spread a clock's chords out or pull them together.

```
signalbox clocks pace-chords <clock> <factor> [--from <number>]
```

- `<clock>` (string): The clock's id.
- `--from` (number): The quarter the chords are spread from. Default 0.
- `<factor>` (number): How many times as long each chord lasts.

Example, a chord every two bars:

```sh
signalbox clocks pace-chords a 2
```

### signalbox clocks push-chords

Bring a clock's chord changes in an eighth early, or put them back on the beat.

```
signalbox clocks push-chords <clock> [--from <number>] [--to <number>] [--by <string>]
```

- `<clock>` (string): The clock's id.
- `--from` (number): Chords after this quarter move. Default: every chord but one at the very start.
- `--to` (number): Chords before this quarter move. Default: to the end.
- `--by` ("eighth" | "sixteenth" | "none"): How early. Default `eighth`.

Example, every change an eighth early:

```sh
signalbox clocks push-chords a
```

### signalbox clocks repeat-chords

Write a stretch of a clock's chords again and again after it.

```
signalbox clocks repeat-chords <clock> <from> <to> <until>
```

- `<clock>` (string): The clock's id.
- `<from>` (number): Where the stretch to repeat starts, in quarters.
- `<to>` (number): Where it ends and the copies start.
- `<until>` (number): Where the copies stop.

Example, two bars of C and G fill eight:

```sh
signalbox clocks repeat-chords a 0 8 16
```

### signalbox clocks write-chords

Write chords along a clock by name.

```
signalbox clocks write-chords <clock> <text> [--at <number>]
```

- `<clock>` (string): The clock's id.
- `<text>` (string): The chords, for example `Dm7 G7 | Cmaj7`, or in a key `ii7 V7 | Imaj7`.
- `--at` (number): The quarter of the clock where the first bar starts. Default 0.

Example, four bars typed from the start:

```sh
signalbox clocks write-chords a 'C Am Fmaj7 G7'
```

### signalbox clocks chords-from-clip

Read the chords a MIDI clip plays and write them along its track's clock.

```
signalbox clocks chords-from-clip <track> <clip>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.

Example, c then A minor, played as block chords:

```sh
signalbox clocks chords-from-clip drums c1
```

### signalbox clocks chords-from-parts

Write a clock's chords from what its parts play together.

```
signalbox clocks chords-from-parts <clock>
```

- `<clock>` (string): The clock's id.

Example, a bass note and two notes above it make a chord:

```sh
signalbox clocks chords-from-parts b
```

### signalbox clocks key-from-parts

Guess a clock's key from what its parts play together and set it.

```
signalbox clocks key-from-parts <clock>
```

- `<clock>` (string): The clock's id.

Example, a bass on E and A under a tune on the white keys reads as A minor:

```sh
signalbox clocks key-from-parts a
```

### signalbox clocks key-from-chords

Guess a clock's key from its chords and set it.

```
signalbox clocks key-from-chords <clock>
```

- `<clock>` (string): The clock's id.

Example, am, F, C and G opening on Am read as A minor:

```sh
signalbox clocks key-from-chords a
```

### signalbox clocks key-from-clip

Guess the key of a MIDI clip from its notes and make it the key of its track's clock.

```
signalbox clocks key-from-clip <track> <clip>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.

Example, a tune that sits on A, C and E reads as A minor:

```sh
signalbox clocks key-from-clip drums c1
```

### signalbox clocks tempo-from-clip

Set a clock's tempo so that an audio clip lasts a number of bars.

```
signalbox clocks tempo-from-clip <track> <clip> [--bars <integer>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--bars` (integer): How many bars the clip is. Default 1.

Example, a 1.6 second sample as one bar of 7/8:

```sh
signalbox clocks tempo-from-clip bells c1 --bars 1
```

### signalbox clocks set-tempo-changes

Set every tempo along a clock: speed-ups, slow-downs and ramps.

```
signalbox clocks set-tempo-changes <clock> <tempos>
```

- `<clock>` (string): The clock's id.
- `<tempos>` (json): Every tempo, the first at quarter 0.

Example, ramp clock a from 120 to 140 over eight bars:

```sh
signalbox clocks set-tempo-changes a '[{"at":0,"bpm":120,"ramp":true},{"at":32,"bpm":140}]'
```

### signalbox clocks slow-ending

Slow the tempo down over the last bars of the song.

```
signalbox clocks slow-ending <clock> [--bars <integer>] [--to <number>]
```

- `<clock>` (string): The clock's id.
- `--bars` (integer): How many bars the slowing takes, counted back from the end of the last clip. Default 2.
- `--to` (number): The tempo at the very end, as a percentage of the tempo where the slowing starts. Default 70.

Example, the last two bars slow to 70 percent:

```sh
signalbox clocks slow-ending a
```

### signalbox clocks set-meter-changes

Set every meter along a clock, for odd bars and changing time signatures.

```
signalbox clocks set-meter-changes <clock> <meters>
```

- `<clock>` (string): The clock's id.
- `<meters>` (json): Every meter, the first at bar 1.

Example, clock b in 4/4, with a bar of 7/8 at bar 9:

```sh
signalbox clocks set-meter-changes b '[{"bar":1,"numerator":4,"denominator":4},{"bar":9,"numerator":7,"denominator":8},{"bar":10,"numerator":4,"denominator":4}]'
```

### signalbox clocks link

Make a clock follow another clock's tempo at a ratio.

```
signalbox clocks link <clock> <parent> <ratio>
```

- `<clock>` (string): The clock that will follow.
- `<parent>` (string): The clock to follow. It must not be the same clock or one that already follows this clock.
- `<ratio>` (number): This clock's tempo divided by the parent's tempo, for example 1.5 for 3:2.

Example, lock b to a at 3:4:

```sh
signalbox clocks link b a 0.75
```

### signalbox clocks unlink

Stop following another clock.

```
signalbox clocks unlink <clock>
```

- `<clock>` (string): The clock's id.

Example, free clock b:

```sh
signalbox clocks unlink b
```

## tracks

### signalbox tracks list

List every track in order, without clips and slots.

```
signalbox tracks list
```

Example, list tracks:

```sh
signalbox tracks list
```

### signalbox tracks get

Read one track, with its clips and slots.

```
signalbox tracks get <track>
```

- `<track>` (string): The track's id.

Example, read the drums:

```sh
signalbox tracks get drums
```

### signalbox tracks add

Add a track.

```
signalbox tracks add <kind> [--name <string>] [--clock <string>] [--type <string>]
```

- `<kind>` (string): The track kind: audio for recording and playing audio, midi for notes into an instrument, signal for lanes sent to a port, or any installed kind's id. An unknown kind is NotFound; a kind that is turned off is InvalidValue.
- `--name` (string): A display name. Default "Audio N" or "MIDI N".
- `--clock` (string): The clock to follow. Default: the first clock.
- `--type` (string): For kind signal: the track type to start from.

Example, add a MIDI track on clock b:

```sh
signalbox tracks add midi --name Lead --clock b
```

### signalbox tracks duplicate

Copy a track, with its sounds, settings and clips, right below it.

```
signalbox tracks duplicate <track> [--clips] [--transpose <integer>]
```

- `<track>` (string): The track to copy.
- `--clips` (boolean): False to copy the track without its clips. Default true.
- `--transpose` (integer): Semitones to move every note of the copy by, to double a part an octave or another interval away. Needs the clips.

Example, a second bells track:

```sh
signalbox tracks duplicate bells
```

### signalbox tracks transpose

Move every note on a track up or down.

```
signalbox tracks transpose <track> <semitones>
```

- `<track>` (string): The track whose notes to move.
- `<semitones>` (integer): How far, up (positive) or down. 12 is an octave.

Example, the bells an octave down:

```sh
signalbox tracks transpose bells -12
```

### signalbox tracks swap-clips

Two tracks trade their parts.

```
signalbox tracks swap-clips <track> <with>
```

- `<track>` (string): One of the two tracks.
- `<with>` (string): The other track.

Example, the drums track's line on a new track:

```sh
signalbox tracks swap-clips drums t3
```

### signalbox tracks remove

Remove a track and its clips.

```
signalbox tracks remove <track>
```

- `<track>` (string): The track's id.

Example, remove the bells:

```sh
signalbox tracks remove bells
```

### signalbox tracks remove-empty

Remove every track that has no clip.

```
signalbox tracks remove-empty
```

Example, only the drums have a clip:

```sh
signalbox tracks remove-empty
```

### signalbox tracks move

Move a track to a new position in the list.

```
signalbox tracks move <track> <index>
```

- `<track>` (string): The track's id.
- `<index>` (integer): The new position, from 0.

Example, put the bells first:

```sh
signalbox tracks move bells 0
```

### signalbox tracks freeze

Freeze a track: play a render of it in place of its instrument and inserts.

```
signalbox tracks freeze <track> [--tail <number>] [--seconds <number>]
```

- `<track>` (string): The track's id.
- `--tail` (number): Seconds rendered past the end of the last clip, for reverb and release tails. Default 2.
- `--seconds` (number): Render this many seconds from the start instead (for a track without clips, such as a drone).

Example, freeze the bells:

```sh
signalbox tracks freeze bells --seconds 2
```

### signalbox tracks bounce

Bounce a track in place: render it onto a new audio track and mute this one.

```
signalbox tracks bounce <track> [--tail <number>] [--seconds <number>]
```

- `<track>` (string): The track's id.
- `--tail` (number): Seconds rendered past the end of the last clip, for reverb and release tails. Default 2.
- `--seconds` (number): Render this many seconds from the start instead (for a track without clips, such as a drone).

Example, bounce the bells:

```sh
signalbox tracks bounce bells --seconds 2
```

### signalbox tracks bounce-range

Bounce part of a track in place: a time range or some clips, rendered to audio.

```
signalbox tracks bounce-range <track> [--from <number>] [--to <number>] [--clips <json>] [--target <undefined>] [--source <undefined>] [--tail <number>]
```

- `<track>` (string): The track's id.
- `--from` (number): Range start in seconds from the start of the timeline. With `to`; leave both out to use the clips' extent.
- `--to` (number): Range end in seconds.
- `--clips` (json): Only these clips play in the render and are muted, kept or deleted after it. Default: every clip.
- `--target` ("new" | "same"): Where the render goes: a new audio track (`new`) or this track (`same`).
- `--source` ("mute" | "keep" | "delete"): What happens to the source inside the range. `keep` is refused with target `same`, which would play it twice.
- `--tail` (number): Seconds rendered past the range, for reverb and release tails. Default 0.

Example, bounce the bells' first two seconds:

```sh
signalbox tracks bounce-range bells --from 0 --to 2
```

### signalbox tracks unfreeze

Unfreeze a track, or stop a freeze or bounce that is rendering.

```
signalbox tracks unfreeze <track>
```

- `<track>` (string): The track's id.

Example, unfreeze the bells:

```sh
signalbox tracks unfreeze bells
```

### signalbox tracks update

Change a track's settings.

```
signalbox tracks update <track> [--name <string>] [--clock <string>] [--gain <number>] [--pan <number>] [--muted] [--solo] [--armed] [--monitor <string>] [--player <string>] [--swing <number>] [--swing-grid <number>] [--mpe-bend-range <integer>] [--colour <integer>]
```

- `<track>` (string): The track's id.
- `--name` (string): Display name.
- `--clock` (string): The clock to follow.
- `--gain` (number): Linear gain, 1 for unity.
- `--pan` (number): -1 for left, 0 for centre, 1 for right.
- `--muted` (boolean): True to silence the track.
- `--solo` (boolean): True to solo the track.
- `--armed` (boolean): True to record into this track when recording starts.
- `--monitor` ("off" | "auto" | "on"): When to hear the track's input: off, auto (while armed) or on.
- `--player` ("stretch" | "varispeed"): How the track plays audio clips that follow the tempo: stretch (pitch kept) or varispeed (pitch follows speed, like tape).
- `--swing` (number): Swing on the track's MIDI clips: every second step of swingGrid plays late. 0 is straight, 0.333 puts the late step on the triplet, 0.75 is the most.
- `--swing-grid` (0.5 | 0.25): The step swing works on, in quarters: 0.5 (eighths, the default) or 0.25 (sixteenths).
- `--mpe-bend-range` (integer): MPE: how many semitones a full pitch bend is on the channels of notes with their own expression (2 to 16). 48 is the MPE default; set it to what the instrument or controller uses. The track tells the instrument (RPN 0 on those channels) when it changes and when play starts.
- `--colour` (integer): The track's own colour: 0 to 5, one of the theme's six, or -1 to go back to its kind's colour. Tints the track's bar and its clips.

Example, mute the bells:

```sh
signalbox tracks update bells --muted
```

### signalbox tracks spread-pans

Pan the tracks apart for a first stereo picture.

```
signalbox tracks spread-pans [--tracks <json>] [--width <number>]
```

- `--tracks` (json): The tracks to place. Default: every track.
- `--width` (number): How far out the outermost tracks go: 1 is hard left and right. Default 0.6.

Example, two keyboards either side of the drums:

```sh
signalbox tracks spread-pans --width 0.5
```

### signalbox tracks instruments-by-name

Give each track that still plays the default instrument one that fits its name

```
signalbox tracks instruments-by-name [--tracks <json>] [--replace] [--apply]
```

- `--tracks` (json): The tracks to look at. Default: every track.
- `--replace` (boolean): Also change tracks whose instrument is not the default one.
- `--apply` (boolean): False only looks: the result lists what would be chosen and nothing changes.

Example, a track named Drums gets the Drum Machine:

```sh
signalbox tracks instruments-by-name --tracks '["t3"]'
```

### signalbox tracks effects-by-name

Give each track without effects a first effect chain that fits its name

```
signalbox tracks effects-by-name [--tracks <json>] [--apply]
```

- `--tracks` (json): The tracks to look at. Default: every track.
- `--apply` (boolean): False only looks: the result lists what would be chosen and nothing changes.

Example, a track whose name says nothing stays dry:

```sh
signalbox tracks effects-by-name --tracks '["drums"]'
```

### signalbox tracks rough-levels

Set a first balance of the tracks by what each part is.

```
signalbox tracks rough-levels [--tracks <json>]
```

- `--tracks` (json): The tracks to balance. Default: every track.

Example, the keys step back behind the drums:

```sh
signalbox tracks rough-levels
```

### signalbox tracks level-by-listening

Set the balance of the tracks by listening to the song.

```
signalbox tracks level-by-listening [--tracks <json>] [--marker <string>]
```

- `--tracks` (json): The tracks to balance against each other. Default: every track.
- `--marker` (string): Listen to this marker's section only (to its end marker, the next marker or the end of the song). The tracks with clips there are balanced as they sound in it. Default: the whole song.

Example, a listen begins:

```sh
signalbox tracks level-by-listening
```

### signalbox tracks listening

Get the progress and the result of the current or last listen for levels.

```
signalbox tracks listening
```

Example, no listen yet:

```sh
signalbox tracks listening
```

### signalbox tracks set-input

Choose a track's inputs.

```
signalbox tracks set-input <track> <left> [--right <integer>] [--midi]
```

- `<track>` (string): The track's id.
- `<left>` (integer): Audio input channel from 0, or -1 for none.
- `--right` (integer): Second channel for a stereo input, or -1 for mono. Default -1.
- `--midi` (boolean): True to take notes from the MIDI inputs. Default false.

Example, record from input 1:

```sh
signalbox tracks set-input drums 0
```

## slots

### signalbox slots set

Put an instrument or effect in a track's slot, or empty it.

```
signalbox slots set <track> <slot> <kind> [--name <string>] [--code <string>] [--path <string>] [--plugin-id <string>] [--sandbox]
```

- `<track>` (string): The track's id.
- `<slot>` (integer): 0 is the instrument slot; 1 and up are the insert effects, in order. A slot past the end of the chain grows it (to at most 127), with empty slots between.
- `<kind>` ("" | "builtin" | "faust" | "plugin" | "wasm" | "clap" | "drums" | "rack"): What to load: "builtin" (by name: the instruments synth, sampler, click and tone, and the effect looper, see docs/LOOPER.md), "faust" (Faust code), "wasm" (a WebAssembly module, see docs/WASM.md), "plugin" (a VST3, Audio Unit or CLAP plugin the app's scan found, by pluginId, desktop app only), "clap" (a CLAP plugin by the path of its .clap file, see docs/PLUGINS.md), "rack" (chains of devices side by side; name "audio" or "instrument" for a new one, code for a saved one, see racks.get), or "" to empty the slot.
- `--name` (string): Built-in name (synth, sampler, click, tone, looper, ltc, tuner), or a display name for Faust code or a WebAssembly module.
- `--code` (string): Faust source code, for kind faust; or the module's bytes in base64, for kind wasm.
- `--path` (string): A .dsp file (kind faust), a .wasm file (kind wasm), a .clap file (kind clap), or for the built-in sampler a WAV file (played at the pitch of each note) or a folder of WAV files (a kit, one file per note from 36 up; a name starting with a note number or name such as "38 snare" or "D2 snare" picks the note). Faust and WebAssembly files are reloaded when they change. Only from programs on this computer.
- `--plugin-id` (string): The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded.
- `--sandbox` (boolean): For plugins: run it in its own process, so a crash or a hang there cannot take Signalbox down (the slot goes silent, or passes audio through for an effect, until it is loaded again). Adds no latency, a little CPU per block. Desktop app on macOS and Linux.

Example, put the synth on the drums:

```sh
signalbox slots set drums 0 builtin --name synth
```

## clips

### signalbox clips add-midi

Add a MIDI clip to a track.

```
signalbox clips add-midi <track> <start> <length> [--notes <json>]
```

- `<track>` (string): The track's id.
- `<start>` (number): Where the clip starts, in quarters on the track's clock.
- `<length>` (number): Clip length in quarters.
- `--notes` (json): The notes. Default none.

Example, a one-bar clip with middle C:

```sh
signalbox clips add-midi drums 0 4 --notes '[{"start":0,"length":0.5,"pitch":60,"velocity":0.8}]'
```

### signalbox clips add-audio

Add an audio file to a track as a clip. Only from this computer.

```
signalbox clips add-audio <track> <file> <start>
```

- `<track>` (string): The track's id.
- `<file>` (string): Path to a WAV file on this computer. Only from programs on this computer.
- `<start>` (number): Where the clip starts, in quarters on the track's clock.

### signalbox clips set-notes

Replace a MIDI clip's notes.

```
signalbox clips set-notes <track> <clip> <notes>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<notes>` (json): The new notes.

Example, two notes:

```sh
signalbox clips set-notes drums c1 '[{"start":0,"length":1,"pitch":62,"velocity":0.9},{"start":2,"length":1,"pitch":65,"velocity":0.7}]'
```

### signalbox clips quantize

Pull a MIDI clip's notes toward the grid.

```
signalbox clips quantize <track> <clip> [--grid <number>] [--strength <number>] [--swing <number>] [--ends] [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--grid` (number): Quarters between grid lines: 1 is quarter notes, 0.5 eighths, 0.25 sixteenths, 0.3333 eighth triplets.
- `--strength` (number): How far each note moves toward its line: 1 lands on it, 0.5 goes halfway.
- `--swing` (number): Every second grid line sits this share of a step late. 0 is straight; 0.3333 puts it on the triplet.
- `--ends` (boolean): Also move note ends to the grid. A note is never made shorter than one step.
- `--notes` (json): Indices into the clip's notes to glide. Leave out for every note.

Example, sixteenths:

```sh
signalbox clips quantize drums c1 --grid 0.25
```

### signalbox clips glide

Slide each note of a MIDI clip into the note after it.

```
signalbox clips glide <track> <clip> [--glide <number>] [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--glide` (number): How long the slide takes, in quarters, at the end of each note.
- `--notes` (json): Indices into the clip's notes to strum; only these count as chords. Leave out for every note.

Example, join a three-note line:

```sh
signalbox clips glide drums c1
```

### signalbox clips legato

Make each note of a MIDI clip last until the next one starts.

```
signalbox clips legato <track> <clip> [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--notes` (json): Indices into the clip's notes to work on; only these count as the line. Leave out for every note.

Example, close the gaps in a line:

```sh
signalbox clips legato drums c1
```

### signalbox clips from-chords

Write the chords along a track's clock into a new MIDI clip on the track.

```
signalbox clips from-chords <track> [--part <string>] [--from <number>] [--to <number>] [--variation <integer>]
```

- `<track>` (string): A track that holds MIDI clips. The chords are those of its clock.
- `--part` ("chords" | "bass" | "arpeggio" | "stabs" | "offbeat" | "bassEighths" | "bassFifths" | "bassWalk" | "melody" | "line" | "bassKick" | "pedal" | "bassOctaves" | "strum" | "answer" | "harmony" | "afterbeats"): What to write. Default chords. `afterbeats` plays the chord short on every beat of the bar but the first, the answer to a bass on the one (a waltz's chords).
- `--from` (number): Where the clip starts, in quarters of the track's clock. Default: the first chord.
- `--to` (number): Where it ends. Default: the end of the bar the last chord starts in.
- `--variation` (integer): For the `melody` part: which of eight tunes to write over the same chords. 0 is the first; the others start from another note, order the bars' rhythms differently or turn the phrases the other way. For the `arpeggio` part: the shape, 0 up (the default), 1 down, 2 up and down, 3 broken (low, top, middle, top), 4 up in sixteenths, 5 up over two octaves; 6 and 7 are 0 and 1 again. Other parts ignore it.

Example, a bass line under two bars of chords:

```sh
signalbox clips from-chords drums --part bass
```

### signalbox clips parts-from-chords

Write a part from a clock's chords on every empty track that follows it.

```
signalbox clips parts-from-chords [--clock <string>] [--from <number>] [--to <number>] [--beat <string>] [--style <string>]
```

- `--clock` (string): The clock whose chords to write. Default: the first clock.
- `--from` (number): Where the clips start, in quarters of the clock. Default: the first chord.
- `--to` (number): Where they end. Default: the end of the bar the last chord starts in.
- `--beat` (string): The stock beat for the drum track, by name in any case: Four on the floor, Backbeat, Half-time, Boom bap, Shuffle, Breakbeat, Trap, Bossa nova, One drop, Disco, Dembow, Motown, Two-step, Twelve-eight or Ride swing. Default: Backbeat. An unknown name is refused and the error lists the names.
- `--style` ("rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight"): A feel for the whole band: it picks the beat (unless `beat` names one), what the chord player does and how the bass moves. `rock` (the default) is a backbeat, held chords and a bass on roots and fifths; `ballad` a half-time beat, held chords and held roots (`bass`); `disco` the disco beat, chords on the offbeats (`offbeat`) and a bass in octaves (`bassOctaves`); `reggae` a one drop, offbeat chords and held roots; `bossa` a bossa nova beat, a chord on every beat (`stabs`) and roots and fifths; `swing` the ride swing beat, a chord on every beat and a walking bass (`bassWalk`). Four more pair a beat that was already there with parts that suit it: `house` (four on the floor, offbeat chords, a bass in octaves), `hiphop` (boom bap, held chords, held roots), `shuffle` (the shuffle beat, a chord on every beat, a walking bass) and `motown` (the Motown beat, a chord on every beat, roots and fifths). Three more: `funk` (a Funk beat with sixteenth hats, a chord on every beat, a bass in octaves), `reggaeton` (the Dembow beat, offbeat chords, held roots) and `trap` (the Trap beat, held chords, held roots). `waltz` is the one style in three: the Waltz beat, the chord on beats two and three (`afterbeats`) and the root on one. `sixeight` is the style for 6/8: the Six eight beat (kick on one, snare on four), the chord rolled in eighths (`arpeggio`) and the root on one. `twelveeight` is the slow blues in 12/8: the Slow blues beat, the chord rolled in eighths and the root on one. `fivefour` is for 5/4: the Five four beat (three beats and two), the chord short on every beat (`stabs`) and the root on one. `seveneight` is for 7/8: the Seven eight beat (two, two and three eighths), the chord rolled in eighths and the root on one. All five are refused on a clock in another meter, and the other styles are refused in theirs. It is for a clock in 3/4 and is refused elsewhere. The other parts (arpeggio, melody, strum, line) are the same in every style.

Example, a beat under two bars of chords:

```sh
signalbox clips parts-from-chords --clock a
```

### signalbox clips add-ending

End the song: one last held chord on every track that plays.

```
signalbox clips add-ending [--clock <string>] [--bars <integer>]
```

- `--clock` (string): The clock whose tracks get the ending. Default: the first clock.
- `--bars` (integer): How long the last chord is held. Default 2.

Example, a last kick and a held C chord after two bars:

```sh
signalbox clips add-ending --clock a
```

### signalbox clips add-count-in

Start the song with a count-in on the drum track.

```
signalbox clips add-count-in [--clock <string>] [--bars <integer>]
```

- `--clock` (string): The clock whose drum track counts in. Default: the first clock.
- `--bars` (1 | 2): 1 (the default) or 2 bars.

Example, a bar of clicks before the song:

```sh
signalbox clips add-count-in --clock a
```

### signalbox clips transpose

Move the notes of a MIDI clip up or down.

```
signalbox clips transpose <track> <clip> <steps> [--in-key] [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<steps>` (integer): How far: semitones, or steps of the key with inKey. 12 is an octave up, -12 an octave down (7 and -7 with inKey in a seven-note scale).
- `--in-key` (boolean): True to move by steps of the clock's key where the clip starts. InvalidValue when the clock has no key there. Default false.
- `--notes` (json): Indices into the clip's notes to work on. Leave out for every note.

Example, up an octave:

```sh
signalbox clips transpose drums c1 12
```

### signalbox clips mirror

Play a MIDI clip's notes backwards, or turn them upside down.

```
signalbox clips mirror <track> <clip> <axis> [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<axis>` ("time" | "pitch"): `time` to reverse, `pitch` to invert.
- `--notes` (json): Indices into the clip's notes to work on. Leave out for every note.

Example, backwards:

```sh
signalbox clips mirror drums c1 time
```

### signalbox clips divide-notes

Divide a MIDI clip's notes into equal parts.

```
signalbox clips divide-notes <track> <clip> [--parts <integer>] [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--parts` (integer): How many notes each becomes. 2 when left out.
- `--notes` (json): Indices into the clip's notes to work on. Leave out for every note.

Example, the second note into four:

```sh
signalbox clips divide-notes drums c1 --parts 4 --notes '[1]'
```

### signalbox clips join-notes

Join a MIDI clip's touching notes of the same pitch into one.

```
signalbox clips join-notes <track> <clip> [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--notes` (json): Indices into the clip's notes to work on. Leave out for every note.

Example, two touching notes become one:

```sh
signalbox clips join-notes drums c1
```

### signalbox clips keep-line

Keep only the top or the bottom line of a MIDI clip's notes.

```
signalbox clips keep-line <track> <clip> [--line <string>] [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--line` ("top" | "bottom"): Which line stays. Default `top`.
- `--notes` (json): Indices into the clip's notes to work on. Leave out for every note.

Example, the melody over two chords:

```sh
signalbox clips keep-line drums c1
```

### signalbox clips thin

Thin a MIDI clip's notes out: every other one, or only those on the beat.

```
signalbox clips thin <track> <clip> [--keep <string>] [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--keep` ("everyOther" | "onBeats" | "oddBars" | "evenBars"): What stays. Default `everyOther`.
- `--notes` (json): Indices into the clip's notes to work on. Leave out for every note.

Example, eighths become quarters:

```sh
signalbox clips thin drums c1
```

### signalbox clips fold-notes

Bring a MIDI clip's notes into a range of pitches by octaves.

```
signalbox clips fold-notes <track> <clip> <low> <high> [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<low>` (integer): The lowest pitch of the range, as a MIDI note number.
- `<high>` (integer): The highest pitch of the range, 11 or more above `low`.
- `--notes` (json): Indices into the clip's notes to work on. Leave out for every note.

Example, a line that wanders comes into the bass register:

```sh
signalbox clips fold-notes drums c1 28 43
```

### signalbox clips apply-rhythm

Play a MIDI clip in the rhythm of another clip.

```
signalbox clips apply-rhythm <track> <clip> <rhythm>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<rhythm>` (json): The clip whose rhythm to take.

Example, a held third played where the other clip's kick falls:

```sh
signalbox clips apply-rhythm drums c1 '{"track":"bells","clip":"c2"}'
```

### signalbox clips describe

Say what a MIDI clip plays in a few facts: range, voices, grid, chords, key.

```
signalbox clips describe <track> <clip>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.

Example, a tune with a bass note under it:

```sh
signalbox clips describe drums c1
```

### signalbox clips rotate

Rotate a MIDI clip's notes: all start later or earlier, and those pushed off one end come round to the other.

```
signalbox clips rotate <track> <clip> <by> [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<by>` (number): Quarters to turn the notes by: positive is later, negative earlier.
- `--notes` (json): Indices into the clip's notes to work on. Leave out for every note.

Example, a pattern turned one quarter later:

```sh
signalbox clips rotate drums c1 1
```

### signalbox clips fit-to-chords

Fit a MIDI clip's notes to the chords along its track's clock.

```
signalbox clips fit-to-chords <track> <clip> [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--notes` (json): Indices into the clip's notes to work on. Leave out for every note.

Example, a line over C then F:

```sh
signalbox clips fit-to-chords drums c1
```

### signalbox clips turn-chords

Chord inversion: turn the chords of a MIDI clip into their next shape up or down.

```
signalbox clips turn-chords <track> <clip> [--direction <string>] [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--direction` ("up" | "down" | "smooth" | "open" | "close"): `up`, `down`, `smooth`, `open` or `close`. Default `up`.
- `--notes` (json): Indices into the clip's notes to work on. Leave out for every note.

Example, c major to its first inversion; the single note stays:

```sh
signalbox clips turn-chords drums c1
```

### signalbox clips arpeggiate

Arpeggiate: play the chords of a MIDI clip one note at a time.

```
signalbox clips arpeggiate <track> <clip> [--step <number>] [--order <string>] [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--step` (number): Quarters from one note to the next. Default 0.5, an eighth note.
- `--order` ("up" | "down" | "upDown"): `up`, `down` or `upDown`. Default `up`.
- `--notes` (json): Indices into the clip's notes to work on. Leave out for every note.

Example, c major as eighth notes going up; the single note stays:

```sh
signalbox clips arpeggiate drums c1
```

### signalbox clips harmonize

Add a harmony: a second note with each note of a MIDI clip, a third, a sixth or an octave away.

```
signalbox clips harmonize <track> <clip> [--interval <string>] [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--interval` ("thirdAbove" | "thirdBelow" | "sixthAbove" | "sixthBelow" | "octaveAbove" | "octaveBelow"): Default thirdAbove.
- `--notes` (json): Indices into the clip's notes to work on. Leave out for every note.

Example, a melody doubled an octave above:

```sh
signalbox clips harmonize drums c1 --interval octaveAbove
```

### signalbox clips echo

Echo a MIDI clip's notes: each one again and again, softer every time.

```
signalbox clips echo <track> <clip> [--step <number>] [--repeats <integer>] [--decay <number>] [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--step` (number): Quarters between a note and its echo, and between echoes. Default 0.5, an eighth.
- `--repeats` (integer): How many echoes each note gets. Default 3.
- `--decay` (number): Each echo's loudness as a share of the one before. Default 0.6.
- `--notes` (json): Indices into the clip's notes to work on. Leave out for every note.

Example, a note with two echoes a quarter apart:

```sh
signalbox clips echo drums c1 --step 1 --repeats 2 --decay 0.5
```

### signalbox clips set-note-lengths

Make a MIDI clip's notes shorter or longer, or all one length.

```
signalbox clips set-note-lengths <track> <clip> [--scale <number>] [--length <number>] [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--scale` (number): How many times as long each note becomes.
- `--length` (number): The length for every note, in quarters.
- `--notes` (json): Indices into the clip's notes to work on. Leave out for every note.

Example, staccato:

```sh
signalbox clips set-note-lengths drums c1 --scale 0.5
```

### signalbox clips set-velocities

Make a MIDI clip's notes louder or softer, or shape them into a crescendo.

```
signalbox clips set-velocities <track> <clip> [--scale <number>] [--offset <number>] [--from <number>] [--to <number>] [--accent <number>] [--accent-on <string>] [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--scale` (number): Multiply each velocity by this. Default 1.
- `--offset` (number): Then add this. Default 0.
- `--from` (number): The velocity of the first note, for a ramp. Needs to.
- `--to` (number): The velocity of the last note, for a ramp. Needs from.
- `--accent` (number): How much louder the notes on the beat become (0 to 1 of full velocity); every other note gets half of this softer. Applied after the scale, offset or ramp.
- `--accent-on` ("beat" | "bar"): Which notes `accent` lifts: those on each `beat` (a quarter of the track's clock, the default) or only those on the first beat of each `bar`.
- `--notes` (json): Indices into the clip's notes to work on. Leave out for every note.

Example, half as hard:

```sh
signalbox clips set-velocities drums c1 --scale 0.5
```

### signalbox clips scale-notes

Play a MIDI clip's notes at half speed, double speed or anything between.

```
signalbox clips scale-notes <track> <clip> <factor> [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<factor>` (number): How many times as long: 2 for half speed, 0.5 for double speed. From 1/16 to 16.
- `--notes` (json): Indices into the clip's notes to work on. Leave out for every note.

Example, half speed:

```sh
signalbox clips scale-notes drums c1 2
```

### signalbox clips double

Make a MIDI clip twice as long by writing what it plays a second time.

```
signalbox clips double <track> <clip>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.

Example, one bar becomes two:

```sh
signalbox clips double drums c1
```

### signalbox clips humanize

Loosen the timing and velocity of a MIDI clip's notes.

```
signalbox clips humanize <track> <clip> [--timing <number>] [--velocity <number>] [--seed <integer>] [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--timing` (number): The furthest a start moves, in quarters, either way. 0.02 is about ten milliseconds at 120 bpm.
- `--velocity` (number): The furthest a velocity moves, either way.
- `--seed` (integer): A number that fixes the chance: the same seed on the same notes gives the same result.
- `--notes` (json): Indices into the clip's notes to humanize. Leave out for every note.

Example, loosen two hits:

```sh
signalbox clips humanize drums c1 --seed 7
```

### signalbox clips strum

Strum the chords of a MIDI clip.

```
signalbox clips strum <track> <clip> [--step <number>] [--down] [--notes <json>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--step` (number): Quarters between one note of a chord and the next: 0.0625 is a sixty-fourth note.
- `--down` (boolean): Strum from the highest note down.
- `--notes` (json): Indices into the clip's notes to strum; only these count as chords. Leave out for every note.

Example, strum a C major chord:

```sh
signalbox clips strum drums c1
```

### signalbox clips move

Move a clip.

```
signalbox clips move <track> <clip> <start>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<start>` (number): New start in quarters on the track's clock.

Example, move to bar 2:

```sh
signalbox clips move drums c1 4
```

### signalbox clips set-length

Change a MIDI clip's length.

```
signalbox clips set-length <track> <clip> <length>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<length>` (number): New length in quarters.

Example, make it two bars:

```sh
signalbox clips set-length drums c1 8
```

### signalbox clips remove

Remove a clip.

```
signalbox clips remove <track> <clip>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.

Example, remove clip c1:

```sh
signalbox clips remove drums c1
```

## mixer

### signalbox mixer get

Get the groups, the mix outputs and the delay the mix adds.

```
signalbox mixer get
```

Example, the default mix:

```sh
signalbox mixer get
```

### signalbox mixer add-bus

Add a group with no children (a return for sends): it sums whatever is routed or sent to it and goes to the main group. Same as mixer.addGroup with kind sum.

```
signalbox mixer add-bus [--name <string>]
```

- `--name` (string): Display name.

Example, add a reverb bus:

```sh
signalbox mixer add-bus --name Reverb
```

### signalbox mixer remove-bus

Remove a group (same as mixer.removeGroup): its children move to where it went; sends to it turn off.

```
signalbox mixer remove-bus <bus>
```

- `<bus>` (string): The bus.

Example, remove a bus:

```sh
signalbox mixer remove-bus g1
```

### signalbox mixer update-bus

Change a bus's settings. Only the settings you pass change.

```
signalbox mixer update-bus <bus> [--name <string>] [--gain <number>] [--pan <number>] [--muted] [--clock <string>]
```

- `<bus>` (string): The bus.
- `--name` (string): Display name.
- `--gain` (number): Linear gain, 1 for unity.
- `--pan` (number): -1 for left, 0 for centre, 1 for right.
- `--muted` (boolean): True to silence it.
- `--clock` (string): The clock its automation follows.

Example, turn the main group down ("master" still names it):

```sh
signalbox mixer update-bus master --gain 0.5
```

### signalbox mixer set-bus-slot

Put an effect in one of a bus's insert slots, or empty it.

```
signalbox mixer set-bus-slot <bus> <slot> <kind> [--name <string>] [--code <string>] [--path <string>] [--plugin-id <string>]
```

- `<bus>` (string): The bus.
- `<slot>` (integer): 0 and up, in order. A slot past the end of the chain grows it (to at most 127).
- `<kind>` ("" | "builtin" | "faust" | "plugin" | "wasm" | "clap" | "drums" | "rack"): "faust", "plugin", "builtin", or "" to empty the slot.
- `--name` (string): A display name, or the built-in name.
- `--code` (string): Faust source code, for kind faust.
- `--path` (string): A .dsp file on this computer, for kind faust. Only from programs on this computer.
- `--plugin-id` (string): The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded.

Example, empty a slot:

```sh
signalbox mixer set-bus-slot master 0 ''
```

### signalbox mixer strip

Get the routing, sends and automation of a track, a bus or the master bus.

```
signalbox mixer strip <strip>
```

- `<strip>` (string): A track id, a bus id or "master".

Example, a track's routing:

```sh
signalbox mixer strip drums
```

### signalbox mixer set-output

Send a track or group somewhere: into a group, to a pair of outputs, or nowhere. This is how strips move between groups.

```
signalbox mixer set-output <track> <bus>
```

- `<track>` (string): The track or group. (Called track for older clients; any strip id works.)
- `<bus>` (string): Where it goes: a group id, out:1-2, out:3-4, ..., or none. (Called bus for older clients.)

Example, route the drums to a bus:

```sh
signalbox mixer set-output drums g1
```

### signalbox mixer set-mix-target

Choose which pair of outputs is "the mix": what the loudness meter measures and what export renders as the mix.

```
signalbox mixer set-mix-target <output>
```

- `<output>` (string): out:1-2, out:3-4, ...

Example, measure outputs 3-4:

```sh
signalbox mixer set-mix-target out:3-4
```

### signalbox mixer set-send

Set one of a track's four sends: a copy of its audio at some level to a bus.

```
signalbox mixer set-send <track> <index> <bus> [--level <number>] [--pre-fader]
```

- `<track>` (string): The track's id.
- `<index>` (integer): 0 to 3.
- `<bus>` (string): A sum group, or empty to turn the send off.
- `--level` (number): Linear level, 1 for unity.
- `--pre-fader` (boolean): True to send before the track's gain, pan and mute. Default false.

Example, send the bells to the reverb:

```sh
signalbox mixer set-send bells 0 g1 --level 0.5
```

### signalbox mixer set-automation

Replace one automation lane of a track, a bus or the master bus.

```
signalbox mixer set-automation <strip> <target> <points>
```

- `<strip>` (string): A track id, a bus id or "master".
- `<target>` (string): What the lane moves.
- `<points>` (json): The points, in any order. An empty list removes the lane.

Example, fade the drums in over a bar:

```sh
signalbox mixer set-automation drums gain '[{"quarter":0,"value":0},{"quarter":4,"value":1}]'
```

### signalbox mixer set-automation-enabled

Turn a strip's automation on or off.

```
signalbox mixer set-automation-enabled <strip> <enabled>
```

- `<strip>` (string): A track id, a bus id or "master".
- `<enabled>` (boolean): False to ignore the automation.

Example, ignore the drums' automation:

```sh
signalbox mixer set-automation-enabled drums false
```

### signalbox mixer parameters

List the parameters of the instrument or effect in a slot, with their values.

```
signalbox mixer parameters <strip> <slot>
```

- `<strip>` (string): A track id, a bus id or "master".
- `<slot>` (integer): The slot: 0 (instrument) and up on tracks, 0 and up on buses.

Example, the bells' synth parameters:

```sh
signalbox mixer parameters bells 0
```

### signalbox mixer readouts

Read what the instrument or effect in a slot shows: its meters and positions, now.

```
signalbox mixer readouts <strip> <slot>
```

- `<strip>` (string): A track id, a bus id or "master".
- `<slot>` (integer): The slot: 0 (instrument) and up on tracks, 0 and up on buses.

Example, the bells' synth shows nothing:

```sh
signalbox mixer readouts bells 0
```

### signalbox mixer set-parameter

Set a parameter of the instrument or effect in a slot.

```
signalbox mixer set-parameter <strip> <slot> <id> <value>
```

- `<strip>` (string): A track id, a bus id or "master".
- `<slot>` (integer): The slot: 0 (instrument) and up on tracks, 0 and up on buses.
- `<id>` (string): The parameter's id, from mixer.parameters.
- `<value>` (number): The new value, in the parameter's range.

Example, brighten the bells:

```sh
signalbox mixer set-parameter bells 0 tone 0.8
```

### signalbox mixer reset-parameters

Put every parameter of the instrument or effect in a slot back to its default.

```
signalbox mixer reset-parameters <strip> <slot>
```

- `<strip>` (string): A track id, a bus id or "master".
- `<slot>` (integer): The slot: 0 (instrument) and up on tracks, 0 and up on buses.

Example, start the bells' synth over:

```sh
signalbox mixer reset-parameters bells 0
```

### signalbox mixer vary-parameters

Move the knobs of the instrument or effect in a slot a random way from where they are.

```
signalbox mixer vary-parameters <strip> <slot> [--amount <number>] [--seed <integer>]
```

- `<strip>` (string): A track id, a bus id or "master".
- `<slot>` (integer): The slot: 0 (instrument) and up on tracks, 0 and up on buses.
- `--amount` (number): How far a knob may move, as a part of its travel. Default 0.15.
- `--seed` (integer): Give one to get the same moves again; left out, every call differs.

Example, a variation of the bells' synth:

```sh
signalbox mixer vary-parameters bells 0 --amount 0.2 --seed 7
```

### signalbox mixer presets

List the presets of the sound module in a slot.

```
signalbox mixer presets <strip> <slot>
```

- `<strip>` (string): A track id, a bus id or "master".
- `<slot>` (integer): The slot: 0 (instrument) and up on tracks, 0 and up on buses.

Example, a built-in synth has no presets:

```sh
signalbox mixer presets bells 0
```

### signalbox mixer apply-preset

Set a slot's parameters from one of its presets.

```
signalbox mixer apply-preset <strip> <slot> <name> [--amount <number>]
```

- `<strip>` (string): A track id, a bus id or "master".
- `<slot>` (integer): The slot: 0 (instrument) and up on tracks, 0 and up on buses.
- `<name>` (string): The preset's name, from mixer.presets.
- `--amount` (number): How far to go, 0 to 1. Left out or 1: the preset itself. Less: every knob moves that part of its travel from where it is towards the preset (0.5 is halfway between the two sounds), and switches and lists change over from a half up.

### signalbox mixer step-preset

Move a slot to the next or the previous of its presets.

```
signalbox mixer step-preset <strip> <slot> [--by <integer>]
```

- `<strip>` (string): A track id, a bus id or "master".
- `<slot>` (integer): The slot: 0 (instrument) and up on tracks, 0 and up on buses.
- `--by` (integer): 1 or left out: the next preset. -1: the previous one. Larger numbers skip that many.

### signalbox mixer save-preset

Save a slot's parameter values as a preset.

```
signalbox mixer save-preset <strip> <slot> <name>
```

- `<strip>` (string): A track id, a bus id or "master".
- `<slot>` (integer): The slot: 0 (instrument) and up on tracks, 0 and up on buses.
- `<name>` (string): What to call the preset.

### signalbox mixer remove-preset

Remove a preset someone saved.

```
signalbox mixer remove-preset <strip> <slot> <name>
```

- `<strip>` (string): A track id, a bus id or "master".
- `<slot>` (integer): The slot: 0 (instrument) and up on tracks, 0 and up on buses.
- `<name>` (string): The preset's name, from mixer.presets.

## export

### signalbox export start

Render the project to audio files: the mix, and optionally stems and chosen groups. Only from this computer.

```
signalbox export start <folder> [--name <string>] [--format <string>] [--mix] [--stems] [--groups <json>] [--start-seconds <number>] [--end-seconds <number>] [--tail-seconds <number>] [--normalize <number>] [--loudness <number>]
```

- `<folder>` (string): Where the files go; created if needed.
- `--name` (string): File name for the mix, without extension. Default "mix". Stems are named after it and the track or group.
- `--format` ("wav16" | "wav24" | "wav32f" | "flac16" | "flac24"): Default wav24.
- `--mix` (boolean): Write the mix outputs (mixer.setMixTarget, default out:1-2). Default true.
- `--stems` (boolean): Write one file per track and group, lined up with the mix. A group that is the only thing reaching the mix outputs is the mix, so it gets no stem. Default false.
- `--groups` (json): Groups to bounce, one file each, with or without stems.
- `--start-seconds` (number): Where to start. Default 0.
- `--end-seconds` (number): Where to stop. Default: the end of the last clip plus the tail.
- `--tail-seconds` (number): Extra time after the last clip, for reverb and delay tails. Default 2.
- `--normalize` (number): Peak for the mix in dBFS, 0 or lower (-1 is usual). One gain is worked out from the mix and used for every file, so stems still add up to it; the result's gainDb says what it was. Leave out to write the levels as they are.
- `--loudness` (number): Integrated loudness for the mix in LUFS (-14 suits most streaming services, -16 podcasts, -23 broadcast). The mix is measured whole (ITU-R BS.1770) and one gain is used for every file, held back where it would lift the mix's highest sample over -1 dBFS, or over `normalize` when that is given too; the result's gainDb says what it was and lufs where the mix ended up. Leave out to write the levels as they are.

Example, export the mix and stems:

```sh
signalbox export start '{tmp}/bounce' --stems --end-seconds 1
```

### signalbox export measure

Render the mix and say how loud it is, without writing a file.

```
signalbox export measure [--start-seconds <number>] [--end-seconds <number>] [--tail-seconds <number>]
```

- `--start-seconds` (number): Where to start. Default 0.
- `--end-seconds` (number): Where to stop. Default: the end of the last clip plus the tail.
- `--tail-seconds` (number): Extra time after the last clip, for reverb and delay tails. Default 2.

Example, measure the first second:

```sh
signalbox export measure --end-seconds 1
```

### signalbox export get

Get the progress of the current or last export.

```
signalbox export get
```

Example, no export yet:

```sh
signalbox export get
```

### signalbox export cancel

Stop the export that is running. Nothing is written.

```
signalbox export cancel
```

Example, cancel a long export:

```sh
signalbox export cancel
```

## project

### signalbox project history

List the undo history.

```
signalbox project history
```

Example, one clip added:

```sh
signalbox project history
```

### signalbox project undo

Undo the last step, or several.

```
signalbox project undo [--steps <integer>]
```

- `--steps` (integer): How many steps. More than there are does them all.

Example, take back adding a clip:

```sh
signalbox project undo
```

### signalbox project redo

Redo what was undone, one step or several.

```
signalbox project redo [--steps <integer>]
```

- `--steps` (integer): How many steps. More than there are does them all.

Example, bring back an undone clip:

```sh
signalbox project redo
```

### signalbox project insert-time

Open a gap in the whole arrangement: everything from a moment on moves later.

```
signalbox project insert-time <at> <length>
```

- `<at>` (number): Where the gap opens.
- `<length>` (number): How long the gap is, in seconds.

Example, two seconds of room after the first second:

```sh
signalbox project insert-time 1 2
```

### signalbox project delete-time

Cut a stretch of time out of the whole arrangement and close the gap.

```
signalbox project delete-time <from> <to>
```

- `<from>` (number): Where the stretch starts.
- `<to>` (number): Where it ends. After from.

Example, take out the second second:

```sh
signalbox project delete-time 1 2
```

### signalbox project duplicate-time

Repeat a stretch of time right after itself, on every track.

```
signalbox project duplicate-time <from> <to>
```

- `<from>` (number): Where the stretch starts.
- `<to>` (number): Where it ends. After from.

Example, the first two seconds twice:

```sh
signalbox project duplicate-time 0 2
```

### signalbox project transpose

Move the whole song to another key.

```
signalbox project transpose <semitones> [--tracks <json>]
```

- `<semitones>` (integer): How far to move, up (positive) or down. Not 0.
- `--tracks` (json): Move the notes on these tracks only. Default: every MIDI track without a drum rack.

Example, up a whole tone:

```sh
signalbox project transpose 2
```

### signalbox project humanize

Loosen the timing and velocities of every part, so a sketch sounds less like a machine.

```
signalbox project humanize [--timing <number>] [--velocity <number>] [--seed <integer>] [--tracks <json>]
```

- `--timing` (number): The furthest a start moves, in quarters, either way. 0.02 is about ten milliseconds at 120 bpm.
- `--velocity` (number): The furthest a velocity moves, either way.
- `--seed` (integer): A number that fixes the chance: the same seed on the same notes gives the same result.
- `--tracks` (json): Loosen the clips on these tracks only. Default: every track.

Example, every part a little looser:

```sh
signalbox project humanize
```

### signalbox project swing

Give every MIDI track the same swing, or make the whole song straight again.

```
signalbox project swing <swing> [--grid <number>] [--tracks <json>]
```

- `<swing>` (number): How late every second step plays, as a share of a step. 0 is straight.
- `--grid` (0.5 | 0.25): The step, in quarters: 0.5 for eighths, 0.25 for sixteenths.
- `--tracks` (json): Set the swing on these tracks only. Default: every MIDI and trigger track.

Example, a light swing on every track:

```sh
signalbox project swing 0.25
```

### signalbox project get

Read the project: where it is saved, whether it has unsaved changes, and optionally the whole project document.

```
signalbox project get [--document]
```

- `--document` (boolean): True to include the full project document (the same JSON as project.json on disk). Default false.

Example, read the project:

```sh
signalbox project get
```

### signalbox project describe

Describe the whole project in a few lines of text.

```
signalbox project describe
```

Example, a short song with one clip:

```sh
signalbox project describe
```

### signalbox project review

List what stands out in the project: silent parts, missing key or chords, notes outside the key.

```
signalbox project review
```

Example, notes on a clock without key or chords:

```sh
signalbox project review
```

### signalbox project finish

Give a sketched song its finishing touches in one step.

```
signalbox project finish [--listen]
```

- `--listen` (boolean): Set the levels by ear instead of by name: `tracks.levelByListening` starts when the other steps are in. Default false.

Example, a song sketched from a chart gets fills, an ending, levels and a first mix:

```sh
signalbox project finish
```

### signalbox project from-chart

Sketch a whole song from a chord chart, on the tracks that are there.

```
signalbox project from-chart <text> [--clock <string>] [--listen] [--band] [--style <string>]
```

- `<text>` (string): The chart, a row or a section name per line. A first line with the key, the tempo in BPM and the meter is honoured.
- `--clock` (string): The clock whose chords to write. Default: the first clock.
- `--listen` (boolean): Set the levels by ear instead of by name: `tracks.levelByListening` starts when the other steps are in. Default false.
- `--band` (boolean): Bring the players too: when fewer than three tracks on the clock hold MIDI clips, tracks named Drums, Bass, Piano, Strings and Lead are added (those no track is named for already) and given instruments by name (`tracks.instrumentsByName`) and, where a name asks for one, a first effect chain (`tracks.effectsByName`; `effects` lists them), all inside the same undo step. With three or more such tracks nothing is added. Default false.
- `--style` ("rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight"): The feel of the sketch: the beat, what the chord player does and how the bass moves (`clips.partsFromChords` takes the same). Left out, it is the style the chart's meter asks for: `waltz` when its first line says 3/4, `sixeight` for 6/8, `twelveeight` for 12/8, `fivefour` for 5/4, `seveneight` for 7/8, and `rock` for any other meter or none (the result's `style` says which). `rock` is a backbeat, held chords and a bass on roots and fifths; `ballad` a half-time beat, held chords and held roots (`bass`); `disco` the disco beat, chords on the offbeats (`offbeat`) and a bass in octaves (`bassOctaves`); `reggae` a one drop, offbeat chords and held roots; `bossa` a bossa nova beat, a chord on every beat (`stabs`) and roots and fifths; `swing` the ride swing beat, a chord on every beat and a walking bass (`bassWalk`). Four more pair a beat that was already there with parts that suit it: `house` (four on the floor, offbeat chords, a bass in octaves), `hiphop` (boom bap, held chords, held roots), `shuffle` (the shuffle beat, a chord on every beat, a walking bass) and `motown` (the Motown beat, a chord on every beat, roots and fifths). Three more: `funk` (a Funk beat with sixteenth hats, a chord on every beat, a bass in octaves), `reggaeton` (the Dembow beat, offbeat chords, held roots) and `trap` (the Trap beat, held chords, held roots). `waltz` is the one style in three (the Waltz beat, the chord on beats two and three, the root on one): a chart whose first line names no meter is read in 3/4, which the clock is set to. `sixeight` is the same for 6/8: the Six eight beat, the chord rolled in eighths and the root on one; `twelveeight` (the Slow blues beat) is the same for 12/8, `fivefour` (the Five four beat, chords short on every beat) for 5/4 and `seveneight` (the Seven eight beat, the chord rolled in eighths) for 7/8. With `swing` and `shuffle` the pitched tracks also get swung eighths (`project.swing`, a third of the way), since those beats already play them that way.

Example, the band template plays a song of six sections:

```sh
signalbox project from-chart 'Intro:
G | C
Verse:
G | Em | C | D
Chorus:
C | D | G | Em
Verse:
G | Em | C | D
Chorus:
C | D | G | Em
Outro:
C | G'
```

### signalbox project stock-chart

A chord chart to start a song from, in a style and a key.

```
signalbox project stock-chart [--style <string>] [--root <integer>] [--variation <integer>] [--bridge]
```

- `--style` ("rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight"): The style whose progression and tempo to use. Default `rock`.
- `--root` (integer): The key's first note, 0 (C) to 11 (B). Left out: C for a style in a major key, A for one in a minor key.
- `--variation` (integer): Which of the style's progressions, counted from 0. Past the last (`variations` in the result) it wraps.
- `--bridge` (boolean): Add a Bridge and a third Chorus before the Outro; a twelve-bar blues (shuffle, twelveeight) gets a Solo over the verse's bars in the bridge's place. Default false.

Example, a bossa nova in D:

```sh
signalbox project stock-chart --style bossa --root 2
```

### signalbox project styles

The song styles, with what each one plays.

```
signalbox project styles
```

Example, the styles:

```sh
signalbox project styles
```

### signalbox project restyle

Play a song that already exists in another style: the beat, the chords and the bass are written again where they stand.

```
signalbox project restyle <style> [--clock <string>] [--tempo]
```

- `<style>` ("rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight"): The style to play the song in, as on `clips.partsFromChords`.
- `--clock` (string): The clock whose song to change. Default: the first clock.
- `--tempo` (boolean): Also set the clock to the tempo of the style's stock chart. Default false.

Example, the same song as a disco track:

```sh
signalbox project restyle disco
```

### signalbox project new

Start a new project: empty, or from a template.

```
signalbox project new [--template <string>]
```

- `--template` (string): A template's id from project.templates. Leave out for an empty project.

Example, new project:

```sh
signalbox project new
```

### signalbox project templates

List the project templates.

```
signalbox project templates
```

Example, the built-in templates:

```sh
signalbox project templates
```

### signalbox project save-template

Save the open project as a template. Only from this computer.

```
signalbox project save-template <name> [--replace]
```

- `<name>` (string): The template's name. Letters, digits, spaces, - and _ are kept; anything else becomes _.
- `--replace` (boolean): Overwrite a template of the same name.

Example, keep this setup:

```sh
signalbox project save-template 'My band'
```

### signalbox project save

Save the project to a folder on this computer. Only from this computer.

```
signalbox project save <folder>
```

- `<folder>` (string): The project folder; created if needed. Holds project.json and an audio folder.

Example, save to a folder:

```sh
signalbox project save '{tmp}/my-song'
```

### signalbox project open

Open a project folder, a project.json or a scene file from this computer. Only from this computer.

```
signalbox project open <path>
```

- `<path>` (string): The folder or file.

Example, open a saved project:

```sh
signalbox project open '{tmp}/my-song'
```

## theme

### signalbox theme list

List the themes there are and which one is in use.

```
signalbox theme list
```

Example, the built-in themes:

```sh
signalbox theme list
```

### signalbox theme get

Get a theme with every token filled in (the one in use when no id is given).

```
signalbox theme get [--id <string>]
```

- `--id` (string): The theme; default the one in use.

Example, the light theme's accent colour:

```sh
signalbox theme get --id light
```

### signalbox theme set

Switch to a theme. The app redraws at once and remembers the choice.

```
signalbox theme set <id>
```

- `<id>` (string): The theme.

Example, switch to the light theme:

```sh
signalbox theme set light
```

### signalbox theme save

Save a theme to the user's themes folder, replacing one with the same id.

```
signalbox theme save <theme> [--activate]
```

- `<theme>` (json): The theme, as in a theme file.
- `--activate` (boolean): Also switch to it.

Example, a dark theme with an orange accent:

```sh
signalbox theme save '{"id":"ember","name":"Ember","colors":{"accent":"#ff7a1a","controlFill":"#ff7a1a"}}' --activate
```

### signalbox theme remove

Remove a theme from the user's themes folder.

```
signalbox theme remove <id>
```

- `<id>` (string): The theme.

Example, remove a saved theme:

```sh
signalbox theme remove ember
```

### signalbox theme tokens

List every token a theme can set, with its default and what it colours or sizes.

```
signalbox theme tokens
```

Example, the first token:

```sh
signalbox theme tokens
```

### signalbox theme check

Check a theme without saving it.

```
signalbox theme check <theme>
```

- `<theme>` (json): The theme, as in a theme file.

Example, a misspelt token:

```sh
signalbox theme check '{"id":"oops","colors":{"acent":"#ff0000"}}'
```

## layout

### signalbox layout list

List the window layouts there are and which one is in use.

```
signalbox layout list
```

Example, the built-in layouts:

```sh
signalbox layout list
```

### signalbox layout get

Get a layout with every region and track setting filled in (the one in use, with its changes, when no id is given).

```
signalbox layout get [--id <string>]
```

- `--id` (string): The layout; default the one in use.

Example, where the mixer starts:

```sh
signalbox layout get --id default
```

### signalbox layout set

Switch to a layout. The window rearranges at once and remembers it.

```
signalbox layout set <id>
```

- `<id>` (string): The layout.

Example, switch to tracks with their headers on the right:

```sh
signalbox layout set headers-right
```

### signalbox layout save

Save a layout to the user's layouts folder, replacing one with the same id.

```
signalbox layout save <layout> [--activate]
```

- `<layout>` (json): The layout, as in a layout file.
- `--activate` (boolean): Also switch to it.

Example, the mixer in the right rail:

```sh
signalbox layout save '{"id":"mix-right","name":"Mix on the right","regions":{"right":{"open":true,"size":520,"views":["mix"],"active":"mix"}}}' --activate
```

### signalbox layout remove

Remove a layout from the user's layouts folder.

```
signalbox layout remove <id>
```

- `<id>` (string): The layout.

Example, remove a saved layout:

```sh
signalbox layout remove mine
```

### signalbox layout check

Check a layout without saving it.

```
signalbox layout check <layout>
```

- `<layout>` (json): The layout, as in a layout file.

Example, a header on the wrong side:

```sh
signalbox layout check '{"id":"oops","tracks":{"header":"top"}}'
```

## extensions

### signalbox extensions list

List installed extensions and whether each is running.

```
signalbox extensions list
```

Example, list extensions:

```sh
signalbox extensions list
```

### signalbox extensions install

Install an extension from a folder on this computer and start it. Only from this computer.

```
signalbox extensions install <path>
```

- `<path>` (string): The extension's folder, holding signalbox-extension.json.

Example, install the step sequencer:

```sh
signalbox extensions install '{repo}/extensions/step-sequencer'
```

### signalbox extensions uninstall

Stop and forget an extension. Its folder is left alone.

```
signalbox extensions uninstall <extension>
```

- `<extension>` (string): The extension's id.

Example, uninstall the step sequencer:

```sh
signalbox extensions uninstall org.signalbox.step-sequencer
```

### signalbox extensions set-enabled

Start or stop an extension, and remember the choice.

```
signalbox extensions set-enabled <extension> <enabled>
```

- `<extension>` (string): The extension's id.
- `<enabled>` (boolean): True to run it.

Example, disable the step sequencer:

```sh
signalbox extensions set-enabled org.signalbox.step-sequencer false
```

### signalbox extensions restart

Restart an extension's process, picking up changed files.

```
signalbox extensions restart <extension>
```

- `<extension>` (string): The extension's id.

Example, restart the step sequencer:

```sh
signalbox extensions restart org.signalbox.step-sequencer
```

### signalbox extensions grant

Allow the permissions an extension has asked for since it was installed. Only from this computer.

```
signalbox extensions grant <extension> [--permissions <json>]
```

- `<extension>` (string): The extension's id.
- `--permissions` (json): Which waiting permissions to allow. Left out: all of them.

Example, nothing waiting: the extension is returned as it is:

```sh
signalbox extensions grant org.signalbox.step-sequencer
```

### signalbox extensions logs

Read the last lines an extension printed, and Signalbox's notes about it.

```
signalbox extensions logs <extension> [--lines <integer>]
```

- `<extension>` (string): The extension's id.
- `--lines` (integer): How many of the most recent lines to return (default 100).

Example, why did the step sequencer stop?:

```sh
signalbox extensions logs org.signalbox.step-sequencer --lines 20
```

## sync

### signalbox sync get

Which clocks send MIDI clock, follow MIDI clock and follow Ableton Link, and whether MIDI timecode is sent.

```
signalbox sync get
```

Example, read the sync settings:

```sh
signalbox sync get
```

### signalbox sync set

Choose which clocks send MIDI clock, follow MIDI clock and follow Ableton Link, and set MIDI timecode out. Leave a field out to keep it.

```
signalbox sync set [--midi-clock-out <string>] [--midi-clock-in <string>] [--link <string>] [--timecode-fps <integer>] [--timecode-offset-seconds <number>] [--timecode-in] [--ltc-input <integer>]
```

- `--midi-clock-out` (string): Clock to send as MIDI clock.
- `--midi-clock-in` (string): Clock to follow incoming MIDI clock.
- `--link` (string): Clock to follow Ableton Link.
- `--timecode-fps` (0 | 24 | 25 | 30): Send MIDI timecode for the timeline at this many frames a second; 0 turns it off.
- `--timecode-offset-seconds` (number): The time of day at the start of the timeline, in seconds (3600 for 01:00:00:00).
- `--timecode-in` (boolean): Follow incoming MIDI timecode with the transport.
- `--ltc-input` (integer): Follow timecode arriving as audio (LTC) on this hardware input, 1 for the first; 0 turns it off.

Example, send clock A as MIDI clock:

```sh
signalbox sync set --midi-clock-out a
```

## clips

### signalbox clips trim

Trim a clip to a new start and end.

```
signalbox clips trim <track> <clip> <start> <end>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<start>` (number): The new start, in quarters on the track's clock.
- `<end>` (number): The new end, in quarters on the track's clock.

Example, keep the middle of a MIDI clip:

```sh
signalbox clips trim bells c1 1 3
```

### signalbox clips split

Split a clip in two.

```
signalbox clips split <track> <clip> <at>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<at>` (number): Where to cut, in quarters on the track's clock. Must be inside the clip.

Example, cut a four-quarter clip in the middle:

```sh
signalbox clips split bells c1 2
```

### signalbox clips arrange

Put clips of one track in a new order.

```
signalbox clips arrange <track> <clips>
```

- `<track>` (string): The track's id.
- `<clips>` (json): The clips, in the order they should play.

Example, swap two clips:

```sh
signalbox clips arrange bells '["c2","c1"]'
```

### signalbox clips split-at

Split clips at moments in time, across tracks.

```
signalbox clips split-at <at> [--clips <json>] [--tracks <json>]
```

- `<at>` (json): Where to cut, in seconds from the start of the timeline. Times outside a clip leave it alone.
- `--clips` (json): The clips to cut.
- `--tracks` (json): Cut every clip on these tracks.

Example, cut a track's clips at one second:

```sh
signalbox clips split-at '[1]' --tracks '["bells"]'
```

### signalbox clips crop

Crop clips to a stretch of time, across tracks.

```
signalbox clips crop <from> <to> [--clips <json>] [--tracks <json>]
```

- `<from>` (number): Where the stretch starts, in seconds from the start of the timeline.
- `<to>` (number): Where it ends, in seconds. After `from`.
- `--clips` (json): The clips to crop.
- `--tracks` (json): Crop every clip on these tracks.

Example, keep the second beat of a one-bar clip:

```sh
signalbox clips crop 0.5 1 --tracks '["drums"]'
```

### signalbox clips clear

Empty a stretch of time on some tracks or on all of them, leaving a gap.

```
signalbox clips clear <from> <to> [--tracks <json>]
```

- `<from>` (number): Where the stretch starts, in seconds from the start of the timeline.
- `<to>` (number): Where it ends, in seconds. After `from`.
- `--tracks` (json): Clear these tracks only. Default: every track.

Example, take the second beat out of a one-bar clip:

```sh
signalbox clips clear 0.5 1 --tracks '["drums"]'
```

### signalbox clips link

Link clips so they share their content.

```
signalbox clips link <clips>
```

- `<clips>` (json): Two or more MIDI clips, or two or more audio clips of one file. The first one's content becomes everyone's.

Example, make the second clip a linked copy of the first:

```sh
signalbox clips link '[{"track":"bells","clip":"c1"},{"track":"bells","clip":"c2"}]'
```

### signalbox clips unlink

Unlink clips so each keeps its own content.

```
signalbox clips unlink <clips>
```

- `<clips>` (json): The clips to unlink.

Example, a clip that is not linked is left alone:

```sh
signalbox clips unlink '[{"track":"bells","clip":"c1"}]'
```

### signalbox clips capture

Make a clip of what was just played, without having recorded it.

```
signalbox clips capture [--track <string>]
```

- `--track` (string): The track to capture on. Left out: every track that heard something.

Example, keep the note just played:

```sh
signalbox clips capture --track bells
```

### signalbox clips join

Join clips on a track into one.

```
signalbox clips join <track> <clips>
```

- `<track>` (string): The track's id.
- `<clips>` (json): The clips to join, at least two.

Example, join two MIDI clips with a gap between them:

```sh
signalbox clips join bells '["c1","c2"]'
```

### signalbox clips duplicate

Copy a clip to another place on its track.

```
signalbox clips duplicate <track> <clip> <start>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<start>` (number): Where the copy starts, in quarters on the track's clock.

Example, copy a clip to quarter 8:

```sh
signalbox clips duplicate bells c1 8
```

### signalbox clips repeat

Repeat a clip: copies one after another from its end, a number of them or up to a time.

```
signalbox clips repeat <track> <clip> [--times <integer>] [--until <number>] [--to-end]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--times` (integer): How many copies. 1 when `until` and `toEnd` are left out too.
- `--until` (number): Fill up to this time, in seconds from the timeline start.
- `--to-end` (boolean): Fill up to where the last clip of the project ends.

Example, three more of a one-bar clip:

```sh
signalbox clips repeat drums c1 --times 3
```

### signalbox clips set-loop

Loop the start of a clip's content.

```
signalbox clips set-loop <track> <clip> <loop>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<loop>` (number): Loop length in quarters; 0 turns looping off.

Example, loop the first bar:

```sh
signalbox clips set-loop bells c1 1
```

### signalbox clips set-pattern

Write a MIDI clip as a text pattern.

```
signalbox clips set-pattern <track> <clip> <pattern> [--cycle <number>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<pattern>` (string): The pattern text; empty to make the clip an ordinary one again.
- `--cycle` (number): Quarters one cycle lasts. Left out: what the clip had before, or one bar of the track's clock.

Example, kick and snare, turn about, over four quarters:

```sh
signalbox clips set-pattern bells c1 'bd sn bd sn' --cycle 4
```

### signalbox clips set-fades

Set an audio clip's fade-in and fade-out.

```
signalbox clips set-fades <track> <clip> [--fade-in <number>] [--fade-out <number>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--fade-in` (number): Fade-in in seconds.
- `--fade-out` (number): Fade-out in seconds.

Example, fade a sample in and out:

```sh
signalbox clips set-fades bells c1 --fade-in 0.01 --fade-out 0.5
```

### signalbox clips crossfade

Crossfade an audio clip into the clip that follows it.

```
signalbox clips crossfade <track> <clip> [--seconds <number>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The earlier clip's id.
- `--seconds` (number): Crossfade length in seconds. 0 removes it.

Example, smooth a cut:

```sh
signalbox clips crossfade bells c1 --seconds 0.05
```

### signalbox clips set-warp

Set an audio clip's warp markers.

```
signalbox clips set-warp <track> <clip> <markers>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<markers>` (json): The markers, in any order.

Example, play the first half second over a whole quarter:

```sh
signalbox clips set-warp bells c1 '[{"quarter":0,"time":0},{"quarter":1,"time":0.25}]'
```

### signalbox clips warp-to-grid

Quantize audio: pull the hits of an audio clip onto the grid.

```
signalbox clips warp-to-grid <track> <clip> [--grid <number>] [--strength <number>] [--sensitivity <number>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--grid` (number): Quarters between grid lines (0.25 = sixteenths).
- `--strength` (number): How far each hit moves toward its line, 0 to 1.
- `--sensitivity` (number): 0 finds only strong hits, 1 soft attacks too.

### signalbox clips set-gain

Set a clip's gain.

```
signalbox clips set-gain <track> <clip> <gain>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<gain>` (number): Linear gain, 0 to 8 (1 leaves the sound as it is).

Example, halve a sample's level:

```sh
signalbox clips set-gain bells c1 0.5
```

### signalbox clips set-follow-tempo

Make an audio clip follow the track's tempo, or play at its own speed.

```
signalbox clips set-follow-tempo <track> <clip> <on> [--bpm <number>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<on>` (boolean): true to follow the tempo, false for the source's own speed.
- `--bpm` (number): The tempo the source was played at. Left out: the tempo at the clip now, so nothing changes until the tempo does.

Example, a sample recorded at 100 bpm:

```sh
signalbox clips set-follow-tempo bells c1 true --bpm 100
```

### signalbox clips rename

Rename a clip.

```
signalbox clips rename <track> <clip> <name>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<name>` (string): The new name.

Example, name a clip:

```sh
signalbox clips rename bells c1 Verse
```

### signalbox clips set-muted

Mute or unmute a clip.

```
signalbox clips set-muted <track> <clip> <muted>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<muted>` (boolean): True to silence the clip.

Example, mute a clip:

```sh
signalbox clips set-muted bells c1 true
```

### signalbox clips set-colour

Give a clip a colour of its own.

```
signalbox clips set-colour <track> <clip> <colour>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<colour>` (integer): 0 to 5 for one of the theme's six colours, -1 for the track's colour again.

Example, colour a clip:

```sh
signalbox clips set-colour bells c1 2
```

### signalbox clips set-lane

Move a clip to another lane.

```
signalbox clips set-lane <track> <clip> <lane>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<lane>` (integer): 0 for the first lane.

Example, put a clip on the second lane:

```sh
signalbox clips set-lane bells c1 1
```

### signalbox clips comp

Choose which take is heard over a range (comping).

```
signalbox clips comp <track> <clip> [--start <number>] [--end <number>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--start` (number): Quarters on the track's clock. Left out: the clip's start.
- `--end` (number): Quarters on the track's clock. Left out: the clip's end.

Example, use the second take for quarters 1 to 3:

```sh
signalbox clips comp bells c2 --start 1 --end 3
```

### signalbox clips set-envelope

Replace an audio clip's gain envelope.

```
signalbox clips set-envelope <track> <clip> <envelope>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<envelope>` (json): The new points, in any order.

Example, duck the tail of a sample:

```sh
signalbox clips set-envelope bells c1 '[{"at":0.5,"gain":1},{"at":0,"gain":1},{"at":1,"gain":0.25}]'
```

### signalbox clips reverse

Play an audio clip backwards.

```
signalbox clips reverse <track> <clip>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.

Example, reverse a sample:

```sh
signalbox clips reverse bells c1
```

### signalbox clips normalize

Set an audio clip's gain so its loudest moment reaches a level.

```
signalbox clips normalize <track> <clip> [--peak <number>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--peak` (number): The level to reach, in dBFS.

Example, normalize to -1 dBFS:

```sh
signalbox clips normalize bells c1 --peak -1
```

### signalbox clips transients

Find where sounds start inside an audio clip.

```
signalbox clips transients <track> <clip> [--sensitivity <number>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--sensitivity` (number): 0 finds only strong hits, 1 soft attacks too.

Example, a single bell has no cut points after its start:

```sh
signalbox clips transients bells c1
```

### signalbox clips to-midi

Write the notes heard in an audio clip as a MIDI clip.

```
signalbox clips to-midi <track> <clip> [--mode <string>] [--to-track <string>] [--sensitivity <number>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--mode` ("melody" | "expressive" | "drums"): melody (one note at a time), expressive (melody with each note's pitch movement as its own bend) or drums.
- `--to-track` (string): A track that holds notes, to put the clip on. Left out: a new track.
- `--sensitivity` (number): 0 keeps only clear, loud notes and strong hits; 1 takes quiet ones too.

Example, turn a bell sample into its note on a new track:

```sh
signalbox clips to-midi bells c1
```

### signalbox clips to-tracks-by-pitch

Put each pitch of a MIDI clip on a track of its own.

```
signalbox clips to-tracks-by-pitch <track> <clip>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.

Example, a kick and a snare each get a track:

```sh
signalbox clips to-tracks-by-pitch drums c1
```

### signalbox clips call-and-answer

Split a part into a call and an answer on two tracks.

```
signalbox clips call-and-answer <track> <clip> [--bars <integer>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--bars` (1 | 2 | 4): How long each phrase is: 1 (the default), 2 or 4 bars.

Example, two bars become a bar each:

```sh
signalbox clips call-and-answer drums c1
```

### signalbox clips from-looper

Keep a Looper's loop as an audio clip.

```
signalbox clips from-looper <track> <slot> [--to-track <string>] [--start <number>]
```

- `<track>` (string): The track's id.
- `<slot>` (integer): The slot the Looper is in (1 and up).
- `--to-track` (string): An audio track to put the clip on. Left out: the looper's track if it is an audio track, else a new audio track.
- `--start` (number): Where the clip starts, in quarters on the track's clock. Left out: the bar line at or before the playhead.

### signalbox clips slice

Cut a clip into pieces.

```
signalbox clips slice <track> <clip> [--at <json>] [--bars] [--every <number>] [--sensitivity <number>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--at` (json): Where to cut, in quarters on the track's clock. Positions outside the clip are skipped.
- `--bars` (boolean): True to cut at every bar line inside the clip.
- `--every` (number): Cut every so many quarters, on the grid.
- `--sensitivity` (number): Without `at`: how readily transients are found, 0 to 1.

Example, cut a clip into quarters:

```sh
signalbox clips slice bells c1 --at '[3,1,2,7]'
```

### signalbox clips peaks

Read an audio clip's waveform for drawing.

```
signalbox clips peaks <track> <clip> [--points <integer>] [--from <integer>] [--to <integer>]
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `--points` (integer): How many pieces.
- `--from` (integer): First source frame. Default: the start of the source.
- `--to` (integer): Source frame to stop before. Default: the end of the source.

Example, four points of a bell:

```sh
signalbox clips peaks bells c1 --points 4
```

## ports

### signalbox ports register

Register an output port: this connection then receives a ports.frame event for it about rateHz times a second, ahead of time.

```
signalbox ports register <id> [--name <string>] [--rate-hz <number>] [--latency-ms <number>] [--lead-ms <number>] [--mirror <string>]
```

- `<id>` (string): The port's id, unique in this session.
- `--name` (string): A display name. Default: the id.
- `--rate-hz` (number): Default 40.
- `--latency-ms` (number): Default 0.
- `--lead-ms` (number): Default 120.
- `--mirror` (string): Receive the frames of the tracks routed to this other port as well, e.g. a visualizer next to a driver.

Example, register a DMX port:

```sh
signalbox ports register dmx --name DMX
```

### signalbox ports unregister

Remove an output port this connection registered.

```
signalbox ports unregister <id>
```

- `<id>` (string): The port's id.

Example, remove the DMX port:

```sh
signalbox ports unregister dmx
```

### signalbox ports list

List the output ports registered now.

```
signalbox ports list
```

Example, no ports yet:

```sh
signalbox ports list
```

## signals

### signalbox signals register-type

Offer a kind of signal track (its lanes, port and mixer controls) that people can add from the app or tracks.add.

```
signalbox signals register-type <id> <name> <lanes> [--port <string>] [--loop <number>] [--controls <json>]
```

- `<id>` (string): The type's id; use your extension id as a prefix, e.g. org.example.dmx/light.
- `<name>` (string): A display name, also the base of new tracks' names.
- `--port` (string): Port for new tracks.
- `--loop` (number): Loop length for new tracks in quarters; 0 for none.
- `<lanes>` (json): Template lanes for new tracks.
- `--controls` (json): Mixer controls for tracks of this type, kept as declared.

Example, offer a one-channel light:

```sh
signalbox signals register-type org.example/light Light '[{"id":"dim","name":"Dimmer","min":0,"max":255,"address":"1/1"}]' --port dmx
```

### signalbox signals list-types

List the signal track types offered now.

```
signalbox signals list-types
```

Example, no types yet:

```sh
signalbox signals list-types
```

### signalbox signals get

A signal track's lanes, loop and port.

```
signalbox signals get <track>
```

- `<track>` (string): A signal track's id.

Example, read a new signal track:

```sh
signalbox signals get t3
```

### signalbox signals set

Change a signal track's port, loop or lanes (all lanes at once). Leave a field out to keep it. One undo step.

```
signalbox signals set <track> [--port <string>] [--loop <number>] [--lanes <json>]
```

- `<track>` (string): A signal track's id.
- `--port` (string): Output port id; "" for none.
- `--loop` (number): Repeat every this many quarters; 0 plays once.
- `--lanes` (json): Every lane, replacing the current ones.

Example, loop a 7/8 bar on the DMX port:

```sh
signalbox signals set t3 --port dmx --loop 3.5
```

### signalbox signals set-lane

Add or replace one lane of a signal track (matched by id). One undo step.

```
signalbox signals set-lane <track> <lane>
```

- `<track>` (string): A signal track's id.
- `<lane>` (json): The lane; an existing lane with the same id is replaced.

Example, fade up over a bar:

```sh
signalbox signals set-lane t3 '{"id":"value","points":[{"quarter":0,"value":0},{"quarter":4,"value":1}]}'
```

## project

### signalbox project preload

Read the next project ahead of time, while this one keeps playing, so project.open of the same path starts at once. Only from this computer.

```
signalbox project preload <path>
```

- `<path>` (string): The folder or file, as for project.open.

Example, preload the next song:

```sh
signalbox project preload '{tmp}/next-song'
```

## show

### signalbox show get

Performance mode: whether show-safe is on, and the preloaded next project.

```
signalbox show get
```

Example, read the show state:

```sh
signalbox show get
```

### signalbox show set

Turn show-safe mode on or off.

```
signalbox show set <safe>
```

- `<safe>` (boolean): True to lock structural edits.

Example, lock the show:

```sh
signalbox show set true
```

## bus

### signalbox bus post

Send a message to every client listening for bus.message: a way for an extension's panel and its process (or two extensions) to talk.

```
signalbox bus post <topic> [--data <undefined>]
```

- `<topic>` (string): What the message is about; use your extension id, or id/something.
- `--data` (undefined): Anything JSON.

Example, ask a setlist for its state:

```sh
signalbox bus post org.example.demo --data '{"want":"state"}'
```

## clips

### signalbox clips set-controls

Replace a MIDI clip's controller points: CCs, pitch bend and pressure.

```
signalbox clips set-controls <track> <clip> <controls>
```

- `<track>` (string): The track's id.
- `<clip>` (string): The clip's id.
- `<controls>` (json): The new points, in any order.

Example, a mod wheel swell:

```sh
signalbox clips set-controls bells c1 '[{"start":0,"cc":1,"value":0},{"start":2,"cc":1,"value":1},{"start":1,"cc":128,"value":0.5}]'
```

## markers

### signalbox markers list

List the markers, in time order.

```
signalbox markers list
```

Example, no markers yet:

```sh
signalbox markers list
```

### signalbox markers add

Add a marker at a time on the timeline.

```
signalbox markers add <seconds> [--name <string>] [--colour <json>] [--end <json>]
```

- `<seconds>` (number): Seconds from the start.
- `--name` (string): Shown in the markers lane.
- `--colour` (json): Index into the theme's clock colours; null or left out for the default.
- `--end` (json): Its end marker, in seconds, after the marker (its section and cue end there); left out for none.

Example, mark the chorus:

```sh
signalbox markers add 32 --name Chorus
```

### signalbox markers write-form

Lay a song's form out as markers, written as text.

```
signalbox markers write-form <text> [--clock <string>] [--at <number>] [--replace]
```

- `<text>` (string): The sections, for example `Intro 4 | Verse 8 | Chorus 8`.
- `--clock` (string): The clock whose bars are counted. The first clock when left out.
- `--at` (number): Seconds from the start where the form begins; it starts on the bar line at or after this. Default 0.
- `--replace` (boolean): `true` also removes the markers after the end of the form, so a changed form replaces the old one whole. Default `false`: only markers inside the stretch the form covers go.

Example, a short song at 120 BPM in 4/4:

```sh
signalbox markers write-form 'Intro 2 | Verse 4 | Chorus 4 | Verse 4'
```

### signalbox markers from-clips

Mark the sections of a song arranged without markers, from where the playing tracks change.

```
signalbox markers from-clips [--clock <string>]
```

- `--clock` (string): The clock whose bars are counted. The first clock when left out.

Example, the bells come in at bar 3:

```sh
signalbox markers from-clips
```

### signalbox markers name-by-parts

Name sections that only have letters, from how many tracks play in each.

```
signalbox markers name-by-parts [--clock <string>]
```

- `--clock` (string): The clock whose bars are counted. The first clock when left out.

Example, the drums alone, then everyone:

```sh
signalbox markers name-by-parts
```

### signalbox markers form

Read the song's sections back as text.

```
signalbox markers form [--clock <string>]
```

- `--clock` (string): The clock whose bars are counted. The first clock when left out.

Example, two sections and an End marker at 120 BPM in 4/4:

```sh
signalbox markers form
```

### signalbox markers outline

Read the song as sections: where each is, its chords and which tracks play in it.

```
signalbox markers outline [--clock <string>]
```

- `--clock` (string): The clock whose bars and chords to read. Default: the first clock.

Example, a verse and a chorus:

```sh
signalbox markers outline
```

### signalbox markers update

Rename, move or recolour a marker.

```
signalbox markers update <id> [--name <string>] [--seconds <number>] [--colour <json>] [--end <json>]
```

- `<id>` (string): The marker.
- `--name` (string): New name.
- `--seconds` (number): New time, seconds from the start.
- `--colour` (json): Index into the theme's clock colours; null for the default.
- `--end` (json): Its end marker, in seconds, after the marker; null removes it. Left out on update, the end moves with the marker.

Example, move a marker:

```sh
signalbox markers update m1 --seconds 40
```

### signalbox markers remove

Remove a marker.

```
signalbox markers remove <id>
```

- `<id>` (string): The marker.

Example, remove a marker:

```sh
signalbox markers remove m1
```

### signalbox markers duplicate-section

Play a section twice: the stretch from a marker to the next one.

```
signalbox markers duplicate-section <id>
```

- `<id>` (string): The marker the section starts at.

Example, the verse twice:

```sh
signalbox markers duplicate-section m1
```

### signalbox markers fill-sections

Copy a section's clips over every other section of the same name.

```
signalbox markers fill-sections <id>
```

- `<id>` (string): The marker the section starts at.

Example, every verse like the first:

```sh
signalbox markers fill-sections m1
```

### signalbox markers transpose-section

Move one section up or down by semitones: its notes and its chords.

```
signalbox markers transpose-section <id> <semitones> [--key] [--to-end] [--tracks <json>]
```

- `<id>` (string): The marker the section starts at.
- `<semitones>` (integer): How far to move, -24 to 24, not 0.
- `--key` (boolean): Move the key too over the section, on every clock that has one: a key change at the section's start and one back at its end (the clock's own key when the section starts the song). The app's menu does. Default false.
- `--to-end` (boolean): Move everything from the marker to the end of the song, not only its section. Default false.
- `--tracks` (json): Move only these tracks' notes, and leave the chords and keys alone. Left out: every pitched MIDI track, and the chords.

Example, the second half of a clip up a tone:

```sh
signalbox markers transpose-section m1 2
```

### signalbox markers fade-section

Fade the song out, or in, over a section.

```
signalbox markers fade-section <id> [--direction <string>]
```

- `<id>` (string): The marker the section starts at.
- `--direction` ("out" | "in"): Default out.

Example, fade out from the chorus to the end:

```sh
signalbox markers fade-section m1
```

### signalbox markers fade-out-ending

End the song the way records do: the last section once more, fading out.

```
signalbox markers fade-out-ending
```

Example, the chorus once more, fading:

```sh
signalbox markers fade-out-ending
```

### signalbox markers repeat-lifted

Play the last chorus once more, a step higher.

```
signalbox markers repeat-lifted [--id <string>] [--semitones <integer>]
```

- `--id` (string): The marker of the section to repeat. Left out: the last section named Chorus, Refrain or Hook.
- `--semitones` (integer): How far up the repeat and what follows go. Default 2, a whole tone.

Example, the chorus once more, a tone up:

```sh
signalbox markers repeat-lifted
```

### signalbox markers add-intro

Add an intro made of the song's opening bars.

```
signalbox markers add-intro [--bars <integer>]
```

- `--bars` (integer): How many bars the intro takes. Default 4.

Example, two bars of intro without the drums:

```sh
signalbox markers add-intro --bars 2
```

### signalbox markers add-bridge

Add a bridge before the last chorus: new bars, chords of the key and a part on every track.

```
signalbox markers add-bridge [--before <string>] [--bars <integer>] [--style <string>]
```

- `--before` (string): The marker the bridge leads into. Left out: the last marker named Chorus, Refrain or Hook.
- `--bars` (4 | 8 | 16): How long the bridge is. Default 8.
- `--style` ("rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight"): The feel the bridge's parts are played in, as on `clips.partsFromChords`. Left out, the bridge is played the way the song's drums already play: a song sketched as a swing tune (`project.fromChart` with `style: swing`) has a drum clip named Ride swing, so its bridge gets the ride, a chord on every beat and a walking bass too. A song whose drum clips carry no stock beat's name gets `rock`.

Example, four bars before the chorus:

```sh
signalbox markers add-bridge --bars 4
```

### signalbox markers add-pre-chorus

Add a pre-chorus before every chorus: new bars, chords that climb to the chorus and a part on every track.

```
signalbox markers add-pre-chorus [--bars <integer>] [--style <string>]
```

- `--bars` (2 | 4): How long each pre-chorus is. Default 4.
- `--style` ("rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight"): The feel the parts are played in, as on `markers.addBridge`. Left out, the style the song's drums already play, else `rock`.

Example, two bars into the chorus:

```sh
signalbox markers add-pre-chorus --bars 2
```

### signalbox markers add-solo

Add a solo before the last chorus: a verse's worth of bars over the verse's chords, with another tune on the lead.

```
signalbox markers add-solo [--before <string>] [--style <string>]
```

- `--before` (string): The marker the solo leads into. Left out: the last marker named Chorus, Refrain or Hook.
- `--style` ("rock" | "ballad" | "disco" | "reggae" | "bossa" | "swing" | "house" | "hiphop" | "shuffle" | "motown" | "funk" | "reggaeton" | "trap" | "waltz" | "sixeight" | "twelveeight" | "fivefour" | "seveneight"): The feel the solo's parts are played in, as on `markers.addBridge`. Left out, the style the song's drums already play, else `rock`.

Example, a solo over the verse's two bars:

```sh
signalbox markers add-solo
```

### signalbox markers solo

A track plays a solo in one section.

```
signalbox markers solo <id> [--track <string>] [--variation <integer>]
```

- `<id>` (string): The marker the section starts at.
- `--track` (string): The track that plays the solo. Left out: the track named for the tune, else the highest part in the section.
- `--variation` (integer): Which of the eight tunes, 0 to 7. 5 when left out (the melody sketch uses 0).

Example, the first track takes a solo over the verse:

```sh
signalbox markers solo m1 --track drums
```

### signalbox markers mute-track

Silence one track over a section, or bring it back: drop the drums in the intro.

```
signalbox markers mute-track <id> <track> [--muted]
```

- `<id>` (string): The marker the section starts at.
- `<track>` (string): The track to silence in the section.
- `--muted` (boolean): false brings the track back in the section. Default true.

Example, no drums in the chorus:

```sh
signalbox markers mute-track m1 drums
```

### signalbox markers break-down

Thin a section to its drums, its drums and bass, or everything but the drums, in one step.

```
signalbox markers break-down <id> <keep>
```

- `<id>` (string): The marker the section starts at.
- `<keep>` ("drums" | "rhythm" | "noDrums" | "all"): Which parts go on playing.

Example, the chorus without its drums:

```sh
signalbox markers break-down m1 noDrums
```

### signalbox markers stagger

Bring a section's tracks in one by one, or take them out one by one.

```
signalbox markers stagger <id> [--direction <string>]
```

- `<id>` (string): The marker the section starts at.
- `--direction` ("in" | "out"): `in` (the default) or `out`.

Example, the other part waits two bars for the kit:

```sh
signalbox markers stagger m1 --direction in
```

### signalbox markers drum-feel

Put a section's drums in half time or double time, thin them to the kick and snare, or move the hats to the ride.

```
signalbox markers drum-feel <id> [--feel <string>]
```

- `<id>` (string): The marker the section starts at.
- `--feel` ("half" | "double" | "simple" | "ride"): `half` (the default), `double`, `simple` or `ride`.

Example, the chorus in half time:

```sh
signalbox markers drum-feel m1 --feel half
```

### signalbox markers remove-section

Take a section out: the stretch from a marker to the next one, with the marker.

```
signalbox markers remove-section <id>
```

- `<id>` (string): The marker the section starts at.

Example, take the verse out:

```sh
signalbox markers remove-section m1
```

### signalbox markers move-section

Swap a section with the one after or before it.

```
signalbox markers move-section <id> [--direction <string>]
```

- `<id>` (string): The marker the section starts at.
- `--direction` ("later" | "earlier"): Which neighbour to swap with. Default `later`.

Example, put the verse after the chorus:

```sh
signalbox markers move-section m1
```

### signalbox markers resize-section

Make a section twice or half as long.

```
signalbox markers resize-section <id> [--length <string>]
```

- `<id>` (string): The marker the section starts at.
- `--length` ("double" | "half"): `double` (the default) or `half`.

Example, play the verse twice:

```sh
signalbox markers resize-section m1
```

### signalbox markers insert-section

Open an empty section before a marker.

```
signalbox markers insert-section <before> [--bars <integer>] [--name <string>]
```

- `<before>` (string): The marker the new section goes in front of.
- `--bars` (integer): How long the new section is. Default 4.
- `--name` (string): The new marker's name. Default `Section`.

Example, two bars for a bridge before the chorus:

```sh
signalbox markers insert-section m2 --bars 2 --name Bridge
```

### signalbox markers break-before

Silence the last beat or bar before a marker, so its section lands harder.

```
signalbox markers break-before <id> [--length <string>] [--tracks <string>]
```

- `<id>` (string): The marker the break leads into.
- `--length` ("beat" | "bar" | "stop"): How much goes silent: the last `bar`, the last `beat`, or with `stop` the last bar after its first beat. Default bar.
- `--tracks` ("all" | "drums" | "others"): What stops. Default all.

Example, a bar of silence before the chorus:

```sh
signalbox markers break-before m2
```

### signalbox markers fill-before

Write a drum fill into the bar before a marker, or before every marker.

```
signalbox markers fill-before [--id <string>] [--track <string>] [--fill <string>]
```

- `--id` (string): The marker the fill leads into. Left out: every marker after the start.
- `--track` (string): The drum track. Left out: the first trigger track or track with the Drum Machine.
- `--fill` ("snareRoll" | "tomRun" | "buildUp" | "lastBeat"): Which fill. Left out: they take turns in this order.

Example, a tom run into the chorus:

```sh
signalbox markers fill-before --id m1 --fill tomRun
```

### signalbox markers crash

Put a crash cymbal on the first beat of a section, or of every section.

```
signalbox markers crash [--id <string>] [--track <string>]
```

- `--id` (string): The marker whose section starts with the crash. Left out: every marker where the drums play on the first beat.
- `--track` (string): The drum track. Left out: the first trigger track or track with the Drum Machine.

Example, a crash where the chorus starts:

```sh
signalbox markers crash --id m1
```

### signalbox markers turnaround

Turn the bar before a section to the chord that pulls into it.

```
signalbox markers turnaround <id> [--fit]
```

- `<id>` (string): The marker the section starts at.
- `--fit` (boolean): Move the notes the parts play in that bar onto the new chord. Default true.

Example, g7 before a chorus on C:

```sh
signalbox markers turnaround m1
```

### signalbox markers set-chords

Give one section other chords, and move its parts onto them.

```
signalbox markers set-chords <id> <chords> [--fit]
```

- `<id>` (string): The marker the section starts at.
- `<chords>` (string): The progression, bar by bar. It repeats until the section is full.
- `--fit` (boolean): Move the notes the pitched parts play in the section onto the new chords. Default true.

Example, a chorus on IV I V vi:

```sh
signalbox markers set-chords m1 'IV | I | V | vi'
```

### signalbox markers pickup

Lead one track into a section: three notes that walk up to its first note there.

```
signalbox markers pickup <id> <track>
```

- `<id>` (string): The marker the section starts at.
- `<track>` (string): The pitched MIDI track that plays the pickup.

Example, walk up to the chorus's first note:

```sh
signalbox markers pickup m1 drums
```

### signalbox markers build-into

Make the bars before a marker grow louder, so its section arrives on a build.

```
signalbox markers build-into <id> [--bars <integer>]
```

- `<id>` (string): The marker the build leads into.
- `--bars` (integer): How many bars the build takes. Default 1.

Example, the bar before the chorus grows louder:

```sh
signalbox markers build-into m2
```

### signalbox markers scale-velocities

Make a whole section play softer or louder.

```
signalbox markers scale-velocities <id> <factor>
```

- `<id>` (string): The marker the section starts at.
- `<factor>` (number): What each velocity is multiplied by: under 1 softer, over 1 louder.

Example, the verse plays softer:

```sh
signalbox markers scale-velocities m1 0.8
```

### signalbox markers double-octave

Double a section's parts an octave up.

```
signalbox markers double-octave <id> [--tracks <json>]
```

- `<id>` (string): The marker the section starts at.
- `--tracks` (json): Only these tracks are doubled. Left out, every pitched MIDI track whose notes in the section average C3 (48) or higher, so the bass stays single.

Example, the verse's notes get their octave above:

```sh
signalbox markers double-octave m1
```

### signalbox markers swap-parts

Two tracks trade what they play in one section.

```
signalbox markers swap-parts <id> <track> <with>
```

- `<id>` (string): The marker the section starts at.
- `<track>` (string): One of the two tracks.
- `<with>` (string): The track it trades with.

Example, a new keys track takes the first track's line for the verse:

```sh
signalbox markers swap-parts m1 drums t3
```

### signalbox markers turn-chords

Play a section's chords in another shape.

```
signalbox markers turn-chords <id> [--direction <string>] [--tracks <json>]
```

- `<id>` (string): The marker the section starts at.
- `--direction` ("up" | "down" | "smooth" | "open" | "close"): `up`, `down`, `smooth`, `open` or `close`. Default `up`.
- `--tracks` (json): Only these tracks. Left out, every pitched MIDI track.

Example, the verse's chord one inversion higher:

```sh
signalbox markers turn-chords m1
```

### signalbox markers sketch-song

Turn one section into the sketch of a whole song.

```
signalbox markers sketch-song <id> [--form <string>] [--sections <json>]
```

- `<id>` (string): The marker the section starts at.
- `--form` ("song" | "long" | "dance"): The layout of the song. Default song.
- `--sections` (json): A layout of your own in place of `form`: the names of the sections in order, 2 to 24 of them. Parts sit out by the word each name starts with, as `markers.arrangeByName` reads them.

Example, a loop becomes six sections:

```sh
signalbox markers sketch-song m1
```

### signalbox markers arrange-by-name

Let parts sit out in each section by what the section is called.

```
signalbox markers arrange-by-name
```

Example, the bass waits for the chorus:

```sh
signalbox markers arrange-by-name
```

### signalbox markers dynamics-by-name

Set how hard each section plays by what the section is called.

```
signalbox markers dynamics-by-name
```

Example, the verse comes down under the chorus:

```sh
signalbox markers dynamics-by-name
```

### signalbox markers vary-by-name

Set the verses and the last chorus apart by their names.

```
signalbox markers vary-by-name
```

Example, the verse's drums come down to the kick and snare:

```sh
signalbox markers vary-by-name
```

## mixer

### signalbox mixer controls

List a strip's controls: its faders, knobs and toggles, with their units and values.

```
signalbox mixer controls <strip>
```

- `<strip>` (string): The strip.

Example, a synth track's controls:

```sh
signalbox mixer controls bells
```

### signalbox mixer set-control

Move a control. Follows link groups; undoable; values outside the range are clamped.

```
signalbox mixer set-control <strip> <control> <value>
```

- `<strip>` (string): The strip.
- `<control>` (string): The control's id, from mixer.controls.
- `<value>` (number): The new value, in the control's range (toggles: min or max).

Example, pull the bells down to half:

```sh
signalbox mixer set-control bells gain 0.5
```

### signalbox mixer pin-control

Add a control to a strip: a knob for any parameter of its instruments and effects, or any target.

```
signalbox mixer pin-control <strip> <control>
```

- `<strip>` (string): The strip.
- `<control>` (json): The control.

Example, put the synth's tone on the strip:

```sh
signalbox mixer pin-control bells '{"target":"param:0:tone"}'
```

### signalbox mixer unpin-control

Remove a pinned control.

```
signalbox mixer unpin-control <strip> <control>
```

- `<strip>` (string): The strip.
- `<control>` (string): The control's id, from mixer.controls.

Example, take the tone knob off again:

```sh
signalbox mixer unpin-control bells param:0:tone
```

### signalbox mixer declare-controls

Give a track its own controls, replacing the built-in ones: what an extension's track kind uses.

```
signalbox mixer declare-controls <strip> <controls>
```

- `<strip>` (string): The strip.
- `<controls>` (json): The controls, first fader is the main one unless one says main.

Example, a light: intensity in percent:

```sh
signalbox mixer declare-controls bells '[{"id":"intensity","label":"Intensity","kind":"fader","unit":"%","min":0,"max":100,"target":"port:dmx:1"}]'
```

### signalbox mixer groups

List every group, parents before their children.

```
signalbox mixer groups
```

Example, a new project's Main group:

```sh
signalbox mixer groups
```

### signalbox mixer add-group

Group tracks and groups: a new group goes where its members went (if they agree, else into the main group) and they move into it.

```
signalbox mixer add-group [--name <string>] [--kind <string>] [--members <json>]
```

- `--name` (string): Shown on its strip.
- `--kind` ("sum" | "vca" | "link"): sum (default): the children's audio runs through the group's effects and fader. vca: no audio of its own; its fader scales the children. link: a vca group with link on, so the children move together.
- `--members` (json): Tracks and groups to put in it.

Example, a drum group:

```sh
signalbox mixer add-group --name Drums --members '["drums","bells"]'
```

### signalbox mixer update-group

Change a group: name, kind, link, members, where it goes, its port, fader, pan, mute, intensity and colour.

```
signalbox mixer update-group <group> [--name <string>] [--members <json>] [--gain <number>] [--muted] [--colour <integer>] [--kind <string>] [--link] [--output <string>] [--port <string>] [--pan <number>] [--intensity <number>]
```

- `<group>` (string): The group.
- `--name` (string): New name.
- `--members` (json): Its children: listed strips move in, others move out to where the group goes.
- `--gain` (number): Fader, linear 0 to 4.
- `--muted` (boolean): Mute the group (and so everything inside).
- `--colour` (integer): 0 to 5.
- `--kind` ("sum" | "vca"): sum or vca.
- `--link` (boolean): Children move together.
- `--output` (string): Where it goes.
- `--port` (string): Signal port for signal tracks inside that have none; empty for none.
- `--pan` (number): -1 to 1 (sum groups).
- `--intensity` (number): 0 to 1: scales the level lanes of signal tracks inside.

Example, pull a group down:

```sh
signalbox mixer update-group g1 --gain 0.5
```

### signalbox mixer duplicate-group

Make a second copy of a group with everything inside it.

```
signalbox mixer duplicate-group <group> [--clips]
```

- `<group>` (string): The group.
- `--clips` (boolean): False for the same tracks with no clips. Default true.

Example, a second drum group:

```sh
signalbox mixer duplicate-group g1
```

### signalbox mixer remove-group

Remove a group: its children move to where it went; sends to it turn off.

```
signalbox mixer remove-group <group>
```

- `<group>` (string): The group.

Example, remove a group:

```sh
signalbox mixer remove-group g1
```

### signalbox mixer learn

Learn: the next MIDI control change or OSC message Signalbox receives will move this control. No strip cancels.

```
signalbox mixer learn [--strip <string>] [--control <string>]
```

- `--strip` (string): The strip; leave out to cancel learning.
- `--control` (string): The control's id, from mixer.controls.

Example, learn the bells' fader:

```sh
signalbox mixer learn --strip bells --control gain
```

### signalbox mixer osc-control

Move the control that has learned an OSC address, or teach the address to the control that is waiting to learn.

```
signalbox mixer osc-control <address> [--value <number>]
```

- `<address>` (string): The OSC address, starting with a slash.
- `--value` (number): Where the fader is, from 0 to 1. A button sends 1 for down and 0 for up.

Example, a fader nothing has learned yet:

```sh
signalbox mixer osc-control /1/fader1 --value 0.5
```

### signalbox mixer unlearn

Forget the MIDI control learned for a control.

```
signalbox mixer unlearn <strip> <control>
```

- `<strip>` (string): The strip.
- `<control>` (string): The control's id, from mixer.controls.

### signalbox mixer meters

Read every strip's meters, each sum group's loudness and the mix outputs' loudness.

```
signalbox mixer meters
```

Example, meters before playing:

```sh
signalbox mixer meters
```

### signalbox mixer reset-meters

Clear the clip lights and start the loudness measurements again: every one, or one strip's.

```
signalbox mixer reset-meters [--strip <string>]
```

- `--strip` (string): Only this one: "mix" for the mix outputs, or a sum group's id. Leave out for every meter.

Example, start measuring again:

```sh
signalbox mixer reset-meters
```

### signalbox mixer loudness

Read the full loudness meter of the mix outputs or of a sum group.

```
signalbox mixer loudness [--strip <string>]
```

- `--strip` (string): "mix" (the default) for the mix outputs, or a sum group's id ("master" is the main group).

Example, the main group before playing:

```sh
signalbox mixer loudness --strip main
```

### signalbox mixer spectrum

Read the spectrum of the mix outputs, a sum group or a track, now.

```
signalbox mixer spectrum [--strip <string>] [--bands <integer>]
```

- `--strip` (string): "mix" (the default) for the mix outputs, a sum group's id or a track's id.
- `--bands` (integer): How many bands, 8 to 256 (other values are brought into that range).

Example, eight bands of the main group before playing:

```sh
signalbox mixer spectrum --strip main --bands 8
```

### signalbox mixer set-slot-bypass

Bypass a slot, or bring it back.

```
signalbox mixer set-slot-bypass <strip> <slot> <bypass>
```

- `<strip>` (string): The track, bus or "master".
- `<slot>` (integer): Track slots 0 (instrument) and up, bus slots 0 and up.
- `<bypass>` (boolean): True to bypass.

Example, bypass the bells' instrument:

```sh
signalbox mixer set-slot-bypass bells 0 true
```

### signalbox mixer set-slot-mix

Set how much of a slot's effect to hear (wet/dry).

```
signalbox mixer set-slot-mix <strip> <slot> <mix>
```

- `<strip>` (string): The track, bus or "master".
- `<slot>` (integer): Track slots 0 (instrument) and up, bus slots 0 and up.
- `<mix>` (number): 0 (dry: the effect's input) to 1 (wet: its output, the default).

Example, half wet on the first insert:

```sh
signalbox mixer set-slot-mix bells 1 0.5
```

### signalbox mixer set-slot-sidechain

Make a slot's effect listen to another track or to an audio input (sidechain).

```
signalbox mixer set-slot-sidechain <strip> <slot> <source>
```

- `<strip>` (string): The track, bus or "master".
- `<slot>` (integer): Track slots 0 (instrument) and up, bus slots 0 and up.
- `<source>` (string): The id of the track to listen to, "in:N" for audio input N, or "" for none.

Example, the bells' first insert listens to the drums:

```sh
signalbox mixer set-slot-sidechain bells 1 drums
```

### signalbox mixer move-slot

Move an effect to another position in a strip's chain.

```
signalbox mixer move-slot <strip> <from> <to>
```

- `<strip>` (string): The track, bus or "master".
- `<from>` (integer): The slot to move.
- `<to>` (integer): Where it goes; the slots between shift over.

Example, move the first insert to the end:

```sh
signalbox mixer move-slot bells 1 4
```

### signalbox mixer remove-slot

Take a slot out of a strip's effect chain.

```
signalbox mixer remove-slot <strip> <slot>
```

- `<strip>` (string): The track, bus or "master".
- `<slot>` (integer): The slot to take out: 1 and up on tracks, 0 and up on buses.

Example, remove the first insert:

```sh
signalbox mixer remove-slot bells 1
```

### signalbox mixer modulator-types

List the modulator types and the settings each has.

```
signalbox mixer modulator-types
```

Example, the types:

```sh
signalbox mixer modulator-types
```

### signalbox mixer modulators

Read the modulators of a track or group.

```
signalbox mixer modulators <strip>
```

- `<strip>` (string): The track or group.

Example, a track with none:

```sh
signalbox mixer modulators bells
```

### signalbox mixer set-modulators

Replace the modulators of a track or group.

```
signalbox mixer set-modulators <strip> <modulators>
```

- `<strip>` (string): The track or group.
- `<modulators>` (json): The modulators, in order.

Example, a slow LFO on the pan and an envelope on the gain:

```sh
signalbox mixer set-modulators bells '[{"type":"lfo","settings":{"sync":0,"rate":0.5},"routes":[{"target":"pan","amount":0.6}]},{"type":"envelope","routes":[{"target":"gain","amount":0.5}]}]'
```

### signalbox mixer add-modulator

Add a modulator to a track or group.

```
signalbox mixer add-modulator <strip> <type> [--name <string>] [--source <string>]
```

- `<strip>` (string): The track or group.
- `<type>` (string): lfo, random, steps, envelope, follower or signal.
- `--name` (string): A name to show.
- `--source` (string): follower: the track or group to listen to. signal: "TRACK:LANE" to follow.

Example, an LFO on the bells:

```sh
signalbox mixer add-modulator bells lfo
```

### signalbox mixer remove-modulator

Remove a modulator.

```
signalbox mixer remove-modulator <strip> <id>
```

- `<strip>` (string): The track or group.
- `<id>` (string): The modulator's id, as in mixer.modulators.

Example, remove the LFO:

```sh
signalbox mixer remove-modulator bells m1
```

### signalbox mixer set-modulator-setting

Change one setting of a modulator.

```
signalbox mixer set-modulator-setting <strip> <id> <setting> <value>
```

- `<strip>` (string): The track or group.
- `<id>` (string): The modulator's id, as in mixer.modulators.
- `<setting>` (string): The setting's id: on, depth, rate, division, shape, s1...
- `<value>` (number): Kept within the setting's range.

Example, two cycles a second:

```sh
signalbox mixer set-modulator-setting bells m1 rate 2
```

### signalbox mixer route-modulator

Point a modulator at a control, or change how far it moves it.

```
signalbox mixer route-modulator <strip> <id> <target> <amount>
```

- `<strip>` (string): The track or group.
- `<id>` (string): The modulator's id, as in mixer.modulators.
- `<target>` (string): gain, pan, send:N, param:SLOT:ID or intensity:GROUP.
- `<amount>` (number): -1 to 1; 0 removes the route.

Example, the LFO moves the pan:

```sh
signalbox mixer route-modulator bells m1 pan 0.5
```

## kinds

### signalbox kinds list

List the track kinds: bundled ones (audio, midi, signal, trigger), packages from the kinds folder and ones registered by extensions.

```
signalbox kinds list
```

Example, the bundled kinds:

```sh
signalbox kinds list
```

### signalbox kinds get

One track kind.

```
signalbox kinds get <kind>
```

- `<kind>` (string): The kind's id.

Example, the audio kind:

```sh
signalbox kinds get audio
```

### signalbox kinds register

Offer a track kind, or replace one with the same id while this connection is open.

```
signalbox kinds register <kind>
```

- `<kind>` (json): The kind, as in a package's signalbox-kind.json.

Example, offer a motor axis track:

```sh
signalbox kinds register '{"id":"org.example.axis","name":"Motor axis","holds":["signal"],"signal":{"type":"","port":"","loop":0,"lanes":[{"id":"position","name":"Position","max":1,"address":"/axis/position"}]},"colour":"#0d9488"}'
```

### signalbox kinds unregister

Take back a track kind this connection registered.

```
signalbox kinds unregister <kind>
```

- `<kind>` (string): The kind's id.

Example, take back the motor axis kind:

```sh
signalbox kinds unregister org.example.axis
```

### signalbox kinds set-enabled

Turn a track kind on or off, and remember the choice.

```
signalbox kinds set-enabled <kind> <enabled>
```

- `<kind>` (string): The kind's id.
- `<enabled>` (boolean): True to offer it.

Example, turn off signal tracks:

```sh
signalbox kinds set-enabled signal false
```

### signalbox kinds reload

Read the kinds folder again (~/.signalbox/kinds), after adding, changing or removing a package. Only from this computer.

```
signalbox kinds reload
```

Example, nothing in the folder yet:

```sh
signalbox kinds reload
```

## library

### signalbox library list

List everything installed on this computer: extensions, track kinds, signal track types, sound modules, themes and layouts. Only from this computer.

```
signalbox library list [--type <string>]
```

- `--type` ("extension" | "kind" | "signal-type" | "module" | "theme" | "layout"): Only items of this type.

Example, the track kinds:

```sh
signalbox library list --type kind
```

### signalbox library set-enabled

Turn an extension, track kind or sound module on or off, and remember the choice. Only from this computer.

```
signalbox library set-enabled <item> <enabled>
```

- `<item>` (string): The item's id from library.list.
- `<enabled>` (boolean): True to turn it on.

Example, turn off the signal track kind:

```sh
signalbox library set-enabled kind:signal false
```

### signalbox library reload

Read an item's files again: restart an extension, or read the kinds folder again. Only from this computer.

```
signalbox library reload [--item <string>]
```

- `--item` (string): The item's id from library.list; leave out for every folder.

Example, read every folder again:

```sh
signalbox library reload
```

### signalbox library remove

Remove something installed: forget an extension, or move a theme, layout, kind package or module out of the user's folders. Only from this computer.

```
signalbox library remove <item>
```

- `<item>` (string): The item's id from library.list.

## performance

### signalbox performance get

Read the CPU load, late audio callbacks and dropouts, overall and per track.

```
signalbox performance get
```

Example, read the load:

```sh
signalbox performance get
```

### signalbox performance reset

Start the peaks and the late and dropout counts again.

```
signalbox performance reset
```

Example, start counting again:

```sh
signalbox performance reset
```

## samples

### signalbox samples roots

List the library folders and how the scan is going.

```
signalbox samples roots
```

Example, a new library:

```sh
signalbox samples roots
```

### signalbox samples add-root

Add a sample folder to the library and scan it. Only from this computer.

```
signalbox samples add-root <path>
```

- `<path>` (string): The folder.

Example, add a folder:

```sh
signalbox samples add-root '{repo}/tests/references'
```

### signalbox samples remove-root

Take a folder out of the library. Only from this computer.

```
signalbox samples remove-root <path>
```

- `<path>` (string): The folder, as samples.roots lists it.

### signalbox samples scan

Look for new, changed and deleted files in the library folders.

```
signalbox samples scan [--path <string>]
```

- `--path` (string): One library folder; left out, all of them.

Example, nothing to scan:

```sh
signalbox samples scan
```

### signalbox samples sources

Folders where sample apps keep their downloads, found on this computer or not.

```
signalbox samples sources
```

Example, what is known:

```sh
signalbox samples sources
```

### signalbox samples add-remote

List samples that are kept somewhere else and not on this computer yet.

```
signalbox samples add-remote <samples> [--provider <string>]
```

- `<samples>` (json): Up to 2000 per call.
- `--provider` (string): Who fetches them, when the caller is not an extension.

Example, one kick that is still in the store:

```sh
signalbox samples add-remote '[{"path":"{tmp}/cloud/kick.wav","bytes":88244,"seconds":0.5,"sampleRate":44100,"channels":2,"type":"one-shot","category":"kick"}]' --provider org.example.store
```

### signalbox samples remove-remote

Forget away samples.

```
signalbox samples remove-remote [--paths <json>] [--provider <string>]
```

- `--paths` (json): Which; left out, all of them.
- `--provider` (string): Whose, when the caller is not an extension.

Example, forget everything from one store:

```sh
signalbox samples remove-remote --provider org.example.store
```

### signalbox samples fetch

Ask for an away sample's file.

```
signalbox samples fetch <path>
```

- `<path>` (string): An away sample.

Example, fetch the kick:

```sh
signalbox samples fetch '{tmp}/cloud/kick.wav'
```

### signalbox samples arrived

Say that a file is now at its path (or could not be fetched).

```
signalbox samples arrived <path> [--error <string>]
```

- `<path>` (string): The file.
- `--error` (string): Why the fetch failed, in words for a person.

### signalbox samples search

Find samples by words, type, tempo, key, tags and more.

```
signalbox samples search [--text <string>] [--type <string>] [--category <string>] [--bpm-min <number>] [--bpm-max <number>] [--key <string>] [--key-relative] [--favorites] [--tag <string>] [--collection <string>] [--root <string>] [--where <string>] [--max-seconds <number>] [--sort <string>] [--offset <integer>] [--limit <integer>]
```

- `--text` (string): Words to look for.
- `--type` ("loop" | "one-shot" | ""): Only loops or only one-shots.
- `--category` (string): Only this category (see Sample.category).
- `--bpm-min` (number): Slowest tempo.
- `--bpm-max` (number): Fastest tempo.
- `--key` (string): Only this key (C, F#m, Bb minor ...).
- `--key-relative` (boolean): Also the relative major or minor (Am with C).
- `--favorites` (boolean): Only favorites.
- `--tag` (string): Only samples with this tag.
- `--collection` (string): Only samples in this collection.
- `--root` (string): Only under this library folder.
- `--where` ("here" | "away"): here: only files on this computer; away: only samples not downloaded yet. Left out, both.
- `--max-seconds` (number): Only samples this short or shorter.
- `--sort` ("name" | "bpm" | "key" | "length" | "recent" | "added"): Order: name (default), bpm, key, length, recent (last used first), added (newest file first).
- `--offset` (integer): Skip this many (paging).
- `--limit` (integer): At most this many (default 100).

Example, an empty library:

```sh
signalbox samples search --text kick --type one-shot
```

### signalbox samples get

One sample's details.

```
signalbox samples get <path>
```

- `<path>` (string): The file.

### signalbox samples update

Favorite, tag or file a sample, or correct its tempo, key, type or category.

```
signalbox samples update <path> [--favorite] [--tags <json>] [--collections <json>] [--bpm <json>] [--key <json>] [--type <json>] [--category <json>]
```

- `<path>` (string): The file.
- `--favorite` (boolean): Star it.
- `--tags` (json): Its tags, all of them.
- `--collections` (json): The collections it is in, all of them.
- `--bpm` (json): Its tempo; 0 for none; null: back to the detected one.
- `--key` (json): Its key; empty for none; null: back to the detected one.
- `--type` (json): Loop or one-shot; null: back to the detected one.
- `--category` (json): Its category; null: back to the detected one.

### signalbox samples facets

What the library holds: counts by category, key, tag and collection.

```
signalbox samples facets
```

Example, an empty library:

```sh
signalbox samples facets
```

### signalbox samples rename-collection

Rename a collection, or remove it (empty name) from every sample.

```
signalbox samples rename-collection <from> <to>
```

- `<from>` (string): The collection.
- `<to>` (string): Its new name; empty removes it.

Example, no such collection:

```sh
signalbox samples rename-collection Old New
```

### signalbox samples preview

Audition a sample on the main outputs, transport running or not. Only from this computer.

```
signalbox samples preview <path> [--sync] [--loop] [--gain <number>] [--start <number>]
```

- `<path>` (string): Any audio file on this computer.
- `--sync` (boolean): Follow the project tempo.
- `--loop` (boolean): Repeat until stopped.
- `--gain` (number): Level, default 0.7.
- `--start` (number): Start this many seconds in.

### signalbox samples stop-preview

Stop auditioning.

```
signalbox samples stop-preview
```

Example, stop:

```sh
signalbox samples stop-preview
```

### signalbox samples preview-state

What is being auditioned, and where it is.

```
signalbox samples preview-state
```

Example, nothing playing:

```sh
signalbox samples preview-state
```

### signalbox samples missing

Audio files the open project uses that can't be found, with library files of the same name.

```
signalbox samples missing
```

Example, nothing missing:

```sh
signalbox samples missing
```

### signalbox samples relink

Point every clip that uses a missing (or any) file at another WAV file. Only from this computer.

```
signalbox samples relink <from> <to>
```

- `<from>` (string): The file the clips use now.
- `<to>` (string): The WAV file to use instead.

### signalbox samples relink-found

Relink every missing file that the library has a likely match for.

```
signalbox samples relink-found
```

Example, nothing missing:

```sh
signalbox samples relink-found
```

## tracks

### signalbox tracks set-midi-output

Send a track's MIDI to an external synth or another program.

```
signalbox tracks set-midi-output <track> <device> [--channel <integer>]
```

- `<track>` (string): The track's id.
- `<device>` (json): The MIDI output's name, or null to stop sending.
- `--channel` (integer): 1-16 to put everything on one channel; 0 (the default) keeps each message's own.

Example, play the bells on an external synth, channel 2:

```sh
signalbox tracks set-midi-output bells 'IAC Driver Bus 1' --channel 2
```

### signalbox tracks play-note

Play a note into a track now, as a keyboard would: for screen keyboards, phones, panels and agents.

```
signalbox tracks play-note <track> <note> [--velocity <number>] [--channel <integer>]
```

- `<track>` (string): The track's id.
- `<note>` (integer): MIDI note number; 60 is middle C.
- `--velocity` (number): How hard, 0 to 1. 0 releases the note. Default 0.8.
- `--channel` (integer): MIDI channel, 1 to 16. Default 1.

Example, press middle C:

```sh
signalbox tracks play-note bells 60 --velocity 0.9
```

## racks

### signalbox racks get

Read the rack in a slot: its chains, devices, zones and macros.

```
signalbox racks get <strip> <slot>
```

- `<strip>` (string): The track or group.
- `<slot>` (integer): The slot that holds the rack.

Example, read a new audio rack:

```sh
signalbox racks get drums 1
```

### signalbox racks set

Change a rack: add or remove chains and devices, set zones, map macros, add modulators.

```
signalbox racks set <strip> <slot> <rack>
```

- `<strip>` (string): The track or group.
- `<slot>` (integer): The slot that holds the rack.
- `<rack>` (json): The rack as racks.get gives it (errors and now are ignored).

Example, a dry chain and a wet chain picked by the chain selector:

```sh
signalbox racks set drums 1 '{"type":"audio","chains":[{"id":"c1","name":"Dry","devices":[]},{"id":"c2","name":"Wet","select":[64,127],"devices":[]}],"macros":[{"name":"Space"}]}'
```

### signalbox racks group

Put what a slot holds into a new rack, as its first chain.

```
signalbox racks group <strip> <slot>
```

- `<strip>` (string): The track or group.
- `<slot>` (integer): The slot that holds the rack.

Example, wrap the synth in an instrument rack:

```sh
signalbox racks group drums 0
```

### signalbox racks presets

List the rack presets that come with Signalbox.

```
signalbox racks presets [--type <string>]
```

- `--type` ("audio" | "instrument"): Only presets of this type. Default: both.

Example, the audio racks:

```sh
signalbox racks presets --type audio
```

## midifx

### signalbox midifx list

The MIDI effects on a track, in the order notes meet them.

```
signalbox midifx list <track>
```

- `<track>` (string): The track's id.

Example, the bells start with none:

```sh
signalbox midifx list bells
```

### signalbox midifx add

Add a MIDI effect to a track: an arpeggiator, a chord, a scale, a Wasm MIDI effect or a plugin's MIDI effect.

```
signalbox midifx add <track> <kind> [--index <integer>] [--name <string>] [--code <string>] [--path <string>] [--plugin-id <string>] [--sandbox]
```

- `<track>` (string): The track's id.
- `--index` (integer): Where in the chain, from 0; leave it out to add at the end.
- `<kind>` ("builtin" | "wasm" | "plugin"): What to load: "builtin" (arpeggiator, chord, scale or note-length), "wasm" (a WebAssembly module whose meta says "midiEffect": true, see docs/WASM.md) or "plugin" (an AU MIDI FX or a VST3 that plays MIDI, desktop app only).
- `--name` (string): Built-in effect name, or a display name for a WebAssembly module.
- `--code` (string): The module's bytes in base64, for kind wasm.
- `--path` (string): A .wasm file on this computer. Reloaded when the file changes. Only from programs on this computer.
- `--plugin-id` (string): The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded.
- `--sandbox` (boolean): For plugins: run it in its own process (see slots.set).

Example, arpeggiate the bells:

```sh
signalbox midifx add bells builtin --name arpeggiator
```

### signalbox midifx set

Replace the MIDI effect in one place of a track's chain.

```
signalbox midifx set <track> <index> <kind> [--name <string>] [--code <string>] [--path <string>] [--plugin-id <string>] [--sandbox]
```

- `<track>` (string): The track's id.
- `<index>` (integer): The effect's place in the chain, from 0.
- `<kind>` ("builtin" | "wasm" | "plugin"): What to load: "builtin" (arpeggiator, chord, scale or note-length), "wasm" (a WebAssembly module whose meta says "midiEffect": true, see docs/WASM.md) or "plugin" (an AU MIDI FX or a VST3 that plays MIDI, desktop app only).
- `--name` (string): Built-in effect name, or a display name for a WebAssembly module.
- `--code` (string): The module's bytes in base64, for kind wasm.
- `--path` (string): A .wasm file on this computer. Reloaded when the file changes. Only from programs on this computer.
- `--plugin-id` (string): The plugin's identifier, for kind plugin. For kind clap, the plugin's CLAP id (such as com.example.reverb); left out, the file's first plugin is loaded.
- `--sandbox` (boolean): For plugins: run it in its own process (see slots.set).

Example, swap the arpeggiator for a chord:

```sh
signalbox midifx set bells 0 builtin --name chord
```

### signalbox midifx remove

Take a MIDI effect out of a track's chain.

```
signalbox midifx remove <track> <index>
```

- `<track>` (string): The track's id.
- `<index>` (integer): The effect's place in the chain, from 0.

Example, remove the arpeggiator:

```sh
signalbox midifx remove bells 0
```

### signalbox midifx move

Move a MIDI effect to another place in the chain.

```
signalbox midifx move <track> <from> <to>
```

- `<track>` (string): The track's id.
- `<from>` (integer): Its place now.
- `<to>` (integer): Its new place.

Example, put the chord first:

```sh
signalbox midifx move bells 1 0
```

### signalbox midifx set-bypass

Turn a MIDI effect off (notes pass through) or back on.

```
signalbox midifx set-bypass <track> <index> <bypass>
```

- `<track>` (string): The track's id.
- `<index>` (integer): The effect's place in the chain, from 0.
- `<bypass>` (boolean): True passes notes through untouched.

Example, bypass the arpeggiator:

```sh
signalbox midifx set-bypass bells 0 true
```

### signalbox midifx set-parameter

Set a parameter of a MIDI effect.

```
signalbox midifx set-parameter <track> <index> <id> <value>
```

- `<track>` (string): The track's id.
- `<index>` (integer): The effect's place in the chain, from 0.
- `<id>` (string): The parameter's id, from midifx.list.
- `<value>` (number): The new value, in the parameter's range.

Example, arpeggiate in eighths:

```sh
signalbox midifx set-parameter bells 0 rate 1
```

### signalbox midifx presets

List the presets of a MIDI effect.

```
signalbox midifx presets <track> <index>
```

- `<track>` (string): The track's id.
- `<index>` (integer): The effect's place in the chain, from 0.

### signalbox midifx apply-preset

Set a MIDI effect's parameters to a preset.

```
signalbox midifx apply-preset <track> <index> <name>
```

- `<track>` (string): The track's id.
- `<index>` (integer): The effect's place in the chain, from 0.
- `<name>` (string): The preset's name, from midifx.presets.

### signalbox midifx save-preset

Save a MIDI effect's parameter values as a preset.

```
signalbox midifx save-preset <track> <index> <name>
```

- `<track>` (string): The track's id.
- `<index>` (integer): The effect's place in the chain, from 0.
- `<name>` (string): What to call the preset.

### signalbox midifx remove-preset

Remove a MIDI effect preset someone saved.

```
signalbox midifx remove-preset <track> <index> <name>
```

- `<track>` (string): The track's id.
- `<index>` (integer): The effect's place in the chain, from 0.
- `<name>` (string): The preset's name, from midifx.presets.

### signalbox midifx catalog

What can go in a MIDI-effect chain on this computer.

```
signalbox midifx catalog
```

Example, the built-in arpeggiator comes first:

```sh
signalbox midifx catalog
```

## mixer

### signalbox mixer set-automation-mode

Choose how a strip uses its automation: off, read, touch, latch or write.

```
signalbox mixer set-automation-mode <strip> <mode>
```

- `<strip>` (string): A track id, a group id or "master".
- `<mode>` ("off" | "read" | "touch" | "latch" | "write"): The mode.

Example, record the bells' fader by touch:

```sh
signalbox mixer set-automation-mode bells touch
```

### signalbox mixer reenable-automation

Let lanes overridden by hand play again.

```
signalbox mixer reenable-automation [--strip <string>] [--target <string>]
```

- `--strip` (string): A track id, a group id or "master". Leave out for every strip.
- `--target` (string): One lane's target. Leave out for every lane of the strip.

Example, hand the bells' fader back to its lane:

```sh
signalbox mixer reenable-automation
```

### signalbox mixer touch-control

Hold or let go of a control, for touch and latch recording.

```
signalbox mixer touch-control <strip> <target> <down>
```

- `<strip>` (string): A track id, a group id or "master".
- `<target>` (string): The control's target.
- `<down>` (boolean): True when grabbed, false when let go.

Example, grab the bells' fader:

```sh
signalbox mixer touch-control bells gain true
```

### signalbox mixer shift-automation

Move or copy every lane's points in a range of a strip.

```
signalbox mixer shift-automation <strip> <from> <to> <delta> [--copy]
```

- `<strip>` (string): A track id, a group id or "master".
- `<from>` (number): Start of the range, in quarters.
- `<to>` (number): End of the range, in quarters (after from).
- `<delta>` (number): Quarters to move by (negative: earlier).
- `--copy` (boolean): True to keep the originals. Default false.

Example, move the bells' automation in the first bar a bar later:

```sh
signalbox mixer shift-automation bells 0 4 4
```

### signalbox mixer set-automation-follows-clips

Choose whether moving or duplicating a clip takes the automation under it along.

```
signalbox mixer set-automation-follows-clips <on>
```

- `<on>` (boolean): True to move automation with clips.

Example, keep automation where it is when clips move:

```sh
signalbox mixer set-automation-follows-clips false
```

## transport

### signalbox transport set-quantize

Set launch quantize: when locates, Stop and cue jumps happen while playing.

```
signalbox transport set-quantize <quantize>
```

- `<quantize>` ("none" | "1/4" | "1/2" | "1bar" | "2bars" | "4bars" | "8bars"): none, 1/4, 1/2, 1bar, 2bars, 4bars or 8bars.

Example, jumps wait for the next bar:

```sh
signalbox transport set-quantize 1bar
```

## cues

### signalbox cues list

The cue list, in play order, and where the playhead is in it.

```
signalbox cues list
```

Example, no cues yet:

```sh
signalbox cues list
```

### signalbox cues add

Add another cue for a marker (to play its section again).

```
signalbox cues add <marker> [--index <integer>] [--follow <string>] [--wait <number>] [--end <json>] [--name <json>] [--skip] [--loop-from <json>] [--loop-to <json>]
```

- `<marker>` (string): The marker it starts at.
- `--index` (integer): Where in the list (0 is first); left out to add it at the end.
- `--follow` ("next" | "stop" | "wait" | "loop"): What happens at its end.
- `--wait` (number): Seconds before the next cue plays, for follow wait (up to an hour).
- `--end` (json): The marker it ends at; null or left out for the next marker in time.
- `--name` (json): Its own name; null or left out to use the marker's.
- `--skip` (boolean): Skip it: it stays in the list, but Go and follow actions pass over it.
- `--loop-from` (json): For follow loop: the first bar to vamp, counted from 1 (the bar its marker is in) on the first clock. Give loopTo with it; null or 0 with loopTo null or 0 loops the whole cue.
- `--loop-to` (json): For follow loop: the last bar to vamp, included; at or after loopFrom.

Example, cue the verse:

```sh
signalbox cues add m1
```

### signalbox cues update

Change a cue's marker, end, name, follow action, wait or skip.

```
signalbox cues update <id> [--marker <string>] [--follow <string>] [--wait <number>] [--end <json>] [--name <json>] [--skip] [--loop-from <json>] [--loop-to <json>]
```

- `<id>` (string): The cue.
- `--marker` (string): The marker it starts at.
- `--follow` ("next" | "stop" | "wait" | "loop"): What happens at its end.
- `--wait` (number): Seconds before the next cue plays, for follow wait (up to an hour).
- `--end` (json): The marker it ends at; null or left out for the next marker in time.
- `--name` (json): Its own name; null or left out to use the marker's.
- `--skip` (boolean): Skip it: it stays in the list, but Go and follow actions pass over it.
- `--loop-from` (json): For follow loop: the first bar to vamp, counted from 1 (the bar its marker is in) on the first clock. Give loopTo with it; null or 0 with loopTo null or 0 loops the whole cue.
- `--loop-to` (json): For follow loop: the last bar to vamp, included; at or after loopFrom.

Example, stop after the verse, wait 4 seconds, then play on:

```sh
signalbox cues update q1 --follow wait --wait 4
```

### signalbox cues remove

Remove a cue (its marker stays).

```
signalbox cues remove <id>
```

- `<id>` (string): The cue.

Example, remove a cue:

```sh
signalbox cues remove q1
```

### signalbox cues move

Move a cue to another place in the play order.

```
signalbox cues move <id> <index>
```

- `<id>` (string): The cue.
- `<index>` (integer): Its new place (0 is first).

Example, play the chorus first:

```sh
signalbox cues move q2 0
```

### signalbox cues from-markers

Put the cue list in timeline order.

```
signalbox cues from-markers
```

Example, cue every marker:

```sh
signalbox cues from-markers
```

### signalbox cues get

Where the playhead is in the cue list.

```
signalbox cues get
```

Example, outside every cue:

```sh
signalbox cues get
```

### signalbox cues go

Go: the one button for playing a cue list.

```
signalbox cues go
```

Example, go from the top:

```sh
signalbox cues go
```

### signalbox cues jump

Go to a cue: now, at the next bar, or at the end of the cue playing.

```
signalbox cues jump <cue> [--when <string>] [--play]
```

- `<cue>` (string): The cue.
- `--when` ("now" | "bar" | "end"): now (the default), bar (the next bar line of the first clock) or end (of the cue playing).
- `--play` (boolean): Start playing when stopped (default true).

Example, stand ready at the chorus:

```sh
signalbox cues jump q2 --play false
```

### signalbox cues cancel

Drop a queued jump and stop a wait from playing.

```
signalbox cues cancel
```

Example, nothing to cancel:

```sh
signalbox cues cancel
```

## drums

### signalbox drums get

A drum rack's kit: its pads, what each plays, how it sounds and what it is doing.

```
signalbox drums get <track> [--slot <integer>]
```

- `<track>` (string): The track's id.
- `--slot` (integer): The slot holding the drum rack; leave out for the track's first.

Example, the kick is pad 0, bottom-left:

```sh
signalbox drums get bells
```

### signalbox drums set

Give a drum rack a whole kit: a built-in kit, a folder of samples or a kit of your own.

```
signalbox drums set <track> [--slot <integer>] [--preset <string>] [--folder <string>] [--kit <json>] [--reset]
```

- `<track>` (string): The track's id.
- `--slot` (integer): The slot holding the drum rack; leave out for the track's first.
- `--preset` (string): A built-in kit's id.
- `--folder` (string): A folder of WAV files on this computer (local only).
- `--kit` (json): The kit: name, banks (1-8), volume and pads.
- `--reset` (boolean): Drop sound values set by hand, so the kit's own play.

Example, load the punchy kit:

```sh
signalbox drums set bells --preset punch
```

### signalbox drums set-pad

Change one pad: what it plays, its note, name, colour, choke group or sound.

```
signalbox drums set-pad <track> <pad> <change> [--slot <integer>]
```

- `<track>` (string): The track's id.
- `--slot` (integer): The slot holding the drum rack; leave out for the track's first.
- `<pad>` (integer): The pad's index from 0.
- `<change>` (json): What to change.

Example, rename the clap and put it in choke group 2:

```sh
signalbox drums set-pad bells 3 '{"name":"Big clap","choke":2}'
```

### signalbox drums hit

Play a pad now, as if it was struck: for pad controllers, phones and panels.

```
signalbox drums hit <track> [--pad <integer>] [--velocity <number>] [--note <integer>] [--slot <integer>]
```

- `<track>` (string): The track's id.
- `--pad` (integer): The pad's index from 0.
- `--velocity` (number): How hard, 0 to 1 (default 0.8); 0 releases.
- `--note` (integer): Play the pad on this note instead of naming the pad.
- `--slot` (integer): The slot holding the drum rack; leave out for the track's first.

Example, hit the snare:

```sh
signalbox drums hit bells --pad 2 --velocity 1
```

### signalbox drums lights

What every pad of a drum rack is doing, small enough to poll for controller lights.

```
signalbox drums lights <track> [--slot <integer>]
```

- `<track>` (string): The track's id.
- `--slot` (integer): The slot holding the drum rack; leave out for the track's first.

Example, all ready:

```sh
signalbox drums lights bells
```

### signalbox drums catalog

The drum voices, characters and built-in kits a drum rack offers.

```
signalbox drums catalog
```

Example, kick first:

```sh
signalbox drums catalog
```
