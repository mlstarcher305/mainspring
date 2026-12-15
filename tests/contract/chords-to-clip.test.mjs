// clips.fromChords over the API: the chords along a clock become a clip of notes on a track.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('chords written by name become block chords, a bass line and an arpeggio', () =>
  withServer([], async (s) => {
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const clock = keys.clock;
    const none = await s.rpc('clips.fromChords', { track: keys.id });
    assert.equal(none.error?.code, 1004, 'no chords yet');
    await ok(s, 'clocks.writeChords', { clock, text: 'C Am F G7' });

    const chords = await ok(s, 'clips.fromChords', { track: keys.id });
    assert.equal(chords.name, 'Chords');
    assert.equal(chords.start, 0);
    assert.equal(chords.length, 16);
    assert.equal(chords.notes.length, 3 + 3 + 3 + 4);
    assert.ok(chords.notes.every((n) => n.pitch >= 53 && n.pitch <= 64));
    assert.deepEqual(chords.notes.filter((n) => n.start === 4).map((n) => n.pitch).sort(), [57, 60, 64]);  // Am
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Chords to clip');
    await ok(s, 'project.undo', {});

    const bass = await ok(s, 'clips.fromChords', { track: keys.id, part: 'bass', from: 4, to: 12 });
    assert.equal(bass.name, 'Bass line');
    assert.equal(bass.start, 4);
    assert.equal(bass.length, 8);
    assert.deepEqual(bass.notes.map((n) => [n.start, n.pitch]), [[0, 33], [4, 29]]);  // A1, F1
    await ok(s, 'project.undo', {});

    const arp = await ok(s, 'clips.fromChords', { track: keys.id, part: 'arpeggio', to: 4 });
    assert.equal(arp.notes.length, 8);
    assert.deepEqual(arp.notes.slice(0, 4).map((n) => n.pitch), [60, 64, 67, 60]);

    await ok(s, 'project.undo', {});
    // The arpeggio's other shapes go by `variation`: falling, up and down, in sixteenths, two octaves.
    const shape = async (variation) => {
      const clip = await ok(s, 'clips.fromChords', { track: keys.id, part: 'arpeggio', to: 4, variation });
      await ok(s, 'project.undo', {});
      return clip.notes;
    };
    assert.deepEqual((await shape(1)).slice(0, 4).map((n) => n.pitch), [67, 64, 60, 67]);
    assert.deepEqual((await shape(2)).slice(0, 5).map((n) => n.pitch), [60, 64, 67, 64, 60]);
    assert.deepEqual((await shape(3)).slice(0, 4).map((n) => n.pitch), [60, 67, 64, 67]);
    assert.equal((await shape(4)).length, 16);
    assert.deepEqual((await shape(5)).slice(0, 6).map((n) => n.pitch), [60, 64, 67, 72, 76, 79]);
    // A slow line: one long note a chord, its third or seventh.
    const line = await ok(s, 'clips.fromChords', { track: keys.id, part: 'line' });
    assert.equal(line.name, 'Line');
    assert.ok(line.notes.length >= 2);
    for (let i = 1; i < line.notes.length; ++i) assert.ok(Math.abs(line.notes[i].pitch - line.notes[i - 1].pitch) <= 4);
    await ok(s, 'project.undo', {});
    // The rhythm parts: the chord on each quarter, and the bass note with its fifth.
    const stabs = await ok(s, 'clips.fromChords', { track: keys.id, part: 'stabs', to: 4 });
    assert.deepEqual([...new Set(stabs.notes.map((n) => n.start))], [0, 1, 2, 3]);
    await ok(s, 'project.undo', {});
    const fifths = await ok(s, 'clips.fromChords', { track: keys.id, part: 'bassFifths', to: 4 });
    assert.equal(fifths.notes.length, 4);
    assert.equal(fifths.notes[1].pitch - fifths.notes[0].pitch, 7);
    await ok(s, 'project.undo', {});
    const walk = await ok(s, 'clips.fromChords', { track: keys.id, part: 'bassWalk', to: 4 });
    assert.equal(walk.notes.length, 4);
    assert.deepEqual(walk.notes.map((n) => n.start), [0, 1, 2, 3]);
    await ok(s, 'project.undo', {});
    // A melody sketch sits above the other parts and is the same each time.
    const tune = await ok(s, 'clips.fromChords', { track: keys.id, part: 'melody', to: 8 });
    assert.equal(tune.name, 'Melody');
    assert.ok(tune.notes.length >= 6);
    assert.ok(tune.notes.every((n) => n.pitch >= 64 && n.pitch <= 84));
    await ok(s, 'project.undo', {});
    const tuneAgain = await ok(s, 'clips.fromChords', { track: keys.id, part: 'melody', to: 8 });
    assert.deepEqual(tuneAgain.notes.map((n) => n.pitch), tune.notes.map((n) => n.pitch));
    await ok(s, 'project.undo', {});
    // A variation is another tune over the same chords, in the same range.
    const other = await ok(s, 'clips.fromChords', { track: keys.id, part: 'melody', to: 8, variation: 3 });
    assert.notDeepEqual(other.notes.map((n) => [n.start, n.pitch]), tune.notes.map((n) => [n.start, n.pitch]));
    assert.ok(other.notes.every((n) => n.pitch >= 64 && n.pitch <= 84));
    assert.equal((await s.rpc('clips.fromChords', { track: keys.id, part: 'melody', variation: 8 })).error?.code, -32602);
    assert.equal((await s.rpc('clips.fromChords', { track: keys.id, part: 'polka' })).error?.code, -32602);

    const audio = await ok(s, 'tracks.add', { kind: 'audio', name: 'Voice' });
    assert.equal((await s.rpc('clips.fromChords', { track: audio.id })).error?.code, 1004);
  }));
