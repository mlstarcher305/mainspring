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
      // A group that sums its tracks can be the key; a group cannot listen to itself.
      const drums = await ms.mixer.addGroup({ name: 'Drum bus', kind: 'sum', members: ['drums'] });
      strip = await ms.mixer.setSlotSidechain({ strip: 'bells', slot: 1, source: drums.id });
      assert.equal(strip.slotSidechain[1], drums.id);
      await assert.rejects(ms.mixer.setSlotSidechain({ strip: drums.id, slot: 0, source: drums.id }), (e) => e.code === 1004);
      await ms.mixer.removeGroup({ group: drums.id });
      assert.equal((await ms.mixer.strip({ strip: 'bells' })).slotSidechain[1], '');
      await ms.project.undo();
      assert.equal((await ms.mixer.strip({ strip: 'bells' })).slotSidechain[1], drums.id);
      strip = await ms.mixer.setSlotSidechain({ strip: 'bells', slot: 1, source: '' });
      for (let i = 0; i < 3; i++) await ms.project.undo();  // back to before the group
      // One undo step each.
      await ms.project.undo();
      assert.equal((await ms.mixer.strip({ strip: 'bells' })).slotSidechain[1], 'in:2');
    } finally {
      ms.close();
    }
  }, { scene: 'examples/api-demo.json' }));
