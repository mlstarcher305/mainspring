// The DMX extension: packet formats, pattern generators, and an end-to-end
// run against signalboxd with an Art-Net receiver on localhost.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createSocket } from 'node:dgram';
import { withExtension, waitFor } from '../../tests/harness/extension.mjs';
import { artDmxPacket } from './lib/artnet.js';
import { usbProPacket } from './lib/usbpro.js';
import { applyValues, chase, downbeatFlash, lanesFor, parseAddress, repatch, valueAt } from './panel/dmx.js';

test('ArtDmx packet layout', () => {
  const data = new Uint8Array(512);
  data[0] = 255;
  data[511] = 7;
  const p = artDmxPacket(0x0123, data, 9);
  assert.equal(p.length, 18 + 512);
  assert.equal(p.subarray(0, 8).toString('latin1'), 'Art-Net\0');
  assert.equal(p.readUInt16LE(8), 0x5000);
  assert.equal(p.readUInt16BE(10), 14);
  assert.equal(p[12], 9);
  assert.equal(p.readUInt16LE(14), 0x0123);
  assert.equal(p.readUInt16BE(16), 512);
  assert.equal(p[18], 255);
  assert.equal(p[18 + 511], 7);
  assert.equal(artDmxPacket(0, new Uint8Array(3)).readUInt16BE(16), 4, 'length is made even');
});

test('DMX USB Pro packet layout', () => {
  const data = new Uint8Array(512);
  data[0] = 10;
  const p = usbProPacket(data);
  assert.deepEqual([...p.subarray(0, 6)], [0x7e, 6, 513 & 0xff, 513 >> 8, 0, 10]);
  assert.equal(p[p.length - 1], 0xe7);
  assert.equal(p.length, 518);
});

test('addresses, patching and universes', () => {
  assert.deepEqual(parseAddress('2/17'), { universe: 2, channel: 17 });
  assert.equal(parseAddress('1/0'), null);
  assert.equal(parseAddress('1/513'), null);
  assert.equal(parseAddress('x'), null);
  const lanes = repatch(lanesFor('rgb'), 1, 10);
  assert.deepEqual(lanes.map((l) => l.address), ['1/10', '1/11', '1/12']);
  const u = new Map();
  applyValues(u, [{ address: '1/10', value: 300 }, { address: '3/1', value: 12.6 }, { address: 'bad', value: 1 }]);
  assert.equal(u.get(1)[9], 255);
  assert.equal(u.get(3)[0], 13);
});

test('a chase on 7/8 with 3 lights lines up after 21 eighths', () => {
  const { loop, points } = chase({ lights: 3, meter: { numerator: 7, denominator: 8 } });
  assert.equal(loop, 10.5);  // 21 eighths = 3 bars of 7/8
  for (let step = 0; step < 21; step++) {
    const q = step * 0.5 + 0.25;
    const lit = points.map((p) => valueAt({ points: p }, q) > 0);
    assert.deepEqual(lit, [0, 1, 2].map((i) => i === step % 3), `step ${step}`);
  }
});

test('downbeat flash is one bar long and starts full', () => {
  const { loop, points } = downbeatFlash({ meter: { numerator: 5, denominator: 4 }, decay: 1 });
  assert.equal(loop, 5);
  assert.equal(valueAt({ points }, 0), 255);
  assert.equal(valueAt({ points }, 0.5), 127.5);
  assert.equal(valueAt({ points }, 2), 0);
});

test('end to end: a light on a curve reaches Art-Net on time', async () => {
  const rx = createSocket('udp4');
  await new Promise((r) => rx.bind(0, '127.0.0.1', r));
  const packets = [];
  rx.on('message', (m) => packets.push(m));
  const config = { statsEverySeconds: 1, outputs: [{ type: 'artnet', host: '127.0.0.1', port: rx.address().port }] };
  try {
    await withExtension('dmx', { config }, async ({ ms, logs }) => {
      await waitFor(async () => (await ms.signals.listTypes()).types.some((t) => t.id === 'org.signalbox.dmx/rgb'), 5000, 'the light types');
      const track = await ms.tracks.add({ kind: 'signal', type: 'org.signalbox.dmx/rgb' });
      const got = await ms.signals.get({ track: track.id });
      const lanes = repatch(got.lanes, 1, 5).map((l) => (l.id === 'r' ? { ...l, points: [{ quarter: 0, value: 200 }] } : l));
      await ms.signals.set({ track: track.id, lanes });
      // Stopped: frames hold the look at the playhead.
      await waitFor(() => packets.length && packets[packets.length - 1][18 + 4] === 200, 3000, 'channel 5 to be red');
      assert.equal(packets[packets.length - 1][18 + 5], 0);
      // Playing: the rate holds and the driver's own timing log stays inside 25 ms.
      await ms.transport.play();
      const n0 = packets.length;
      await new Promise((r) => setTimeout(r, 1500));
      await ms.transport.stop();
      const rate = (packets.length - n0) / 1.5;
      assert.ok(rate > 30 && rate < 50, `about 40 packets a second, got ${rate}`);
      const text = () => logs.map((l) => l.line).join('\n');
      await waitFor(() => /p95/.test(text()), 3000, 'a timing line');
      for (const [, p95, worst] of text().matchAll(/p95 (-?[\d.]+) ms, worst (-?[\d.]+) ms/g)) {
        assert.ok(Number(p95) < 25, `p95 ${p95} ms`);
        assert.ok(Number(worst) < 25, `worst ${worst} ms`);
      }
    });
  } finally {
    rx.close();
  }
});
