// clips.partsFromChords over the API: a chord chart becomes a part on every empty track.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('every empty track of the clock gets a part that suits its name', () =>
  withServer([], async (s) => {
    const pad = await ok(s, 'tracks.add', { kind: 'midi', name: 'Warm Pad' });
    const clock = pad.clock;
    const lead = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead' });
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Sub Bass' });
    const extra = await ok(s, 'tracks.add', { kind: 'midi', name: 'Other' });
    for (const t of [pad, lead, bass, extra]) assert.equal(t.clock, clock);
    // The server starts with a track named "drums" on this clock: its name makes it the drum track.
    const kit = { id: 'drums' };
    assert.equal(clock, 'a');

    assert.equal((await s.rpc('clips.partsFromChords', { clock })).error?.code, 1004, 'no chords yet');
    await ok(s, 'clocks.writeChords', { clock, text: 'C Am F G7' });
    const before = (await ok(s, 'project.history', {})).undo.length;
    const { clips } = await ok(s, 'clips.partsFromChords', { clock });
    const by = Object.fromEntries(clips.map((c) => [c.track, c]));
    assert.equal(by[pad.id]?.part, 'chords');
    assert.equal(by[lead.id]?.part, 'melody');
    assert.equal(by[extra.id]?.part, 'arpeggio');
    assert.equal(by[bass.id]?.part, 'bassFifths');
    assert.equal(by[kit.id]?.part, 'beat');
    for (const c of clips) {
      assert.equal(c.clip.start, 0);
      assert.equal(c.clip.length, 16);
    }
    assert.ok(by[bass.id].clip.notes.every((n) => n.pitch < 48));
    assert.ok(by[lead.id].clip.notes.every((n) => n.pitch >= 64));
    assert.equal(by[kit.id].clip.name, 'Backbeat');
    // One undo step for all of it.
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Parts from the chords');

    // Nothing is empty now, so a second call writes nothing.
    assert.equal((await s.rpc('clips.partsFromChords', { clock })).error?.code, 1004);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1, 'a refused call leaves no undo step');
    await ok(s, 'project.undo', {});
    // Another stock beat by name; an unknown one is refused.
    assert.equal((await s.rpc('clips.partsFromChords', { clock, beat: 'polka' })).error?.code, 1004);
    const bossa = await ok(s, 'clips.partsFromChords', { clock, beat: 'bossa nova' });
    assert.equal(bossa.clips.find((c) => c.part === 'beat').clip.name, 'Bossa nova');
    await ok(s, 'project.undo', {});
    // Names pick the newer parts too: a guitar strums, and strings beside a piano play a slow line.
    const guitar = await ok(s, 'tracks.add', { kind: 'midi', name: 'Guitar' });
    const piano = await ok(s, 'tracks.add', { kind: 'midi', name: 'Piano' });
    const strings = await ok(s, 'tracks.add', { kind: 'midi', name: 'Strings' });
    const band = Object.fromEntries((await ok(s, 'clips.partsFromChords', { clock })).clips.map((c) => [c.track, c.part]));
    assert.equal(band[guitar.id], 'strum');
    assert.equal(band[piano.id], 'chords');
    assert.equal(band[pad.id], 'line', 'the pad gives the chords to the piano');
    assert.equal(band[strings.id], undefined, 'one line is enough');
    assert.equal(band[lead.id], 'melody');
    assert.equal(band[extra.id], 'arpeggio');
    await ok(s, 'project.undo', {});
    for (const t of [guitar, piano, strings]) await ok(s, 'tracks.remove', { track: t.id });
    // A track that has a clip there keeps it; the others are filled.
    await ok(s, 'clips.addMidi', { track: pad.id, start: 4, length: 4 });
    const again = await ok(s, 'clips.partsFromChords', { clock, from: 0, to: 8 });
    assert.ok(!again.clips.some((c) => c.track === pad.id));
    assert.equal(again.clips.find((c) => c.track === extra.id)?.part, 'chords');
    assert.ok(again.clips.every((c) => c.clip.length === 8));
    assert.equal((await s.rpc('clips.partsFromChords', { clock: 'nothing' })).error?.code, 1001);
  }));

test('a style changes the beat, the chords and the bass together', () =>
  withServer([], async (s) => {
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Bass' });
    const clock = keys.clock;
    await ok(s, 'clocks.writeChords', { clock, text: 'C Am F G7' });
    const before = (await ok(s, 'project.history', {})).undo.length;
    assert.equal((await s.rpc('clips.partsFromChords', { clock, style: 'polka' })).error?.code, -32602);
    const wants = { rock: ['Backbeat', 'chords', 'bassFifths'], ballad: ['Half-time', 'chords', 'bass'], disco: ['Disco', 'offbeat', 'bassOctaves'],
                    reggae: ['One drop', 'offbeat', 'bass'], bossa: ['Bossa nova', 'stabs', 'bassFifths'], swing: ['Ride swing', 'stabs', 'bassWalk'],
                    house: ['Four on the floor', 'offbeat', 'bassOctaves'], hiphop: ['Boom bap', 'chords', 'bass'],
                    shuffle: ['Shuffle', 'stabs', 'bassWalk'], motown: ['Motown', 'stabs', 'bassFifths'] };
    for (const [style, [beat, chords, low]] of Object.entries(wants)) {
      const { clips } = await ok(s, 'clips.partsFromChords', { clock, style });
      const by = Object.fromEntries(clips.map((c) => [c.track, c]));
      assert.equal(by.drums.clip.name, beat, style);
      assert.equal(by[keys.id].part, chords, style);
      assert.equal(by[bass.id].part, low, style);
      assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);
      await ok(s, 'project.undo', {});
    }
    // Offbeat chords never start on a beat; a walking bass moves on every one.
    const disco = (await ok(s, 'clips.partsFromChords', { clock, style: 'disco' })).clips.find((c) => c.track === keys.id).clip;
    assert.ok(disco.notes.length > 0 && disco.notes.every((n) => Math.abs(n.start % 1 - 0.5) < 1e-6));
    await ok(s, 'project.undo', {});
    const walk = (await ok(s, 'clips.partsFromChords', { clock, style: 'swing' })).clips.find((c) => c.track === bass.id).clip;
    assert.equal(new Set(walk.notes.map((n) => Math.floor(n.start + 1e-6))).size, 16);
  }));

test('an ending holds the home chord after the last clip', () =>
  withServer([], async (s) => {
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const clock = keys.clock;
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 6, notes: [{ start: 0, length: 1, pitch: 64, velocity: 0.8 }] });
    assert.equal((await s.rpc('clips.addEnding', { clock })).error?.code, 1004, 'no key and no chords');
    await ok(s, 'clocks.writeChords', { clock, text: 'Dm G' });
    const before = (await ok(s, 'project.history', {})).undo.length;
    // Without a key the first chord written is home.
    const byChord = await ok(s, 'clips.addEnding', { clock, bars: 1 });
    assert.equal(byChord.from, 8);
    assert.equal(byChord.clips.length, 1);
    assert.equal(byChord.clips[0].part, 'chord');
    assert.equal(byChord.clips[0].clip.length, 4);
    assert.deepEqual([...new Set(byChord.clips[0].clip.notes.map((n) => n.pitch % 12))].sort((a, b) => a - b), [2, 5, 9]);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);
    await ok(s, 'project.undo', {});
    // With a key its tonic chord is.
    await ok(s, 'clocks.setKey', { clock, root: 0, scale: 'major' });
    const byKey = await ok(s, 'clips.addEnding', { clock });
    assert.equal(byKey.clips[0].clip.name, 'Ending');
    assert.equal(byKey.clips[0].clip.length, 8);
    assert.deepEqual([...new Set(byKey.clips[0].clip.notes.map((n) => n.pitch % 12))].sort((a, b) => a - b), [0, 4, 7]);
    assert.equal((await s.rpc('clips.addEnding', { clock, bars: 20 })).error?.code, -32602);
    assert.equal((await s.rpc('clips.addEnding', { clock: 'nothing' })).error?.code, 1001);
  }));

test('a count-in puts a bar of clicks before the song and moves the song later', () =>
  withServer([], async (s) => {
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: 'a' });
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 8, notes: [{ start: 0, length: 1, pitch: 64 }] });
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'C | F' });
    const marker = await ok(s, 'markers.add', { seconds: 2, name: 'Verse' });
    const before = (await ok(s, 'project.history', {})).undo.length;

    // The server's "drums" track is the drum track by its name.
    const one = await ok(s, 'clips.addCountIn', { clock: 'a' });
    assert.equal(one.track, 'drums');
    assert.equal(one.clip.name, 'Count-in');
    assert.equal(one.clip.start, 0);
    assert.equal(one.clip.length, 4);
    assert.equal(one.clip.pattern.text, 'rim*4');
    assert.deepEqual(one.clip.notes.map((n) => [n.start, n.pitch]), [[0, 37], [1, 37], [2, 37], [3, 37]]);
    assert.equal((await ok(s, 'tracks.get', { track: keys.id })).clips[0].start, 4, 'the song starts a bar later');
    assert.equal((await ok(s, 'markers.list', {})).markers.find((m) => m.id === marker.id).seconds, 4);
    assert.equal((await ok(s, 'clocks.get', { clock: 'a' })).chords[0].at, 4);
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Add a count-in');
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'tracks.get', { track: keys.id })).clips[0].start, 0);
    assert.equal((await ok(s, 'tracks.get', { track: 'drums' })).clips.length, 0);

    // Two bars: every other beat, then every beat.
    const two = await ok(s, 'clips.addCountIn', { clock: 'a', bars: 2 });
    assert.equal(two.clip.length, 8);
    assert.equal((await ok(s, 'tracks.get', { track: keys.id })).clips[0].start, 8);
    await ok(s, 'project.undo', {});

    assert.equal((await s.rpc('clips.addCountIn', { clock: 'a', bars: 3 })).error?.code, -32602);
    assert.equal((await s.rpc('clips.addCountIn', { clock: 'nothing' })).error?.code, 1001);
    // Clock b has only the bells: no drum track to count in on.
    assert.equal((await s.rpc('clips.addCountIn', { clock: 'b' })).error?.code, 1004);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before, 'refused calls leave no undo step');
  }));
