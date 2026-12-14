// The control surface page (web/remote/surface): what it reads from the API
// and how it sets levels, mutes and looper modes.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { connect } from '../../sdk/dist/index.js';
import { withDaemon } from '../harness/daemon.mjs';
import {
  MIN_DB, dbToGain, formatDb, formatTime, gainToDb, latestOnly, loopersOn, meterFill, parseDb, readSurface, setLevel, setMuted,
  centsPlace, harmonyAt, readReadouts, setLooperPlayback, tunersOn, undoLastDub,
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

test('the surface shows tuners and can undo a looper\'s last dub', () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'surface test' });
    const pause = (msec) => new Promise((r) => setTimeout(r, msec));
    try {
      await ms.slots.set({ track: 'bells', slot: 1, kind: 'builtin', name: 'tuner' });
      await ms.slots.set({ track: 'bells', slot: 2, kind: 'builtin', name: 'looper' });
      let s;
      for (let i = 0; i < 50; ++i) {
        s = await readSurface(ms);
        if (s.tuners.length && s.loopers.length) break;
        await pause(50);
      }
      assert.deepEqual(s.tuners, [{ strip: 'bells', stripName: s.tuners[0].stripName, slot: 1, muted: false }]);
      assert.deepEqual(tunersOn({ id: 't', slots: [{ index: 1, kind: 'builtin', name: 'looper' }] }), []);
      assert.equal(centsPlace(0), 0.5);
      assert.equal(centsPlace(-80), 0);
      assert.equal(centsPlace(25), 0.75);
      assert.equal((await readReadouts(ms, s.tuners[0])).note.text, '-');
      await ms.mixer.setParameter({ strip: 'bells', slot: 1, id: 'mute', value: 1 });
      assert.equal((await readSurface(ms)).tuners[0].muted, true);

      // Record a short loop, dub onto it, then take the dub out and put it back.
      const looper = s.loopers[0];
      const set = (id, value) => ms.mixer.setParameter({ strip: 'bells', slot: 2, id, value });
      const dub = async () => Math.round((await readReadouts(ms, looper)).dub.value);
      // The looper takes a change in at its next block, which on a busy machine can be a while: wait
      // for the readout to say so and do not count on a fixed pause.
      const dubIs = async (want) => {
        let got;
        for (let i = 0; i < 60; ++i) {
          got = await dub();
          if (got === want) break;
          await pause(50);
        }
        assert.equal(got, want);
      };
      await set('sync', 0);
      await set('mode', 1);
      await pause(200);
      await set('mode', 3);
      await pause(500);  // more than once round, so the dub is whole
      await set('mode', 2);
      await dubIs(1);
      await undoLastDub(ms, looper, 1);
      await dubIs(2);
      await undoLastDub(ms, looper, 2);
      await dubIs(1);
      // The control already sits on Undo from an older dub: it still undoes.
      await set('undo', 1);
      await pause(100);
      await set('mode', 3);
      await pause(500);
      await set('mode', 2);
      await dubIs(1);
      await undoLastDub(ms, looper, 1);
      await dubIs(2);

      // Reverse and half speed are switches on the looper, read back with the rest.
      assert.deepEqual({ reverse: looper.reverse, half: looper.half }, { reverse: false, half: false });
      await setLooperPlayback(ms, looper, 'reverse', true);
      await setLooperPlayback(ms, looper, 'half', true);
      const again = (await readSurface(ms)).loopers[0];
      assert.deepEqual({ reverse: again.reverse, half: again.half }, { reverse: true, half: true });
      await setLooperPlayback(ms, looper, 'half', false);
      assert.equal((await readSurface(ms)).loopers[0].half, false);
    } finally {
      ms.close();
    }
  }, { scene: 'examples/api-demo.json' }));

test('the Clocks tab knows the chord playing, the next one and the key', () =>
  withDaemon(async ({ url }) => {
    const ms = await connect({ url, client: 'surface harmony test' });
    try {
      const id = (await ms.tracks.get({ track: 'bells' })).clock;
      await ms.clocks.setKey({ clock: id, root: 0, scale: 'major' });
      await ms.clocks.setKeyChanges({ clock: id, changes: [{ at: 8, root: 9, scale: 'minor' }] });
      await ms.clocks.setChords({ clock: id, chords: [
        { at: 0, root: 0, type: 'maj' }, { at: 4, root: 0, type: 'none' }, { at: 8, root: 9, type: 'min', bass: 7 }, { at: 10, root: 5, type: 'maj' },
      ] });
      const clock = (await readSurface(ms)).clocks.find((c) => c.id === id);
      assert.deepEqual(harmonyAt(clock, 0), { key: 'C Major', chord: 'C', next: 'N.C.', nextIn: 4 });
      assert.deepEqual(harmonyAt(clock, 5), { key: 'C Major', chord: '', next: 'Am/G', nextIn: 3 });
      assert.deepEqual(harmonyAt(clock, 8), { key: 'A Minor', chord: 'Am/G', next: 'F', nextIn: 2 });
      assert.deepEqual(harmonyAt(clock, 11), { key: 'A Minor', chord: 'F', next: '', nextIn: 0 });
      assert.deepEqual(harmonyAt({ id: 'x' }, 3), { key: '', chord: '', next: '', nextIn: 0 });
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
