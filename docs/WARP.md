# Warp markers and audio quantize

A warp marker pins one moment of an audio file to a place in the bar. The audio between two markers is
stretched evenly, so a late snare can be pulled onto the beat, or a loose take tightened, without
cutting the clip. Warping belongs to clips that follow the track's tempo; a clip playing at its own
speed starts following the tempo when it gets its first marker, and sounds the same until a marker
moves.

## In the app

Right-click an audio clip > **Warp**:

- **Marker at the playhead** adds a marker there. The first marker also pins the clip's two ends, so
  dragging one marker leaves the ends where they are.
- **Markers on the hits** finds where sounds start and puts a marker on each, without moving anything.
- **Quantize the hits to the grid** does the same and moves each hit to the nearest line of the snap
  grid (sixteenths when the grid is Adaptive).
- **Remove this marker** (when the click was on a marker's handle) and **Remove all markers**.

Markers show as a line through the clip with a handle at its bottom edge. Drag a handle to move that
moment; the waveform follows. It snaps like everything else and Alt moves it freely. A marker cannot
pass its neighbours, and a move that would stretch the audio more than 8 times is refused.

The track's clip player decides how a stretch sounds: Stretch keeps the pitch, Varispeed lets it move.

## API

- `clips.setWarp { track, clip, markers: [{ "quarter": 1, "time": 0.53 }, ...] }` replaces the markers;
  an empty list removes them. `quarter` is a content quarter (0 is where the content starts; the clip's
  `offset` says which content quarter plays at the clip's start), `time` is seconds into the file.
  Markers must rise in both fields.
- `clips.warpToGrid { track, clip, grid, strength, sensitivity }` is audio quantize. `strength: 0`
  only places markers on the hits. It returns how many hits moved.
- A clip reports its markers as `warp`; the project file stores the same list on the clip.

```sh
signalbox clips warp-to-grid t1 c1 --grid 0.5 --strength 0.8
signalbox clips set-warp t1 c1 '[{"quarter":0,"time":0},{"quarter":1,"time":0.53},{"quarter":4,"time":2}]'
```

## What follows the markers

Splitting, trimming, looping, joining, bouncing and export all play the clip through its markers. The
audio editor shows the file itself, unwarped, with the played part marked. Reverse is refused on a
warped clip (remove the markers first). Changing the clip's source tempo keeps each marker on its
moment of the file. Turning tempo following off removes the markers.

## For agents

Before the first marker and after the last, the clip runs at its source tempo (`followTempo.bpm`). To
keep a clip's length fixed while moving something inside it, include a marker at each end, as the app
does. Read hits with `clips.transients` when you want to choose targets yourself, then write the
markers with `clips.setWarp`.
