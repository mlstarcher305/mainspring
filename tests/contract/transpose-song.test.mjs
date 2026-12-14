// project.transpose over the API: keys, chords and notes move together.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const pitches = async (s, track) =>
  (await ok(s, 'tracks.get', { track })).clips.flatMap((c) => c.notes.map((n) => n.pitch));

test('the song moves to another key: key, chords and pitched notes, and the drums stay', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    const drums = await ok(s, 'tracks.add', { kind: 'midi', name: 'Drums', clock: clock.id });
    await ok(s, 'slots.set', { track: drums.id, slot: 0, kind: 'drums', code: 'boom' });
    const note = (pitch) => ({ start: 0, length: 1, pitch, velocity: 0.8 });
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 4, notes: [note(60), note(64), note(127)] });
    await ok(s, 'clips.addMidi', { track: drums.id, start: 0, length: 4, notes: [note(36)] });
    await ok(s, 'clocks.setKey', { clock: clock.id, root: 0, scale: 'major' });
    await ok(s, 'clocks.setChords', { clock: clock.id, chords: [{ at: 0, root: 0, type: 'maj' }, { at: 4, root: 9, type: 'min', bass: 0 }] });

    const moved = await ok(s, 'project.transpose', { semitones: 3 });
    assert.deepEqual(moved, { semitones: 3, clips: 1 });
    assert.deepEqual(await pitches(s, keys.id), [63, 67, 127]);   // the top note has nowhere to go
    assert.deepEqual(await pitches(s, drums.id), [36]);
    let now = (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === clock.id);
    assert.equal(now.key.root, 3);
    assert.equal(now.key.scale, 'major');
    assert.deepEqual(now.chords.map((c) => [c.root, c.bass ?? -1]), [[3, -1], [0, 3]]);

    await ok(s, 'project.undo', {});
    assert.deepEqual(await pitches(s, keys.id), [60, 64, 127]);
    now = (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === clock.id);
    assert.equal(now.key.root, 0);
    assert.equal(now.chords[0].root, 0);

    // Named tracks only: the drums when asked.
    await ok(s, 'project.transpose', { semitones: -1, tracks: [drums.id] });
    assert.deepEqual(await pitches(s, drums.id), [35]);
    assert.deepEqual(await pitches(s, keys.id), [60, 64, 127]);

    assert.ok((await s.rpc('project.transpose', { semitones: 0 })).error);
    assert.ok((await s.rpc('project.transpose', { semitones: 2, tracks: ['nothing'] })).error);
  }));
