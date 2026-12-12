# Pattern clips

A MIDI clip can be written as a line of text instead of drawn. The text is the mini-notation live coders use
(TidalCycles, Strudel): it describes one cycle, and the steps in it share the cycle equally.

```
bd*2 [~ sn] hh*4          two kicks, a rest then a snare, four hats
c4 e4 <g4 b4>             g4 on one pass, b4 on the next
[c4,e4,g4] ~ c4'min7      a stacked chord, a rest, a named chord
bd(3,8) hh?               three kicks spread over eight steps; a hat that plays half the time
```

The text becomes ordinary notes the moment it is set. Nothing is evaluated while audio runs, so a pattern
clip plays, exports, links, quantizes and shows in the piano roll like any other clip. Changing the text
while the song plays swaps the notes in at once, which is what makes it playable as an instrument.

## In the app

In the piano roll, Tools > **Write as pattern text** shows a text row under the toolbar. Type in it and
each version that can be read becomes the clip's notes; one that cannot shows why, and at which character,
beside the field, and leaves the notes as they were. The menu at the right sets how long one cycle lasts
(a beat, half a bar, a bar, two or four bars). Everything typed between clicking into the field and leaving
it is one undo step.

The clip in the arrangement shows its pattern after its name. The clip loops over the pattern, so make the
clip as long as you want it to play.

A clip stays a pattern clip until its notes are changed some other way: drawing, moving or deleting a note,
changing a velocity, quantizing, or setting the loop by hand. Then it is an ordinary clip with the notes it
had, and the text row goes away. Tools > Write as pattern text again starts a new pattern. Moving, trimming,
splitting and copying the clip keep the pattern. A linked copy follows the text.

## The notation

| Write | Meaning |
| --- | --- |
| `a b c` | Steps: each gets an equal share of the cycle. |
| `~` | A rest. |
| `[a b]` | A group: its steps fit into one step. Groups nest. |
| `a b . c d e` | A dot on its own splits the steps into groups, so there are fewer brackets to write: this is `[a b] [c d e]`. |
| `a , b` | Together: `[c4,e4,g4]` is a chord; `bd bd, hh hh hh` runs two layers over the same cycle. |
| `<a b c>` | Turns: one of them each cycle. |
| `a \| b` | By chance: one of them each cycle. `hh [bd\|sn]` puts a kick or a snare after the hat; `bd bd \| sn sn sn` picks between two whole runs. The choice is fixed when the text is read: the clip holds eight cycles of it, then comes round. |
| `a*3` | Three times in its step. |
| `a/2` | Half as fast: its step spreads over two cycles. |
| `a(3,8)` | A Euclidean rhythm: 3 hits spread over 8 steps. `a(3,8,2)` starts it two steps in. |
| `{a b c}%4` | A polymeter: each cycle takes the next 4 steps, going round the 3 again and again, so the pattern comes round after 3 cycles. With no `%n` the first layer sets the pace: `{bd sn hh, c4 e4}` plays three steps a cycle and the two notes drift against the drums. Steps in `{ }` all last one step (no `_` or `@`); a `[group]` is one step. |
| `a?` | Plays half the time. `a?0.2` is left out a fifth of the time. This sets the note's chance. |
| `a^` | An accent: full velocity. `a^0.4` plays it at velocity 0.4 (above 0, up to 1). On a group it sets every note inside, and a mark nearer the note wins: `[sn sn^]^0.3` is a soft hit, then a loud one. |
| `a@3` | Lasts three steps. |
| `a _ _` | The same: `_` holds the step before. |
| `a!3` | Three steps of `a`. A bare `!` repeats the step before. |

Words:

- Drum names, on the General MIDI drum notes: `bd` or `kick` 36, `rim` 37, `sn` or `sd` 38, `cp` 39, `hh` 42,
  `ph` 44, `lt` 45, `oh` 46, `mt` 47, `cr` 49, `ht` 50, `rd` 51, `tamb` 54, `cb` 56, `sh` 70.
- Note names: `c4` is note 60, and a name without an octave is in octave 4. Sharps are `#` or `s`, flats `b`
  or `f`: `c#4`, `eb3`, `bf2`. Octaves run from -1 to 9. `cb` is the cowbell; write C flat as `b3`.
- Note numbers from 0 to 127.
- Chords: a note, `'`, and a chord type: `c4'maj`, `a3'min7`, `g'7`. The types are those of the
  [chord lane](CHORDS.md): maj, min, dim, aug, sus2, sus4, 6, m6, 7, maj7, m7, m7b5, dim7, 9 and the rest.
- Steps of the key: `s1` is the first note of the [clock's key](KEYS.md), `s3` its third, `s5` its fifth,
  `s8` the first again an octave up, and `s0`, `s-1` the notes below. `s1 s3 s5 s3` is an arpeggio in
  whatever key the song is in. `s1'` is the key's own chord on that step (every other note of the scale,
  so in C major `s2'` is D minor), `s5'7` its seventh chord and `s1'9` its ninth. Steps start in the
  octave from middle C up. With no key set they are read in C major.

Patterns written in steps follow the key: change the clock's key (or move the track to another clock) and
their notes move with it, in the same undo step. Note names and numbers stay where they are.

When the clock [changes key along the way](KEYS.md), a pattern is read in the key where its clip starts.
Move or copy the clip past a key change and its steps are read again in the key it lands in; add, move or
remove a key change and the clips after it follow. Linked copies share their notes, so they all keep the
key of the copy that was written. A clip that runs across a key change stays in the key it started in.

Each note lasts its whole step and has velocity 0.8 unless a `^` says otherwise. A pattern with turns or `/` needs several cycles to
come round; the clip holds all of them, up to 64 cycles and 8192 notes.

## API

```sh
signalbox clips set-pattern t2 c1 "bd*2 [~ sn] hh*4"
signalbox clips set-pattern t2 c1 "c4 e4 <g4 b4>" --cycle 2
```

`clips.setPattern {track, clip, pattern, cycle?}` returns the clip, which now has
`"pattern": {"text": "...", "cycle": 4}` and the notes. Without `cycle` the clip keeps the cycle it had, or
takes one bar of the track's clock. An empty pattern makes the clip ordinary and keeps its notes. A pattern
that cannot be read is error 1004 with `data.at`, the character it went wrong at. It emits `clips.changed`
and is one undo step.

In the project file a pattern clip has `"pattern": {"text": "...", "cycle": 4}` next to its notes, so a
project opens the same in a build that does not know patterns.

For agents: this is the quickest way to write drums or an arpeggio into a clip. Add an empty MIDI clip of the
length you want, then call `clips.setPattern`.

## Not done yet

- The functions of full TidalCycles (`every`, `rev`, `jux`). Only the mini-notation is here.
- Steps that follow the chords along the clock (they follow the key).
- Patterns for controller lanes and for signal tracks.
