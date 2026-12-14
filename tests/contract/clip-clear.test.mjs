// clips.clear over the API: a gap on some tracks or on all of them.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const spans = async (s, track) =>
  (await ok(s, 'tracks.get', { track })).clips.map((c) => [c.start, c.length]).sort((a, b) => a[0] - b[0]);

test('a stretch of time is emptied on one track or on every track, and nothing moves', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const drums = await ok(s, 'tracks.add', { kind: 'midi', name: 'Drums', clock: clock.id });
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Bass', clock: clock.id });
    await ok(s, 'clips.addMidi', { track: drums.id, start: 0, length: 16 });   // 0 to 8 s
    await ok(s, 'clips.addMidi', { track: bass.id, start: 0, length: 8 });     // 0 to 4 s
    await ok(s, 'clips.addMidi', { track: bass.id, start: 8, length: 8 });     // 4 to 8 s

    // Two seconds out of the middle of the drums: the clip is cut twice and the middle goes.
    assert.deepEqual(await ok(s, 'clips.clear', { from: 2, to: 4, tracks: [drums.id] }), { removed: 1 });
    assert.deepEqual(await spans(s, drums.id), [[0, 4], [8, 8]]);
    assert.deepEqual(await spans(s, bass.id), [[0, 8], [8, 8]]);

    // Every track: a whole clip and part of another.
    assert.deepEqual(await ok(s, 'clips.clear', { from: 3, to: 8 }), { removed: 3 });
    assert.deepEqual(await spans(s, drums.id), [[0, 4]]);
    assert.deepEqual(await spans(s, bass.id), [[0, 6]]);

    await ok(s, 'project.undo', {});
    assert.deepEqual(await spans(s, bass.id), [[0, 8], [8, 8]]);

    // An empty stretch changes nothing and leaves no undo step.
    assert.deepEqual(await ok(s, 'clips.clear', { from: 100, to: 101 }), { removed: 0 });
    await ok(s, 'project.undo', {});
    assert.deepEqual(await spans(s, drums.id), [[0, 16]]);

    assert.ok((await s.rpc('clips.clear', { from: 2, to: 1 })).error);
    assert.ok((await s.rpc('clips.clear', { from: 0, to: 1, tracks: ['nothing'] })).error);
  }));
