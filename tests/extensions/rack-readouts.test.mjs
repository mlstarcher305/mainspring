// A rack shows the readouts of the devices inside it, and one can be pinned to the strip as a meter.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { connect } from '../../sdk/dist/index.js';
import { withDaemon } from '../harness/daemon.mjs';

test('a rack lists what its devices show', () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'rack readouts test' });
    try {
      await ms.slots.set({ track: 'drums', slot: 1, kind: 'rack', name: 'audio' });
      assert.deepEqual((await ms.mixer.readouts({ strip: 'drums', slot: 1 })).readouts, []);
      const rack = await ms.racks.set({
        strip: 'drums',
        slot: 1,
        rack: {
          type: 'audio',
          chains: [
            { id: 'c1', name: 'A', devices: [{ id: 'd2', spec: { kind: 'builtin', name: 'looper' } }] },
            { id: 'c3', name: 'B', devices: [{ id: 'd4', spec: { kind: 'builtin', name: 'tuner' } }] },
          ],
          macros: [{ name: 'Macro 1' }],
        },
      });
      assert.deepEqual(rack.errors, {});
      const { readouts } = await ms.mixer.readouts({ strip: 'drums', slot: 1 });
      const ids = readouts.map((r) => r.id);
      assert.ok(ids.includes('d2.position'), ids.join(' '));
      assert.ok(ids.includes('d4.cents'), ids.join(' '));
      assert.ok(ids.indexOf('d2.position') < ids.indexOf('d4.cents'));
      assert.match(readouts.find((r) => r.id === 'd2.position').name, /: /);

      const pinned = await ms.mixer.pinControl({ strip: 'drums', control: { kind: 'meter', target: 'readout:1:d2.position' } });
      const meter = pinned.controls.find((c) => c.target === 'readout:1:d2.position');
      assert.ok(meter, 'the meter is on the strip');
      assert.equal(meter.value, 0);
    } finally {
      ms.close();
    }
  }, { scene: 'examples/api-demo.json' }));
