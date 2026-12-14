// tracks.spreadPans over the API: a first stereo picture for a sketch.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('tracks are panned apart with the drums and the bass in the middle', () =>
  withServer([], async (s) => {
    // The server starts with "drums" and "bells": one track beside the drums is not enough.
    assert.equal((await s.rpc('tracks.spreadPans', {})).error?.code, 1004);
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Bass' });
    const guitar = await ok(s, 'tracks.add', { kind: 'audio', name: 'Guitar' });
    await ok(s, 'tracks.update', { track: bass.id, pan: 0.4 });
    const before = (await ok(s, 'project.history', {})).undo.length;

    const { tracks } = await ok(s, 'tracks.spreadPans', {});
    const pans = Object.fromEntries(tracks.map((t) => [t.id, Math.round(t.pan * 100) / 100]));
    // Three for the sides: the first stays in the middle, the other two go either side.
    assert.deepEqual(pans, { [keys.id]: -0.6, [guitar.id]: 0.6, [bass.id]: 0 });
    assert.equal((await ok(s, 'tracks.get', { track: 'bells' })).pan, 0);
    assert.equal((await ok(s, 'tracks.get', { track: 'drums' })).pan, 0);
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Pan the tracks apart');

    // Already there: an empty list and no undo step.
    assert.deepEqual((await ok(s, 'tracks.spreadPans', {})).tracks, []);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);

    // Two named tracks, all the way out.
    const wide = await ok(s, 'tracks.spreadPans', { tracks: [keys.id, guitar.id], width: 1 });
    assert.deepEqual(wide.tracks.map((t) => [t.id, t.pan]), [[keys.id, -1], [guitar.id, 1]]);
    assert.equal((await s.rpc('tracks.spreadPans', { tracks: ['nothing'] })).error?.code, 1001);
    assert.equal((await s.rpc('tracks.spreadPans', { width: 3 })).error?.code, -32602);
  }));
