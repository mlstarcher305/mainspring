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

test('the parts of a clock together set its key, where each alone says too little', () =>
  withServer([], async (s) => {
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Bass' });
    const lead = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead', clock: bass.clock });
    const clockId = (await ok(s, 'tracks.get', { track: bass.id })).clock;
    // The bass holds D then A; the lead plays F, G, A, Bb, C, D. Neither clip alone has a full picture.
    const low = await ok(s, 'clips.addMidi', {
      track: bass.id, start: 0, length: 8,
      notes: [{ start: 0, length: 6, pitch: 38 }, { start: 6, length: 2, pitch: 45 }],
    });
    await ok(s, 'clips.addMidi', {
      track: lead.id, start: 0, length: 8,
      notes: [65, 67, 69, 70, 72, 74, 69, 65].map((pitch, i) => ({ start: i, length: 1, pitch })),
    });
    assert.match((await s.rpc('clocks.keyFromClip', { track: bass.id, clip: low.id })).error.message, /Too few notes/);

    const clock = await ok(s, 'clocks.keyFromParts', { clock: clockId });
    assert.equal(clock.id, clockId);
    assert.deepEqual([clock.key.root, clock.key.scale], [2, 'minor']);

    await ok(s, 'project.undo', {});
    const back = (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === clockId);
    assert.ok(!back.key);

    assert.ok((await s.rpc('clocks.keyFromParts', { clock: 'nope' })).error);
  }));

test('the key is read from the chord lane, and a chart without a key line gives its song one', () =>
  withServer([], async (s) => {
    assert.equal((await s.rpc('clocks.keyFromChords', { clock: 'a' })).error?.code, 1004);   // no chords yet
    assert.equal((await s.rpc('clocks.keyFromChords', { clock: 'nope' })).error?.code, 1001);
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'Am | F | C | G' });
    assert.deepEqual((await ok(s, 'clocks.keyFromChords', { clock: 'a' })).key, { root: 9, scale: 'minor', name: 'A Minor' });
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Key');
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'C | Am | F | G' });
    assert.equal((await ok(s, 'clocks.keyFromChords', { clock: 'a' })).key.name, 'C Major');

    // project.fromChart: no key line and no key on the clock, so the chords name it; a key line wins.
    await ok(s, 'project.new', { template: 'band' });
    await ok(s, 'project.fromChart', { text: 'Verse:\nD | Bm | G | A\nChorus:\nG | A | D | D' });
    const clocks = (await ok(s, 'clocks.list', {})).clocks;
    assert.equal(clocks[0].key.name, 'D Major');
    await ok(s, 'project.new', { template: 'band' });
    await ok(s, 'project.fromChart', { text: 'B Minor, 90 BPM, 4/4\nVerse:\nD | Bm | G | A' });
    assert.equal((await ok(s, 'clocks.list', {})).clocks[0].key.name, 'B Minor');
  }));
