// A device's sidechain can listen to a hardware audio input.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { connect } from '../../sdk/dist/index.js';
import { withDaemon } from '../harness/daemon.mjs';

test('mixer.setSlotSidechain takes in:N for an audio input, on tracks and groups', () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'sidechain test' });
    try {
      let strip = await ms.mixer.setSlotSidechain({ strip: 'bells', slot: 1, source: 'in:2' });
      assert.equal(strip.slotSidechain[1], 'in:2');
      strip = await ms.mixer.setSlotSidechain({ strip: 'main', slot: 0, source: 'in:1' });
      assert.equal(strip.slotSidechain[0], 'in:1');
      for (const source of ['in:0', 'in:33', 'in:', 'in:1x'])
        await assert.rejects(ms.mixer.setSlotSidechain({ strip: 'bells', slot: 1, source }), (e) => e.code === 1004 && /in:1/.test(e.message), source);
      strip = await ms.mixer.setSlotSidechain({ strip: 'bells', slot: 1, source: '' });
      assert.equal(strip.slotSidechain[1], '');
      // One undo step each.
      await ms.project.undo();
      assert.equal((await ms.mixer.strip({ strip: 'bells' })).slotSidechain[1], 'in:2');
    } finally {
      ms.close();
    }
  }, { scene: 'examples/api-demo.json' }));
