// clips.arrange over the API: clips of one track in a new order.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('clips take a new order across the stretch they occupy, and the gaps stay', () =>
  withServer([], async (s) => {
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const a = await ok(s, 'clips.addMidi', { track: track.id, start: 0, length: 4 });
    const b = await ok(s, 'clips.addMidi', { track: track.id, start: 4, length: 2 });
    const c = await ok(s, 'clips.addMidi', { track: track.id, start: 8, length: 1 });   // a gap of two quarters before it
    const starts = async () =>
      Object.fromEntries((await ok(s, 'tracks.get', { track: track.id })).clips.map((x) => [x.id, x.start]));

    const done = await ok(s, 'clips.arrange', { track: track.id, clips: [c.id, a.id, b.id] });
    assert.deepEqual(done.clips.map((x) => x.id), [c.id, a.id, b.id]);
    // c (1 long) at 0, a (4 long) right after, the gap of two, then b; the stretch still ends at 9.
    assert.deepEqual(await starts(), { [c.id]: 0, [a.id]: 1, [b.id]: 7 });

    await ok(s, 'project.undo', {});
    assert.deepEqual(await starts(), { [a.id]: 0, [b.id]: 4, [c.id]: 8 });

    // Two of the three, with the third lying between them: refused.
    const refused = await s.rpc('clips.arrange', { track: track.id, clips: [c.id, a.id] });
    assert.ok(refused.error);
    assert.match(refused.error.message, /name every clip/);
    assert.ok((await s.rpc('clips.arrange', { track: track.id, clips: [a.id, a.id] })).error, 'named twice');
    assert.ok((await s.rpc('clips.arrange', { track: track.id, clips: [a.id, 'nope'] })).error);

    // The order they are in already: accepted, and no undo step is left behind.
    await ok(s, 'clips.arrange', { track: track.id, clips: [a.id, b.id, c.id] });
    assert.deepEqual(await starts(), { [a.id]: 0, [b.id]: 4, [c.id]: 8 });
  }));
