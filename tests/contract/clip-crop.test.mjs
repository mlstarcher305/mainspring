// clips.crop over the API: clips on tracks with different clocks are trimmed to the same stretch of time.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('cropping trims the clips that stick out of a stretch of time, on each track by its own clock', () =>
  withServer([], async (s) => {
    const slow = await ok(s, 'clocks.add', { bpm: 60 });
    const fast = await ok(s, 'clocks.add', { bpm: 120 });
    const one = await ok(s, 'tracks.add', { kind: 'midi', name: 'One', clock: slow.id });
    const two = await ok(s, 'tracks.add', { kind: 'midi', name: 'Two', clock: fast.id });
    // Both clips last eight seconds: eight quarters at 60, sixteen at 120.
    const a = await ok(s, 'clips.addMidi', { track: one.id, start: 0, length: 8 });
    const b = await ok(s, 'clips.addMidi', { track: two.id, start: 0, length: 16 });
    const whole = await ok(s, 'clips.addMidi', { track: two.id, start: 20, length: 2 });

    const { clips } = await ok(s, 'clips.crop', { from: 2, to: 6, tracks: [one.id, two.id] });
    assert.deepEqual(clips.map((c) => c.id).sort(), [a.id, b.id].sort(), 'the clip already inside is not listed');
    const first = clips.find((c) => c.id === a.id), second = clips.find((c) => c.id === b.id);
    assert.equal(first.start, 2);
    assert.equal(first.length, 4);
    assert.equal(second.start, 4);
    assert.equal(second.length, 8);
    const kept = (await ok(s, 'tracks.get', { track: two.id })).clips.find((c) => c.id === whole.id);
    assert.equal(kept.start, 20);
    assert.equal(kept.length, 2);

    // One step back for both tracks.
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'tracks.get', { track: one.id })).clips[0].length, 8);
    assert.equal((await ok(s, 'tracks.get', { track: two.id })).clips.find((c) => c.id === b.id).length, 16);

    const backwards = await s.rpc('clips.crop', { from: 6, to: 2, clips: [{ track: one.id, clip: a.id }] });
    assert.ok(backwards.error, 'a stretch that ends before it starts is refused');
    const unnamed = await s.rpc('clips.crop', { from: 0, to: 1 });
    assert.ok(unnamed.error, 'naming neither clips nor tracks is refused');
  }));
