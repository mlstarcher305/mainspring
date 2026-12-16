// The script of docs/guides/sketch-a-song.md, call for call: a template, a chord chart, a part on every
// track, a whole song from the one section, a break, an ending and a first stereo picture; then the
// guide's second route, from a whole chart, its longer form, its finishing touches, its tune and answer, and its sections that differ, by hand and in one call.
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
    assert.deepEqual(parts, ['bassFifths', 'beat', 'chords', 'line', 'strum']);
    const length = clips[0].clip.length;
    assert.equal(length, 16, 'four bars');

    // The section becomes a song of six.
    const first = await ok(s, 'markers.add', { seconds: 0, name: 'Loop' });
    const { markers } = await ok(s, 'markers.sketchSong', { id: first.id });
    assert.deepEqual(markers.map((m) => m.name), ['Intro', 'Verse', 'Chorus', 'Breakdown', 'Chorus', 'Outro']);

    // A drum fill leads into each of the five sections after the first.
    const fills = await ok(s, 'markers.fillBefore', {});
    assert.equal(fills.clips.length, 5);
    assert.ok(fills.clips.every((c) => c.length === 4 && c.pattern.text));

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
    const balance = await ok(s, 'tracks.roughLevels', {});
    assert.ok(balance.tracks.some((t) => t.role === 'bass') && balance.tracks.some((t) => t.role === 'support'));

    // Read back: the intro has no bass, the first chorus has every part.
    const outline = await ok(s, 'markers.outline', { clock });
    const named = Object.fromEntries((await ok(s, 'tracks.list', {})).tracks.map((t) => [t.id, t.name]));
    const playing = (section) => section.tracks.map((id) => named[id]);
    assert.deepEqual(outline.sections.map((x) => x.name), ['Intro', 'Verse', 'Chorus', 'Breakdown', 'Chorus', 'Outro']);
    // (The drums count as playing in the intro only for the fill in its last bar.)
    assert.ok(!playing(outline.sections[0]).includes('Bass'));
    assert.ok(['Drums', 'Bass', 'Guitar', 'Piano', 'Organ'].every((n) => playing(outline.sections[2]).includes(n)));
    assert.equal(outline.sections[0].chords, 'Am7 Fmaj7 | Cmaj7 G7 | Am7 Fmaj7 | Cmaj7 E7');

    // The whole sketch is a handful of undo steps, and the song is six sections and an ending long.
    const { tracks } = await ok(s, 'tracks.list', {});
    const bass = await ok(s, 'tracks.get', { track: tracks.find((t) => t.name === 'Bass').id });
    const end = Math.max(...bass.clips.map((c) => c.start + c.length));
    assert.equal(end, 6 * length + 8, 'six sections of four bars and a two-bar ending');
  }));

test('the guide\'s whole chart becomes chords, sections, parts and an arrangement', () =>
  withServer([], async (s) => {
    const chart = ['Intro:', 'G | C', 'Verse:', 'G | Em | C | D', 'Chorus:', 'C | D | G | Em',
                   'Verse:', 'G | Em | C | D', 'Chorus:', 'C | D | G | Em', 'Outro:', 'C | G'].join('\n');
    await ok(s, 'project.new', { template: 'band' });
    const clock = 'A';
    await ok(s, 'clocks.setKey', { clock, root: 7, scale: 'major' });
    const written = await ok(s, 'clocks.writeChart', { clock, text: chart });
    assert.deepEqual(written.markers.map((m) => m.name), ['Intro', 'Verse', 'Chorus', 'Verse', 'Chorus', 'Outro']);
    assert.equal(written.end, 80, 'twenty bars');

    const { clips } = await ok(s, 'clips.partsFromChords', { clock });
    assert.equal(clips.length, 5);
    assert.ok(clips.every((c) => c.clip.start === 0 && c.clip.length === 80), 'each part runs the whole song');

    const named = Object.fromEntries((await ok(s, 'tracks.list', {})).tracks.map((t) => [t.id, t.name]));
    const { sections } = await ok(s, 'markers.arrangeByName', {});
    assert.deepEqual(sections.map((x) => [x.name, x.out.map((id) => named[id])]), [
      ['Intro', ['Drums', 'Bass']], ['Verse', ['Organ']], ['Verse', ['Organ']], ['Outro', ['Drums']],
    ]);

    const outline = await ok(s, 'markers.outline', { clock });
    const playing = outline.sections.map((x) => x.tracks.map((id) => named[id]));
    assert.deepEqual(playing[0], ['Guitar', 'Piano', 'Organ']);
    assert.deepEqual(playing[2], ['Drums', 'Bass', 'Guitar', 'Piano', 'Organ']);
    assert.equal(outline.sections[1].chords, 'G | Em | C | D');
    assert.equal(outline.sections[5].bars, 2);

    // With the key set, the same intro can be typed by the chords' places in it.
    const numerals = await ok(s, 'clocks.writeChart', { clock, text: 'Intro:\nI | IV' });
    assert.deepEqual(numerals.clock.chords.slice(0, 2).map((c) => c.name), ['G', 'C']);
  }));

test('the guide\'s finishing touches: fills, crashes, levels by section name and an ending', () =>
  withServer([], async (s) => {
    const chart = ['Intro:', 'G | C', 'Verse:', 'G | Em | C | D', 'Chorus:', 'C | D | G | Em',
                   'Verse:', 'G | Em | C | D', 'Chorus:', 'C | D | G | Em', 'Outro:', 'C | G'].join('\n');
    await ok(s, 'project.new', { template: 'band' });
    const clock = 'A';
    await ok(s, 'clocks.setKey', { clock, root: 7, scale: 'major' });
    await ok(s, 'clocks.writeChart', { clock, text: chart });
    await ok(s, 'clips.partsFromChords', { clock });
    await ok(s, 'markers.arrangeByName', {});
    const before = (await ok(s, 'project.review', {})).findings.map((f) => f.kind);
    for (const kind of ['flatDynamics', 'noFills', 'abruptEnd', 'evenFaders', 'allCentre', 'sameVerses']) assert.ok(before.includes(kind), kind);

    // The verses and the last chorus are set apart first; its stop is the one bar the fills then leave alone.
    const apart = await ok(s, 'markers.varyByName', {});
    assert.ok(apart.sections.some((x) => x.change === 'turnedChords') && apart.sections.some((x) => x.change === 'stop'));
    const fills = await ok(s, 'markers.fillBefore', {});
    assert.deepEqual(fills.clips.map((c) => c.start), [4, 20, 36, 68], 'the bar before each section but the stop');
    const crashes = await ok(s, 'markers.crash', {});
    // The drums sit out of the intro and the outro, so the crashes mark the verses and choruses.
    assert.deepEqual(crashes.clips.map((c) => c.start), [8, 24, 40, 56]);
    const levels = await ok(s, 'markers.dynamicsByName', {});
    assert.deepEqual(levels.sections.map((x) => x.name), ['Intro', 'Verse', 'Verse', 'Outro']);
    assert.ok(levels.sections.every((x) => x.gain > 0.7 && x.gain < 0.9));
    const ending = await ok(s, 'clips.addEnding', { clock });
    assert.equal(ending.from, 80);
    const spread = await ok(s, 'tracks.spreadPans', {});
    assert.ok(spread.tracks.length >= 2);
    const balance = await ok(s, 'tracks.roughLevels', {});
    assert.deepEqual([...new Set(balance.tracks.map((t) => t.role))].sort(), ['bass', 'support']);
    const after = (await ok(s, 'project.review', {})).findings.map((f) => f.kind);
    // What is left is the tune: the audio track nobody has recorded on yet, and no part that carries a melody.
    assert.deepEqual([...after].sort(), ['emptyTracks', 'noBridge', 'noTune']);
  }));

test('the guide\'s longer form: a bridge before the last chorus and that chorus again a tone up', () =>
  withServer([], async (s) => {
    const chart = ['Intro:', 'G | C', 'Verse:', 'G | Em | C | D', 'Chorus:', 'C | D | G | Em',
                   'Verse:', 'G | Em | C | D', 'Chorus:', 'C | D | G | Em', 'Outro:', 'C | G'].join('\n');
    await ok(s, 'project.new', { template: 'band' });
    const clock = 'A';
    await ok(s, 'clocks.setKey', { clock, root: 7, scale: 'major' });
    await ok(s, 'clocks.writeChart', { clock, text: chart });
    await ok(s, 'clips.partsFromChords', { clock });

    const bridge = await ok(s, 'markers.addBridge', { bars: 8 });
    assert.equal(bridge.chords, 'vi | vi | IV | IV | ii | ii | V | V');
    assert.equal(bridge.clips.length, 5, 'a part on every MIDI track');
    const lifted = await ok(s, 'markers.repeatLifted', { semitones: 2 });
    assert.ok(lifted.clips >= 5);
    await ok(s, 'markers.arrangeByName', {});

    const outline = await ok(s, 'markers.outline', { clock });
    assert.deepEqual(outline.sections.map((x) => [x.name, x.bar, x.chords]), [
      ['Intro', 1, 'G | C'], ['Verse', 3, 'G | Em | C | D'], ['Chorus', 7, 'C | D | G | Em'],
      ['Verse', 11, 'G | Em | C | D'], ['Bridge', 15, 'Em | Em | C | C | Am | Am | D | D'],
      ['Chorus', 23, 'C | D | G | Em'], ['Chorus', 27, 'D | E | A | F#m'], ['Outro', 31, 'D | A'],
    ]);
    const named = Object.fromEntries((await ok(s, 'tracks.list', {})).tracks.map((t) => [t.id, t.name]));
    // The drums rest through the bridge and come back for the chorus after it.
    assert.deepEqual(outline.sections[4].tracks.map((id) => named[id]), ['Bass', 'Guitar', 'Piano']);
    assert.deepEqual(outline.sections[5].tracks.map((id) => named[id]), ['Drums', 'Bass', 'Guitar', 'Piano', 'Organ']);
    assert.deepEqual((await ok(s, 'clocks.get', { clock })).keyChanges.map((k) => [k.at, k.name]), [[104, 'A Major']]);
  }));

test('the guide\'s sections that differ: thin verse drums, a turned second verse, a stop and a doubled last chorus', () =>
  withServer([], async (s) => {
    const chart = ['Verse:', 'G | Em | C | D', 'Chorus:', 'C | D | G | Em',
                   'Verse:', 'G | Em | C | D', 'Chorus:', 'C | D | G | Em', 'Outro:', 'C | G'].join('\n');
    await ok(s, 'project.new', { template: 'band' });
    const clock = 'A';
    await ok(s, 'clocks.setKey', { clock, root: 7, scale: 'major' });
    await ok(s, 'clocks.writeChart', { clock, text: chart });
    await ok(s, 'clips.partsFromChords', { clock });
    assert.ok((await ok(s, 'project.review', {})).findings.some((f) => f.kind === 'abruptStart'));

    const intro = await ok(s, 'markers.addIntro', { bars: 2 });
    assert.equal(intro.out.length, 2, 'the drums and the bass wait for the verse');
    const { markers } = await ok(s, 'markers.list', {});
    assert.deepEqual(markers.map((m) => m.name), ['Intro', 'Verse', 'Chorus', 'Verse', 'Chorus', 'Outro']);
    const verses = markers.filter((m) => m.name === 'Verse');
    const lastChorus = markers.filter((m) => m.name === 'Chorus').at(-1);
    for (const verse of verses) assert.ok((await ok(s, 'markers.drumFeel', { id: verse.id, feel: 'simple' })).clips >= 1);
    assert.ok((await ok(s, 'markers.turnChords', { id: verses[1].id })).notes > 0);
    assert.equal((await ok(s, 'markers.breakBefore', { id: lastChorus.id, length: 'stop' })).removed, 5, 'every part stops after beat one');
    assert.ok((await ok(s, 'markers.doubleOctave', { id: lastChorus.id })).notes > 0);

    const after = (await ok(s, 'project.review', {})).findings.map((f) => f.kind);
    assert.ok(!after.includes('abruptStart'));
    const outline = await ok(s, 'markers.outline', { clock });
    assert.deepEqual(outline.sections.map((x) => [x.name, x.bar]), [['Intro', 1], ['Verse', 3], ['Chorus', 7], ['Verse', 11], ['Chorus', 15], ['Outro', 19]]);
    assert.equal(outline.sections[0].tracks.length, 3);
  }));

test('the guide\'s one call that sets the verses and the last chorus apart', () =>
  withServer([], async (s) => {
    const chart = ['Verse:', 'G | Em | C | D', 'Chorus:', 'C | D | G | Em',
                   'Verse:', 'G | Em | C | D', 'Chorus:', 'C | D | G | Em', 'Outro:', 'C | G'].join('\n');
    await ok(s, 'project.new', { template: 'band' });
    const clock = 'A';
    await ok(s, 'clocks.setKey', { clock, root: 7, scale: 'major' });
    await ok(s, 'clocks.writeChart', { clock, text: chart });
    await ok(s, 'clips.partsFromChords', { clock });
    const before = (await ok(s, 'project.history', {})).undo.length;

    const { sections } = await ok(s, 'markers.varyByName', {});
    assert.deepEqual(sections.map((x) => [x.name, x.change]), [
      ['Verse', 'simpleDrums'], ['Verse', 'simpleDrums'], ['Verse', 'turnedChords'], ['Chorus', 'rideCymbal'],
      ['Chorus', 'rideCymbal'], ['Chorus', 'stop'], ['Chorus', 'doubled'],
    ]);
    const markers = (await ok(s, 'markers.list', {})).markers;
    assert.equal(sections[2].marker, markers[2].id, 'the second verse');
    assert.equal(sections[5].marker, markers[3].id, 'the last chorus');
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Set sections apart');

    // Again there is nothing left to do; fills written afterwards go around the stop.
    assert.deepEqual((await ok(s, 'markers.varyByName', {})).sections, []);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);
    const fills = await ok(s, 'markers.fillBefore', {});
    assert.deepEqual(fills.clips.map((c) => c.start), [12, 28, 60], 'no fill in the bar of the stop');

    await ok(s, 'project.new', {});
    assert.equal((await s.rpc('markers.varyByName', {})).error?.code, 1004);
  }));

test('the guide\'s tune and its answer: a melody, a line in its gaps, and the two trading places for a verse', () =>
  withServer([], async (s) => {
    const chart = ['Verse:', 'G | Em | C | D', 'Chorus:', 'C | D | G | Em',
                   'Verse:', 'G | Em | C | D', 'Chorus:', 'C | D | G | Em', 'Outro:', 'C | G'].join('\n');
    await ok(s, 'project.new', { template: 'band' });
    const clock = 'A';
    await ok(s, 'clocks.setKey', { clock, root: 7, scale: 'major' });
    await ok(s, 'clocks.writeChart', { clock, text: chart });
    await ok(s, 'clips.partsFromChords', { clock });

    const missing = (await ok(s, 'project.review', {})).findings.find((f) => f.kind === 'noTune');
    assert.equal(missing?.method, 'clips.fromChords');
    assert.equal(missing.clock, clock);
    const lead = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead', clock });
    const tune = await ok(s, 'clips.fromChords', { track: lead.id, part: 'melody' });
    assert.equal(tune.length, 72, 'the whole chart');
    const fills = await ok(s, 'tracks.add', { kind: 'midi', name: 'Fills', clock });
    const answer = await ok(s, 'clips.fromChords', { track: fills.id, part: 'answer' });
    assert.equal(answer.name, 'Answer');
    assert.ok(answer.notes.length >= 8);
    // Every answering note starts while the tune holds a long note or rests: never on a note's first eighth.
    const starts = new Set(tune.notes.map((n) => n.start));
    assert.ok(answer.notes.every((n) => !starts.has(n.start)));
    // All of it lies under the tune.
    const top = Math.max(...answer.notes.map((n) => n.pitch));
    assert.ok(top < Math.max(...tune.notes.map((n) => n.pitch)));

    const verse2 = (await ok(s, 'markers.list', {})).markers.filter((m) => m.name === 'Verse')[1];
    const traded = await ok(s, 'markers.swapParts', { id: verse2.id, track: lead.id, with: fills.id });
    assert.equal(traded.clips, 2);
    const names = async (track) => (await ok(s, 'tracks.get', { track })).clips.sort((a, b) => a.start - b.start).map((c) => [Math.round(c.start * 1000) / 1000, c.name]);
    assert.deepEqual(await names(lead.id), [[0, 'Melody'], [32, 'Answer'], [48, 'Melody']]);
    assert.deepEqual(await names(fills.id), [[0, 'Answer'], [32, 'Melody'], [48, 'Answer']]);

    // The choruses in two parts: a harmony under whatever sits on top there, which is the tune.
    const voice = await ok(s, 'tracks.add', { kind: 'midi', name: 'Second voice', clock });
    const { sections } = await ok(s, 'markers.outline', { clock });
    for (const chorus of sections.filter((x) => x.name === 'Chorus')) {
      const from = (chorus.bar - 1) * 4;
      const harmony = await ok(s, 'clips.fromChords', { track: voice.id, part: 'harmony', from, to: from + chorus.bars * 4 });
      assert.equal(harmony.length, 16);
      const sung = tune.notes.filter((n) => n.start >= from && n.start < from + 16);
      assert.equal(harmony.notes.length, sung.length, 'a note under each note of the tune');
      assert.ok(harmony.notes.every((n, i) => sung[i].pitch - n.pitch >= 3 && sung[i].pitch - n.pitch <= 9));
    }
    assert.deepEqual((await names(voice.id)).map(([start]) => start), [16, 48]);
    assert.ok(!(await ok(s, 'project.review', {})).findings.some((f) => f.kind === 'noTune'), 'the song has its tune');
  }));

test('the guide\'s finishing touches in one call: every step once, nothing the second time, one undo step', () =>
  withServer([], async (s) => {
    const chart = ['Intro:', 'G | C', 'Verse:', 'G | Em | C | D', 'Chorus:', 'C | D | G | Em',
                   'Verse:', 'G | Em | C | D', 'Chorus:', 'C | D | G | Em', 'Outro:', 'C | G'].join('\n');
    await ok(s, 'project.new', { template: 'band' });
    const clock = 'A';
    await ok(s, 'clocks.setKey', { clock, root: 7, scale: 'major' });
    await ok(s, 'clocks.writeChart', { clock, text: chart });
    await ok(s, 'clips.partsFromChords', { clock });
    await ok(s, 'markers.arrangeByName', {});
    const full = async () => Promise.all((await ok(s, 'tracks.list', {})).tracks.map((t) => ok(s, 'tracks.get', { track: t.id })));
    const count = async () => (await full()).reduce((n, t) => n + t.clips.length, 0);
    const clipsBefore = await count();

    const done = await ok(s, 'project.finish', {});
    assert.deepEqual(done.steps.map((x) => x.step), ['setApart', 'fills', 'crashes', 'ending', 'dynamics', 'pans', 'levels']);
    assert.ok(done.steps.every((x) => x.count >= 1 && x.method.includes('.')));
    assert.deepEqual(done.findings.map((f) => f.kind).sort(), ['emptyTracks', 'noBridge', 'noTune']);
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Finishing touches');
    const tracks = await full();
    assert.ok(tracks.some((t) => t.pan !== 0) && new Set(tracks.filter((t) => t.clips.length).map((t) => t.gain)).size > 1);

    // Nothing is left for it to do, and it takes no undo step for that.
    const steps = (await ok(s, 'project.history', {})).undo.length;
    const again = await ok(s, 'project.finish', {});
    assert.deepEqual(again.steps, []);
    assert.equal((await ok(s, 'project.history', {})).undo.length, steps);

    // One undo takes all of it back.
    await ok(s, 'project.undo', {});
    assert.equal(await count(), clipsBefore);
    assert.ok((await full()).every((t) => t.pan === 0));
    const back = (await ok(s, 'project.review', {})).findings.map((f) => f.kind);
    for (const kind of ['noFills', 'abruptEnd', 'evenFaders', 'allCentre']) assert.ok(back.includes(kind), kind);
  }));

test('the guide\'s one call from a chart to a song: sections, parts, finishing touches, one undo step', () =>
  withServer([], async (s) => {
    const chart = ['Intro:', 'G | C', 'Verse:', 'G | Em | C | D', 'Chorus:', 'C | D | G | Em',
                   'Verse:', 'G | Em | C | D', 'Chorus:', 'C | D | G | Em', 'Outro:', 'C | G'].join('\n');
    await ok(s, 'project.new', { template: 'band' });
    const clock = 'A';
    await ok(s, 'clocks.setKey', { clock, root: 7, scale: 'major' });
    const steps = (await ok(s, 'project.history', {})).undo.length;
    // A chart that cannot be read changes nothing and takes no undo step.
    assert.equal((await s.rpc('project.fromChart', { text: 'Verse:' })).error?.code, 1004);
    assert.equal((await s.rpc('project.fromChart', { text: 'G | Xyz' })).error?.code, 1004);
    assert.equal((await ok(s, 'project.history', {})).undo.length, steps);

    const song = await ok(s, 'project.fromChart', { text: chart });
    assert.equal(song.clock, clock);
    assert.deepEqual(song.markers.map((m) => m.name), ['Intro', 'Verse', 'Chorus', 'Verse', 'Chorus', 'Outro']);
    assert.deepEqual(song.parts.map((x) => x.part).sort(), ['bassFifths', 'beat', 'chords', 'line', 'strum']);
    assert.equal(song.end, 80);
    assert.deepEqual(song.steps.map((x) => x.step), ['setApart', 'fills', 'crashes', 'ending', 'dynamics', 'pans', 'levels']);
    assert.deepEqual(song.findings.map((f) => f.kind).sort(), ['emptyTracks', 'noBridge', 'noTune']);
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, steps + 1);
    assert.equal(history.at(-1), 'Song from a chart');
    // The intro is thinner than the first chorus, and the song runs two bars past the chart for its ending.
    const outline = await ok(s, 'markers.outline', { clock });
    assert.ok(outline.sections[0].tracks.length < outline.sections[2].tracks.length);

    // It is for empty tracks: a second call is refused, and one undo clears the song.
    assert.equal((await s.rpc('project.fromChart', { text: chart })).error?.code, 1004);
    await ok(s, 'project.undo', {});
    const tracks = await Promise.all((await ok(s, 'tracks.list', {})).tracks.map((t) => ok(s, 'tracks.get', { track: t.id })));
    assert.ok(tracks.every((t) => t.clips.length === 0));
    assert.equal((await ok(s, 'markers.list', {})).markers.length, 0);
  }));

test('the same chart as a swing tune: the ride, a walking bass and swung eighths on the pitched tracks', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', { template: 'band' });
    const steps = (await ok(s, 'project.history', {})).undo.length;
    const chart = ['G Major, 140 BPM, 4/4', 'Verse:', 'G | Em | Am | D7', 'Chorus:', 'C | D7 | G | Em'].join('\n');
    const song = await ok(s, 'project.fromChart', { text: chart, style: 'swing' });
    assert.deepEqual(song.parts.map((x) => x.part).sort(), ['bassWalk', 'beat', 'line', 'stabs', 'strum']);
    const tracks = (await ok(s, 'tracks.list', {})).tracks;
    for (const x of song.parts) {
      const t = await ok(s, 'tracks.get', { track: x.track });
      // The beat is written swung; every other part gets its eighths a third of the way late.
      if (x.part === 'beat') {
        assert.equal(t.swing ?? 0, 0);
        assert.equal(t.clips[0].name, 'Ride swing');
      } else {
        assert.ok(Math.abs(t.swing - 1 / 3) < 1e-5, t.name);
        assert.equal(t.swingGrid, 0.5);
      }
    }
    assert.ok(tracks.length >= song.parts.length);
    // Still one step: undoing it takes the swing away with the song.
    assert.equal((await ok(s, 'project.history', {})).undo.length, steps + 1);
    await ok(s, 'project.undo', {});
    for (const x of song.parts) assert.equal((await ok(s, 'tracks.get', { track: x.track })).swing ?? 0, 0);
    // The plain call is the rock band it always was.
    const rock = await ok(s, 'project.fromChart', { text: chart });
    assert.deepEqual(rock.parts.map((x) => x.part).sort(), ['bassFifths', 'beat', 'chords', 'line', 'strum']);
  }));

test('a bridge added to a swing tune swings too, unless another style is asked for', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', { template: 'band' });
    const chart = ['G Major, 140 BPM, 4/4', 'Verse:', 'G | Em | Am | D7', 'Chorus:', 'C | D7 | G | Em'].join('\n');
    await ok(s, 'project.fromChart', { text: chart, style: 'swing' });
    const bridge = await ok(s, 'markers.addBridge', { bars: 4 });
    const parts = bridge.clips.map((x) => x.part);
    assert.ok(parts.includes('stabs') && parts.includes('bassWalk'), parts.join(' '));
    assert.equal(bridge.clips.find((x) => x.part === 'beat').clip.name, 'Ride swing');
    await ok(s, 'project.undo', {});
    const disco = await ok(s, 'markers.addBridge', { bars: 4, style: 'disco' });
    const other = disco.clips.map((x) => x.part);
    assert.ok(other.includes('offbeat') && other.includes('bassOctaves'), other.join(' '));
    assert.equal(disco.clips.find((x) => x.part === 'beat').clip.name, 'Disco');
    assert.equal((await s.rpc('markers.addBridge', { style: 'polka' })).error?.code, -32602);
  }));

test('a song from scratch: a stock chart in a style and a key, sketched on a new project with its band', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', {});
    const before = JSON.stringify(await ok(s, 'tracks.list', {}));
    const { text, style } = await ok(s, 'project.stockChart', { style: 'house', root: 2 });
    assert.equal(style, 'house');
    assert.ok(text.startsWith('D Minor, 124 BPM, 4/4\nIntro:\nDm | Bb | F | C\nVerse:\n'), text);
    assert.equal(JSON.stringify(await ok(s, 'tracks.list', {})), before);   // only text comes back
    assert.ok((await ok(s, 'project.stockChart', {})).text.startsWith('C Major, 120 BPM, 4/4'));
    assert.equal((await s.rpc('project.stockChart', { style: 'polka' })).error?.code, -32602);
    assert.equal((await s.rpc('project.stockChart', { root: 12 })).error?.code, -32602);
    const song = await ok(s, 'project.fromChart', { text, style, band: true });
    assert.deepEqual(song.markers.map((m) => m.name), ['Intro', 'Verse', 'Chorus', 'Verse', 'Chorus', 'Outro']);
    assert.equal(song.end, 38 * 4);
    const parts = song.parts.map((x) => x.part);
    assert.ok(parts.includes('beat') && parts.includes('offbeat') && parts.includes('bassOctaves'), parts.join(' '));
    const outline = await ok(s, 'markers.outline', {});
    assert.equal(outline.style, 'house');
    const clock = (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === song.clock);
    assert.equal(clock.bpm, 124);
  }));

test('a waltz: the chart is read in 3/4 and the band plays the one and the two beats after it', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', { template: 'band' });
    const stock = await ok(s, 'project.stockChart', { style: 'waltz' });
    assert.ok(stock.text.startsWith('C Major, 96 BPM, 3/4\nIntro:\nC | Am | F | G\n'), stock.text);
    // A chart that names no meter: the style brings it.
    const song = await ok(s, 'project.fromChart', { text: 'Verse:\nC | Am | F | G\nChorus:\nF | G | C | C', style: 'waltz' });
    const clock = (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === song.clock);
    assert.deepEqual(clock.meter, { numerator: 3, denominator: 4 });
    assert.equal(song.end, 8 * 3);
    const parts = song.parts.map((x) => x.part);
    assert.ok(parts.includes('beat') && parts.includes('afterbeats') && parts.includes('bass'), parts.join(' '));
    assert.equal((await ok(s, 'markers.outline', {})).style, 'waltz');
    // The song is in three, so the styles in four are refused, and one undo takes the meter back.
    assert.equal((await s.rpc('project.restyle', { style: 'rock' })).error?.code, 1004);
    await ok(s, 'project.undo', {});
    const back = (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === song.clock);
    assert.deepEqual(back.meter, { numerator: 4, denominator: 4 });
    // In four a waltz writes nothing.
    await ok(s, 'clocks.writeChords', { clock: song.clock, text: 'C | F' });
    assert.equal((await s.rpc('clips.partsFromChords', { clock: song.clock, style: 'waltz' })).error?.code, 1004);
  }));

test('a style has three charts to start from, and each sketches a whole song', () =>
  withServer([], async (s) => {
    const texts = [];
    for (const variation of [0, 1, 2]) {
      await ok(s, 'project.new', {});
      const stock = await ok(s, 'project.stockChart', { style: 'ballad', variation });
      assert.equal(stock.variation, variation);
      assert.equal(stock.variations, 3);
      assert.ok(stock.text.startsWith('C Major, 72 BPM, 4/4\nIntro:\n'), stock.text);
      texts.push(stock.text);
      const song = await ok(s, 'project.fromChart', { text: stock.text, style: 'ballad', band: true });
      assert.equal(song.end, (4 + 32 + 2) * 4);
      assert.ok(song.parts.length >= 3);
    }
    assert.equal(new Set(texts).size, 3);
    // With a bridge: eight bars somewhere else and a third chorus.
    const long = await ok(s, 'project.stockChart', { style: 'ballad', bridge: true });
    assert.match(long.text, /Bridge:\nAm \| F \| Dm \| G\nAm \| F \| Dm \| G\nChorus:\n/);
    await ok(s, 'project.new', {});
    const whole = await ok(s, 'project.fromChart', { text: long.text, style: 'ballad', band: true });
    assert.equal(whole.end, (4 + 48 + 2) * 4);
    assert.deepEqual((await ok(s, 'markers.outline', {})).sections.map((x) => x.name), ['Intro', 'Verse', 'Chorus', 'Verse', 'Chorus', 'Bridge', 'Chorus', 'Outro']);
    // Past the last it starts over.
    const again = await ok(s, 'project.stockChart', { style: 'ballad', variation: 3 });
    assert.equal(again.variation, 0);
    assert.equal(again.text, texts[0]);
  }));

test('a 6/8 ballad: the chart is read in 6/8 and the keys roll the chord in eighths', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', { template: 'band' });
    const stock = await ok(s, 'project.stockChart', { style: 'sixeight' });
    assert.ok(stock.text.startsWith('C Major, 84 BPM, 6/8\nIntro:\nC | Em | F | G\n'), stock.text);
    const song = await ok(s, 'project.fromChart', { text: 'Verse:\nC | Em | F | G\nChorus:\nAm | F | C | G', style: 'sixeight' });
    const clock = (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === song.clock);
    assert.deepEqual(clock.meter, { numerator: 6, denominator: 8 });
    assert.equal(song.end, 8 * 3);
    const parts = song.parts.map((x) => x.part);
    assert.ok(parts.includes('beat') && parts.includes('arpeggio') && parts.includes('bass'), parts.join(' '));
    assert.equal((await ok(s, 'markers.outline', {})).style, 'sixeight');
    // A waltz is for 3/4, so it is refused here, and so is a style in four.
    assert.equal((await s.rpc('project.restyle', { style: 'waltz' })).error?.code, 1004);
    assert.equal((await s.rpc('project.restyle', { style: 'rock' })).error?.code, 1004);
  }));

test('a slow blues: twelve bars in 12/8 from scratch', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', {});
    const stock = await ok(s, 'project.stockChart', { style: 'twelveeight', root: 9 });
    assert.ok(stock.text.startsWith('A Major, 90 BPM, 12/8\nIntro:\nE7 | D7 | A7 | E7\nVerse:\nA7 | D7 | A7 | A7\n'), stock.text);
    const song = await ok(s, 'project.fromChart', { text: stock.text, style: 'twelveeight', band: true });
    const clock = (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === song.clock);
    assert.deepEqual(clock.meter, { numerator: 12, denominator: 8 });
    assert.equal(clock.bpm, 90);
    assert.equal(song.end, (4 + 48 + 2) * 6);
    assert.equal((await ok(s, 'markers.outline', {})).style, 'twelveeight');
    assert.equal((await s.rpc('project.restyle', { style: 'shuffle' })).error?.code, 1004);
    // The fills are the ones written for 12/8: twelve eighths to the bar, never a four-beat fill stretched over it.
    const drums = song.parts.find((x) => x.part === 'beat').track;
    const fills = (await ok(s, 'tracks.get', { track: drums })).clips.filter((c) => c.length === 6 && c.pattern && /sn|ht/.test(c.pattern.text));
    assert.ok(fills.length >= 3, String(fills.length));
    for (const f of fills) assert.equal(f.pattern.text.split(',')[0].trim().split(' ').length, 12, f.pattern.text);
  }));

test('a blues from scratch in the longer form: a solo round the twelve bars where other feels have a bridge', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', {});
    const stock = await ok(s, 'project.stockChart', { style: 'shuffle', bridge: true });
    assert.ok(!stock.text.includes('Bridge:'));
    assert.match(stock.text, /Chorus:\n[^:]+Solo:\n[^:]+Chorus:\n[^:]+Outro:\n/);
    const song = await ok(s, 'project.fromChart', { text: stock.text, style: 'shuffle', band: true });
    const outline = (await ok(s, 'markers.outline', {})).sections;
    assert.deepEqual(outline.map((x) => x.name), ['Intro', 'Verse', 'Chorus', 'Verse', 'Chorus', 'Solo', 'Chorus', 'Outro']);
    const solo = outline.find((x) => x.name === 'Solo');
    assert.equal(solo.bars, 12);
    assert.equal(solo.chords, outline[1].chords);
    // The lead's clip there is the solo, and it sounds.
    const lead = song.parts.find((x) => x.part === 'melody').track;
    const clips = (await ok(s, 'tracks.get', { track: lead })).clips.filter((c) => c.name === 'Solo');
    assert.equal(clips.length, 1);
    assert.equal(Math.round(clips[0].start), (solo.bar - 1) * 4);
    assert.equal(clips[0].muted, false);
  }));

test('a tune in 5/4 from scratch: the beat, the fills and every part are five beats to the bar', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', {});
    const stock = await ok(s, 'project.stockChart', { style: 'fivefour' });
    assert.ok(stock.text.startsWith('A Minor, 152 BPM, 5/4\nIntro:\nAm | Em7 | Am | Em7\n'), stock.text);
    assert.equal(stock.variations, 3);
    const song = await ok(s, 'project.fromChart', { text: stock.text, style: 'fivefour', band: true });
    const clock = (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === song.clock);
    assert.deepEqual(clock.meter, { numerator: 5, denominator: 4 });
    assert.equal(song.end, (4 + 32 + 2) * 5);
    assert.equal((await ok(s, 'markers.outline', {})).style, 'fivefour');
    assert.equal((await s.rpc('project.restyle', { style: 'rock' })).error?.code, 1004);
    const drums = song.parts.find((x) => x.part === 'beat').track;
    const clips = (await ok(s, 'tracks.get', { track: drums })).clips;
    assert.ok(clips.some((c) => c.name === 'Five four' && c.pattern.cycle === 5));
    // The fills are the ones written for 5/4: the kick's line is one, five or ten steps, never four.
    const fills = clips.filter((c) => c.length === 5 && c.pattern && /\[sn|ht|sn\*8/.test(c.pattern.text));
    assert.ok(fills.length >= 2, String(fills.length));
    for (const f of fills) assert.ok([1, 5, 10].includes(f.pattern.text.split(',')[0].trim().split(' ').length), f.pattern.text);
    // A chart with no meter of its own is put in 5/4 by the style.
    await ok(s, 'project.new', {});
    const plain = await ok(s, 'project.fromChart', { text: 'Verse:\nAm | Em7 | Am | Em7', style: 'fivefour', band: true });
    assert.deepEqual((await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === plain.clock).meter, { numerator: 5, denominator: 4 });
  }));

test('a tune in 7/8 from scratch: seven eighths to the bar in the beat and the fills', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', {});
    const stock = await ok(s, 'project.stockChart', { style: 'seveneight' });
    assert.ok(stock.text.startsWith('C Major, 126 BPM, 7/8\nIntro:\nC | F | G | F\n'), stock.text);
    const song = await ok(s, 'project.fromChart', { text: stock.text, style: 'seveneight', band: true });
    const clock = (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === song.clock);
    assert.deepEqual(clock.meter, { numerator: 7, denominator: 8 });
    assert.equal(song.end, (4 + 32 + 2) * 3.5);
    assert.equal((await ok(s, 'markers.outline', {})).style, 'seveneight');
    assert.equal((await s.rpc('project.restyle', { style: 'rock' })).error?.code, 1004);
    const drums = song.parts.find((x) => x.part === 'beat').track;
    const clips = (await ok(s, 'tracks.get', { track: drums })).clips;
    assert.ok(clips.some((c) => c.name === 'Seven eight' && c.pattern.cycle === 3.5));
    const fills = clips.filter((c) => c.length === 3.5 && c.pattern && /ht|sn\*2/.test(c.pattern.text));
    assert.ok(fills.length >= 2, String(fills.length));
    for (const f of fills) assert.equal(f.pattern.text.split(',')[0].trim().split(' ').length, 7, f.pattern.text);
  }));

test('a tune in 6/8 and 12/8 moves on the dotted beats', () =>
  withServer([], async (s) => {
    for (const [style, bar] of [['sixeight', 3], ['twelveeight', 6]]) {
      await ok(s, 'project.new', {});
      const stock = await ok(s, 'project.stockChart', { style });
      const song = await ok(s, 'project.fromChart', { text: stock.text, style, band: true });
      const lead = song.parts.find((x) => x.part === 'melody').track;
      const clips = (await ok(s, 'tracks.get', { track: lead })).clips.filter((c) => c.name === 'Melody');
      assert.ok(clips.length >= 1, style);
      const halves = new Set();
      for (const c of clips)
        for (const n of c.notes) {
          // A piece cut at a section's edge keeps the whole tune and an offset into it.
          const at = c.start - (c.offset ?? 0) + n.start;
          const beat = Math.floor(at / 1.5 + 1e-9) * 1.5;
          // A note that starts between two beats ends by the next one; one on a beat may hold for two.
          assert.ok(at + n.length <= beat + (at - beat < 1e-9 ? 3 : 1.5) + 1e-9, `${style} ${at} ${n.length}`);
          halves.add(Math.floor((at % bar) / 3 + 1e-9));
        }
      // Every half of the bar is sung in, the second half of a 12/8 bar too.
      assert.equal(halves.size, bar / 3, style);
    }
  }));

test('funk, reggaeton and trap: each has its beat, its parts and a minor chart', () =>
  withServer([], async (s) => {
    const rows = { funk: ['Funk', 'bassOctaves', 'stabs'], reggaeton: ['Dembow', 'bass', 'offbeat'], trap: ['Trap', 'bass', 'chords'] };
    for (const [style, [beat, bass, chords]] of Object.entries(rows)) {
      await ok(s, 'project.new', {});
      const stock = await ok(s, 'project.stockChart', { style });
      assert.ok(stock.text.startsWith('A Minor, '), stock.text);
      assert.equal(stock.variations, 3);
      const song = await ok(s, 'project.fromChart', { text: stock.text, style, band: true });
      assert.equal((await ok(s, 'markers.outline', {})).style, style);
      const parts = new Set(song.parts.map((x) => x.part));
      assert.ok(parts.has(bass) && parts.has(chords), [...parts].join(' '));
      const drums = song.parts.find((x) => x.part === 'beat').track;
      assert.ok((await ok(s, 'tracks.get', { track: drums })).clips.some((c) => c.name === beat), beat);
    }
  }));

test('a song played in another style can take that style\'s tempo, in the same undo step', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', {});
    const stock = await ok(s, 'project.stockChart', { style: 'rock' });
    const song = await ok(s, 'project.fromChart', { text: stock.text, style: 'rock', band: true });
    const bpm = async () => (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === song.clock).bpm;
    assert.equal(await bpm(), 120);
    // Without `tempo` the song keeps its own.
    const disco = await ok(s, 'project.restyle', { style: 'disco' });
    assert.equal(disco.bpm, undefined);
    assert.equal(await bpm(), 120);
    const steps = (await ok(s, 'project.history', {})).undo.length;
    const ballad = await ok(s, 'project.restyle', { style: 'ballad', tempo: true });
    assert.equal(ballad.bpm, 72);
    assert.equal(await bpm(), 72);
    assert.equal((await ok(s, 'project.history', {})).undo.length, steps + 1);
    await ok(s, 'project.undo', {});
    assert.equal(await bpm(), 120);
    assert.equal((await ok(s, 'markers.outline', {})).style, 'disco');
    // A clock with tempo changes keeps them.
    await ok(s, 'clocks.setTempoChanges', { clock: song.clock, tempos: [{ at: 0, bpm: 100 }, { at: 16, bpm: 110 }] });
    const trap = await ok(s, 'project.restyle', { style: 'trap', tempo: true });
    assert.equal(trap.style, 'trap');
    assert.equal(trap.bpm, 100);
  }));

test('a chart that names its meter and no style gets the style that plays in it', () =>
  withServer([], async (s) => {
    const rows = [['3/4', 'waltz', 'Waltz'], ['6/8', 'sixeight', 'Six eight'], ['12/8', 'twelveeight', 'Slow blues'], ['5/4', 'fivefour', 'Five four'], ['7/8', 'seveneight', 'Seven eight'], ['4/4', 'rock', 'Backbeat'], ['7/4', 'rock', 'Backbeat']];
    for (const [meter, style, beat] of rows) {
      await ok(s, 'project.new', {});
      const song = await ok(s, 'project.fromChart', { text: `C Major, 100 BPM, ${meter}\nVerse:\nC | Am | F | G\nChorus:\nF | G | C | C`, band: true });
      assert.equal(song.style, style, meter);
      assert.equal((await ok(s, 'markers.outline', {})).style, style, meter);
      const drums = song.parts.find((x) => x.part === 'beat').track;
      assert.ok((await ok(s, 'tracks.get', { track: drums })).clips.some((c) => c.name === beat), meter);
    }
    // No first line: rock, and a style that is named is the one used.
    await ok(s, 'project.new', {});
    assert.equal((await ok(s, 'project.fromChart', { text: 'Verse:\nC | Am | F | G', band: true })).style, 'rock');
    await ok(s, 'project.new', {});
    assert.equal((await ok(s, 'project.fromChart', { text: 'Verse:\nC | Am | F | G', style: 'bossa', band: true })).style, 'bossa');
  }));

test('the styles list says what each one plays and what its chart starts with', () =>
  withServer([], async (s) => {
    const { styles } = await ok(s, 'project.styles', {});
    assert.equal(styles.length, 18);
    assert.deepEqual(styles[0], { id: 'rock', beat: 'Backbeat', chords: 'chords', bass: 'bassFifths', swung: false, beats: 4, bpm: 120, meter: '4/4', minor: false, charts: 3 });
    const by = Object.fromEntries(styles.map((x) => [x.id, x]));
    assert.equal(by.waltz.beats, 3);
    assert.equal(by.waltz.meter, '3/4');
    assert.equal(by.twelveeight.meter, '12/8');
    assert.deepEqual([by.fivefour.meter, by.fivefour.beats, by.fivefour.beat, by.fivefour.chords], ['5/4', 5, 'Five four', 'stabs']);
    assert.deepEqual([by.seveneight.meter, by.seveneight.beats, by.seveneight.beat, by.seveneight.chords], ['7/8', 7, 'Seven eight', 'arpeggio']);
    assert.ok(by.swing.swung && by.shuffle.swung && !by.funk.swung);
    assert.ok(by.trap.minor && by.trap.bpm === 140);
    // Every row agrees with the chart the style brings.
    for (const x of styles) {
      const stock = await ok(s, 'project.stockChart', { style: x.id });
      assert.ok(stock.text.startsWith(`${x.minor ? 'A Minor' : 'C Major'}, ${x.bpm} BPM, ${x.meter}\n`), stock.text.split('\n')[0]);
    }
  }));

test('a finished song is played in another style where it stands, and back in one undo', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', { template: 'band' });
    const chart = ['G Major, 120 BPM, 4/4', 'Verse:', 'G | Em | Am | D7', 'Chorus:', 'C | D7 | G | Em', 'Verse:', 'G | Em | Am | D7', 'Chorus:', 'C | D7 | G | Em'].join('\n');
    const song = await ok(s, 'project.fromChart', { text: chart });
    const drums = song.parts.find((x) => x.part === 'beat').track;
    const before = (await ok(s, 'tracks.get', { track: drums })).clips;
    assert.equal((await ok(s, 'markers.outline', {})).style, 'rock');
    const steps = (await ok(s, 'project.history', {})).undo.length;
    const swing = await ok(s, 'project.restyle', { style: 'swing' });
    assert.equal(swing.was, 'rock');
    assert.equal(swing.style, 'swing');
    assert.equal((await ok(s, 'markers.outline', {})).style, 'swing');
    const parts = new Set(swing.clips.map((x) => x.part));
    assert.deepEqual([...parts].sort(), ['bassWalk', 'beat', 'stabs']);
    // Every piece of the chord player's part changes, the ones cut at a section's edge too.
    for (const x of song.parts.filter((y) => y.part === 'chords')) {
      const pieces = (await ok(s, 'tracks.get', { track: x.track })).clips.filter((c) => c.name === 'Chords');
      assert.ok(pieces.length > 1);
      assert.equal(swing.clips.filter((c) => c.track === x.track && c.part === 'stabs').length, pieces.length);
      for (const c of pieces) assert.ok(c.notes.every((n) => n.length <= 1 && n.start >= 0 && n.start < c.length), c.id);
    }
    // The song keeps its shape: the same clips in the same places, fills and crashes as they were.
    const after = (await ok(s, 'tracks.get', { track: drums })).clips;
    assert.deepEqual(after.map((c) => [c.id, c.start, c.length]), before.map((c) => [c.id, c.start, c.length]));
    assert.ok(after.some((c) => c.name === 'Ride swing'));
    assert.ok(!after.some((c) => c.name === 'Backbeat'));
    assert.deepEqual(after.filter((c) => c.name !== 'Ride swing').map((c) => c.name).sort(),
      before.filter((c) => c.name !== 'Backbeat').map((c) => c.name).sort());
    for (const x of song.parts) {
      const t = await ok(s, 'tracks.get', { track: x.track });
      if (x.part === 'beat') assert.equal(t.swing ?? 0, 0);
      else assert.ok(Math.abs(t.swing - 1 / 3) < 1e-5, t.name);
    }
    assert.equal((await ok(s, 'project.history', {})).undo.length, steps + 1);
    assert.equal((await s.rpc('project.restyle', { style: 'swing' })).error?.code, 1004);  // already
    assert.equal((await s.rpc('project.restyle', { style: 'polka' })).error?.code, -32602);
    await ok(s, 'project.undo', {});
    const back = (await ok(s, 'tracks.get', { track: drums })).clips;
    assert.deepEqual(back.map((c) => c.name), before.map((c) => c.name));
    for (const x of song.parts) assert.equal((await ok(s, 'tracks.get', { track: x.track })).swing ?? 0, 0);
  }));

test('a chart\'s first line gives the sketched song its key, tempo and meter, and one undo takes them back', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', { template: 'band' });
    const before = (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === 'A');
    // No key on the clock, so the numerals can only be read through the chart's own first line.
    const rows = ['Verse:', 'i | VII | VI | V', 'Chorus:', 'III | VII | i | i'];
    assert.equal((await s.rpc('project.fromChart', { text: rows.join('\n') })).error?.code, 1004);
    const song = await ok(s, 'project.fromChart', { text: ['A Minor, 90 BPM, 4/4', '', ...rows].join('\n') });
    assert.deepEqual(song.markers.map((m) => m.name), ['Verse', 'Chorus']);
    const after = (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === 'A');
    assert.equal(after.bpm, 90);
    assert.deepEqual([after.key.root, after.key.scale], [9, 'minor']);
    assert.deepEqual(after.chords.slice(0, 2).map((c) => c.root), [9, 7]);
    // The chorus marker sits where bar five starts at the new tempo.
    assert.ok(Math.abs(song.markers[1].seconds - 16 * 60 / 90) < 1e-6);
    // What comes back out says the same first line.
    assert.ok((await ok(s, 'clocks.chordChart', { clock: 'A' })).text.startsWith('A Minor, 90 BPM, 4/4'));
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Song from a chart');
    await ok(s, 'project.undo', {});
    const undone = (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === 'A');
    assert.equal(undone.bpm, before.bpm);
    assert.deepEqual(undone.key ?? null, before.key ?? null);
  }));

test('the guide\'s sounds, space and balance: instruments and effects by name, then the faders by the chorus', () =>
  withServer([], async (s) => {
    const clock = 'a';
    const faust = (await ok(s, 'session.hello', {})).capabilities.includes('faust');
    const mine = [];
    for (const name of ['Bass', 'Piano', 'Strings', 'Lead'])   // the server's own track on this clock is the drums
      mine.push((await ok(s, 'tracks.add', { kind: 'midi', name, clock })).id);
    const sounds = (await ok(s, 'tracks.instrumentsByName', { tracks: ['drums', ...mine] })).tracks;
    const chains = (await ok(s, 'tracks.effectsByName', { tracks: ['drums', ...mine] })).tracks;
    // (The server's drums already play a sound somebody chose, so they keep it.)
    if (faust) {
      assert.deepEqual(sounds.map((t) => t.id), mine);
      assert.deepEqual(chains.map((t) => t.preset), ['Glue', 'Low end', 'Room', 'Wide beside dry', 'Space']);
    } else assert.deepEqual(chains, []);
    const chart = ['G Major, 120 BPM, 4/4', 'Verse:', 'G | Em | C | D', 'Chorus:', 'C | D | G | Em'].join('\n');
    const song = await ok(s, 'project.fromChart', { text: chart, clock });
    assert.deepEqual(song.added ?? [], []);
    assert.equal(song.parts.length, 5);

    const chorus = song.markers.find((m) => m.name === 'Chorus');
    assert.equal((await ok(s, 'tracks.levelByListening', { marker: chorus.id })).running, true);
    let heard;
    for (let i = 0; i < 1600; ++i) {
      heard = await ok(s, 'tracks.listening', {});
      if (heard.finished && !heard.running) break;
      await new Promise((r) => setTimeout(r, 25));
    }
    assert.equal(heard.error, '');
    // Every part that plays in the chorus was heard, and the one that needed the most fader sits at the top or under the headroom trim.
    assert.ok(heard.tracks.length >= 3, JSON.stringify(heard.tracks));
    assert.ok(heard.tracks.every((t) => t.gain <= 0.8 && t.gain >= 0.05));
    assert.ok(heard.peak <= -1 + 1e-9);
  }));
