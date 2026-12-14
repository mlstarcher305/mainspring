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
