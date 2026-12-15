// markers.writeForm: a song's sections, typed, become markers on the bar lines.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('a typed form lays out markers, replaces the ones in its way and makes sections', () =>
  withServer([], async (s) => {
    const clock = (await ok(s, 'clocks.list', {})).clocks[0];
    const bar = (4 * 60) / clock.bpm;
    await ok(s, 'markers.add', { seconds: bar * 3, name: 'Old' });
    const done = await ok(s, 'markers.writeForm', { text: 'Intro 2 | Verse 4, Chorus x4\nVerse: 4 bars' });
    assert.equal(done.clock, clock.id);
    assert.deepEqual(done.markers.map((m) => [m.name, m.seconds / bar]), [['Intro', 0], ['Verse', 2], ['Chorus', 6], ['Verse', 10], ['End', 14]]);
    assert.equal(done.markers[1].colour, done.markers[3].colour);
    assert.equal(done.markers[4].colour, null);
    assert.deepEqual((await ok(s, 'markers.list', {})).markers.map((m) => m.name), ['Intro', 'Verse', 'Chorus', 'Verse', 'End']);

    // A section made this way can be duplicated by its marker.
    const copy = await ok(s, 'markers.duplicateSection', { id: done.markers[2].id });
    assert.equal(copy.length, bar * 4);

    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    assert.deepEqual((await ok(s, 'markers.list', {})).markers.map((m) => m.name), ['Old']);

    // Later in the song: from the bar line at or after `at`.
    const late = await ok(s, 'markers.writeForm', { text: 'Bridge 2', at: bar * 20 + 0.3, clock: clock.id });
    assert.deepEqual(late.markers.map((m) => m.seconds / bar), [21, 23]);
    assert.match((await s.rpc('markers.writeForm', { text: 'Verse 0' })).error.message, /1 to 999 bars/);
    assert.ok((await s.rpc('markers.writeForm', { text: 'Verse 8', clock: 'nope' })).error);
  }));

test('the form is read back from the markers and can be written again', () =>
  withServer([], async (s) => {
    assert.deepEqual(await ok(s, 'markers.form', {}), { clock: (await ok(s, 'clocks.list', {})).clocks[0].id, text: '', at: 0 });
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    await ok(s, 'markers.writeForm', { text: 'Intro 2 | Verse 4 | Chorus 4', clock: clock.id, at: 4 });
    let form = await ok(s, 'markers.form', { clock: clock.id });
    assert.equal(form.text, 'Intro 2 | Verse 4 | Chorus 4');
    assert.equal(form.at, 4);
    // A longer verse, written from where the form starts: the chorus moves four bars later.
    const again = await ok(s, 'markers.writeForm', { text: form.text.replace('Verse 4', 'Verse 8'), clock: clock.id, at: form.at });
    assert.equal(again.markers[2].seconds, 4 + 10 * 2);
    form = await ok(s, 'markers.form', { clock: clock.id });
    assert.equal(form.text, 'Intro 2 | Verse 8 | Chorus 4');
    // A shorter form leaves the old End marker behind unless it replaces the rest.
    const short = { text: 'Intro 2 | Verse 2', clock: clock.id, at: form.at };
    await ok(s, 'markers.writeForm', short);
    assert.equal((await ok(s, 'markers.list', {})).markers.length, 5);
    await ok(s, 'project.undo', {});
    await ok(s, 'markers.writeForm', { ...short, replace: true });
    assert.equal((await ok(s, 'markers.form', { clock: clock.id })).text, 'Intro 2 | Verse 2');
    await ok(s, 'project.undo', {});
    // Without an End marker the last section has no number until a clip gives it an end.
    await ok(s, 'markers.remove', { id: again.markers[3].id });
    assert.equal((await ok(s, 'markers.form', { clock: clock.id })).text, 'Intro 2 | Verse 8 | Chorus');
  }));

test('markers.fromClips marks the sections where the playing tracks change', () =>
  withServer([], async (s) => {
    const refused = await s.rpc('markers.fromClips', {});
    assert.equal(refused.error?.code, 1004);
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: 'a' });
    const lead = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead', clock: 'a' });
    const n = [{ start: 0, length: 1, pitch: 60 }];
    // 120 BPM in 4/4: drums throughout, keys from bar 3, lead in bars 5 and 6, then drums and keys again.
    await ok(s, 'clips.addMidi', { track: 'drums', start: 0, length: 32, notes: n });
    await ok(s, 'clips.addMidi', { track: keys.id, start: 8, length: 24, notes: n });
    const solo = await ok(s, 'clips.addMidi', { track: lead.id, start: 16, length: 8, notes: n });
    const made = await ok(s, 'markers.fromClips', {});
    assert.deepEqual(made.markers.map((m) => [m.name, m.seconds, m.colour]), [['A', 0, 0], ['B', 4, 1], ['C', 8, 2], ['B', 12, 1]]);
    assert.equal(made.clock, 'a');
    // The markers make sections the other tools read.
    const outline = await ok(s, 'markers.outline', {});
    assert.deepEqual(outline.sections.map((x) => x.bars), [2, 2, 2, 2]);
    // With markers there, it is refused; one undo takes them all away.
    assert.equal((await s.rpc('markers.fromClips', {})).error?.code, 1004);
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'markers.list', {})).markers.length, 0);
    // A muted clip does not count: without the lead the song is A, B.
    await ok(s, 'clips.setMuted', { track: lead.id, clip: solo.id, muted: true });
    assert.deepEqual((await ok(s, 'markers.fromClips', {})).markers.map((m) => m.name), ['A', 'B']);
    await ok(s, 'project.undo', {});
    // The same tracks from start to end: nothing to tell apart.
    await ok(s, 'tracks.remove', { track: keys.id });
    await ok(s, 'tracks.remove', { track: lead.id });
    const same = await s.rpc('markers.fromClips', {});
    assert.equal(same.error?.code, 1004);
    assert.match(same.error.message, /same tracks/);
  }));

test('markers.nameByParts names lettered sections by how full they are', () =>
  withServer([], async (s) => {
    assert.equal((await s.rpc('markers.nameByParts', {})).error?.code, 1004);
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: 'a' });
    const lead = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead', clock: 'a' });
    const n = [{ start: 0, length: 1, pitch: 60 }];
    // Bars of 120 BPM 4/4: drums alone for 2, with keys for 2, all three for 2, drums and keys for 2.
    await ok(s, 'clips.addMidi', { track: 'drums', start: 0, length: 32, notes: n });
    await ok(s, 'clips.addMidi', { track: keys.id, start: 8, length: 24, notes: n });
    await ok(s, 'clips.addMidi', { track: lead.id, start: 16, length: 8, notes: n });
    await ok(s, 'markers.fromClips', {});

    const named = await ok(s, 'markers.nameByParts', {});
    assert.equal(named.clock, 'a');
    assert.deepEqual(named.markers.map((m) => [m.name, m.seconds]), [['Intro', 0], ['Verse', 4], ['Chorus', 8], ['Outro', 12]]);
    assert.equal((await ok(s, 'markers.form', {})).text, 'Intro 2 | Verse 2 | Chorus 2 | Outro 2');
    // Named sections are left alone, and one undo brings the letters back.
    assert.equal((await s.rpc('markers.nameByParts', {})).error?.code, 1004);
    await ok(s, 'project.undo', {});
    const letters = (await ok(s, 'markers.list', {})).markers;
    assert.deepEqual(letters.map((m) => m.name), ['A', 'B', 'C', 'B']);

    // A name somebody chose stays.
    await ok(s, 'markers.update', { id: letters[1].id, name: 'Groove' });
    const some = await ok(s, 'markers.nameByParts', {});
    assert.deepEqual(some.markers.map((m) => m.name), ['Intro', 'Chorus', 'Outro']);
    assert.deepEqual((await ok(s, 'markers.list', {})).markers.map((m) => m.name), ['Intro', 'Groove', 'Chorus', 'Outro']);
    assert.equal((await s.rpc('markers.nameByParts', { clock: 'zz' })).error?.code, 1001);
  }));
