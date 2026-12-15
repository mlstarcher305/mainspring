// The script of docs/guides/sketch-a-song.md, call for call: a template, a chord chart, a part on every
// track, a whole song from the one section, a break, an ending and a first stereo picture.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('the sketch-a-song guide runs from a template to a finished outline', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', { template: 'band' });
    const clock = 'A';
    await ok(s, 'clocks.setKey', { clock, root: 9, scale: 'minor' });
    await ok(s, 'clocks.writeChords', { clock, text: 'Am F | C G | Am F | C E7' });
    await ok(s, 'clocks.colourChords', { clock, colour: 'sevenths' });

    // One section in which every part plays.
    const { clips } = await ok(s, 'clips.partsFromChords', { clock, beat: 'Boom bap' });
    const parts = clips.map((c) => c.part).sort();
    assert.deepEqual(parts, ['arpeggio', 'bassFifths', 'beat', 'chords', 'melody']);
    const length = clips[0].clip.length;
    assert.equal(length, 16, 'four bars');

    // The section becomes a song of six.
    const first = await ok(s, 'markers.add', { seconds: 0, name: 'Loop' });
    const { markers } = await ok(s, 'markers.sketchSong', { id: first.id });
    assert.deepEqual(markers.map((m) => m.name), ['Intro', 'Verse', 'Chorus', 'Breakdown', 'Chorus', 'Outro']);

    // The bar before each chorus goes silent, the song ends on a held chord and fades.
    const choruses = markers.filter((m) => m.name === 'Chorus');
    for (const m of choruses) {
      const { removed } = await ok(s, 'markers.breakBefore', { id: m.id, length: 'beat' });
      assert.ok(removed >= 1);
    }
    const slowed = await ok(s, 'clocks.slowEnding', { clock, bars: 2 });
    assert.equal(slowed.tempos.length, 3);
    assert.ok(slowed.tempos[2].bpm < slowed.tempos[0].bpm);
    const ending = await ok(s, 'clips.addEnding', { clock, bars: 2 });
    assert.ok(ending.clips.length >= 3);
    assert.ok(ending.clips.every((c) => c.clip.name === 'Ending'));

    // A first mix: the tracks apart.
    const loose = await ok(s, 'project.humanize', { timing: 0.01, velocity: 0.05 });
    assert.ok(loose.clips >= 3 && loose.notes >= loose.clips);
    const spread = await ok(s, 'tracks.spreadPans', {});
    assert.ok(spread.tracks.some((t) => t.pan < 0) && spread.tracks.some((t) => t.pan > 0));

    // Read back: the intro has no drums and no bass, the first chorus has every part.
    const outline = await ok(s, 'markers.outline', { clock });
    const named = Object.fromEntries((await ok(s, 'tracks.list', {})).tracks.map((t) => [t.id, t.name]));
    const playing = (section) => section.tracks.map((id) => named[id]);
    assert.deepEqual(outline.sections.map((x) => x.name), ['Intro', 'Verse', 'Chorus', 'Breakdown', 'Chorus', 'Outro']);
    assert.ok(!playing(outline.sections[0]).includes('Drums') && !playing(outline.sections[0]).includes('Bass'));
    assert.ok(['Drums', 'Bass', 'Guitar', 'Piano', 'Organ'].every((n) => playing(outline.sections[2]).includes(n)));
    assert.equal(outline.sections[0].chords, 'Am7 Fmaj7 | Cmaj7 G7 | Am7 Fmaj7 | Cmaj7 E7');

    // The whole sketch is a handful of undo steps, and the song is six sections and an ending long.
    const { tracks } = await ok(s, 'tracks.list', {});
    const bass = await ok(s, 'tracks.get', { track: tracks.find((t) => t.name === 'Bass').id });
    const end = Math.max(...bass.clips.map((c) => c.start + c.length));
    assert.equal(end, 6 * length + 8, 'six sections of four bars and a two-bar ending');
  }));
