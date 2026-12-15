// Glide and strum over the API: what changes, undo, and what is refused.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('strum and glide edit a clip in one undo step each', () =>
  withServer([], async (s) => {
    const notes = [
      { start: 0, length: 1, pitch: 60, velocity: 0.8 },
      { start: 0, length: 1, pitch: 67, velocity: 0.8 },
      { start: 1, length: 1, pitch: 62, velocity: 0.8 },
    ];
    const clip = await ok(s, 'clips.addMidi', { track: 'bells', start: 0, length: 4, notes });
    const id = clip.id;

    let r = await ok(s, 'clips.strum', { track: 'bells', clip: id, step: 0.125, down: true });
    assert.equal(r.changed, 1);
    // The high note leads; the low one starts an eighth of a quarter later and they end together.
    assert.deepEqual(r.clip.notes.map((n) => [n.pitch, n.start, n.length]), [[60, 0.125, 0.875], [67, 0, 1], [62, 1, 1]]);
    await ok(s, 'project.undo', {});

    r = await ok(s, 'clips.glide', { track: 'bells', clip: id, glide: 0.5 });
    assert.equal(r.changed, 2);
    const g = r.clip.notes.find((n) => n.pitch === 67);
    assert.deepEqual(g.expression, [{ at: 0.5, type: 'bend', value: 0 }, { at: 1, type: 'bend', value: -5 }]);
    // Nothing left to do the second time, and no chords among single notes.
    assert.equal((await ok(s, 'clips.glide', { track: 'bells', clip: id, glide: 0.5 })).changed, 0);
    assert.equal((await ok(s, 'clips.strum', { track: 'bells', clip: id, notes: [2] })).changed, 0);

    for (const method of ['clips.strum', 'clips.glide']) {
      const bad = await s.rpc(method, { track: 'bells', clip: 'nope' });
      assert.ok(bad.error, `${method} on a clip that is not there`);
    }
  }));

test('legato closes the gaps and humanize is the same for the same seed', () =>
  withServer([], async (s) => {
    const notes = [
      { start: 0, length: 0.25, pitch: 60, velocity: 0.8 },
      { start: 1, length: 0.25, pitch: 62, velocity: 0.8 },
      { start: 3, length: 0.5, pitch: 64, velocity: 0.8 },
    ];
    const { id } = await ok(s, 'clips.addMidi', { track: 'bells', start: 0, length: 4, notes });
    let r = await ok(s, 'clips.legato', { track: 'bells', clip: id });
    assert.equal(r.changed, 2);
    assert.deepEqual(r.clip.notes.map((n) => n.length), [1, 2, 0.5]);

    const first = await ok(s, 'clips.humanize', { track: 'bells', clip: id, timing: 0.05, velocity: 0.1, seed: 9 });
    assert.equal(first.changed, 3);
    for (const [i, n] of first.clip.notes.entries()) assert.ok(Math.abs(n.start - [0, 1, 3][i]) <= 0.05 + 1e-9);
    await ok(s, 'project.undo', {});
    const again = await ok(s, 'clips.humanize', { track: 'bells', clip: id, timing: 0.05, velocity: 0.1, seed: 9 });
    assert.deepEqual(again.clip.notes, first.clip.notes);
    const bad = await s.rpc('clips.humanize', { track: 'bells', clip: id, timing: 5 });
    assert.ok(bad.error, 'timing above 1 is refused');
  }));

test('dividing notes makes a roll of each chosen note, in one undo step', () =>
  withServer([], async (s) => {
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Drums' });
    const notes = [
      { start: 0, length: 1, pitch: 42, velocity: 0.5 },
      { start: 1, length: 1, pitch: 38, velocity: 0.9 },
    ];
    const clip = await ok(s, 'clips.addMidi', { track: track.id, start: 0, length: 4, notes });
    const one = await ok(s, 'clips.divideNotes', { track: track.id, clip: clip.id, parts: 4, notes: [0] });
    assert.equal(one.divided, 1);
    assert.deepEqual(one.clip.notes.map((n) => [n.start, n.length, n.pitch]), [
      [0, 0.25, 42], [0.25, 0.25, 42], [0.5, 0.25, 42], [0.75, 0.25, 42], [1, 1, 38],
    ]);
    assert.equal(one.clip.notes[2].velocity, 0.5);
    // Left out, parts is 2 and every note is divided.
    const all = await ok(s, 'clips.divideNotes', { track: track.id, clip: clip.id });
    assert.equal(all.divided, 5);
    assert.equal(all.clip.notes.length, 10);
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'tracks.get', { track: track.id })).clips[0].notes.length, 2);
    // No notes named is nothing to do; too many parts is refused by the schema.
    assert.equal((await ok(s, 'clips.divideNotes', { track: track.id, clip: clip.id, notes: [] })).divided, 0);
    assert.ok((await s.rpc('clips.divideNotes', { track: track.id, clip: clip.id, parts: 65 })).error);
  }));

test('note lengths are scaled or set, and touching notes of one pitch join into one', () =>
  withServer([], async (s) => {
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const notes = [
      { start: 0, length: 1, pitch: 60, velocity: 0.5 },
      { start: 1, length: 1, pitch: 60, velocity: 0.9 },
      { start: 2, length: 2, pitch: 67, velocity: 0.8 },
    ];
    const clip = await ok(s, 'clips.addMidi', { track: track.id, start: 0, length: 4, notes });
    const at = { track: track.id, clip: clip.id };

    const joined = await ok(s, 'clips.joinNotes', at);
    assert.equal(joined.joined, 1);
    assert.deepEqual(joined.clip.notes.map((n) => [n.start, n.length, n.pitch]), [[0, 2, 60], [2, 2, 67]]);
    assert.equal(joined.clip.notes[0].velocity, 0.5);

    const short = await ok(s, 'clips.setNoteLengths', { ...at, scale: 0.5 });
    assert.equal(short.changed, 2);
    assert.deepEqual(short.clip.notes.map((n) => n.length), [1, 1]);
    const eighths = await ok(s, 'clips.setNoteLengths', { ...at, length: 0.5, notes: [1] });
    assert.equal(eighths.changed, 1);
    assert.deepEqual(eighths.clip.notes.map((n) => n.length), [1, 0.5]);

    for (let i = 0; i < 3; ++i) await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'tracks.get', { track: track.id })).clips[0].notes.length, 3);

    assert.ok((await s.rpc('clips.setNoteLengths', at)).error, 'neither scale nor length');
    assert.ok((await s.rpc('clips.setNoteLengths', { ...at, scale: 2, length: 1 })).error, 'both scale and length');
  }));

test('keeping the top or the bottom line leaves one note where several sounded together', () =>
  withServer([], async (s) => {
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const n = (start, pitch) => ({ start, length: 2, pitch, velocity: 0.8 });
    const notes = [n(0, 60), n(0, 64), n(0, 67), n(2, 62), n(2, 69)];
    const clip = await ok(s, 'clips.addMidi', { track: track.id, start: 0, length: 4, notes });

    const top = await ok(s, 'clips.keepLine', { track: track.id, clip: clip.id });
    assert.equal(top.removed, 3);
    assert.deepEqual(top.clip.notes.map((x) => x.pitch), [67, 69]);
    await ok(s, 'project.undo', {});

    const bottom = await ok(s, 'clips.keepLine', { track: track.id, clip: clip.id, line: 'bottom' });
    assert.deepEqual(bottom.clip.notes.map((x) => x.pitch), [60, 62]);
    // Nothing left to remove: nothing changes.
    assert.equal((await ok(s, 'clips.keepLine', { track: track.id, clip: clip.id, line: 'bottom' })).removed, 0);
    assert.ok((await s.rpc('clips.keepLine', { track: track.id, clip: 'nope' })).error);
  }));

test('chord inversion turns each chord to its next shape and leaves single notes', () =>
  withServer([], async (s) => {
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const n = (start, pitch) => ({ start, length: 2, pitch, velocity: 0.8 });
    const clip = await ok(s, 'clips.addMidi', { track: track.id, start: 0, length: 4, notes: [n(0, 60), n(0, 64), n(0, 67), n(2, 62)] });

    const up = await ok(s, 'clips.turnChords', { track: track.id, clip: clip.id });
    assert.equal(up.changed, 1);
    assert.deepEqual(up.clip.notes.map((x) => x.pitch), [72, 64, 67, 62]);
    const again = await ok(s, 'clips.turnChords', { track: track.id, clip: clip.id, direction: 'up' });
    assert.deepEqual(again.clip.notes.map((x) => x.pitch), [72, 76, 67, 62]);
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});

    const down = await ok(s, 'clips.turnChords', { track: track.id, clip: clip.id, direction: 'down' });
    assert.deepEqual(down.clip.notes.map((x) => x.pitch), [60, 64, 55, 62]);
    await ok(s, 'project.undo', {});
    // Open drops the second note from the top an octave; close gathers the chord again.
    const open = await ok(s, 'clips.turnChords', { track: track.id, clip: clip.id, direction: 'open' });
    assert.equal(open.changed, 1);
    assert.deepEqual(open.clip.notes.map((x) => x.pitch), [60, 52, 67, 62]);
    const close = await ok(s, 'clips.turnChords', { track: track.id, clip: clip.id, direction: 'close' });
    assert.deepEqual(close.clip.notes.map((x) => x.pitch), [60, 52, 55, 62]);
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    // Smooth: a chord a fourth up comes to sit beside the first.
    const prog = await ok(s, 'clips.addMidi', { track: track.id, start: 8, length: 8, notes: [n(0, 60), n(0, 64), n(0, 67), n(4, 65), n(4, 69), n(4, 72)] });
    const smooth = await ok(s, 'clips.turnChords', { track: track.id, clip: prog.id, direction: 'smooth' });
    assert.equal(smooth.changed, 1);
    assert.deepEqual(smooth.clip.notes.map((x) => x.pitch), [60, 64, 67, 65, 69, 60]);
    // Only the single note named: nothing to turn.
    assert.equal((await ok(s, 'clips.turnChords', { track: track.id, clip: clip.id, notes: [3] })).changed, 0);
    assert.ok((await s.rpc('clips.turnChords', { track: track.id, clip: clip.id, direction: 'sideways' })).error);
    assert.ok((await s.rpc('clips.turnChords', { track: track.id, clip: 'nope' })).error);
  }));

test('notes are fitted to the chords of the clock, counted from where the clip sits', () =>
  withServer([], async (s) => {
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead' });
    const clockId = (await ok(s, 'tracks.get', { track: track.id })).clock;
    const n = (start, pitch) => ({ start, length: 1, pitch, velocity: 0.8 });
    const clip = await ok(s, 'clips.addMidi', { track: track.id, start: 4, length: 8, notes: [n(0, 62), n(1, 64), n(4, 64), n(5, 67)] });

    // No chords yet: refused.
    assert.match((await s.rpc('clips.fitToChords', { track: track.id, clip: clip.id })).error.message, /no chords/);
    // Am for the first bar, then C from the clip's start and F a bar later.
    await ok(s, 'clocks.writeChords', { clock: clockId, text: 'Am C F' });
    const done = await ok(s, 'clips.fitToChords', { track: track.id, clip: clip.id });
    assert.equal(done.changed, 3);
    assert.deepEqual(done.clip.notes.map((x) => x.pitch), [60, 64, 65, 65]);
    await ok(s, 'project.undo', {});
    const one = await ok(s, 'clips.fitToChords', { track: track.id, clip: clip.id, notes: [3] });
    assert.deepEqual(one.clip.notes.map((x) => x.pitch), [62, 64, 64, 65]);
    assert.ok((await s.rpc('clips.fitToChords', { track: track.id, clip: 'nope' })).error);
  }));

test('arpeggiate turns a held chord into single notes in one undo step', () =>
  withServer([], async (s) => {
    const note = (start, length, pitch) => ({ start, length, pitch, velocity: 0.8 });
    const made = await ok(s, 'clips.addMidi', {
      track: 'bells', start: 0, length: 4,
      notes: [note(0, 2, 60), note(0, 2, 64), note(0, 2, 67), note(2, 2, 62)],
    });
    const r = await ok(s, 'clips.arpeggiate', { track: 'bells', clip: made.id, step: 0.5, order: 'upDown' });
    assert.equal(r.changed, 1);
    assert.deepEqual(r.clip.notes.map((n) => [n.start, n.pitch]), [[2, 62], [0, 60], [0.5, 64], [1, 67], [1.5, 64]]);
    // A single note has no chord to play through, and an empty list of notes does nothing.
    assert.equal((await ok(s, 'clips.arpeggiate', { track: 'bells', clip: made.id, notes: [0] })).changed, 0);
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'tracks.get', { track: 'bells' })).clips[0].notes.length, 4);
    const bad = await s.rpc('clips.arpeggiate', { track: 'bells', clip: made.id, step: 0 });
    assert.equal(bad.error.code, -32602);
  }));

test('harmonize adds a third in the key or an octave, and needs a key for the third', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead', clock: clock.id });
    const note = (start, pitch) => ({ start, length: 1, pitch, velocity: 0.8 });
    const clip = await ok(s, 'clips.addMidi', { track: track.id, start: 0, length: 4, notes: [note(0, 60), note(1, 62), note(2, 64)] });
    const args = { track: track.id, clip: clip.id };

    // No key yet: a third has nothing to follow, an octave works.
    assert.equal((await s.rpc('clips.harmonize', args)).error?.code, 1004);
    const octave = await ok(s, 'clips.harmonize', { ...args, interval: 'octaveBelow' });
    assert.equal(octave.added, 3);
    assert.deepEqual(octave.clip.notes.map((n) => n.pitch), [60, 62, 64, 48, 50, 52]);
    await ok(s, 'project.undo', {});

    await ok(s, 'clocks.setKey', { clock: clock.id, root: 0, scale: 'major' });
    const third = await ok(s, 'clips.harmonize', { ...args, notes: [0, 1] });
    assert.equal(third.added, 2);
    assert.deepEqual(third.clip.notes.map((n) => n.pitch), [60, 62, 64, 64, 65]);  // E over C, F over D
    const sixth = await ok(s, 'clips.harmonize', { ...args, interval: 'sixthBelow', notes: [2] });
    assert.equal(sixth.clip.notes.at(-1).pitch, 55);  // G under E
    assert.equal((await ok(s, 'clips.harmonize', { ...args, notes: [] })).added, 0);
    assert.equal((await s.rpc('clips.harmonize', { ...args, interval: 'fourth' })).error?.code, -32602);
  }));

test('echo repeats notes softer each time and stops at the end of the clip', () =>
  withServer([], async (s) => {
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const clip = await ok(s, 'clips.addMidi', {
      track: keys.id, start: 0, length: 4,
      notes: [{ start: 0, length: 0.25, pitch: 60, velocity: 0.8 }, { start: 3, length: 0.25, pitch: 64, velocity: 1 }],
    });
    const args = { track: keys.id, clip: clip.id };
    const echoed = await ok(s, 'clips.echo', { ...args, step: 0.5, repeats: 3, decay: 0.5 });
    assert.equal(echoed.added, 4);
    assert.deepEqual(echoed.clip.notes.map((n) => [n.start, n.pitch]), [[0, 60], [3, 64], [0.5, 60], [1, 60], [1.5, 60], [3.5, 64]]);
    assert.ok(Math.abs(echoed.clip.notes[2].velocity - 0.4) < 1e-6);
    assert.ok(Math.abs(echoed.clip.notes[5].velocity - 0.5) < 1e-6);

    await ok(s, 'project.undo', {});
    const only = await ok(s, 'clips.echo', { ...args, notes: [1], step: 0.25, repeats: 1 });
    assert.equal(only.added, 1);
    assert.equal(only.clip.notes.at(-1).start, 3.25);
    assert.equal((await ok(s, 'clips.echo', { ...args, notes: [] })).added, 0);
    assert.equal((await s.rpc('clips.echo', { ...args, repeats: 0 })).error?.code, -32602);
  }));

test('thin keeps every other note, or only the notes on the beat', () =>
  withServer([], async (s) => {
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Hats' });
    const hit = (start) => ({ start, length: 0.25, pitch: 42, velocity: 0.8 });
    const clip = await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 4, notes: [0, 0.5, 1, 1.5, 2, 2.75, 3].map(hit) });
    const args = { track: keys.id, clip: clip.id };
    const beats = await ok(s, 'clips.thin', { ...args, keep: 'onBeats' });
    assert.equal(beats.removed, 3);
    assert.deepEqual(beats.clip.notes.map((n) => n.start), [0, 1, 2, 3]);
    const half = await ok(s, 'clips.thin', args);
    assert.equal(half.removed, 2);
    assert.deepEqual(half.clip.notes.map((n) => n.start), [0, 2]);
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'tracks.get', { track: keys.id })).clips[0].notes.length, 7);
    assert.equal((await ok(s, 'clips.thin', { ...args, notes: [] })).removed, 0);
    assert.equal((await s.rpc('clips.thin', { ...args, keep: 'most' })).error?.code, -32602);
  }));

test('velocity accents lift the beats, or only each bar\'s first beat', () =>
  withServer([], async (s) => {
    const hats = await ok(s, 'tracks.add', { kind: 'midi', name: 'Hats' });
    const hit = (start) => ({ start, length: 0.25, pitch: 42, velocity: 0.6 });
    const clip = await ok(s, 'clips.addMidi', { track: hats.id, start: 0, length: 8, notes: [0, 0.5, 1, 4, 4.5].map(hit) });
    const args = { track: hats.id, clip: clip.id };
    const near = (a, b) => assert.ok(Math.abs(a - b) < 1e-6, `${a} is not ${b}`);
    const beats = await ok(s, 'clips.setVelocities', { ...args, accent: 0.2 });
    assert.equal(beats.changed, 5);
    [0.8, 0.5, 0.8, 0.8, 0.5].forEach((v, i) => near(beats.clip.notes[i].velocity, v));
    await ok(s, 'project.undo', {});
    const bars = await ok(s, 'clips.setVelocities', { ...args, accent: 0.2, accentOn: 'bar' });
    [0.8, 0.5, 0.5, 0.8, 0.5].forEach((v, i) => near(bars.clip.notes[i].velocity, v));
    assert.equal((await s.rpc('clips.setVelocities', { ...args, accent: 2 })).error?.code, -32602);
  }));

test('rotate turns a pattern round its clip and one undo turns it back', () =>
  withServer([], async (s) => {
    const kit = await ok(s, 'tracks.add', { kind: 'midi', name: 'Kit' });
    const hit = (start, pitch) => ({ start, length: 0.5, pitch, velocity: 0.8 });
    const clip = await ok(s, 'clips.addMidi', { track: kit.id, start: 0, length: 4, notes: [hit(0, 36), hit(1, 38), hit(3.5, 42)] });
    const args = { track: kit.id, clip: clip.id };
    const later = await ok(s, 'clips.rotate', { ...args, by: 0.5 });
    assert.equal(later.moved, 3);
    assert.deepEqual(later.clip.notes.map((n) => [n.start, n.pitch]), [[0.5, 36], [1.5, 38], [0, 42]]);
    await ok(s, 'project.undo', {});
    const earlier = await ok(s, 'clips.rotate', { ...args, by: -1, notes: [0] });
    assert.equal(earlier.moved, 1);
    assert.equal(earlier.clip.notes[0].start, 3);
    assert.equal((await ok(s, 'clips.rotate', { ...args, by: 4 })).moved, 0, 'a full turn changes nothing');
    assert.equal((await s.rpc('clips.rotate', args)).error?.code, -32602);
  }));

test('notes fold into a range by octaves, in one undo step', () =>
  withServer([], async (s) => {
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Bass' });
    const n = (start, pitch) => ({ start, length: 1, pitch, velocity: 0.8 });
    const clip = await ok(s, 'clips.addMidi', { track: track.id, start: 0, length: 4, notes: [n(0, 36), n(1, 48), n(2, 26), n(3, 55)] });
    const before = (await ok(s, 'project.history', {})).undo.length;

    const narrow = await s.rpc('clips.foldNotes', { track: track.id, clip: clip.id, low: 40, high: 45 });
    assert.equal(narrow.error?.code, 1004);
    const folded = await ok(s, 'clips.foldNotes', { track: track.id, clip: clip.id, low: 28, high: 43 });
    assert.equal(folded.changed, 3);
    assert.deepEqual(folded.clip.notes.map((x) => x.pitch), [36, 36, 38, 43]);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);
    // Already inside: nothing moves and no undo step is taken.
    assert.equal((await ok(s, 'clips.foldNotes', { track: track.id, clip: clip.id, low: 28, high: 43 })).changed, 0);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);
    // Only the named note.
    const one = await ok(s, 'clips.foldNotes', { track: track.id, clip: clip.id, low: 60, high: 71, notes: [3] });
    assert.deepEqual(one.clip.notes.map((x) => x.pitch), [36, 36, 38, 67]);
  }));

test("a clip plays in another clip's rhythm, and the other clip stays as it was", () =>
  withServer([], async (s) => {
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const kit = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Kit', clock: keys.clock });
    const held = [60, 64, 67].map((pitch) => ({ start: 0, length: 8, pitch, velocity: 0.8 }));
    const chords = await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 8, notes: held });
    const hits = [0, 1.5, 2.5].map((start) => ({ start, length: 0.25, pitch: 36, velocity: 0.9 }));
    const beat = await ok(s, 'clips.addMidi', { track: kit.id, start: 0, length: 4, notes: hits });
    const empty = await ok(s, 'clips.addMidi', { track: kit.id, start: 4, length: 4 });
    const before = (await ok(s, 'project.history', {})).undo.length;

    const rhythm = { track: kit.id, clip: beat.id };
    assert.equal((await s.rpc('clips.applyRhythm', { track: keys.id, clip: chords.id, rhythm: { track: kit.id, clip: empty.id } })).error.code, 1004);
    assert.equal((await s.rpc('clips.applyRhythm', { track: keys.id, clip: chords.id, rhythm: { track: keys.id, clip: chords.id } })).error.code, 1004);
    assert.equal((await s.rpc('clips.applyRhythm', { track: keys.id, clip: chords.id, rhythm: { track: kit.id, clip: 'nope' } })).error.code, 1001);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before);

    const r = await ok(s, 'clips.applyRhythm', { track: keys.id, clip: chords.id, rhythm });
    assert.equal(r.notes, 18);  // three hits a bar, two bars, three pitches
    assert.deepEqual([...new Set(r.clip.notes.map((n) => n.start))], [0, 1.5, 2.5, 4, 5.5, 6.5]);
    assert.ok(r.clip.notes.every((n) => n.length === 0.25 && Math.abs(n.velocity - 0.9) < 1e-6));
    assert.deepEqual([...new Set(r.clip.notes.map((n) => n.pitch))].sort(), [60, 64, 67]);
    assert.equal((await ok(s, 'tracks.get', { track: kit.id })).clips[0].notes.length, 3);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'tracks.get', { track: keys.id })).clips[0].notes.length, 3);
  }));

test('clips.describe says what a clip plays and changes nothing', () =>
  withServer([], async (s) => {
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: 'a' });
    const n = (start, length, pitch) => ({ start, length, pitch });
    const clip = await ok(s, 'clips.addMidi', {
      track: keys.id, start: 0, length: 8,
      notes: [n(0, 4, 48), n(0, 4, 52), n(0, 4, 55), n(4, 4, 45), n(4, 4, 48), n(4, 4, 52)],
    });
    const before = (await ok(s, 'project.history', {})).undo.length;
    const d = await ok(s, 'clips.describe', { track: keys.id, clip: clip.id });
    assert.equal(d.notes, 6);
    assert.equal(d.bars, 2);
    assert.deepEqual([d.low, d.high, d.voices, d.grid], [45, 55, 3, 4]);
    assert.deepEqual(d.chords, ['C', 'Am']);
    assert.equal(d.drums, false);
    assert.equal(d.outsideKey, null);
    assert.match(d.text, /6 notes over 2 bars, A2 to G3, up to 3 at once, starting on bar lines\./);
    await ok(s, 'clocks.setKey', { clock: 'a', root: 0, scale: 'major' });
    assert.equal((await ok(s, 'clips.describe', { track: keys.id, clip: clip.id })).outsideKey, 0);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);  // only the key

    const kit = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Kit', clock: 'a' });
    const beat = await ok(s, 'clips.addMidi', { track: kit.id, start: 0, length: 4, notes: [n(0, 0.25, 36), n(1.5, 0.25, 36), n(1, 0.25, 38)] });
    const drums = await ok(s, 'clips.describe', { track: kit.id, clip: beat.id });
    assert.equal(drums.drums, true);
    assert.deepEqual([drums.grid, drums.chords.length, drums.key], [0.5, 0, null]);
    const missing = await s.rpc('clips.describe', { track: keys.id, clip: 'nope' });
    assert.equal(missing.error?.code, 1001);
  }));

test('thin to every other bar: two copies of a part answer each other', () =>
  withServer([], async (s) => {
    const lead = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead', clock: 'a' });
    const notes = Array.from({ length: 16 }, (_, k) => ({ start: k, length: 0.5, pitch: 60 + (k % 5) }));
    const call = await ok(s, 'clips.addMidi', { track: lead.id, start: 4, length: 16, notes });
    const other = await ok(s, 'tracks.add', { kind: 'midi', name: 'Answer', clock: 'a' });
    const answer = await ok(s, 'clips.addMidi', { track: other.id, start: 4, length: 16, notes });
    const first = await ok(s, 'clips.thin', { track: lead.id, clip: call.id, keep: 'oddBars' });
    assert.equal(first.removed, 8);
    assert.deepEqual(first.clip.notes.map((n) => n.start), [0, 1, 2, 3, 8, 9, 10, 11]);
    const second = await ok(s, 'clips.thin', { track: other.id, clip: answer.id, keep: 'evenBars' });
    assert.deepEqual(second.clip.notes.map((n) => n.start), [4, 5, 6, 7, 12, 13, 14, 15]);
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'tracks.get', { track: other.id })).clips[0].notes.length, 16);
  }));
