// The OSC out extension: message encoding, and an end-to-end run against
// signalboxd with an OSC receiver on localhost.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createSocket } from 'node:dgram';
import { withExtension, waitFor } from '../../tests/harness/extension.mjs';
import { cueArgs, decodeMessage, encodeMessage, validAddress } from './lib/osc.js';

test('OSC messages encode and decode, padded to 4 bytes', () => {
  const m = encodeMessage('/a/b', [0.5, 'hi', true, 3], { ints: true });
  assert.equal(m.length % 4, 0);
  assert.equal(m.subarray(0, 8).toString('latin1'), '/a/b\0\0\0\0');
  assert.deepEqual(decodeMessage(m), { address: '/a/b', args: [0.5, 'hi', true, 3] });
  assert.deepEqual(decodeMessage(encodeMessage('/x', [3])).args, [3], 'a whole number is a float by default');
  assert.equal(decodeMessage(encodeMessage('/x', [3])).args.length, 1);
  assert.ok(validAddress('/robot/arm/x'));
  assert.ok(!validAddress('robot'));
  assert.ok(!validAddress('/with space'));
  assert.deepEqual(cueArgs({ name: 'go', data: { a: 1, b: 'x' } }), [1, 'x']);
  assert.deepEqual(cueArgs({ name: 'go' }), ['go']);
  assert.deepEqual(cueArgs({ name: 'go', data: [1, 2] }), [1, 2]);
});

test('end to end: a curve and a cue reach an OSC receiver', async () => {
  const rx = createSocket('udp4');
  await new Promise((r) => rx.bind(0, '127.0.0.1', r));
  const got = [];
  rx.on('message', (m) => got.push(decodeMessage(m)));
  const config = { targets: [{ host: '127.0.0.1', port: rx.address().port }] };
  try {
    await withExtension('osc-out', { config }, async ({ ms }) => {
      await waitFor(async () => (await ms.signals.listTypes()).types.some((t) => t.id === 'org.signalbox.osc-out/cues'), 5000, 'the track types');
      const curve = await ms.tracks.add({ kind: 'signal', type: 'org.signalbox.osc-out/value' });
      const lanes = (await ms.signals.get({ track: curve.id })).lanes.map((l) => ({
        ...l, address: '/test/level', points: [{ quarter: 0, value: 0.25 }],
      }));
      await ms.signals.set({ track: curve.id, lanes });
      // Stopped: the value at the playhead goes out.
      await waitFor(() => got.some((m) => m.address === '/test/level' && Math.abs(m.args[0] - 0.25) < 1e-6), 3000, '/test/level 0.25');
      // Unchanged values are not repeated every frame.
      const n = got.filter((m) => m.address === '/test/level').length;
      await new Promise((r) => setTimeout(r, 500));
      assert.ok(got.filter((m) => m.address === '/test/level').length - n <= 1, 'no flood of repeats');

      const cues = await ms.tracks.add({ kind: 'signal', type: 'org.signalbox.osc-out/cues' });
      const cueLanes = (await ms.signals.get({ track: cues.id })).lanes.map((l) => ({
        ...l, address: '/test/cue', cues: [{ quarter: 0.5, name: 'go', data: { scene: 3 } }],
      }));
      await ms.signals.set({ track: cues.id, lanes: cueLanes });
      await ms.transport.play();
      await waitFor(() => got.some((m) => m.address === '/test/cue'), 4000, 'the cue');
      await ms.transport.stop();
      assert.deepEqual(got.find((m) => m.address === '/test/cue').args, [3]);
    });
  } finally {
    rx.close();
  }
});
