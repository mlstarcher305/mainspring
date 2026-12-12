# Fades and crossfades

Audio clips have a fade-in and a fade-out (`clips.setFades`, or drag the fade handles of a selected
clip). A **crossfade** joins two clips that meet: the earlier clip keeps playing past its end while it
fades out, and the later clip fades in over the same time. Both curves are equal power, so the level
holds across the join. The usual use is hiding an edit: split a recording, move or replace a piece, and
crossfade the cuts.

## In the app

- **Edit > Crossfade (X)** crossfades each selected audio clip into the clip that follows it, 20 ms long.
- A clip's right-click menu has **Crossfade into the next clip** with other lengths (5 ms to 500 ms)
  and None.

The crossfade shows as an X where the clips meet: the earlier clip's fade-out line runs on over the
start of the later clip.

## The rules

- The two clips are on the same lane of one track, and the later one starts exactly where the earlier
  one ends.
- The earlier clip plays at its own speed and has source audio left after its end (the right-hand part
  of a split always does, a whole file never does). A crossfade is shortened to the audio that is
  left, and to the length of the later clip.
- Clips that follow the tempo are refused for now. Give those a fade-out and a fade-in.
- A crossfade belongs to the join. When an edit parts the two clips it is gone; undo brings it back.
- Bounce, join and export render it as heard.

## API

`clips.crossfade { "track": "t1", "clip": "c1", "seconds": 0.05 }` on the earlier clip. `seconds: 0`
removes it. The clip reports `crossfade` in seconds, and the later clip's `fadeIn` is set to match.
In the project file the earlier clip carries `"crossfade": 0.05`.

```sh
signalbox clips split t1 c1 8
signalbox clips crossfade t1 c1 --seconds 0.05
```
