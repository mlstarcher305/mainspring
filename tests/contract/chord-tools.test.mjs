// clocks.colourChords, clocks.paceChords, clocks.repeatChords: the chord lane's tools over the API.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const names = (clock) => (clock.chords ?? []).map((c) => `${c.at}:${c.name}`);

test('a progression is coloured by the key, paced, repeated, and each step undoes', () =>
  withServer([], async (s) => {
    const clock = (await ok(s, 'clocks.add', { bpm: 120 })).id;
    await ok(s, 'clocks.writeChords', { clock, text: 'C G Am Em' });
    const plain = ['0:C', '4:G', '8:Am', '12:Em'];

    // Without a key: a major seventh on a major chord.
    assert.deepEqual(names(await ok(s, 'clocks.colourChords', { clock })), ['0:Cmaj7', '4:Gmaj7', '8:Am7', '12:Em7']);
    await ok(s, 'project.undo', {});

    await ok(s, 'clocks.setKey', { clock, root: 0, scale: 'major' });
    assert.deepEqual(names(await ok(s, 'clocks.colourChords', { clock, colour: 'ninths' })), ['0:Cmaj9', '4:G9', '8:Am9', '12:Em7']);
    assert.deepEqual(names(await ok(s, 'clocks.colourChords', { clock, colour: 'triads', from: 4, to: 12 })), ['0:Cmaj9', '4:G', '8:Am', '12:Em7']);
    assert.deepEqual(names(await ok(s, 'clocks.colourChords', { clock, colour: 'triads' })), plain);

    assert.deepEqual(names(await ok(s, 'clocks.paceChords', { clock, factor: 2 })), ['0:C', '8:G', '16:Am', '24:Em']);
    assert.deepEqual(names(await ok(s, 'clocks.paceChords', { clock, from: 8, factor: 0.5 })), ['0:C', '8:G', '12:Am', '16:Em']);
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    assert.deepEqual(names((await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === clock)), plain);

    const again = names(await ok(s, 'clocks.repeatChords', { clock, from: 0, to: 8, until: 24 }));
    assert.deepEqual(again, ['0:C', '4:G', '8:C', '12:G', '16:C', '20:G', '24:Em']);

    assert.equal((await s.rpc('clocks.repeatChords', { clock, from: 8, to: 4, until: 16 })).error?.code, 1004);
    assert.equal((await s.rpc('clocks.colourChords', { clock, colour: 'thirteenths' })).error?.code, -32602);
    assert.equal((await s.rpc('clocks.paceChords', { clock })).error?.code, -32602);
    assert.equal((await s.rpc('clocks.colourChords', { clock: 'nope' })).error?.code, 1001);
  }));
