// clips.slice with bars or every: a clip cut into pieces on the grid.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('a clip is cut at bar lines, or every so many quarters from the bar line before it', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120, numerator: 3, denominator: 4 });
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    const note = (start, pitch) => ({ start, length: 0.5, pitch, velocity: 0.8 });
    // From the second quarter of bar 1 to the end of bar 3 (bars are three quarters long).
    const clip = await ok(s, 'clips.addMidi', { track: track.id, start: 1, length: 8, notes: [note(0, 60), note(2, 62), note(5, 64)] });

    const bars = await ok(s, 'clips.slice', { track: track.id, clip: clip.id, bars: true });
    assert.deepEqual(bars.clips.map((c) => [c.start, c.length]), [[1, 2], [3, 3], [6, 3]]);
    assert.equal(bars.clips[0].id, clip.id);
    // Each piece plays its own notes where they were.
    const all = (await ok(s, 'tracks.get', { track: track.id })).clips;
    assert.equal(all.length, 3);

    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'tracks.get', { track: track.id })).clips.length, 1);

    // Every two quarters, counted from the bar line at 0: cuts at 2, 4, 6 and 8.
    const twos = await ok(s, 'clips.slice', { track: track.id, clip: clip.id, every: 2 });
    assert.deepEqual(twos.clips.map((c) => c.start), [1, 2, 4, 6, 8]);

    const short = await ok(s, 'clips.addMidi', { track: track.id, start: 12, length: 1 });
    assert.ok((await s.rpc('clips.slice', { track: track.id, clip: short.id, bars: true })).error, 'no bar line inside');
    assert.ok((await s.rpc('clips.slice', { track: track.id, clip: clip.id, bars: true, every: 1 })).error, 'one way at a time');
    assert.ok((await s.rpc('clips.slice', { track: track.id, clip: short.id, every: 0.001 })).error, 'too many pieces');
    assert.ok((await s.rpc('clips.slice', { track: track.id, clip: 'nope' })).error);
  }));
