// The DMX extension: packet formats, pattern generators, and an end-to-end
// run against signalboxd with an Art-Net receiver on localhost.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { createSocket } from 'node:dgram';
import { withExtension, waitFor } from '../../tests/harness/extension.mjs';
import { artDmxPacket } from './lib/artnet.js';
import { sacnGroup, sacnPacket } from './lib/sacn.js';
import { usbProPacket } from './lib/usbpro.js';
import { allTypes, applyValues, chase, downbeatFlash, fixtureType, lanesFor, parseAddress, repatch, valueAt } from './panel/dmx.js';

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

test('sACN (E1.31) packet layout', () => {
  const data = new Uint8Array(512);
  data[0] = 255;
  data[511] = 7;
  const cid = Buffer.alloc(16, 0xab);
  const p = sacnPacket(0x0102, data, 9, { cid, sourceName: 'Signalbox test', priority: 120 });
  assert.equal(p.length, 638);
  assert.equal(p.readUInt16BE(0), 0x0010);
  assert.equal(p.subarray(4, 16).toString('latin1'), 'ASC-E1.17\0\0\0');
  assert.equal(p.readUInt16BE(16), 0x7000 | 622);
  assert.equal(p.readUInt32BE(18), 4);
  assert.deepEqual([...p.subarray(22, 38)], [...cid]);
  assert.equal(p.readUInt16BE(38), 0x7000 | 600);
  assert.equal(p.readUInt32BE(40), 2);
  assert.equal(p.subarray(44, 58).toString('utf8'), 'Signalbox test');
  assert.equal(p[58], 0, 'the name ends in a zero');
  assert.equal(p[108], 120);
  assert.equal(p[111], 9);
  assert.equal(p.readUInt16BE(113), 0x0102);
  assert.equal(p.readUInt16BE(115), 0x7000 | 523);
  assert.deepEqual([p[117], p[118]], [0x02, 0xa1]);
  assert.equal(p.readUInt16BE(123), 513);
  assert.equal(p[125], 0, 'DMX start code');
  assert.equal(p[126], 255);
  assert.equal(p[637], 7);
  assert.equal(sacnGroup(1), '239.255.0.1');
  assert.equal(sacnGroup(0x0102), '239.255.1.2');
});

test('fixtures from the settings become light types', () => {
  const spot = fixtureType({ id: 'Mini-Spot', name: 'Mini spot', channels: ['Pan', 'Tilt', 'Dimmer', { name: 'Gobo wheel', default: 300 }, 'Red', 'Red'] });
  assert.equal(spot.id, 'mini-spot');
  assert.equal(spot.name, 'Mini spot (6 channels)');
  const lanes = lanesFor(spot, 2, 100);
  assert.deepEqual(lanes.map((l) => [l.id, l.default, l.level, l.address]), [
    ['pan', 128, false, '2/100'], ['tilt', 128, false, '2/101'], ['dimmer', 0, true, '2/102'],
    ['gobo-wheel', 255, false, '2/103'], ['red', 0, false, '2/104'], ['red-2', 0, false, '2/105'],
  ]);
  // No dimmer channel: the colours carry the brightness, the rest do not.
  assert.deepEqual(lanesFor(fixtureType({ id: 'bar', channels: ['Red', 'Green', 'Blue', 'Macro'] })).map((l) => l.level), [true, true, true, false]);
  assert.deepEqual(lanesFor('dim-rgb-strobe').map((l) => l.level), [true, false, false, false, false]);
  assert.throws(() => fixtureType({ id: 'rgb', channels: ['a'] }), /built-in/);
  assert.throws(() => fixtureType({ id: 'x y', channels: ['a'] }), /letters, digits and dashes/);
  assert.throws(() => fixtureType({ id: 'empty', channels: [] }), /1 to 64 channels/);
  const problems = [];
  const types = allTypes([{ id: 'spot', channels: ['Dimmer'] }, { id: 'spot', channels: ['Dimmer'] }, { id: '!', channels: ['x'] }], (m) => problems.push(m));
  assert.equal(types.at(-1).id, 'spot');
  assert.equal(types.filter((t) => t.id === 'spot').length, 1);
  assert.equal(problems.length, 2);
});

test('end to end: a fixture of your own reaches an sACN receiver', async () => {
  const rx = createSocket('udp4');
  await new Promise((r) => rx.bind(0, '127.0.0.1', r));
  const packets = [];
  rx.on('message', (m) => packets.push(m));
  const config = {
    outputs: [{ type: 'sacn', host: '127.0.0.1', port: rx.address().port, universeBase: 7 }],
    fixtures: [{ id: 'spot', name: 'Mini spot', channels: ['Pan', 'Tilt', 'Dimmer'] }, { id: 'rgb', channels: ['x'] }],
  };
  try {
    await withExtension('dmx', { config }, async ({ ms, logs }) => {
      await waitFor(async () => (await ms.signals.listTypes()).types.some((t) => t.id === 'org.signalbox.dmx/spot'), 5000, 'the fixture type');
      assert.ok(logs.some((l) => /Fixture skipped: "rgb" is a built-in light type/.test(l.line)), 'says why a fixture was skipped');
      assert.ok(logs.some((l) => /Output: sACN to 127\.0\.0\.1/.test(l.line)));
      const track = await ms.tracks.add({ kind: 'signal', type: 'org.signalbox.dmx/spot' });
      const got = await ms.signals.get({ track: track.id });
      assert.deepEqual(got.lanes.map((l) => l.name), ['Pan', 'Tilt', 'Dimmer']);
      const lanes = repatch(got.lanes, 1, 20).map((l) => (l.id === 'dimmer' ? { ...l, points: [{ quarter: 0, value: 180 }] } : l));
      await ms.signals.set({ track: track.id, lanes });
      await waitFor(() => packets.length && packets.at(-1)[126 + 21] === 180, 3000, 'channel 22 at 180');
      const p = packets.at(-1);
      assert.equal(p.length, 638);
      assert.equal(p.readUInt16BE(113), 7, 'Signalbox universe 1 goes out as universeBase');
      assert.equal(p[126 + 19], 128, 'pan rests in the middle');
      assert.equal(p[126 + 20], 128);
      // Sequence numbers count up per universe.
      const n = packets.length;
      await waitFor(() => packets.length >= n + 2, 3000, 'two more packets');
      assert.equal(packets.at(-1)[111], (packets.at(-2)[111] + 1) & 0xff);
    });
  } finally {
    rx.close();
  }
});
