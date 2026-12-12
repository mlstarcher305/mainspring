// Pattern clips written in steps of the key follow the clock's key.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { connect } from '../../sdk/dist/index.js';
import { withDaemon } from '../harness/daemon.mjs';

test('a pattern in steps of the key moves when the key changes', () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'pattern steps test' });
    try {
      const clock = { id: (await ms.tracks.get({ track: 'bells' })).clock };  // the track's own clock
      await ms.clocks.setKey({ clock: clock.id });  // no key: steps are read in C major
      const added = await ms.clips.addMidi({ track: 'bells', start: 64, length: 4 });
      const clipId = added.id;
      const pitches = async () => {
        const clip = (await ms.tracks.get({ track: 'bells' })).clips.find((c) => c.id === clipId);
        return clip.notes.map((n) => n.pitch);
      };
      await ms.clips.setPattern({ track: 'bells', clip: clipId, pattern: "s1 s3 s5 s2'" });
      assert.deepEqual(await pitches(), [60, 64, 67, 62, 65, 69]);
      await ms.clocks.setKey({ clock: clock.id, root: 9, scale: 'minor' });
      assert.deepEqual(await pitches(), [69, 72, 76, 71, 74, 77]);
      await ms.project.undo();
      assert.deepEqual(await pitches(), [60, 64, 67, 62, 65, 69]);
      await assert.rejects(ms.clips.setPattern({ track: 'bells', clip: clipId, pattern: 's1 s3x' }), (e) => e.code === 1004 && e.data.at === 3);
    } finally {
      ms.close();
    }
  }, { scene: 'examples/api-demo.json' }));

test('a pattern in steps is read in the key where its clip starts', () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'pattern key change test' });
    try {
      const clock = (await ms.tracks.get({ track: 'bells' })).clock;
      await ms.clocks.setKey({ clock });
      const { id } = await ms.clips.addMidi({ track: 'bells', start: 64, length: 4 });
      const pitches = async () => (await ms.tracks.get({ track: 'bells' })).clips.find((c) => c.id === id).notes.map((n) => n.pitch);
      await ms.clips.setPattern({ track: 'bells', clip: id, pattern: 's1 s3 s5' });
      await ms.clocks.setKeyChanges({ clock, changes: [{ at: 80, root: 2, scale: 'minor' }] });
      assert.deepEqual(await pitches(), [60, 64, 67]);
      await ms.clips.move({ track: 'bells', clip: id, start: 80 });
      assert.deepEqual(await pitches(), [62, 65, 69]);
      await ms.clocks.setKeyChanges({ clock, changes: [] });
      assert.deepEqual(await pitches(), [60, 64, 67]);
    } finally {
      ms.close();
    }
  }, { scene: 'examples/api-demo.json' }));
