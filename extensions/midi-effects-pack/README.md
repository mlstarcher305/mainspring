# MIDI effects pack

An extension that brings sound modules instead of a program: twenty-three WebAssembly
MIDI effects that show up in every MIDI track's MIDI effects menu while the
extension is on.

| Module | What it does |
| --- | --- |
| Transpose | Moves notes by semitones and octaves; note-offs follow the notes they end. |
| Velocity | Scales velocities, keeps them in a range, and adds random variation ("Humanize"). |
| Chord tones | Moves each note to the nearest note of the chord playing on the track's clock, or of the clock's key. Shows how a module reads the key and chords (`sb_harmony`). |
| Note echo | Repeats each note a few times on the track's clock, quieter each time, optionally moving in pitch. |
| Chance | Lets each note through only some of the time ("Plays"), moves the ones that play by a random interval ("Random pitch") and sends some up an octave. A note that was left out never gets its note-off either. |
| Ratchet | Plays each note as a run of 2 to 8 repeats an eighth, sixteenth, sixteenth triplet or thirty-second apart on the track's clock, fading as it goes; "How often" makes only some notes roll. |
| Strum | Notes that start together are spread a few milliseconds apart, lowest first, highest first or in turn. Each note's end is as late as its start, so lengths stay. |
| Hold | Keys keep sounding after you let go. "The next chord takes over": play a chord, take your hands away, and it stays until the first key of the next one. "Keys add up, a key again ends it": every key stays until it is pressed again. Switching Hold off ends what no finger is on. For pads, drones and arpeggiators, and for playing while the hands are on the knobs. |
| Key range | Lets through only the notes from "Lowest key" to "Highest key" and from "Softest velocity" to "Hardest velocity". One on each of two tracks that hear the same keyboard splits it between two instruments, or layers them by how hard you play. A note that got through always gets its note-off, also after the range moved. |
| One note | Of all the keys held only one sounds: the lowest, the highest or the latest, moved by whole octaves if you like. In front of a bass, full left-hand chords give it only the root; in front of a lead, a chord track gives it only the top line. When the sounding key is let go the next one still held takes over, or nothing does ("When it is let go"). |
| Lay back | Every note comes a little late. "Late" is a fixed amount in milliseconds, which sits a part behind the beat the way a drummer drags a backbeat. "Loose" is a different amount for every note, so a part drawn on the grid stops sounding like a machine. A note ends as late as it started, so its length stays the same, and the notes of a chord stay together unless "Chords" says every note is for itself. |
| Euclid | While keys are held, plays them in a Euclidean rhythm on the track's clock: "Hits" spread as evenly as they will go over "Steps". 3 over 8 is the tresillo, 5 over 8 the cinquillo, 5 over 16 a bossa nova, 7 over 12 a bell pattern. "Rotate" starts the rhythm on a later step, "Step" is the note each step lasts and "Gate" how much of a step a note sounds. Hold a chord and every hit plays the chord. With the transport stopped the rhythm starts on the first key. |
| Accent | Notes that fall on the strong steps of the clock play harder and the ones between play softer, so a part at one even loudness gets a pulse. "Step" and "Strong every" say which steps are strong (every fourth sixteenth is the beat, every third eighth a 6/8 lilt), "Starting at" moves them later (every second quarter starting at 1 is the backbeat), and "Harder" and "Softer" say by how much. A note within a quarter of a step counts as on it. With the transport stopped notes pass as played. |
| Swing | The notes on every second eighth or sixteenth of the clock come late, so an even part gets a lilt. "Amount" is where the second note of each pair falls: 50 is straight, 67 is triplet swing, 75 a hard shuffle. Only notes that sit on the off step are moved, and a note ends as late as it started, so lengths stay. With the transport stopped notes pass as played. |
| In key | Every note gets one or two more beside it, so many steps of the clock's key above or below: a melody comes out in thirds, sixths or tenths that stay in the key. "First voice" and "Second voice" are counted in notes of the key (2 is a third above, -5 a sixth below, 7 an octave; 0 is no voice), "Level" is how hard the added notes play next to yours, and "The note played" can be left out so only the harmony sounds. Where the clock has no key the steps are those of C major. |
| Legato | Every note is held until the next one starts, so a line drawn or played with gaps comes out joined up. With "Overlap" the old note is still down for a moment when the new one begins, which makes a mono synth such as Bass or Lead glide from one to the other. A note with nothing after it ends by itself after "Longest wait". Notes of a chord that are down together all stay until the next note. |
| Pedal | While any key is held, one low note sounds under the playing, as an organist holds a pedal or a piper a drone. "Note" is the root of the clock's key, so the pedal follows key changes in the arrangement, or a note you choose; "Octave" says how low and "Level" how hard it plays next to your first key. It starts with the first key and ends when the last one comes up. Where the clock has no key its root counts as C. |
| Mirror | Turns the keyboard upside down around "Middle note": a key so far above it plays the note as far below, so a rising tune falls and a major chord comes out as its minor reflection. "Keep to the key" moves the mirrored notes onto the nearest note of the clock's key, and "Plays" can sound the note you played as well. |
| Bounce | Every note is played again and again like a dropped ball: each repeat comes sooner after the last and a little softer, until it comes to rest. "First bounce" is the time to the first repeat in milliseconds, "Springy" how much of each gap the next one keeps, and "Fade" how much of its loudness. Note echo repeats on the clock at even steps; Bounce keeps its own time. |
| Trill | While a key is held, its note and a neighbour take turns, quickly, in time with the track's tempo. "Other note" is how many notes of the clock's key above (or below) the neighbour is: 1 is a trill, 2 a tremolo in thirds, 7 an octave shake. It starts on the note played, or on the other note, and ends with the key. |
| Grace | Every note is led into by a quick grace note, as a singer scoops up to a note or a piper cuts one. "From" is how many notes of the clock's key below (or above) the grace note is. It sounds the moment the key goes down, and the note played follows "Length" later and is held as long as the key was. It can ornament every note or only the first of a phrase, a note played with no other key down. |
| Voices | No more than so many notes sound at once. When one more key goes down, a note that is sounding gives way to it: the oldest, the lowest (which keeps the top of a chord) or the highest (which keeps the bass), or the new note is left out. Use it to keep a heavy instrument within what the computer can play, or for the feel of an old synth with four or six voices. |
| Run | The gap between one note and the next is filled with a quick run through the notes of the clock's key between them, as a harpist sweeps up to a note. The run starts as the key goes down, in time with the tempo, and the note played arrives at the end of it and keeps its length. "Most notes" keeps a run short by using only the notes nearest the one played. Notes played together as a chord do not run into each other, and it can run only from a note whose key is still down. |

Several of them come with presets, in a `NAME.presets.json` beside the
`.wasm` file: see the Presets submenu of an effect's card, or
`midifx.presets`. A preset file lists names and the values of the effect's
parameters by id; [docs/PRESETS.md](../../docs/PRESETS.md#presets-for-midi-effects)
has the format.

The C sources are next to the `.wasm` files. Each is about 50 lines and uses
[signalbox-midi.h](modules/signalbox-midi.h). Build one with:

```sh
clang --target=wasm32 -O2 -nostdlib -fno-builtin -Wl,--no-entry -Wl,--export-memory -o echo.wasm echo.c
```

To make your own pack, copy this folder, change the `id` and `name` in
`signalbox-extension.json`, and list your modules under `"modules"`. An
extension with `"modules"` (or themes or layouts) needs no `"entry"` program.
See "MIDI effects" in [docs/WASM.md](../../docs/WASM.md).
