// The step sequencer's pattern, shared by its process (main.js) and its panel.
// SPDX-License-Identifier: MIT
//
// The pattern lives in the project itself, as the notes of one MIDI clip, so
// it is saved with the project and survives the extension restarting. The
// clip is long (BARS bars of 4 quarters) and holds the same 16 steps
// repeated, because clips do not loop on their own yet.

export const TRACK_NAME = 'Step sequencer';
export const STEPS = 16;          // sixteenth notes: one bar of 4 quarters
export const STEP_QUARTERS = 0.25;
export const BARS = 64;
export const CLIP_QUARTERS = BARS * STEPS * STEP_QUARTERS;

// Rows, top to bottom. `drum` pitches follow General MIDI and match drums.dsp;
// `note` pitches are used when Mainspring was built without Faust and the
// track plays the built-in synth instead.
export const ROWS = [
  { name: 'Kick', drum: 36, note: 48 },
  { name: 'Snare', drum: 38, note: 55 },
  { name: 'Clap', drum: 39, note: 60 },
  { name: 'Hat', drum: 42, note: 64 },
];

export const DEFAULT_GRID = [
  [1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0],
  [0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0],
  [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1],
  [0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 1],
];

export function emptyGrid() {
  return ROWS.map(() => new Array(STEPS).fill(0));
}

/** Notes for a grid, repeated across `quarters` (the clip's length). */
export function gridToNotes(grid, mode, quarters = CLIP_QUARTERS) {
  const notes = [];
  const bars = Math.floor(quarters / (STEPS * STEP_QUARTERS));
  for (let bar = 0; bar < bars; bar++) {
    for (let r = 0; r < ROWS.length; r++) {
      for (let s = 0; s < STEPS; s++) {
        if (!grid[r][s]) continue;
        notes.push({
          start: (bar * STEPS + s) * STEP_QUARTERS,
          length: STEP_QUARTERS * 0.9,
          pitch: ROWS[r][mode],
          velocity: s % 4 === 0 ? 0.95 : 0.75,
        });
      }
    }
  }
  return notes;
}

/** The grid in a clip's first bar, and which pitch set (drum or note) it uses. */
export function notesToGrid(notes) {
  const grid = emptyGrid();
  let mode = 'drum';
  for (const n of notes) {
    if (n.start >= STEPS * STEP_QUARTERS) continue;
    const s = Math.round(n.start / STEP_QUARTERS);
    let r = ROWS.findIndex((row) => row.drum === n.pitch);
    if (r < 0) {
      r = ROWS.findIndex((row) => row.note === n.pitch);
      if (r >= 0) mode = 'note';
    }
    if (r >= 0 && s >= 0 && s < STEPS) grid[r][s] = 1;
  }
  return { grid, mode };
}

/** The pitch set a track's instrument understands. */
export function modeForTrack(track) {
  return track.slots?.[0]?.kind === 'faust' ? 'drum' : 'note';
}

// ---------------------------------------------------------------- shared setup
// These take a connected Mainspring SDK object, so main.js and the panel
// can both use them.

/** Finds the sequencer's track and clip, creating them if needed. */
export async function ensureSequencer(ms, { create = true } = {}) {
  const { tracks } = await ms.tracks.list();
  let summary = tracks.find((t) => t.name === TRACK_NAME);
  if (!summary) {
    if (!create) return null;
    const { clocks } = await ms.clocks.list();
    summary = await ms.tracks.add({ kind: 'midi', name: TRACK_NAME, clock: clocks[0]?.id });
    await ms.slots.set({ track: summary.id, slot: 0, kind: 'builtin', name: 'synth' });
  }
  let track = await ms.tracks.get({ track: summary.id });
  let clip = track.clips.find((c) => c.type === 'midi');
  if (!clip) {
    clip = await ms.clips.addMidi({
      track: track.id,
      start: 0,
      length: CLIP_QUARTERS,
      notes: gridToNotes(DEFAULT_GRID, modeForTrack(track)),
    });
    track = await ms.tracks.get({ track: track.id });
  }
  return { track, clip };
}

/** Writes a grid into the clip, repeated across its whole length. */
export function writeGrid(ms, track, clip, grid) {
  return ms.clips.setNotes({ track: track.id, clip: clip.id, notes: gridToNotes(grid, modeForTrack(track), clip.length) });
}

/**
 * Switches the track's sound: 'synth' (built in) or 'drums' (the Faust kit
 * in drums.dsp, when Mainspring was built with Faust), and rewrites the
 * notes in the pitches that sound understands.
 */
export async function setSound(ms, track, clip, grid, sound, drumsCode) {
  if (sound === 'drums') {
    await ms.slots.set({ track: track.id, slot: 0, kind: 'faust', name: 'Sequencer drums', code: drumsCode });
  } else {
    await ms.slots.set({ track: track.id, slot: 0, kind: 'builtin', name: 'synth' });
  }
  const fresh = await ms.tracks.get({ track: track.id });
  await writeGrid(ms, fresh, clip, grid);
  return fresh;
}
