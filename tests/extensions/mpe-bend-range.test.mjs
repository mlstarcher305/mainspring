// A track's MPE bend range over the API.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { connect } from '../../sdk/dist/index.js';
import { withDaemon } from '../harness/daemon.mjs';

test('tracks.update sets the MPE bend range', () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'bend range test' });
    try {
      assert.equal((await ms.tracks.get({ track: 'bells' })).mpeBendRange, undefined);  // 48: left out
      let track = await ms.tracks.update({ track: 'bells', mpeBendRange: 24 });
      assert.equal(track.mpeBendRange, 24);
      await assert.rejects(ms.tracks.update({ track: 'bells', mpeBendRange: 0 }));
      await assert.rejects(ms.tracks.update({ track: 'bells', mpeBendRange: 97 }));
      track = await ms.tracks.update({ track: 'bells', mpeBendRange: 48 });
      assert.equal(track.mpeBendRange, undefined);
      await ms.project.undo();
      assert.equal((await ms.tracks.get({ track: 'bells' })).mpeBendRange, 24);
    } finally {
      ms.close();
    }
  }, { scene: 'examples/api-demo.json' }));
