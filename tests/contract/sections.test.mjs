// markers.duplicateSection and markers.removeSection over the API.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const starts = async (s, track) => (await ok(s, 'tracks.get', { track })).clips.map((c) => c.start).sort((a, b) => a - b);

test('a section takes other chords: repeated to fill it, its parts moved, the rest of the song untouched', () =>
  withServer([], async (s) => {
    const clock = (await ok(s, 'clocks.list', {})).clocks[0];   // the first clock, 120 BPM: a bar is 2 s
    assert.equal(clock.bpm, 120);
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    await ok(s, 'clocks.writeChords', { clock: clock.id, text: 'C | G | Am | F | C | G | Am | F' });
    const roots = [60, 67, 69, 65, 60, 67, 69, 65];
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 32, notes: roots.map((pitch, bar) => ({ start: bar * 4, length: 4, pitch, velocity: 0.8 })) });
    await ok(s, 'markers.add', { seconds: 0, name: 'Verse' });
    const chorus = await ok(s, 'markers.add', { seconds: 8, name: 'Chorus' });
    assert.equal((await s.rpc('markers.setChords', { id: chorus.id, chords: 'I | V' })).error?.code, 1004);   // no key yet
    await ok(s, 'clocks.setKey', { clock: clock.id, root: 0, scale: 'major' });
    const steps = (await ok(s, 'project.history', {})).undo.length;
    const done = await ok(s, 'markers.setChords', { id: chorus.id, chords: 'IV | ii' });
    assert.equal(done.chords, 'IV | ii | IV | ii');
    assert.equal(done.notes, 1);   // only the G has to move: C and A are in F, F is in Dm
    assert.equal((await ok(s, 'project.history', {})).undo.length, steps + 1);
    const chords = (await ok(s, 'clocks.list', {})).clocks[0].chords.map((c) => [c.at, c.name]);
    assert.deepEqual(chords, [[0, 'C'], [4, 'G'], [8, 'Am'], [12, 'F'], [20, 'Dm'], [24, 'F'], [28, 'Dm']]);   // the verse's F holds into the chorus's first bar
    const notes = (await ok(s, 'tracks.get', { track: keys.id })).clips[0].notes.map((n) => n.pitch % 12);
    assert.deepEqual(notes.slice(0, 4), [0, 7, 9, 5]);
    for (const [i, tones] of [[4, [5, 9, 0]], [5, [2, 5, 9]], [6, [5, 9, 0]], [7, [2, 5, 9]]]) assert.ok(tones.includes(notes[i]), `bar ${i + 1}`);
    assert.equal((await s.rpc('markers.setChords', { id: 'm99', chords: 'C' })).error?.code, 1001);
  }));

test('a section is played twice with a marker of its own, and taken out with its marker', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    await ok(s, 'clips.addMidi', { track: track.id, start: 0, length: 8 });   // 0 to 4 s
    await ok(s, 'clips.addMidi', { track: track.id, start: 8, length: 8 });   // 4 to 8 s
    const verse = await ok(s, 'markers.add', { seconds: 0, name: 'Verse', colour: 3 });
    const chorus = await ok(s, 'markers.add', { seconds: 4, name: 'Chorus' });

    const twice = await ok(s, 'markers.duplicateSection', { id: verse.id });
    assert.equal(twice.from, 0);
    assert.equal(twice.length, 4);
    assert.equal(twice.marker.name, 'Verse');
    assert.equal(twice.marker.colour, 3);
    assert.equal(twice.marker.seconds, 4);
    assert.deepEqual(await starts(s, track.id), [0, 8, 16]);
    let markers = (await ok(s, 'markers.list', {})).markers;
    assert.equal(markers.find((m) => m.id === chorus.id).seconds, 8);

    // The last marker's section ends with the last clip.
    const last = await ok(s, 'markers.duplicateSection', { id: chorus.id });
    assert.equal(last.from, 8);
    assert.equal(last.length, 4);
    assert.deepEqual(await starts(s, track.id), [0, 8, 16, 24]);

    const gone = await ok(s, 'markers.removeSection', { id: twice.marker.id });
    assert.deepEqual(gone, { removed: twice.marker.id, from: 4, length: 4 });
    assert.deepEqual(await starts(s, track.id), [0, 8, 16]);
    markers = (await ok(s, 'markers.list', {})).markers;
    assert.equal(markers.find((m) => m.id === twice.marker.id), undefined);
    assert.equal(markers.find((m) => m.id === chorus.id).seconds, 4);

    await ok(s, 'project.undo', {});
    assert.deepEqual(await starts(s, track.id), [0, 8, 16, 24]);

    const empty = await ok(s, 'markers.add', { seconds: 500, name: 'Nothing here' });
    assert.ok((await s.rpc('markers.duplicateSection', { id: empty.id })).error, 'no section after the last clip');
    assert.ok((await s.rpc('markers.removeSection', { id: 'm99' })).error, 'an unknown marker is refused');
  }));

test('a section changes places with its neighbour and both markers keep their ids', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    await ok(s, 'clips.addMidi', { track: track.id, start: 0, length: 4 });    // the verse, 0 to 2 s
    await ok(s, 'clips.addMidi', { track: track.id, start: 4, length: 8 });    // the chorus, 2 to 6 s
    await ok(s, 'clips.addMidi', { track: track.id, start: 12, length: 2 });   // the outro, 6 to 7 s
    const verse = await ok(s, 'markers.add', { seconds: 0, name: 'Verse' });
    const chorus = await ok(s, 'markers.add', { seconds: 2, name: 'Chorus' });
    const outro = await ok(s, 'markers.add', { seconds: 6, name: 'Outro' });
    // The clips are told apart by their lengths.
    const part = { 4: 'verse', 8: 'chorus', 2: 'outro' };
    const named = async () =>
      Object.fromEntries((await ok(s, 'tracks.get', { track: track.id })).clips.map((c) => [part[c.length], c.start]));
    const at = async () => Object.fromEntries((await ok(s, 'markers.list', {})).markers.map((m) => [m.id, m.seconds]));

    const moved = await ok(s, 'markers.moveSection', { id: verse.id });
    assert.equal(moved.marker.id, verse.id);
    assert.equal(moved.marker.seconds, 4);
    assert.deepEqual(await named(), { chorus: 0, verse: 8, outro: 12 });
    assert.deepEqual(await at(), { [verse.id]: 4, [chorus.id]: 0, [outro.id]: 6 });

    await ok(s, 'project.undo', {});
    assert.deepEqual(await named(), { verse: 0, chorus: 4, outro: 12 });

    // Earlier is the same swap asked from the other side.
    await ok(s, 'markers.moveSection', { id: outro.id, direction: 'earlier' });
    assert.deepEqual(await named(), { verse: 0, outro: 4, chorus: 6 });
    assert.deepEqual(await at(), { [verse.id]: 0, [outro.id]: 2, [chorus.id]: 3 });

    assert.ok((await s.rpc('markers.moveSection', { id: verse.id, direction: 'earlier' })).error, 'the first has nothing before it');
    assert.ok((await s.rpc('markers.moveSection', { id: chorus.id })).error, 'the last has nothing after it');
  }));

test('a section is transposed with its chords, drums stay, and one undo puts it back', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    const kit = await ok(s, 'tracks.add', { kind: 'midi', name: 'Kit', clock: clock.id });
    await ok(s, 'slots.set', { track: kit.id, slot: 0, kind: 'drums', code: 'boom' });
    const note = (start) => ({ start, length: 1, pitch: 60, velocity: 0.8 });
    for (const t of [keys, kit]) await ok(s, 'clips.addMidi', { track: t.id, start: 0, length: 16, notes: [note(0), note(8)] });
    await ok(s, 'clocks.setChords', { clock: clock.id, chords: [{ at: 0, root: 0, type: 'maj' }] });
    await ok(s, 'markers.add', { seconds: 0, name: 'Verse' });
    const chorus = await ok(s, 'markers.add', { seconds: 4, name: 'Chorus' });

    const done = await ok(s, 'markers.transposeSection', { id: chorus.id, semitones: 2 });
    assert.equal(done.clips, 1);
    const pitches = async (track) =>
      (await ok(s, 'tracks.get', { track })).clips
        .flatMap((c) => c.notes.filter((n) => n.start >= (c.offset ?? 0) && n.start < (c.offset ?? 0) + c.length).map((n) => n.pitch))
        .sort();
    assert.deepEqual(await pitches(keys.id), [60, 62]);
    assert.deepEqual(await pitches(kit.id), [60, 60]);
    const chords = (await ok(s, 'clocks.get', { clock: clock.id })).chords;
    assert.deepEqual(chords.map((c) => [c.quarter ?? c.at, c.root]), [[0, 0], [8, 2], [16, 0]]);  // C again where the section ends

    await ok(s, 'project.undo', {});
    assert.deepEqual(await pitches(keys.id), [60, 60]);
    assert.equal((await s.rpc('markers.transposeSection', { id: chorus.id, semitones: 0 })).error.code, 1004);

    // With `key` the key moves over the section too: D major at the chorus, C major again where it ends.
    await ok(s, 'clocks.setKey', { clock: clock.id, root: 0, scale: 'major' });
    await ok(s, 'markers.transposeSection', { id: chorus.id, semitones: 2, key: true });
    const state = await ok(s, 'clocks.get', { clock: clock.id });
    assert.deepEqual(state.keyChanges.map((k) => [k.quarter ?? k.at, k.root]), [[8, 2], [16, 0]]);
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'clocks.get', { clock: clock.id })).keyChanges?.length ?? 0, 0);

    // With `toEnd` the lift stays: a third section moves too, and neither the chord nor the key comes back.
    for (const t of [keys, kit]) await ok(s, 'clips.addMidi', { track: t.id, start: 16, length: 8, notes: [note(0)] });
    await ok(s, 'markers.add', { seconds: 8, name: 'Outro' });
    const lifted = await ok(s, 'markers.transposeSection', { id: chorus.id, semitones: 2, key: true, toEnd: true });
    assert.equal(lifted.clips, 2);
    assert.deepEqual(await pitches(keys.id), [60, 62, 62]);
    assert.deepEqual(await pitches(kit.id), [60, 60, 60]);
    const after = await ok(s, 'clocks.get', { clock: clock.id });
    assert.deepEqual(after.chords.map((c) => [c.quarter ?? c.at, c.root]), [[0, 0], [8, 2]]);
    assert.deepEqual(after.keyChanges.map((k) => [k.quarter ?? k.at, k.root]), [[8, 2]]);
    await ok(s, 'project.undo', {});
    assert.deepEqual(await pitches(keys.id), [60, 60, 60]);

    // With `tracks` one part moves on its own: the chords and the key stay, and a drum track is refused.
    const part = await ok(s, 'markers.transposeSection', { id: chorus.id, semitones: 12, key: true, tracks: [keys.id] });
    assert.equal(part.clips, 1);
    assert.deepEqual(await pitches(keys.id), [60, 60, 72]);
    const still = await ok(s, 'clocks.get', { clock: clock.id });
    assert.deepEqual(still.chords.map((c) => [c.quarter ?? c.at, c.root]), [[0, 0]]);
    assert.equal(still.keyChanges?.length ?? 0, 0);
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Transpose a part');
    assert.equal((await s.rpc('markers.transposeSection', { id: chorus.id, semitones: 12, tracks: [kit.id] })).error.code, 1004);
    assert.equal((await s.rpc('markers.transposeSection', { id: chorus.id, semitones: 12, tracks: ['nope'] })).error.code, 1001);
  }));

test('a section is made twice as long and half as long, and what follows moves', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    await ok(s, 'clips.addMidi', { track: track.id, start: 0, length: 8 });    // the verse, 0 to 4 s
    await ok(s, 'clips.addMidi', { track: track.id, start: 8, length: 4 });    // the chorus, 4 to 6 s
    const verse = await ok(s, 'markers.add', { seconds: 0, name: 'Verse' });
    const chorus = await ok(s, 'markers.add', { seconds: 4, name: 'Chorus' });
    const starts = async () => (await ok(s, 'tracks.get', { track: track.id })).clips.map((c) => c.start).sort((a, b) => a - b);
    const at = async (id) => (await ok(s, 'markers.list', {})).markers.find((m) => m.id === id).seconds;

    const twice = await ok(s, 'markers.resizeSection', { id: verse.id });
    assert.equal(twice.from, 0);
    assert.equal(twice.length, 8);
    assert.equal(await at(chorus.id), 8);
    assert.deepEqual(await starts(), [0, 8, 16]);

    await ok(s, 'project.undo', {});
    assert.deepEqual(await starts(), [0, 8]);

    const half = await ok(s, 'markers.resizeSection', { id: verse.id, length: 'half' });
    assert.equal(half.length, 2);
    assert.equal(await at(chorus.id), 2);
    assert.deepEqual(await starts(), [0, 4]);

    assert.ok((await s.rpc('markers.resizeSection', { id: verse.id, length: 'triple' })).error, 'only double or half');
    assert.ok((await s.rpc('markers.resizeSection', { id: 'm99' })).error, 'an unknown marker is refused');
  }));

test('an empty section opens before a marker, and one undo closes it', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const track = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    await ok(s, 'clips.addMidi', { track: track.id, start: 0, length: 8 });    // the verse, 0 to 4 s
    await ok(s, 'clips.addMidi', { track: track.id, start: 8, length: 8 });    // the chorus, 4 to 8 s
    const verse = await ok(s, 'markers.add', { seconds: 0, name: 'Verse' });
    const chorus = await ok(s, 'markers.add', { seconds: 4, name: 'Chorus' });
    const starts = async () => (await ok(s, 'tracks.get', { track: track.id })).clips.map((c) => c.start).sort((a, b) => a - b);
    const at = async () => Object.fromEntries((await ok(s, 'markers.list', {})).markers.map((m) => [m.name, m.seconds]));

    const made = await ok(s, 'markers.insertSection', { before: chorus.id, bars: 2, name: 'Bridge' });
    assert.equal(made.marker.name, 'Bridge');
    assert.equal(made.from, 4);
    assert.equal(made.length, 4);
    assert.deepEqual(await at(), { Verse: 0, Bridge: 4, Chorus: 8 });
    assert.deepEqual(await starts(), [0, 16]);

    await ok(s, 'project.undo', {});
    assert.deepEqual(await at(), { Verse: 0, Chorus: 4 });
    assert.deepEqual(await starts(), [0, 8]);

    const four = await ok(s, 'markers.insertSection', { before: verse.id });
    assert.equal(four.marker.name, 'Section');
    assert.equal(four.length, 8);
    assert.ok((await s.rpc('markers.insertSection', { before: 'm99' })).error, 'an unknown marker is refused');
    assert.equal((await s.rpc('markers.insertSection', { before: verse.id, bars: 0 })).error?.code, -32602);
  }));

test('a loop becomes six named sections with parts sitting out, and one undo takes it back', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const add = async (name) => (await ok(s, 'tracks.add', { kind: 'midi', name, clock: clock.id })).id;
    const kit = await add('Kit');
    await ok(s, 'slots.set', { track: kit, slot: 0, kind: 'drums', code: 'boom' });
    const bass = await add('Bass');
    const keys = await add('Keys');
    const lead = await add('Lead');
    for (const [track, pitch] of [[kit, 36], [bass, 40], [keys, 60], [lead, 79]])
      await ok(s, 'clips.addMidi', { track, start: 0, length: 8, notes: [{ start: 0, length: 1, pitch }] });   // 0 to 4 s
    const loop = await ok(s, 'markers.add', { seconds: 0, name: 'Loop' });

    const { markers } = await ok(s, 'markers.sketchSong', { id: loop.id });
    assert.deepEqual(markers.map((m) => m.name), ['Intro', 'Verse', 'Chorus', 'Breakdown', 'Chorus', 'Outro']);
    assert.deepEqual(markers.map((m) => m.seconds), [0, 4, 8, 12, 16, 20]);
    assert.equal(markers[0].id, loop.id);
    // Which sections each part sounds in, by its clips' starts in quarters.
    const sounding = async (track) =>
      (await ok(s, 'tracks.get', { track })).clips.filter((c) => !c.muted).map((c) => c.start / 8).sort((a, b) => a - b);
    assert.deepEqual(await sounding(kit), [1, 2, 4]);
    assert.deepEqual(await sounding(bass), [1, 2, 3, 4, 5]);
    assert.deepEqual(await sounding(keys), [0, 1, 2, 3, 4, 5]);
    assert.deepEqual(await sounding(lead), [0, 2, 4, 5]);

    // A part comes back the way any section's track does.
    await ok(s, 'markers.muteTrack', { id: markers[1].id, track: lead, muted: false });
    assert.deepEqual(await sounding(lead), [0, 1, 2, 4, 5]);
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'markers.list', {})).markers.length, 1);
    assert.equal((await ok(s, 'tracks.get', { track: keys })).clips.length, 1);

    // The dance form: the bass waits for each drop and the break has no drums.
    const dance = (await ok(s, 'markers.sketchSong', { id: loop.id, form: 'dance' })).markers;
    assert.deepEqual(dance.map((m) => m.name), ['Intro', 'Build', 'Drop', 'Break', 'Build', 'Drop', 'Outro']);
    assert.deepEqual(await sounding(bass), [2, 5]);
    assert.deepEqual(await sounding(kit), [0, 1, 2, 4, 5, 6]);
    assert.deepEqual(await sounding(lead), [1, 2, 3, 4, 5]);
    await ok(s, 'project.undo', {});
    const long = (await ok(s, 'markers.sketchSong', { id: loop.id, form: 'long' })).markers;
    assert.deepEqual(long.map((m) => m.name), ['Intro', 'Verse', 'Chorus', 'Verse', 'Chorus', 'Bridge', 'Chorus', 'Outro']);
    await ok(s, 'project.undo', {});
    assert.equal((await s.rpc('markers.sketchSong', { id: loop.id, form: 'waltz' })).error?.code, -32602);

    // A form of your own: a section per name, thinned by what the names say.
    const sections = ['Intro', 'Verse', 'Pre-chorus', 'Chorus', 'Solo', 'Chorus', 'Outro'];
    const own = (await ok(s, 'markers.sketchSong', { id: loop.id, sections })).markers;
    assert.deepEqual(own.map((m) => m.name), sections);
    assert.deepEqual(await sounding(kit), [1, 2, 3, 4, 5]);
    assert.deepEqual(await sounding(bass), [1, 3, 4, 5, 6]);
    assert.deepEqual(await sounding(lead), [0, 2, 3, 4, 5, 6]);
    assert.equal(own[3].colour, own[5].colour);
    await ok(s, 'project.undo', {});
    assert.equal((await s.rpc('markers.sketchSong', { id: loop.id, sections: ['One'] })).error?.code, -32602);

    const alone = await ok(s, 'markers.add', { seconds: 60, name: 'Nothing here' });
    assert.ok((await s.rpc('markers.sketchSong', { id: alone.id })).error, 'no section after the last clip');
  }));

test('a break silences the bar before a marker, for everything or only the drums', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    const kit = await ok(s, 'tracks.add', { kind: 'midi', name: 'Kit', clock: clock.id });
    await ok(s, 'slots.set', { track: kit.id, slot: 0, kind: 'drums', code: 'boom' });
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 16 });
    await ok(s, 'clips.addMidi', { track: kit.id, start: 0, length: 16 });
    const verse = await ok(s, 'markers.add', { seconds: 0, name: 'Verse' });
    const chorus = await ok(s, 'markers.add', { seconds: 4, name: 'Chorus' });   // quarter 8
    const spans = async (track) =>
      (await ok(s, 'tracks.get', { track })).clips.map((c) => [c.start, c.start + c.length]).sort((a, b) => a[0] - b[0]);

    const drums = await ok(s, 'markers.breakBefore', { id: chorus.id, tracks: 'drums' });
    assert.equal(drums.removed, 1);
    assert.equal(drums.marker.name, 'Chorus');
    assert.deepEqual(await spans(kit.id), [[0, 4], [8, 16]]);
    assert.deepEqual(await spans(keys.id), [[0, 16]]);
    assert.equal((await ok(s, 'markers.breakBefore', { id: chorus.id, tracks: 'drums' })).removed, 0);
    await ok(s, 'project.undo', {});
    assert.deepEqual(await spans(kit.id), [[0, 16]]);

    assert.equal((await ok(s, 'markers.breakBefore', { id: chorus.id, length: 'beat' })).removed, 2);
    assert.deepEqual(await spans(keys.id), [[0, 7], [8, 16]]);
    assert.deepEqual(await spans(kit.id), [[0, 7], [8, 16]]);
    await ok(s, 'project.undo', {});

    // A stop keeps beat one of the bar and clears the rest.
    assert.equal((await ok(s, 'markers.breakBefore', { id: chorus.id, length: 'stop' })).removed, 2);
    assert.deepEqual(await spans(keys.id), [[0, 5], [8, 16]]);
    assert.deepEqual(await spans(kit.id), [[0, 5], [8, 16]]);
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Stop before a section');
    await ok(s, 'project.undo', {});

    assert.equal((await ok(s, 'markers.breakBefore', { id: chorus.id, tracks: 'others' })).removed, 1);
    assert.deepEqual(await spans(keys.id), [[0, 4], [8, 16]]);
    assert.deepEqual(await spans(kit.id), [[0, 16]]);

    assert.equal((await s.rpc('markers.breakBefore', { id: verse.id })).error?.code, 1004, 'nothing comes before the start');
    assert.equal((await s.rpc('markers.breakBefore', { id: 'm99' })).error?.code, 1001);
    assert.equal((await s.rpc('markers.breakBefore', { id: chorus.id, length: 'week' })).error?.code, -32602);
  }));

test('a turnaround puts the dominant of the section\'s first chord in the bar before it', () =>
  withServer([], async (s) => {
    // Clock a: 120 BPM in 4/4, so a marker at 4 seconds is quarter 8.
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'Am | F Dm | C | G' });
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: 'a' });
    // An F chord through bar two: F, A and C.
    const clip = await ok(s, 'clips.addMidi', {
      track: keys.id, start: 4, length: 4,
      notes: [{ start: 0, length: 4, pitch: 65 }, { start: 0, length: 4, pitch: 69 }, { start: 0, length: 4, pitch: 72 }],
    });
    const chorus = await ok(s, 'markers.add', { seconds: 4, name: 'Chorus' });
    const before = (await ok(s, 'project.history', {})).undo.length;

    const r = await ok(s, 'markers.turnaround', { id: chorus.id });
    assert.equal(r.chord, 'G7');
    assert.equal(r.at, 4);
    assert.ok(r.notes > 0, 'the F chord was moved onto G7');
    const chords = (await ok(s, 'clocks.get', { clock: 'a' })).chords.map((c) => [c.at, c.name]);
    assert.deepEqual(chords, [[0, 'Am'], [4, 'G7'], [8, 'C'], [12, 'G']]);
    const g7 = new Set([7, 11, 2, 5]);
    const now = (await ok(s, 'tracks.get', { track: keys.id })).clips.find((c) => c.id === clip.id).notes;
    assert.ok(now.every((n) => g7.has(n.pitch % 12)), JSON.stringify(now.map((n) => n.pitch)));
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Turnaround');

    // Again: the bar already holds G7.
    assert.equal((await s.rpc('markers.turnaround', { id: chorus.id })).error?.code, 1004);
    await ok(s, 'project.undo', {});
    // Without fitting the notes stay.
    const plain = await ok(s, 'markers.turnaround', { id: chorus.id, fit: false });
    assert.equal(plain.notes, 0);
    assert.deepEqual((await ok(s, 'tracks.get', { track: keys.id })).clips[0].notes.map((n) => n.pitch), [65, 69, 72]);
    await ok(s, 'project.undo', {});

    // A marker inside a chord: that chord is written at the marker so the dominant resolves to it.
    const mid = await ok(s, 'markers.add', { seconds: 7, name: 'Tag' });  // quarter 14, inside the G bar
    const tag = await ok(s, 'markers.turnaround', { id: mid.id });
    assert.equal(tag.chord, 'D7');
    assert.equal(tag.at, 10);
    assert.deepEqual((await ok(s, 'clocks.get', { clock: 'a' })).chords.map((c) => [c.at, c.name]).slice(-2), [[10, 'D7'], [14, 'G']]);
    await ok(s, 'project.undo', {});

    // A dominant of another colour is already a turnaround and is left alone.
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'Am | G13 | C | G' });
    assert.equal((await s.rpc('markers.turnaround', { id: chorus.id })).error?.code, 1004);
    await ok(s, 'project.undo', {});
    const start = await ok(s, 'markers.add', { seconds: 0, name: 'Intro' });
    assert.equal((await s.rpc('markers.turnaround', { id: start.id })).error?.code, 1004, 'no bar before the start');
    assert.equal((await s.rpc('markers.turnaround', { id: 'nothing' })).error?.code, 1001);
    // On a clock with neither chords nor key there is nothing to turn around to.
    await ok(s, 'clocks.setChords', { clock: 'a', chords: [] });
    assert.equal((await s.rpc('markers.turnaround', { id: chorus.id })).error?.code, 1004);
    await ok(s, 'clocks.setKey', { clock: 'a', root: 2, scale: 'minor' });
    assert.equal((await ok(s, 'markers.turnaround', { id: chorus.id })).chord, 'A7');
  }));

test('a pickup walks one track up the scale into a section\'s first note', () =>
  withServer([], async (s) => {
    // Clock a: 120 BPM in 4/4, so a marker at 4 seconds is quarter 8.
    const lead = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead', clock: 'a' });
    await ok(s, 'clips.addMidi', { track: lead.id, start: 0, length: 8, notes: [{ start: 0, length: 8, pitch: 57, velocity: 0.8 }] });
    // The section starts with a rest; its first note is the A a quarter in.
    await ok(s, 'clips.addMidi', { track: lead.id, start: 8, length: 8, notes: [{ start: 1, length: 2, pitch: 69, velocity: 1 }] });
    const chorus = await ok(s, 'markers.add', { seconds: 4, name: 'Chorus' });
    // Neither a key nor chords yet.
    assert.equal((await s.rpc('markers.pickup', { id: chorus.id, track: lead.id })).error?.code, 1004);
    await ok(s, 'clocks.setKey', { clock: 'a', root: 9, scale: 'minor' });
    const before = (await ok(s, 'project.history', {})).undo.length;

    const r = await ok(s, 'markers.pickup', { id: chorus.id, track: lead.id });
    assert.equal(r.track, lead.id);
    assert.equal(r.clip.name, 'Pickup');
    assert.deepEqual([r.clip.start, r.clip.length], [6.5, 1.5]);
    // A minor below A: E, F, G.
    assert.deepEqual(r.clip.notes.map((n) => [n.start, n.length, n.pitch]), [[0, 0.5, 64], [0.5, 0.5, 65], [1, 0.5, 67]]);
    assert.ok(r.clip.notes.every((n) => n.velocity < 1));
    const clips = (await ok(s, 'tracks.get', { track: lead.id })).clips;
    assert.equal(clips.length, 3);
    assert.equal(clips.find((c) => c.start === 0).length, 6.5, 'the long note makes room');
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Pickup');

    // Not for drums, for a track that rests through the first bar, or at the start of the song.
    assert.equal((await s.rpc('markers.pickup', { id: chorus.id, track: 'bells' })).error?.code, 1004);
    const kit = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Kit', clock: 'a' });
    assert.equal((await s.rpc('markers.pickup', { id: chorus.id, track: kit.id })).error?.code, 1004);
    const top = await ok(s, 'markers.add', { seconds: 0, name: 'Verse' });
    assert.equal((await s.rpc('markers.pickup', { id: top.id, track: lead.id })).error?.code, 1004);
    assert.equal((await s.rpc('markers.pickup', { id: 'm99', track: lead.id })).error?.code, 1001);
    assert.equal((await s.rpc('markers.pickup', { id: chorus.id, track: 't99' })).error?.code, 1001);
  }));

test('a drum fill takes the bar before a marker, and the fills take turns over the whole song', () =>
  withServer([], async (s) => {
    await ok(s, 'markers.add', { seconds: 0, name: 'Intro' });
    const verse = await ok(s, 'markers.add', { seconds: 8, name: 'Verse' });     // bar 5 at 120 BPM
    const chorus = await ok(s, 'markers.add', { seconds: 16, name: 'Chorus' });  // bar 9
    // The server's own tracks play a synth: neither is a drum track.
    assert.equal((await s.rpc('markers.fillBefore', { id: chorus.id })).error?.code, 1004);
    assert.equal((await s.rpc('markers.fillBefore', { id: chorus.id, track: 'drums' })).error?.code, 1004);

    const kit = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Kit', clock: 'a' });
    const beat = await ok(s, 'clips.addMidi', { track: kit.id, start: 0, length: 48 });
    await ok(s, 'clips.setPattern', { track: kit.id, clip: beat.id, pattern: 'bd*4', cycle: 4 });

    const one = await ok(s, 'markers.fillBefore', { id: chorus.id, fill: 'snareRoll' });
    assert.equal(one.track, kit.id);
    assert.deepEqual(one.clips.map((c) => [c.start, c.length]), [[28, 4]]);
    assert.ok(one.clips[0].pattern.text.includes('sn*8'));
    assert.deepEqual(await starts(s, kit.id), [0, 28, 32]);
    await ok(s, 'project.undo', {});
    assert.deepEqual(await starts(s, kit.id), [0]);

    // Every marker after the start, each with a different fill, in one undo step.
    const all = await ok(s, 'markers.fillBefore', {});
    assert.deepEqual(all.clips.map((c) => c.start), [12, 28]);
    assert.notEqual(all.clips[0].pattern.text, all.clips[1].pattern.text);
    assert.deepEqual(await starts(s, kit.id), [0, 12, 16, 28, 32]);
    await ok(s, 'project.undo', {});
    assert.deepEqual(await starts(s, kit.id), [0]);

    // A stop before the chorus is meant: fills for every section leave it alone, a fill asked for by name does not.
    await ok(s, 'markers.breakBefore', { id: chorus.id, length: 'stop' });
    assert.deepEqual(await starts(s, kit.id), [0, 32]);
    const around = await ok(s, 'markers.fillBefore', {});
    assert.deepEqual(around.clips.map((c) => c.start), [12]);
    assert.deepEqual(await starts(s, kit.id), [0, 12, 16, 32]);
    const anyway = await ok(s, 'markers.fillBefore', { id: chorus.id });
    assert.deepEqual(anyway.clips.map((c) => c.start), [28]);
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    assert.deepEqual(await starts(s, kit.id), [0]);

    // Nothing comes before the first marker; unknown ids are not found; a fill needs a name it knows.
    const first = (await ok(s, 'markers.list', {})).markers[0];
    assert.equal((await s.rpc('markers.fillBefore', { id: first.id })).error?.code, 1004);
    assert.equal((await s.rpc('markers.fillBefore', { id: 'm99' })).error?.code, 1001);
    assert.equal((await s.rpc('markers.fillBefore', { track: 'nope' })).error?.code, 1001);
    assert.equal((await s.rpc('markers.fillBefore', { fill: 'cowbell' })).error?.code, -32602);
    assert.equal(verse.name, 'Verse');
  }));

test('a crash cymbal lands on the first beat of the sections the drums start', () =>
  withServer([], async (s) => {
    await ok(s, 'markers.add', { seconds: 0, name: 'Intro' });
    const verse = await ok(s, 'markers.add', { seconds: 8, name: 'Verse' });     // quarter 16 at 120 BPM
    const chorus = await ok(s, 'markers.add', { seconds: 16, name: 'Chorus' });  // quarter 32
    assert.equal((await s.rpc('markers.crash', { id: chorus.id })).error?.code, 1004);  // no drum track

    // The drums wait out the intro and come in with the verse.
    const kit = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Kit', clock: 'a' });
    const beat = await ok(s, 'clips.addMidi', { track: kit.id, start: 16, length: 32 });
    await ok(s, 'clips.setPattern', { track: kit.id, clip: beat.id, pattern: 'bd sn bd sn', cycle: 4 });

    const all = await ok(s, 'markers.crash', {});
    assert.equal(all.track, kit.id);
    assert.deepEqual(all.clips.map((c) => [c.start, c.length, c.name]), [[16, 1, 'Crash'], [32, 1, 'Crash']]);
    for (const c of all.clips) assert.deepEqual(c.notes.map((n) => n.pitch).sort(), [36, 49]);
    // The kick that was there stays under the crash, and the beat goes on after it.
    assert.deepEqual(await starts(s, kit.id), [16, 17, 32, 33]);

    // A second time there is nothing to do, and nothing is written.
    const again = await ok(s, 'markers.crash', {});
    assert.deepEqual(again, { track: null, clips: [] });
    assert.equal((await s.rpc('markers.crash', { id: verse.id })).error?.code, 1004);

    await ok(s, 'project.undo', {});
    assert.deepEqual(await starts(s, kit.id), [16]);

    // One section by its marker, even where the drums are silent.
    const first = (await ok(s, 'markers.list', {})).markers[0];
    const one = await ok(s, 'markers.crash', { id: first.id });
    assert.deepEqual(one.clips.map((c) => [c.start, c.notes.length]), [[0, 1]]);
    assert.equal((await s.rpc('markers.crash', { id: 'm99' })).error?.code, 1001);
    assert.equal((await s.rpc('markers.crash', { track: 'drums' })).error?.code, 1004);
  }));

test('the last chorus is played once more a tone up, and what follows stays up', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    const note = (start, pitch) => ({ start, length: 1, pitch, velocity: 0.8 });
    // Verse, Chorus, Outro: two bars each.
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 24, notes: [note(0, 60), note(8, 64), note(16, 67)] });
    await ok(s, 'clocks.setKey', { clock: clock.id, root: 0, scale: 'major' });
    await ok(s, 'clocks.writeChords', { clock: clock.id, text: 'C | C | F | F | G | G' });
    await ok(s, 'markers.add', { seconds: 0, name: 'Verse' });
    assert.equal((await s.rpc('markers.repeatLifted', {})).error?.code, 1004);  // nothing is called Chorus yet
    await ok(s, 'markers.add', { seconds: 4, name: 'Chorus' });
    await ok(s, 'markers.add', { seconds: 8, name: 'Outro' });
    const before = (await ok(s, 'project.history', {})).undo.length;

    const done = await ok(s, 'markers.repeatLifted', {});
    assert.deepEqual([done.marker.name, done.marker.seconds], ['Chorus', 8]);
    assert.ok(done.clips >= 1);
    const heard = async () =>
      (await ok(s, 'tracks.get', { track: keys.id })).clips
        .flatMap((c) => c.notes.filter((n) => n.start >= (c.offset ?? 0) && n.start < (c.offset ?? 0) + c.length)
          .map((n) => [c.start + n.start - (c.offset ?? 0), n.pitch]))
        .sort((a, b) => a[0] - b[0]);
    // The chorus again at quarter 16, a tone up, and the outro after it, up as well.
    assert.deepEqual(await heard(), [[0, 60], [8, 64], [16, 66], [24, 69]]);
    const state = await ok(s, 'clocks.get', { clock: clock.id });
    assert.deepEqual(state.keyChanges.map((k) => [k.at, k.root]), [[16, 2]]);
    assert.deepEqual(state.chords.filter((c) => c.at >= 16).map((c) => c.name), ['G', 'A']);
    assert.deepEqual((await ok(s, 'markers.list', {})).markers.map((m) => [m.name, m.seconds]),
      [['Verse', 0], ['Chorus', 4], ['Chorus', 8], ['Outro', 12]]);
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Lifted repeat');

    await ok(s, 'project.undo', {});
    assert.deepEqual(await heard(), [[0, 60], [8, 64], [16, 67]]);

    // A section by its marker, a semitone; unknown markers and steps out of range are refused.
    const verse = (await ok(s, 'markers.list', {})).markers[0];
    const one = await ok(s, 'markers.repeatLifted', { id: verse.id, semitones: 1 });
    assert.equal(one.marker.name, 'Verse');
    assert.equal((await heard())[1][1], 61);
    assert.equal((await s.rpc('markers.repeatLifted', { id: 'm99' })).error?.code, 1001);
    assert.equal((await s.rpc('markers.repeatLifted', { semitones: 7 })).error?.code, -32602);
  }));

test('a bridge opens before the last chorus with chords of the key and a part on every track', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', { template: 'band' });
    const clock = 'A';
    await ok(s, 'clocks.writeChart', { clock, text: 'Verse:\nC | Am | F | G\nChorus:\nF | G | C | C\nChorus:\nF | G | C | G' });
    await ok(s, 'clips.partsFromChords', { clock });
    assert.equal((await s.rpc('markers.addBridge', {})).error?.code, 1004);  // no key to write chords in
    await ok(s, 'clocks.setKey', { clock, root: 0, scale: 'major' });
    const before = (await ok(s, 'project.history', {})).undo.length;

    const done = await ok(s, 'markers.addBridge', {});
    assert.equal(done.marker.name, 'Bridge');
    assert.equal(done.chords, 'vi | vi | IV | IV | ii | ii | V | V');
    assert.equal(done.clips.length, 5, 'drums, bass and three pitched parts');
    assert.ok(done.clips.every((c) => c.clip.start === 32 && c.clip.length === 32));
    // Verse, Chorus, Bridge, Chorus: the last chorus moved eight bars later.
    const outline = (await ok(s, 'markers.outline', { clock })).sections;
    assert.deepEqual(outline.map((x) => [x.name, x.bar, x.bars]), [['Verse', 1, 4], ['Chorus', 5, 4], ['Bridge', 9, 8], ['Chorus', 17, 4]]);
    assert.equal(outline[2].chords, 'Am | Am | F | F | Dm | Dm | G | G');
    assert.equal(outline[3].chords, 'F | G | C | G');
    assert.equal(outline[2].tracks.length, 5);
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Add a bridge');

    await ok(s, 'project.undo', {});
    assert.deepEqual((await ok(s, 'markers.outline', { clock })).sections.map((x) => x.name), ['Verse', 'Chorus', 'Chorus']);

    // Before a marker of one's own choosing, four bars, in a minor key.
    await ok(s, 'clocks.setKey', { clock, root: 9, scale: 'minor' });
    const first = (await ok(s, 'markers.list', {})).markers.find((m) => m.name === 'Chorus');
    const short = await ok(s, 'markers.addBridge', { before: first.id, bars: 4 });
    assert.equal(short.chords, 'VI | VII | iv | V');
    assert.equal(short.marker.seconds, first.seconds);
    assert.equal((await ok(s, 'markers.outline', { clock })).sections[1].chords, 'F | G | Dm | E');
    assert.equal((await s.rpc('markers.addBridge', { before: 'm99' })).error?.code, 1001);
    assert.equal((await s.rpc('markers.addBridge', { bars: 5 })).error?.code, -32602);
  }));

test('a pre-chorus opens before each chorus, with chords that climb and a part on every track', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', { template: 'band' });
    const clock = 'A';
    await ok(s, 'clocks.writeChart', { clock, text: 'Verse:\nC | Am | F | G\nChorus:\nF | G | C | C\nVerse:\nC | Am | F | G\nChorus:\nF | G | C | G\nChorus:\nF | G | C | C' });
    await ok(s, 'clips.partsFromChords', { clock });
    assert.equal((await s.rpc('markers.addPreChorus', {})).error?.code, 1004);  // no key to write chords in
    await ok(s, 'clocks.setKey', { clock, root: 0, scale: 'major' });
    const before = (await ok(s, 'project.history', {})).undo.length;

    const done = await ok(s, 'markers.addPreChorus', {});
    assert.deepEqual(done.markers.map((m) => m.name), ['Pre-chorus', 'Pre-chorus']);
    assert.equal(done.chords, 'ii | IV | V | V');
    assert.equal(done.clips.length, 10, 'drums, bass and three pitched parts in each');
    // Opening bars earlier in the song moves the later clips through seconds and back, which leaves a hair.
    assert.deepEqual([...new Set(done.clips.map((c) => Math.round(c.clip.start * 1e6) / 1e6))], [16, 64]);
    // The chorus that follows a chorus gets none.
    const outline = (await ok(s, 'markers.outline', { clock })).sections;
    assert.deepEqual(outline.map((x) => [x.name, x.bar, x.bars]),
      [['Verse', 1, 4], ['Pre-chorus', 5, 4], ['Chorus', 9, 4], ['Verse', 13, 4], ['Pre-chorus', 17, 4], ['Chorus', 21, 4], ['Chorus', 25, 3]]);  // the parts end with the last chord's bar
    assert.equal(outline[1].chords, 'Dm | F | G | G');
    assert.equal(outline[2].chords, 'F | G | C | C');
    assert.equal(outline[4].tracks.length, 5);
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Add pre-choruses');
    // A second call finds nothing to do.
    assert.equal((await s.rpc('markers.addPreChorus', {})).error?.code, 1004);

    await ok(s, 'project.undo', {});
    const short = await ok(s, 'markers.addPreChorus', { bars: 2, style: 'disco' });
    assert.equal(short.chords, 'IV | V');
    assert.ok(short.clips.some((c) => c.part === 'offbeat'));
    assert.equal((await s.rpc('markers.addPreChorus', { bars: 3 })).error?.code, -32602);
  }));

test("a solo opens before the last chorus over the verse's chords, the lead playing a tune of its own", () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', { template: 'band' });
    const clock = 'A';
    const lead = (await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead', clock })).id;
    await ok(s, 'clocks.writeChart', { clock, text: 'Verse:\nC | Am | F | G\nChorus:\nF | G | C | C\nVerse:\nC | Am | F | G\nChorus:\nF | G | C | G' });
    await ok(s, 'clips.partsFromChords', { clock });
    const before = (await ok(s, 'project.history', {})).undo.length;
    const tune = async (from) => {
      const clips = (await ok(s, 'tracks.get', { track: lead })).clips;
      const heard = [];
      for (const c of clips)
        for (const n of c.notes ?? []) {
          const q = c.start - (c.offset ?? 0) + n.start - from;
          if (q > -1e-6 && q < 16 - 1e-6) heard.push([Math.round(q * 8), n.pitch]);
        }
      return heard.sort((a, b) => a[0] - b[0] || a[1] - b[1]);
    };
    const verse = await tune(0);

    const done = await ok(s, 'markers.addSolo', {});
    assert.equal(done.marker.name, 'Solo');
    assert.equal(done.chords, 'C | Am | F | G');
    assert.deepEqual([...new Set(done.clips.map((c) => Math.round(c.clip.start * 1e6) / 1e6))], [48]);
    const mine = done.clips.find((c) => c.track === lead);
    assert.deepEqual([mine.part, mine.clip.name], ['melody', 'Solo']);
    const outline = (await ok(s, 'markers.outline', { clock })).sections;
    assert.deepEqual(outline.map((x) => [x.name, x.bar, x.bars]),
      [['Verse', 1, 4], ['Chorus', 5, 4], ['Verse', 9, 4], ['Solo', 13, 4], ['Chorus', 17, 4]]);
    assert.equal(outline[3].chords, 'C | Am | F | G');
    assert.equal(outline[4].chords, 'F | G | C | G');
    const solo = await tune(48);
    assert.ok(solo.length > 4);
    assert.notDeepEqual(solo, verse);
    assert.deepEqual(await tune(0), verse);
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Add a solo');

    await ok(s, 'project.undo', {});
    const first = (await ok(s, 'markers.list', {})).markers.find((m) => m.name === 'Chorus');
    const early = await ok(s, 'markers.addSolo', { before: first.id, style: 'disco' });
    assert.ok(early.clips.some((c) => c.part === 'offbeat'));
    assert.equal(Math.round((await ok(s, 'markers.outline', { clock })).sections[1].bar), 5);
    assert.equal((await s.rpc('markers.addSolo', { before: 'nope' })).error?.code, 1001);
  }));

test('a section takes a solo on the lead, and a chart that names a Solo section gets one', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', { template: 'band' });
    const clock = 'A';
    const lead = (await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead', clock })).id;
    const done = await ok(s, 'project.fromChart', { text: 'Verse:\nC | Am | F | G\nChorus:\nF | G | C | C\nSolo:\nC | Am | F | G\nChorus:\nF | G | C | G' });
    assert.ok(done.parts.some((p) => p.track === lead && p.part === 'melody'));
    const heard = async (from) => {
      const out = [];
      for (const c of (await ok(s, 'tracks.get', { track: lead })).clips)
        for (const n of c.notes ?? []) {
          const q = c.start - (c.offset ?? 0) + n.start;
          if (q > c.start - 1e-6 && q < c.start + c.length - 1e-6 && q - from > -1e-6 && q - from < 16 - 1e-6) out.push([Math.round((q - from) * 8), n.pitch]);
        }
      return out.sort((a, b) => a[0] - b[0] || a[1] - b[1]);
    };
    const named = (await ok(s, 'tracks.get', { track: lead })).clips.filter((c) => c.name === 'Solo');
    assert.equal(named.length, 1);
    assert.deepEqual([Math.round(named[0].start), named[0].muted], [32, false]);
    assert.ok(named[0].length > 8 && named[0].length < 16 + 1e-6, 'the finishing touches may stop it short before the last chorus');
    // The verse has the same chords and the stock tune (muted there: the lead sits out a verse); the solo is another one.
    assert.notDeepEqual(await heard(32), await heard(0));
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Song from a chart');

    // By hand on the first chorus, with a tune of the caller's choosing.
    const markers = (await ok(s, 'markers.list', {})).markers;
    const chorus = markers.find((m) => m.name === 'Chorus');
    const before = await heard(16);
    const solo = await ok(s, 'markers.solo', { id: chorus.id, variation: 3 });
    assert.deepEqual([solo.track, solo.clip.name, Math.round(solo.clip.start), solo.marker.name], [lead, 'Solo', 16, 'Chorus']);
    assert.notDeepEqual(await heard(16), before);
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'A solo in this section');
    const piano = (await ok(s, 'tracks.list', {})).tracks.find((t) => t.name === 'Piano').id;
    assert.deepEqual(solo.rests, []);
    const theirs = await ok(s, 'markers.solo', { id: chorus.id, track: piano });
    assert.deepEqual([theirs.track, theirs.rests], [piano, [lead]], 'the lead rests while the piano plays its solo');
    const drums = (await ok(s, 'tracks.list', {})).tracks.find((t) => t.name === 'Drums').id;
    assert.equal((await s.rpc('markers.solo', { id: chorus.id, track: drums })).error?.code, 1004);
    assert.equal((await s.rpc('markers.solo', { id: chorus.id, variation: 9 })).error?.code, -32602);
  }));

test('a typed form in a key gives the pre-chorus and the bridge chords of their own and the solo a tune', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', { template: 'band' });
    const clock = 'A';
    const lead = (await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead', clock })).id;
    await ok(s, 'clocks.writeChart', { clock, text: 'Loop:\nC | Am | F | G' });
    await ok(s, 'clips.partsFromChords', { clock });
    await ok(s, 'clocks.setKey', { clock, root: 0, scale: 'major' });
    const loop = (await ok(s, 'markers.list', {})).markers[0];
    const before = (await ok(s, 'project.history', {})).undo.length;

    const sections = ['Verse', 'Pre-chorus', 'Chorus', 'Bridge', 'Solo', 'Chorus'];
    await ok(s, 'markers.sketchSong', { id: loop.id, sections });
    const outline = (await ok(s, 'markers.outline', { clock })).sections;
    assert.deepEqual(outline.map((x) => [x.name, x.chords]), [
      ['Verse', 'C | Am | F | G'], ['Pre-chorus', 'Dm | F | G | G'], ['Chorus', 'C | Am | F | G'],
      ['Bridge', 'Am | F | Dm | G'], ['Solo', 'C | Am | F | G'], ['Chorus', 'C | Am | F | G'],
    ]);
    const solos = (await ok(s, 'tracks.get', { track: lead })).clips.filter((c) => c.name === 'Solo');
    assert.deepEqual(solos.map((c) => [Math.round(c.start), c.muted]), [[64, false]]);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);
  }));

test("an intro is made of the song's opening bars, the drums and the bass resting", () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', { template: 'band' });
    const clock = 'A';
    await ok(s, 'clocks.writeChart', { clock, text: 'Verse:\nC | Am | F | G\nChorus:\nF | G | C | G' });
    await ok(s, 'clips.partsFromChords', { clock });
    const before = (await ok(s, 'project.history', {})).undo.length;
    const named = Object.fromEntries((await ok(s, 'tracks.list', {})).tracks.map((t) => [t.id, t.name]));

    const done = await ok(s, 'markers.addIntro', { bars: 2 });
    assert.deepEqual([done.marker.name, done.marker.seconds], ['Intro', 0]);
    assert.deepEqual(done.out.map((id) => named[id]), ['Drums', 'Bass']);
    const outline = (await ok(s, 'markers.outline', { clock })).sections;
    assert.deepEqual(outline.map((x) => [x.name, x.bar, x.bars, x.chords]), [
      ['Intro', 1, 2, 'C | Am'], ['Verse', 3, 4, 'C | Am | F | G'], ['Chorus', 7, 4, 'F | G | C | G'],
    ]);
    assert.deepEqual(outline[0].tracks.map((id) => named[id]), ['Guitar', 'Piano', 'Organ']);
    assert.equal(outline[1].tracks.length, 5);
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Add an intro');

    assert.equal((await s.rpc('markers.addIntro', {})).error?.code, 1004, 'it already starts with an intro');
    await ok(s, 'project.undo', {});
    assert.deepEqual((await ok(s, 'markers.list', {})).markers.map((m) => [m.name, m.seconds === 0]), [['Verse', true], ['Chorus', false]]);
    assert.equal((await s.rpc('markers.addIntro', { bars: 0 })).error?.code, -32602);
  }));

test('two tracks trade parts in one section and keep them in the others', () =>
  withServer([], async (s) => {
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: 'a' });
    const guitar = await ok(s, 'tracks.add', { kind: 'midi', name: 'Guitar', clock: 'a' });
    const kit = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Kit', clock: 'a' });
    const one = (pitch) => [{ start: 0, length: 1, pitch }];
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 24, notes: [...one(60), { start: 8, length: 1, pitch: 60 }, { start: 16, length: 1, pitch: 60 }] });
    await ok(s, 'clips.addMidi', { track: guitar.id, start: 8, length: 8, notes: one(72) });
    await ok(s, 'markers.add', { seconds: 0, name: 'Verse' });
    const bridge = await ok(s, 'markers.add', { seconds: 4, name: 'Bridge' });   // quarter 8 at 120 BPM
    await ok(s, 'markers.add', { seconds: 8, name: 'Verse' });

    assert.equal((await s.rpc('markers.swapParts', { id: bridge.id, track: keys.id, with: kit.id })).error?.code, 1004);
    assert.equal((await s.rpc('markers.swapParts', { id: bridge.id, track: keys.id, with: keys.id })).error?.code, 1004);
    assert.equal((await s.rpc('markers.swapParts', { id: 'm99', track: keys.id, with: guitar.id })).error?.code, 1001);

    const traded = await ok(s, 'markers.swapParts', { id: bridge.id, track: keys.id, with: guitar.id });
    assert.equal(traded.clips, 2);
    assert.equal(traded.marker.name, 'Bridge');
    const pitchAt = async (track) => (await ok(s, 'tracks.get', { track })).clips
      .sort((a, b) => a.start - b.start).map((c) => [c.start, c.length, c.notes.find((n) => n.start >= (c.offset ?? 0) - 1e-9 && n.start < (c.offset ?? 0) + c.length)?.pitch]);
    assert.deepEqual(await pitchAt(keys.id), [[0, 8, 60], [8, 8, 72], [16, 8, 60]]);
    assert.deepEqual(await pitchAt(guitar.id), [[8, 8, 60]]);
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Trade parts in a section');
    await ok(s, 'project.undo', {});
    assert.deepEqual(await starts(s, keys.id), [0]);
    assert.deepEqual(await starts(s, guitar.id), [8]);
  }));
