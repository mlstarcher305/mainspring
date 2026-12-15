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
