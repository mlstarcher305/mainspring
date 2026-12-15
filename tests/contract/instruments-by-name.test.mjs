// tracks.instrumentsByName: tracks that still play the default instrument get one that fits their name.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const file = (path) => path.split('/').pop();

test('names pick the instruments, in one undo step, and a chosen instrument is left alone', () =>
  withServer([], async (s) => {
    const add = async (name) => (await ok(s, 'tracks.add', { kind: 'midi', name, clock: 'a' })).id;
    const bass = await add('Bass');
    const upright = await add('Upright Bass 2');
    const pad = await add('warm pad');
    const kit = await add('Drum Kit');
    const odd = await add('Thing');
    const sitar = await add('Sitar (take 1)');
    const chosen = await add('Piano');
    const faust = (await ok(s, 'session.hello', {})).capabilities.includes('faust');
    if (faust) await ok(s, 'slots.set', { track: chosen, slot: 0, kind: 'faust', path: `${process.cwd()}/modules/instruments/organ.dsp` });
    const before = (await ok(s, 'project.history', {})).undo.length;

    const { tracks } = await ok(s, 'tracks.instrumentsByName', { tracks: [bass, upright, pad, kit, odd, sitar, chosen] });
    const got = Object.fromEntries(tracks.map((t) => [t.id, t]));
    if (!faust) {
      // A build without Faust can only load the Drum Machine: the rest stay as they are.
      assert.deepEqual(tracks, [{ id: kit, instrument: 'Drum Machine', kind: 'drums', path: '' }]);
      assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Instruments by name');
      return;
    }
    assert.equal(file(got[bass].path), 'bassguitar.dsp');
    assert.equal(file(got[upright].path), 'uprightbass.dsp');   // two words win over one
    assert.equal(file(got[pad].path), 'strings.dsp');
    assert.deepEqual([got[kit].kind, got[kit].instrument, got[kit].path], ['drums', 'Drum Machine', '']);
    assert.equal(file(got[sitar].path), 'sitar.dsp');
    assert.equal(got[odd], undefined);      // its name says nothing
    assert.equal(got[chosen], undefined);   // somebody chose the organ
    assert.ok(tracks.every((t) => t.instrument.length > 0));
    // The slots hold them.
    assert.equal((await ok(s, 'tracks.get', { track: bass })).slots[0].kind, 'faust');
    assert.equal((await ok(s, 'tracks.get', { track: kit })).slots[0].kind, 'drums');
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Instruments by name');

    // Again: nothing left to do, and no undo step.
    assert.deepEqual((await ok(s, 'tracks.instrumentsByName', { tracks: [bass, upright, pad, kit, odd, sitar, chosen] })).tracks, []);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);
    // With replace the chosen one changes too.
    const again = await ok(s, 'tracks.instrumentsByName', { tracks: [chosen, bass], replace: true });
    assert.deepEqual(again.tracks.map((t) => [t.id, file(t.path)]), [[chosen, 'piano.dsp']]);
    assert.equal((await s.rpc('tracks.instrumentsByName', { tracks: ['nope'] })).error?.code, 1001);

    // One undo takes the first batch back.
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    assert.notEqual((await ok(s, 'tracks.get', { track: bass })).slots[0].kind, 'faust');
  }));
