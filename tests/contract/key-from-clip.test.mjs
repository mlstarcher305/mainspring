// clocks.keyFromClip: the key a MIDI clip is in, set on its track's clock.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test("a clip's notes set the key of the clock its track follows", () =>
  withServer([], async (s) => {
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const clockId = (await ok(s, 'tracks.get', { track: keys.id })).clock;
    const held = [50, 53, 57].map((pitch) => ({ start: 0, length: 8, pitch }));               // D minor under it
    const tune = [62, 64, 65, 67, 69, 70, 72, 74].map((pitch, i) => ({ start: i, length: 1, pitch }));
    const clip = await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 8, notes: [...held, ...tune] });

    const clock = await ok(s, 'clocks.keyFromClip', { track: keys.id, clip: clip.id });
    assert.equal(clock.id, clockId);
    assert.deepEqual([clock.key.root, clock.key.scale], [2, 'minor']);

    await ok(s, 'project.undo', {});
    const back = (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === clockId);
    assert.ok(!back.key);

    const thin = await ok(s, 'clips.addMidi', { track: keys.id, start: 8, length: 4, notes: [{ start: 0, length: 1, pitch: 60 }] });
    assert.match((await s.rpc('clocks.keyFromClip', { track: keys.id, clip: thin.id })).error.message, /Too few notes/);
    assert.ok((await s.rpc('clocks.keyFromClip', { track: keys.id, clip: 'nope' })).error);
  }));
