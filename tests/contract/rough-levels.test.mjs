// tracks.roughLevels over the API: a first balance of a sketch by what each part is.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('tracks get a first balance by their part, and only tracks with clips are touched', () =>
  withServer([], async (s) => {
    assert.equal((await s.rpc('tracks.roughLevels', {})).error?.code, 1004);  // nothing on the timeline
    const kit = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Kit', clock: 'a' });
    const low = await ok(s, 'tracks.add', { kind: 'midi', name: 'Moog', clock: 'a' });
    const vox = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead vocal', clock: 'a' });
    const empty = await ok(s, 'tracks.add', { kind: 'midi', name: 'Spare', clock: 'a' });
    const note = (pitch) => [{ start: 0, length: 1, pitch, velocity: 0.8 }];
    await ok(s, 'clips.addMidi', { track: kit.id, start: 0, length: 4 });
    await ok(s, 'clips.addMidi', { track: low.id, start: 0, length: 4, notes: note(36) });   // low notes: the bass
    await ok(s, 'clips.addMidi', { track: 'bells', start: 0, length: 4, notes: note(72) });
    await ok(s, 'clips.addMidi', { track: vox.id, start: 0, length: 4, notes: note(67) });
    const before = (await ok(s, 'project.history', {})).undo.length;

    const { tracks } = await ok(s, 'tracks.roughLevels', {});
    const got = Object.fromEntries(tracks.map((t) => [t.id, [t.role, Math.round(t.gain * 100) / 100]]));
    // The drums already sit at 0.8, so they are not in the list.
    assert.deepEqual(got, { [low.id]: ['bass', 0.7], bells: ['support', 0.5], [vox.id]: ['lead', 0.7] });
    assert.ok(Math.abs((await ok(s, 'tracks.get', { track: 'bells' })).gain - 0.5) < 1e-6);
    assert.ok(Math.abs((await ok(s, 'tracks.get', { track: empty.id })).gain - 0.8) < 1e-6, 'no clips, no change');
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Rough levels');

    // Already there: an empty list and no undo step. One undo puts every fader back.
    assert.deepEqual((await ok(s, 'tracks.roughLevels', {})).tracks, []);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);
    await ok(s, 'project.undo', {});
    assert.ok(Math.abs((await ok(s, 'tracks.get', { track: 'bells' })).gain - 0.8) < 1e-6);

    // Only the tracks named.
    const some = await ok(s, 'tracks.roughLevels', { tracks: ['bells', kit.id] });
    assert.deepEqual(some.tracks.map((t) => t.id), ['bells']);
    assert.equal((await s.rpc('tracks.roughLevels', { tracks: ['nothing'] })).error?.code, 1001);
  }));
