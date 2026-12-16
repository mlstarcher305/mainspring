// clocks.colourChords, clocks.paceChords, clocks.repeatChords: the chord lane's tools over the API.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const names = (clock) => (clock.chords ?? []).map((c) => `${c.at}:${c.name}`);

test('a progression is coloured by the key, paced, repeated, and each step undoes', () =>
  withServer([], async (s) => {
    const clock = (await ok(s, 'clocks.add', { bpm: 120 })).id;
    await ok(s, 'clocks.writeChords', { clock, text: 'C G Am Em' });
    const plain = ['0:C', '4:G', '8:Am', '12:Em'];

    // Without a key: a major seventh on a major chord.
    assert.deepEqual(names(await ok(s, 'clocks.colourChords', { clock })), ['0:Cmaj7', '4:Gmaj7', '8:Am7', '12:Em7']);
    await ok(s, 'project.undo', {});

    await ok(s, 'clocks.setKey', { clock, root: 0, scale: 'major' });
    assert.deepEqual(names(await ok(s, 'clocks.colourChords', { clock, colour: 'ninths' })), ['0:Cmaj9', '4:G9', '8:Am9', '12:Em7']);
    assert.deepEqual(names(await ok(s, 'clocks.colourChords', { clock, colour: 'triads', from: 4, to: 12 })), ['0:Cmaj9', '4:G', '8:Am', '12:Em7']);
    assert.deepEqual(names(await ok(s, 'clocks.colourChords', { clock, colour: 'triads' })), plain);

    assert.deepEqual(names(await ok(s, 'clocks.paceChords', { clock, factor: 2 })), ['0:C', '8:G', '16:Am', '24:Em']);
    assert.deepEqual(names(await ok(s, 'clocks.paceChords', { clock, from: 8, factor: 0.5 })), ['0:C', '8:G', '12:Am', '16:Em']);
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    assert.deepEqual(names((await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === clock)), plain);

    const again = names(await ok(s, 'clocks.repeatChords', { clock, from: 0, to: 8, until: 24 }));
    assert.deepEqual(again, ['0:C', '4:G', '8:C', '12:G', '16:C', '20:G', '24:Em']);

    assert.equal((await s.rpc('clocks.repeatChords', { clock, from: 8, to: 4, until: 16 })).error?.code, 1004);
    assert.equal((await s.rpc('clocks.colourChords', { clock, colour: 'thirteenths' })).error?.code, -32602);
    assert.equal((await s.rpc('clocks.paceChords', { clock })).error?.code, -32602);
    assert.equal((await s.rpc('clocks.colourChords', { clock: 'nope' })).error?.code, 1001);
  }));

test('the bass walks by step under a progression, and the roots come back', () =>
  withServer([], async (s) => {
    const clock = (await ok(s, 'clocks.add', { bpm: 120 })).id;
    await ok(s, 'clocks.writeChords', { clock, text: 'C G Am F' });
    const before = (await ok(s, 'project.history', {})).undo.length;
    assert.deepEqual(names(await ok(s, 'clocks.stepBass', { clock })), ['0:C', '4:G/B', '8:Am', '12:F']);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);
    // Nothing left to change: the same chords and no new undo step.
    assert.deepEqual(names(await ok(s, 'clocks.stepBass', { clock })), ['0:C', '4:G/B', '8:Am', '12:F']);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);
    assert.deepEqual(names(await ok(s, 'clocks.stepBass', { clock, roots: true })), ['0:C', '4:G', '8:Am', '12:F']);
    assert.deepEqual(names(await ok(s, 'clocks.stepBass', { clock, from: 8 })), ['0:C', '4:G', '8:Am', '12:F']);
    assert.equal((await s.rpc('clocks.stepBass', { clock: 'nothing' })).error?.code, 1001);
  }));

test('stock progressions are listed in the key and write as they read', () =>
  withServer([], async (s) => {
    const clock = (await ok(s, 'clocks.add', { bpm: 100 })).id;
    assert.equal((await s.rpc('clocks.progressions', { clock })).error?.code, 1004, 'no key yet');
    await ok(s, 'clocks.setKey', { clock, root: 7, scale: 'major' });
    const { key, progressions } = await ok(s, 'clocks.progressions', { clock });
    assert.deepEqual(key, { root: 7, scale: 'major' });
    assert.ok(progressions.length >= 14);
    assert.deepEqual(progressions[0], { name: '', steps: [1, 5, 6, 4], text: 'G | D | Em | C', bars: 4 });
    assert.ok(progressions.some((p) => p.name === 'Twelve-bar blues' && p.bars === 12));
    assert.equal(new Set(progressions.map((p) => p.text)).size, progressions.length, 'no two are the same');
    // Each one writes as a bar a chord.
    for (const p of progressions) {
      const written = await ok(s, 'clocks.writeChords', { clock, text: p.text });
      assert.equal(written.chords.at(-1).quarter ?? written.chords.at(-1).at, (p.bars - 1) * 4, p.text);
    }
  }));

test('every part follows the chords after they change, in one undo step', () =>
  withServer([], async (s) => {
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const clock = keys.clock;
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Bass' });
    assert.equal((await s.rpc('clocks.fitParts', { clock })).error?.code, 1004, 'no chords yet');
    await ok(s, 'clocks.writeChords', { clock, text: 'C | F' });
    await ok(s, 'clips.fromChords', { track: keys.id, part: 'chords' });
    await ok(s, 'clips.fromChords', { track: bass.id, part: 'bass' });
    assert.deepEqual(await ok(s, 'clocks.fitParts', { clock }), { clock, clips: 0, notes: 0 });

    await ok(s, 'clocks.writeChords', { clock, text: 'C | G' });
    const before = (await ok(s, 'project.history', {})).undo.length;
    const fitted = await ok(s, 'clocks.fitParts', { clock });
    assert.equal(fitted.clips, 2);
    assert.ok(fitted.notes >= 2);
    const g = new Set([7, 11, 2]);
    for (const track of [keys.id, bass.id]) {
      const clip = (await ok(s, 'tracks.get', { track })).clips[0];
      const second = clip.notes.filter((n) => n.start >= 4);
      assert.ok(second.length > 0 && second.every((n) => g.has(n.pitch % 12)), `${track} plays G in the second bar`);
    }
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Fit the parts to the chords');
  }));

test('chord numerals say what each chord is in the key at its place', () =>
  withServer([], async (s) => {
    // Without a key the chords are listed with no numerals.
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'C | G7 | Am | D7' });
    const bare = await ok(s, 'clocks.chordNumerals', { clock: 'a' });
    assert.equal(bare.text, '');
    assert.deepEqual(bare.chords.map((c) => [c.name, c.numeral, c.inKey, c.key]), [
      ['C', null, null, null], ['G7', null, null, null], ['Am', null, null, null], ['D7', null, null, null]]);

    await ok(s, 'clocks.setKey', { clock: 'a', root: 0, scale: 'major' });
    const inC = await ok(s, 'clocks.chordNumerals', { clock: 'a' });
    assert.equal(inC.text, 'I V7 vi II7');
    assert.deepEqual(inC.chords.map((c) => c.inKey), [true, true, true, false]);
    assert.deepEqual(inC.chords.map((c) => c.at), [0, 4, 8, 12]);
    assert.deepEqual(inC.chords[0].key, { root: 0, scale: 'major' });

    // The same chords in A minor read differently.
    await ok(s, 'clocks.setKey', { clock: 'a', root: 9, scale: 'minor' });
    assert.equal((await ok(s, 'clocks.chordNumerals', { clock: 'a' })).text, 'III VII7 i IV7');
    assert.equal((await s.rpc('clocks.chordNumerals', { clock: 'nope' })).error.code, 1001);
  }));

test('the chords are read from the parts playing together', () =>
  withServer([], async (s) => {
    assert.equal((await s.rpc('clocks.chordsFromParts', { clock: 'a' })).error.code, 1004);
    assert.equal((await s.rpc('clocks.chordsFromParts', { clock: 'nope' })).error.code, 1001);

    const pad = await ok(s, 'tracks.add', { kind: 'midi', name: 'Pad', clock: 'a' });
    const hold = (start, pitch) => ({ start, length: 4, pitch, velocity: 0.8 });
    await ok(s, 'clips.addMidi', { track: 'drums', start: 0, length: 8, notes: [hold(0, 36), hold(4, 43)] });
    await ok(s, 'clips.addMidi', { track: pad.id, start: 0, length: 8, notes: [hold(0, 64), hold(0, 67), hold(4, 59), hold(4, 62), hold(4, 65)] });
    const read = await ok(s, 'clocks.chordsFromParts', { clock: 'a' });
    assert.deepEqual(read.chords.map((c) => [c.at, c.name]), [[0, 'C'], [4, 'G7']]);

    // With the chords on the lane the other chord tools work on the song.
    await ok(s, 'clocks.setKey', { clock: 'a', root: 0, scale: 'major' });
    assert.equal((await ok(s, 'clocks.chordNumerals', { clock: 'a' })).text, 'I V7');
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    assert.equal(((await ok(s, 'clocks.get', { clock: 'a' })).chords ?? []).length, 0);
  }));

test('clocks.pushChords brings the changes in early and puts them back', () =>
  withServer([], async (s) => {
    const at = (c) => c.chords.map((x) => x.at);
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'C | F | G | Am' });
    const before = (await ok(s, 'project.history', {})).undo.length;
    assert.deepEqual(at(await ok(s, 'clocks.pushChords', { clock: 'a' })), [0, 3.5, 7.5, 11.5]);
    assert.deepEqual(at(await ok(s, 'clocks.pushChords', { clock: 'a' })), [0, 3.5, 7.5, 11.5]);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);
    assert.deepEqual(at(await ok(s, 'clocks.pushChords', { clock: 'a', by: 'none', from: 4 })), [0, 3.5, 8, 12]);
    assert.deepEqual(at(await ok(s, 'clocks.pushChords', { clock: 'a', by: 'sixteenth', from: 4, to: 10 })), [0, 3.5, 7.75, 12]);
    assert.equal((await s.rpc('clocks.pushChords', { clock: 'a', by: 'bar' })).error?.code, -32602);
    assert.equal((await s.rpc('clocks.pushChords', { clock: 'zz' })).error?.code, 1001);
  }));

test('chords typed by their place in the key are written as the chords they name', () =>
  withServer([], async (s) => {
    const clock = (await ok(s, 'clocks.add', { bpm: 100 })).id;
    // No key yet: a numeral has nothing to stand on. In A minor the steps are the minor scale's, so VII is G.
    const refused = await s.rpc('clocks.writeChords', { clock, text: 'I V | vi IV' });
    assert.equal(refused.error?.code, 1004);
    assert.match(refused.error.message, /no key/);
    await ok(s, 'clocks.setKey', { clock, root: 9, scale: 'minor' });
    const minor = await ok(s, 'clocks.writeChords', { clock, text: 'i VII | VI V7 | iiø7 | 1m 4m' });
    assert.deepEqual(names(minor), ['0:Am', '2:G', '4:F', '6:E7', '8:Bm7b5', '12:Am', '14:Dm']);
    // What clocks.chordNumerals reads out goes back in as the same chords in another key.
    await ok(s, 'clocks.setKey', { clock, root: 0, scale: 'major' });
    await ok(s, 'clocks.writeChords', { clock, text: 'C Am | Dm7 G7 | Bb' });
    const read = await ok(s, 'clocks.chordNumerals', { clock });
    const numerals = read.chords.slice(0, 5).map((c) => c.numeral).join(' ');
    assert.equal(numerals, 'I vi ii7 V7 bVII');
    await ok(s, 'clocks.setKey', { clock, root: 2, scale: 'major' });
    const moved = await ok(s, 'clocks.writeChords', { clock, text: numerals });
    assert.deepEqual(moved.chords.slice(0, 5).map((c) => c.name), ['D', 'Bm', 'Em7', 'A7', 'C']);
    // Names and numerals mix.
    const mixed = await ok(s, 'clocks.writeChords', { clock, text: 'IV | F#m' });
    assert.deepEqual(mixed.chords.slice(0, 2).map((c) => c.name), ['G', 'F#m']);
  }));

test('a flat key writes its names with flats, a sharp key and no key with sharps', () =>
  withServer([], async (s) => {
    const clock = (await ok(s, 'clocks.add', { bpm: 100 })).id;
    // No key: the black keys are sharps.
    const plain = await ok(s, 'clocks.writeChords', { clock, text: 'F | Bb | Gm7 | C/E' });
    assert.deepEqual(names(plain), ['0:F', '4:A#', '8:Gm7', '12:C/E']);
    // F major is a flat key, and so is its relative minor.
    const flat = await ok(s, 'clocks.setKey', { clock, root: 5, scale: 'major' });
    assert.deepEqual(names(flat), ['0:F', '4:Bb', '8:Gm7', '12:C/E']);
    const chart = await ok(s, 'clocks.chordChart', { clock });
    assert.ok(chart.text.startsWith('F Major, 100 BPM, 4/4'), chart.text);
    assert.match(chart.text, /F \| Bb \| Gm7 \| C\/E/);
    const inKey = await ok(s, 'clocks.keyChords', { clock });
    assert.equal(inKey.chords.find((c) => c.root === 10).name, 'Bb');
    assert.equal((await ok(s, 'clocks.setKey', { clock, root: 10, scale: 'major' })).key.name, 'Bb Major');
    assert.equal((await ok(s, 'clocks.setKey', { clock, root: 7, scale: 'minor' })).key.name, 'G Minor');
    assert.deepEqual(names(await ok(s, 'clocks.get', { clock })), ['0:F', '4:Bb', '8:Gm7', '12:C/E']);
    // B major and F sharp minor are sharp keys.
    const sharp = await ok(s, 'clocks.setKey', { clock, root: 6, scale: 'minor' });
    assert.equal(sharp.key.name, 'F# Minor');
    assert.deepEqual(names(sharp), ['0:F', '4:A#', '8:Gm7', '12:C/E']);
    // A key change in the middle changes the spelling from there on.
    await ok(s, 'clocks.setKey', { clock, root: 0, scale: 'major' });
    await ok(s, 'clocks.writeChords', { clock, text: 'A# | D#', at: 0 });
    const changed = await ok(s, 'clocks.setKeyChanges', { clock, changes: [{ at: 4, root: 3, scale: 'major' }] });
    assert.deepEqual(names(changed).slice(0, 2), ['0:A#', '4:Eb']);
    assert.equal(changed.keyChanges[0].name, 'Eb Major');
  }));

test('a turnaround in a flat key is named with a flat', () =>
  withServer([], async (s) => {
    // Clock a: 120 BPM in 4/4, so a marker at 4 seconds is quarter 8. In B flat the chorus opens on E flat.
    await ok(s, 'clocks.setKey', { clock: 'a', root: 10, scale: 'major' });
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'Bb | F | Eb | Bb' });
    const chorus = await ok(s, 'markers.add', { seconds: 4, name: 'Chorus' });
    const r = await ok(s, 'markers.turnaround', { id: chorus.id, fit: false });
    assert.equal(r.chord, 'Bb7');
    const again = await s.rpc('markers.turnaround', { id: chorus.id, fit: false });
    assert.equal(again.error?.code, 1004);
    assert.match(again.error.message, /already holds Bb7/);
  }));
