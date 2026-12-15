// project.describe: the whole project in a few lines of text.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('an empty project says so', () =>
  withServer([], async (s) => {
    const empty = await ok(s, 'project.describe', {});
    assert.equal(empty.clips, 0);
    assert.equal(empty.bars, 0);
    assert.equal(empty.seconds, 0);
    assert.equal(empty.tracks, 2);
    assert.match(empty.text, /Clock a: 120 BPM, 4\/4, no key\./);
    assert.match(empty.text, /- drums \(drums, midi, clock a\)/);
    assert.match(empty.text, /Nothing is on the timeline yet\.$/);
    assert.doesNotMatch(empty.text, /Sections on clock/);
  }));

test('a song is described by its clocks, tracks, sections and length', () =>
  withServer([], async (s) => {
    await ok(s, 'clocks.setKey', { clock: 'a', root: 9, scale: 'minor' });
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'Am F | C G' });
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    await ok(s, 'slots.set', { track: keys.id, slot: 0, kind: 'builtin', name: 'synth' });
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 16 });
    await ok(s, 'clips.addMidi', { track: 'drums', start: 8, length: 8 });
    await ok(s, 'markers.add', { seconds: 0, name: 'Verse' });
    await ok(s, 'markers.add', { seconds: 4, name: 'Chorus' });
    await ok(s, 'tracks.update', { track: 'drums', muted: true });
    const before = (await ok(s, 'project.history', {})).undo.length;

    const d = await ok(s, 'project.describe', {});
    assert.deepEqual({ clocks: d.clocks, tracks: d.tracks, clips: d.clips, sections: d.sections, bars: d.bars, seconds: d.seconds },
      { clocks: 2, tracks: 3, clips: 2, sections: 2, bars: 4, seconds: 8 });
    const lines = d.text.split('\n');
    assert.equal(lines[0], 'Clock a: 120 BPM, 4/4, A Minor, 4 chords.');
    assert.ok(lines.some((l) => l.startsWith('- drums (drums, midi, clock a)') && l.endsWith('1 clip; muted.')), d.text);
    assert.ok(lines.some((l) => l.startsWith(`- Keys (${keys.id}, midi, clock a)`) && l.endsWith('1 clip.')), d.text);
    assert.ok(lines.includes('Sections on clock a:'));
    assert.ok(lines.some((l) => l.startsWith('Verse: bars 1 to 2. Am F | C G.') && l.includes('Keys')), d.text);
    assert.ok(lines.some((l) => l.startsWith('Chorus: bars 3 to 4.') && l.includes('drums') && l.includes('Keys')), d.text);
    assert.equal(lines.at(-1), 'The song is 4 bars long (8 seconds).');
    // The same lines markers.outline gives, and nothing changed by reading.
    const outline = await ok(s, 'markers.outline', { clock: 'a' });
    for (const line of outline.text.split('\n')) assert.ok(lines.includes(line), line);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before);
  }));
