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

test('a bass line on the kick drum follows the drum track and the chords', () =>
  withServer([], async (s) => {
    const kit = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Kit', clock: 'a' });
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Bass', clock: 'a' });
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'C | F' });
    const none = await s.rpc('clips.fromChords', { track: bass.id, part: 'bassKick' });
    assert.equal(none.error?.code, 1004);
    assert.match(none.error.message, /kick/);

    // Kick on 1 and the and of 2, snare on 2 and 4, one bar looped over two.
    const hit = (start, pitch) => ({ start, length: 0.25, pitch });
    const beat = await ok(s, 'clips.addMidi', { track: kit.id, start: 0, length: 4, notes: [hit(0, 36), hit(1, 38), hit(1.5, 36), hit(3, 38)] });
    await ok(s, 'clips.duplicate', { track: kit.id, clip: beat.id, start: 4 });

    const line = await ok(s, 'clips.fromChords', { track: bass.id, part: 'bassKick' });
    assert.equal(line.name, 'Bass line');
    assert.deepEqual(line.notes.map((n) => [n.start, n.pitch]), [[0, 36], [1.5, 36], [4, 29], [5.5, 29]]);  // C1, then F0
    assert.ok(Math.abs(line.notes[0].length - 0.9) < 1e-6);
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'tracks.get', { track: bass.id })).clips.length, 0);
  }));

test('an answering line plays where the highest other part rests', () =>
  withServer([], async (s) => {
    const lead = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead', clock: 'a' });
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: 'a' });
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'C | F' });
    const none = await s.rpc('clips.fromChords', { track: keys.id, part: 'answer' });
    assert.equal(none.error?.code, 1004);
    assert.match(none.error.message, /melody/);

    // A tune that sings for two beats of each bar and rests for the other two.
    const sung = (start, pitch) => ({ start, length: 1, pitch });
    await ok(s, 'clips.addMidi', { track: lead.id, start: 0, length: 8, notes: [sung(0, 76), sung(1, 79), sung(4, 77), sung(5, 81)] });
    const line = await ok(s, 'clips.fromChords', { track: keys.id, part: 'answer' });
    assert.equal(line.name, 'Answer');
    // Three eighths up the C chord from G3 in the first rest, three up the F chord in the second.
    assert.deepEqual(line.notes.map((n) => [n.start, n.pitch]), [[2, 55], [2.5, 60], [3, 64], [6, 57], [6.5, 60], [7, 65]]);
    assert.ok(line.notes[2].start + line.notes[2].length <= 3.5 + 1e-6, 'an eighth stays free before the tune');
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'tracks.get', { track: keys.id })).clips.length, 0);

    // Under a long held note the line moves too, from an eighth after the note starts.
    const held = await ok(s, 'clips.addMidi', { track: lead.id, start: 8, length: 4, notes: [{ start: 0, length: 2, pitch: 79 }, { start: 2, length: 1, pitch: 77 }, { start: 3, length: 1, pitch: 76 }] });
    const under = await ok(s, 'clips.fromChords', { track: keys.id, part: 'answer', from: 8, to: 12 });
    assert.deepEqual(under.notes.map((n) => [n.start, n.pitch]), [[0.5, 57], [1, 60]]);  // the F chord still holds
    await ok(s, 'project.undo', {});
    await ok(s, 'clips.remove', { track: lead.id, clip: held.id });

    // A tune that never rests gives the line nothing to answer.
    await ok(s, 'clips.addMidi', { track: lead.id, start: 0, length: 8, notes: Array.from({ length: 8 }, (_, i) => ({ start: i, length: 1, pitch: 84 })) });
    const full = await s.rpc('clips.fromChords', { track: keys.id, part: 'answer' });
    assert.equal(full.error?.code, 1004);
    assert.match(full.error.message, /rests/);
  }));

test('a harmony follows the highest other part on chord tones below it', () =>
  withServer([], async (s) => {
    const lead = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead', clock: 'a' });
    const voice = await ok(s, 'tracks.add', { kind: 'midi', name: 'Second voice', clock: 'a' });
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'C | F' });
    assert.equal((await s.rpc('clips.fromChords', { track: voice.id, part: 'harmony' })).error?.code, 1004);

    // E G A G over C, then F A C5 over F.
    const sung = (start, pitch, length = 1) => ({ start, length, pitch, velocity: 0.8 });
    await ok(s, 'clips.addMidi', { track: lead.id, start: 0, length: 8, notes: [sung(0, 76), sung(1, 79), sung(2, 81), sung(3, 79), sung(4, 77), sung(5, 81), sung(6, 84, 2)] });
    const harmony = await ok(s, 'clips.fromChords', { track: voice.id, part: 'harmony' });
    assert.equal(harmony.name, 'Harmony');
    // Under E the C, under G the E, under A the E (the nearest tone of C a third or more below), then under F, A and C the tones of F.
    assert.deepEqual(harmony.notes.map((n) => [n.start, n.length, n.pitch]), [[0, 1, 72], [1, 1, 76], [2, 1, 76], [3, 1, 76], [4, 1, 72], [5, 1, 77], [6, 2, 81]]);
    assert.ok(harmony.notes.every((n) => Math.abs(n.velocity - 0.68) < 1e-6), 'a little softer than the tune');
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'tracks.get', { track: voice.id })).clips.length, 0);
  }));

test('a pedal note holds the key note under every chord', () =>
  withServer([], async (s) => {
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Bass', clock: 'a' });
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'F | G | C' });
    const held = await ok(s, 'clips.fromChords', { track: bass.id, part: 'pedal' });
    assert.equal(held.name, 'Pedal note');
    assert.deepEqual(held.notes.map((n) => [n.start, n.pitch]), [[0, 41], [4, 41], [8, 41]]);  // F, the first chord's root
    await ok(s, 'project.undo', {});
    await ok(s, 'clocks.setKey', { clock: 'a', root: 0, scale: 'major' });
    const inKey = await ok(s, 'clips.fromChords', { track: bass.id, part: 'pedal' });
    assert.deepEqual(inKey.notes.map((n) => n.pitch), [36, 36, 36]);
  }));

test('a bass line in octaves bounces between the bass note and the octave above', () =>
  withServer([], async (s) => {
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Bass', clock: 'a' });
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'F' });
    const line = await ok(s, 'clips.fromChords', { track: bass.id, part: 'bassOctaves' });
    assert.equal(line.name, 'Bass line');
    assert.deepEqual(line.notes.map((n) => [n.start, n.pitch]), [[0, 29], [0.5, 41], [1, 29], [1.5, 41], [2, 29], [2.5, 41], [3, 29], [3.5, 41]]);
  }));

test('strummed chords play down and up strokes from the bar line', () =>
  withServer([], async (s) => {
    const guitar = await ok(s, 'tracks.add', { kind: 'midi', name: 'Guitar', clock: 'a' });
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'C | G' });
    const strum = await ok(s, 'clips.fromChords', { track: guitar.id, part: 'strum' });
    assert.equal(strum.name, 'Strum');
    assert.equal(strum.length, 8);
    // Six strokes a bar: three notes down, three up for a triad.
    assert.equal(strum.notes.length, 2 * 6 * 3);
    const places = [...new Set(strum.notes.map((n) => Math.round(n.start * 2) / 2))];
    assert.deepEqual(places, [0, 1, 1.5, 2.5, 3, 3.5, 4, 5, 5.5, 6.5, 7, 7.5]);
    const first = strum.notes.slice(0, 3).map((n) => n.pitch);
    assert.deepEqual(first, [...first].sort((a, b) => a - b));
    assert.deepEqual([...new Set(first.map((p) => p % 12))].sort((a, b) => a - b), [0, 4, 7]);
  }));

test('in 6/8 the rhythm parts count in dotted beats', () =>
  withServer([], async (s) => {
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    await ok(s, 'clocks.setMeter', { clock: keys.clock, numerator: 6, denominator: 8 });
    await ok(s, 'clocks.writeChords', { clock: keys.clock, text: 'C | F' });
    const starts = async (part) => {
      const clip = await ok(s, 'clips.fromChords', { track: keys.id, part });
      await ok(s, 'project.undo', {});
      return [...new Set(clip.notes.map((n) => Math.round(n.start * 2) / 2))];
    };
    assert.deepEqual(await starts('stabs'), [0, 1.5, 3, 4.5]);
    assert.deepEqual(await starts('offbeat'), [0.5, 1, 2, 2.5, 3.5, 4, 5, 5.5]);
    assert.deepEqual(await starts('bassFifths'), [0, 1.5, 3, 4.5]);
    assert.deepEqual(await starts('bassWalk'), [0, 1.5, 3, 4.5]);
    assert.deepEqual(await starts('strum'), [0, 1, 1.5, 2.5, 3, 4, 4.5, 5.5]);
    // In 3/4 the same parts stay on the quarters.
    await ok(s, 'clocks.setMeter', { clock: keys.clock, numerator: 3, denominator: 4 });
    assert.deepEqual(await starts('stabs'), [0, 1, 2, 3, 4, 5]);
  }));
