// The control surface page (web/remote/surface): what it reads from the API
// and how it sets levels, mutes and looper modes.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { connect } from '../../sdk/dist/index.js';
import { withDaemon } from '../harness/daemon.mjs';
import {
  MIN_DB, dbToGain, formatDb, formatTime, gainToDb, latestOnly, loopersOn, meterFill, parseDb, readSurface, setLevel, setMuted,
} from '../../web/remote/surface/surface.js';

test('levels are decibels: conversions, text and typing', () => {
  assert.equal(gainToDb(1), 0);
  assert.equal(gainToDb(0), MIN_DB);
  assert.ok(Math.abs(gainToDb(0.5) + 6.0206) < 1e-3);
  assert.equal(dbToGain(MIN_DB), 0);
  assert.ok(Math.abs(dbToGain(-6) - 0.5012) < 1e-3);
  assert.equal(dbToGain(40), dbToGain(12), 'never above +12 dB');
  assert.equal(formatDb(0), '0.0');
  assert.equal(formatDb(1.54), '+1.5');
  assert.equal(formatDb(-12), '-12.0');
  assert.equal(formatDb(MIN_DB), '-inf');
  assert.equal(parseDb('-6'), -6);
  assert.equal(parseDb(' +3 dB '), 3);
  assert.equal(parseDb('-inf'), MIN_DB);
  assert.equal(parseDb('loud'), null);
  assert.equal(parseDb('99'), 12);
  assert.equal(meterFill(-60), 0);
  assert.equal(meterFill(6), 1);
  assert.equal(formatTime(75.25), '1:15.3');
  assert.equal(formatTime(5), '0:05.0');
});

test('a fast drag sends one value at a time and ends on the newest', async () => {
  const sent = [];
  let release;
  const push = latestOnly(async (key, v) => {
    sent.push([key, v]);
    if (sent.length === 1) await new Promise((r) => { release = r; });
  });
  const first = push('a', 1);
  push('a', 2);
  push('a', 3);
  release();
  await first;
  assert.deepEqual(sent, [['a', 1], ['a', 3]]);
});

test('the surface reads strips, loopers and cues, and sets them', () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'surface test' });
    try {
      await ms.slots.set({ track: 'drums', slot: 1, kind: 'builtin', name: 'looper' });
      let s;
      for (let i = 0; i < 50; ++i) {
        s = await readSurface(ms);
        if (s.loopers.length) break;
        await new Promise((r) => setTimeout(r, 50));
      }
      assert.deepEqual(s.strips.map((x) => [x.id, x.type]), [['drums', 'track'], ['bells', 'track'], ['main', 'group']]);
      assert.equal(s.loopers.length, 1);
      assert.deepEqual({ strip: s.loopers[0].strip, slot: s.loopers[0].slot, mode: s.loopers[0].mode }, { strip: 'drums', slot: 1, mode: 0 });
      assert.deepEqual(s.loopers[0].modes, ['Stop', 'Rec', 'Play', 'Dub']);
      assert.deepEqual(loopersOn({ id: 't', slots: [{ index: 0, kind: 'builtin', name: 'synth' }] }), []);

      const drums = s.strips[0], main = s.strips[2];
      await setLevel(ms, drums, -6);
      await setMuted(ms, drums, true);
      await setLevel(ms, main, -3);
      await setMuted(ms, main, true);
      await ms.mixer.setParameter({ strip: 'drums', slot: 1, id: 'mode', value: 1 });
      s = await readSurface(ms);
      assert.equal(formatDb(s.strips[0].db), '-6.0');
      assert.equal(s.strips[0].muted, true);
      assert.equal(formatDb(s.strips[2].db), '-3.0');
      assert.equal(s.strips[2].muted, true);
      assert.equal(s.loopers[0].mode, 1);
      assert.deepEqual(s.cues, []);
    } finally {
      ms.close();
    }
  }, { scene: 'examples/api-demo.json' }));

test('Signalbox serves the surface next to the remote page', () =>
  withDaemon(async ({ url }) => {
    const http = url.replace(/^ws/, 'http').replace(/\/api$/, '');
    const page = await fetch(`${http}/surface/`);
    assert.equal(page.status, 200);
    assert.match(await page.text(), /Signalbox surface/);
    assert.equal((await fetch(`${http}/surface/surface.js`)).status, 200);
    assert.match(await (await fetch(`${http}/`)).text(), /href="\/surface\/"/);
  }));
