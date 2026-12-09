// Step sequencer: the extension's process.
// SPDX-License-Identifier: MIT
//
// Mainspring starts this with Node.js and hands it MAINSPRING_URL,
// MAINSPRING_TOKEN and MAINSPRING_SDK. It makes sure the sequencer's track
// and clip exist, then keeps the pattern going: clips do not loop yet, so
// when a clock gets near the end of the clip it makes the clip longer.
// Editing happens in the panel (panel/index.html), which writes the clip
// directly. If this process dies, the music keeps playing; Mainspring
// restarts it and it picks up the pattern from the clip.

import { CLIP_QUARTERS, ensureSequencer, notesToGrid, writeGrid } from './panel/pattern.js';

const { connect } = await import(process.env.MAINSPRING_SDK ?? '@mainspring/sdk');
const ms = await connect({ client: 'step-sequencer' });

let { track, clip } = await ensureSequencer(ms);
console.log(`Step sequencer ready on track ${track.id} (clock ${track.clock}); panel at /extensions/${process.env.MAINSPRING_EXTENSION_ID}/`);

let extending = false;

// Keep our copy of the clip current when the panel (or anyone) edits it.
ms.on('clips.changed', (e) => {
  if (e.track !== track.id) return;
  const c = e.clips.find((x) => x.id === clip.id) ?? e.clips.find((x) => x.type === 'midi');
  if (c) clip = c;
});
ms.on('track.changed', (t) => {
  if (t.id === track.id) track = t;
});
ms.on('tracks.changed', async ({ tracks }) => {
  if (!tracks.some((t) => t.id === track.id)) {
    console.log('The sequencer track was removed; making a new one.');
    ({ track, clip } = await ensureSequencer(ms));
  }
});

// Grow the clip before the playhead runs off its end.
ms.on('clocks.tick', async ({ clocks }) => {
  const clock = clocks.find((c) => c.id === track.clock);
  if (!clock || extending || clock.quarter < clip.start + clip.length - 16) return;
  extending = true;
  try {
    const { grid } = notesToGrid(clip.notes);
    clip = await ms.clips.setLength({ track: track.id, clip: clip.id, length: clip.length + CLIP_QUARTERS });
    await writeGrid(ms, track, clip, grid);
    console.log(`Clip extended to ${clip.length / 4} bars`);
  } catch (err) {
    console.error('Could not extend the clip:', err.message);
  } finally {
    extending = false;
  }
});

process.on('SIGTERM', () => {
  ms.close();
  process.exit(0);
});
