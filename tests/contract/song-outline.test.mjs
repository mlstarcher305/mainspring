// markers.outline over the API: the song read as sections with their chords and the tracks that sound.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('the outline lists each section with its bars, chords and sounding tracks, and changes nothing', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });   // 4/4: a bar is 2 s
    const keys = (await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id })).id;
    const bass = (await ok(s, 'tracks.add', { kind: 'midi', name: 'Bass', clock: clock.id })).id;

    // Nothing on the timeline: no sections.
    const empty = await ok(s, 'markers.outline', { clock: clock.id });
    assert.deepEqual(empty.sections, []);
    assert.equal(empty.text, '');

    // Eight bars of keys, bass from bar 3; chords two to a bar at first, then one held over two bars.
    await ok(s, 'clips.addMidi', { track: keys, start: 0, length: 32 });
    const low = await ok(s, 'clips.addMidi', { track: bass, start: 8, length: 24 });
    await ok(s, 'clocks.writeChords', { clock: clock.id, text: 'Am F | C G | Dm7' });

    // Without markers the song is one section.
    const whole = (await ok(s, 'markers.outline', { clock: clock.id })).sections;
    assert.equal(whole.length, 1);
    assert.equal(whole[0].marker, null);
    assert.equal(whole[0].bars, 8);
    assert.deepEqual(whole[0].tracks, [keys, bass]);

    // Markers at bar 3 and bar 5: an unnamed lead-in, then two sections.
    const verse = await ok(s, 'markers.add', { seconds: 4, name: 'Verse' });
    const chorus = await ok(s, 'markers.add', { seconds: 8, name: 'Chorus' });
    const before = (await ok(s, 'project.history', {})).undo.length;
    const { sections, text } = await ok(s, 'markers.outline', { clock: clock.id });
    assert.deepEqual(sections.map((x) => [x.marker, x.name, x.from, x.to, x.bar, x.bars]), [
      [null, '', 0, 4, 1, 2],
      [verse.id, 'Verse', 4, 8, 3, 2],
      [chorus.id, 'Chorus', 8, 16, 5, 4],
    ]);
    assert.equal(sections[0].chords, 'Am F | C G');
    assert.equal(sections[1].chords, 'Dm7 | Dm7');
    assert.equal(sections[2].chords, 'Dm7 | Dm7 | Dm7 | Dm7');
    assert.deepEqual(sections[0].tracks, [keys]);
    assert.deepEqual(sections[1].tracks, [keys, bass]);
    assert.equal(text.split('\n').length, 3);
    assert.equal(text.split('\n')[1], 'Verse: bars 3 to 4. Dm7 | Dm7. Keys, Bass.');
    assert.equal((await ok(s, 'project.history', {})).undo.length, before, 'reading leaves no undo step');

    // A muted part does not sound in its section.
    await ok(s, 'clips.setMuted', { track: bass, clip: low.id, muted: true });
    const muted = (await ok(s, 'markers.outline', { clock: clock.id })).sections;
    assert.deepEqual(muted[2].tracks, [keys]);

    // How hard each section is played: the mean velocity of the notes that start in it, left out without notes.
    assert.ok(muted.every((x) => !('level' in x)), 'the clips are empty so far');
    await ok(s, 'clips.addMidi', { track: keys, start: 32, length: 8, notes: [
      { start: 0, length: 1, pitch: 60, velocity: 0.5 }, { start: 4, length: 1, pitch: 64, velocity: 0.7 }] });
    await ok(s, 'markers.add', { seconds: 16, name: 'Outro' });
    const levels = (await ok(s, 'markers.outline', { clock: clock.id })).sections;
    assert.equal(levels[3].level, 0.6);
    assert.ok(!('level' in levels[2]));
    assert.equal((await s.rpc('markers.outline', { clock: 'nothing' })).error?.code, 1001);
  }));

test('the chord chart follows the sections and reads back in through writeChords', () =>
  withServer([], async (s) => {
    const call = async (name, params) => {
      const reply = await s.rpc(name, params);
      assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
      return reply.result;
    };
    assert.equal((await s.rpc('clocks.chordChart', { clock: 'a' })).error?.code, 1004);
    assert.equal((await s.rpc('clocks.chordChart', { clock: 'zz' })).error?.code, 1001);
    await call('clocks.setKey', { clock: 'a', root: 7, scale: 'major' });
    await call('clocks.writeChords', { clock: 'a', text: 'G | G | C D | D7 | Em | Em | C | D7' });
    // Clock a is 120 BPM in 4/4: a bar is two seconds.
    await call('clips.addMidi', { track: 'drums', start: 0, length: 32, notes: [{ start: 0, length: 1, pitch: 60, velocity: 0.8 }] });
    await call('markers.add', { seconds: 0, name: 'Verse' });
    await call('markers.add', { seconds: 8, name: 'Chorus' });
    const before = (await call('project.history', {})).undo.length;
    const chart = await call('clocks.chordChart', { clock: 'a' });
    assert.equal(chart.clock, 'a');
    assert.equal(chart.text, 'G Major, 120 BPM, 4/4\n\nVerse (4 bars)\n| G | % | C D | D7 |\n\nChorus (4 bars)\n| Em | % | C | D7 |\n');
    const numbered = await call('clocks.chordChart', { clock: 'a', numerals: true });
    assert.equal(numbered.text, 'G Major, 120 BPM, 4/4\n\nVerse (4 bars)\n| I | % | IV V | V7 |\n\nChorus (4 bars)\n| vi | % | IV | V7 |\n');
    assert.equal((await call('project.history', {})).undo.length, before, 'reading changes nothing');
    // A row of the numbered chart, written in another key.
    await call('clocks.setKey', { clock: 'a', root: 0, scale: 'major' });
    const row = numbered.text.split('\n')[3];
    const written = await call('clocks.writeChords', { clock: 'a', text: row, at: 32 });
    assert.deepEqual(written.chords.filter((c) => c.at >= 32).map((c) => [c.at, c.name]), [[32, 'C'], [40, 'F'], [42, 'G'], [44, 'G7']]);
  }));

test('a chart written as text gives the chords and a marker for each section', () =>
  withServer([], async (s) => {
    const call = async (name, params) => {
      const reply = await s.rpc(name, params);
      assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
      return reply.result;
    };
    const refused = await s.rpc('clocks.writeChart', { clock: 'a', text: 'Verse\n| C | Hm |' });
    assert.equal(refused.error?.code, 1004);
    assert.match(refused.error.message, /'Hm'/);
    assert.equal((await s.rpc('clocks.writeChart', { clock: 'a', text: 'Verse\nChorus' })).error?.code, 1004);
    assert.equal((await s.rpc('clocks.writeChart', { clock: 'zz', text: 'C' })).error?.code, 1001);
    assert.equal((await call('markers.list', {})).markers.length, 0, 'a refused chart leaves nothing behind');

    await call('clocks.setKey', { clock: 'a', root: 2, scale: 'major' });
    const before = (await call('project.history', {})).undo.length;
    // Names, numerals, a row without bar lines, and a section called A.
    const text = 'D Major, 120 BPM, 4/4\n\nIntro (2 bars)\n| D | A/C# |\n\n[A]\n| I | % | IV V | V7 |\nvi IV\n\nOutro:\n| D |\n';
    const r = await call('clocks.writeChart', { clock: 'a', text });
    assert.equal(r.end, 36);
    assert.deepEqual(r.clock.chords.map((c) => [c.at, c.name]), [
      [0, 'D'], [4, 'A/C#'], [8, 'D'], [16, 'G'], [18, 'A'], [20, 'A7'], [24, 'Bm'], [28, 'G'], [32, 'D'],
    ]);
    // Clock a is 120 BPM: a bar is two seconds.
    assert.deepEqual(r.markers.map((m) => [m.name, m.seconds]), [['Intro', 0], ['A', 4], ['Outro', 16]]);
    const history = (await call('project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Chord chart');

    // The chart read out and written again changes nothing but the markers' ids.
    await call('clips.addMidi', { track: 'drums', start: 0, length: 36, notes: [{ start: 0, length: 1, pitch: 60, velocity: 0.8 }] });
    const chart = await call('clocks.chordChart', { clock: 'a' });
    const again = await call('clocks.writeChart', { clock: 'a', text: chart.text });
    assert.deepEqual(again.clock.chords.map((c) => [c.at, c.name]), r.clock.chords.map((c) => [c.at, c.name]));
    assert.deepEqual((await call('markers.list', {})).markers.map((m) => [m.name, m.seconds]).sort((x, y) => x[1] - y[1]), [['Intro', 0], ['A', 4], ['Outro', 16]]);
    await call('project.undo', {});
    await call('project.undo', {});
    await call('project.undo', {});
    assert.equal((await call('markers.list', {})).markers.length, 0);
  }));
