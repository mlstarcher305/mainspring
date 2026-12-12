// Key changes along a clock over the API.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { connect } from '../../sdk/dist/index.js';
import { withDaemon } from '../harness/daemon.mjs';

test('key changes along a clock are set, named, tidied and undone', () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'key changes test' });
    try {
      const clock = (await ms.tracks.get({ track: 'bells' })).clock;
      await ms.clocks.setKey({ clock, root: 0, scale: 'major' });
      const set = await ms.clocks.setKeyChanges({
        clock,
        changes: [{ at: 32, root: 2, scale: 'major' }, { at: 16, root: 9, scale: 'minor' }, { at: 48 }, { at: 8, root: 0, scale: 'major' }],
      });
      assert.deepEqual(set.keyChanges, [
        { at: 16, root: 9, scale: 'minor', name: 'A Minor' },
        { at: 32, root: 2, scale: 'major', name: 'D Major' },
        { at: 48 },
      ]);
      assert.equal(set.key.name, 'C Major');
      await assert.rejects(ms.clocks.setKeyChanges({ clock, changes: [{ at: 4, root: 0, scale: 'wobbly' }] }));
      await assert.rejects(ms.clocks.setKeyChanges({ clock: 'nope', changes: [] }));
      await ms.project.undo();
      const after = (await ms.clocks.list()).clocks.find((c) => c.id === clock);
      assert.equal(after.keyChanges, undefined);
    } finally {
      ms.close();
    }
  }, { scene: 'examples/api-demo.json' }));
