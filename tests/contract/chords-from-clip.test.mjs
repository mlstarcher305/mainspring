// clocks.chordsFromClip: the chords a MIDI clip plays, written along its track's clock.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const chord = (start, length, pitches) => pitches.map((pitch) => ({ start, length, pitch }));

test('a clip of chords names them on the chord lane, over its own stretch only', () =>
  withServer([], async (s) => {
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const clockId = (await ok(s, 'tracks.get', { track: keys.id })).clock;
    await ok(s, 'clocks.writeChords', { clock: clockId, text: 'Dm | G7 | F | F | F | F | Bb' });
    const clip = await ok(s, 'clips.addMidi', {
      track: keys.id, start: 4, length: 12,
      notes: [...chord(0, 4, [48, 52, 55]), ...chord(4, 4, [52, 60, 67]), ...chord(8, 4, [45, 60, 64, 67])],
    });
    const clock = await ok(s, 'clocks.chordsFromClip', { track: keys.id, clip: clip.id });
    assert.deepEqual(clock.chords.map((c) => [c.at, c.name]), [[0, 'Dm'], [4, 'C'], [8, 'C/E'], [12, 'Am7'], [16, 'F'], [24, 'A#']]);

    await ok(s, 'project.undo', {});
    const back = (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === clockId);
    assert.deepEqual(back.chords.map((c) => c.name), ['Dm', 'G7', 'F', 'A#']);

    const tune = await ok(s, 'clips.addMidi', { track: keys.id, start: 40, length: 4, notes: [{ start: 0, length: 1, pitch: 60 }] });
    const refused = await s.rpc('clocks.chordsFromClip', { track: keys.id, clip: tune.id });
    assert.match(refused.error.message, /No chords in the clip/);
    assert.ok((await s.rpc('clocks.chordsFromClip', { track: keys.id, clip: 'nope' })).error);
  }));
