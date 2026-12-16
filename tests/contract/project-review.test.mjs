// project.review: what stands out in the project, as findings with the method that deals with each.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const kinds = (r) => r.findings.map((f) => f.kind);

test('an empty project has nothing to review, and a review changes nothing', () =>
  withServer([], async (s) => {
    const before = (await ok(s, 'project.history', {})).undo.length;
    const r = await ok(s, 'project.review', {});
    assert.deepEqual(r.findings, []);
    assert.equal(r.text, 'Nothing is on the timeline yet.');
    assert.equal((await ok(s, 'project.history', {})).undo.length, before);
  }));

test('silent, muted and empty tracks, and a clock without key or chords', () =>
  withServer([], async (s) => {
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Bass', clock: 'a' });
    await ok(s, 'slots.set', { track: bass.id, slot: 0, kind: '' });
    const notes = [0, 1, 2, 3].map((k) => ({ start: k, length: 1, pitch: 36 + k }));
    await ok(s, 'clips.addMidi', { track: bass.id, start: 0, length: 4, notes });
    await ok(s, 'clips.addMidi', { track: 'drums', start: 0, length: 4, notes: [{ start: 0, length: 4, pitch: 60 }] });
    await ok(s, 'tracks.update', { track: 'drums', muted: true });

    const r = await ok(s, 'project.review', {});
    const by = Object.fromEntries(r.findings.map((f) => [f.kind, f]));
    assert.equal(by.noInstrument.track, bass.id);
    assert.equal(by.noInstrument.method, 'slots.set');
    assert.equal(by.mutedTrack.track, 'drums');
    assert.deepEqual(by.emptyTracks.tracks, ['bells']);
    assert.equal(by.noKey.clock, 'a');
    assert.equal(by.noKey.method, 'clocks.keyFromParts');
    assert.equal(by.noChords.clock, 'a');
    assert.ok(!kinds(r).includes('noSections'), 'one bar needs no markers');
    assert.equal(r.text.split('\n').length, r.findings.length);
    assert.ok(r.text.includes('Bass has notes but no instrument'));
  }));

test('notes outside the key, a song without sections, and sections that are all alike', () =>
  withServer([], async (s) => {
    await ok(s, 'clocks.setKey', { clock: 'a', root: 0, scale: 'major' });
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'C F | G C' });
    const lead = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead', clock: 'a' });
    await ok(s, 'slots.set', { track: lead.id, slot: 0, kind: 'builtin', name: 'synth' });
    // The drums track stays in C major; the lead plays half its notes on black keys.
    const white = Array.from({ length: 32 }, (_, k) => ({ start: k, length: 1, pitch: [60, 62, 64, 65][k % 4] }));
    const mixed = Array.from({ length: 32 }, (_, k) => ({ start: k, length: 1, pitch: k % 2 ? 61 : 60 }));
    await ok(s, 'clips.addMidi', { track: 'drums', start: 0, length: 32, notes: white });
    await ok(s, 'clips.addMidi', { track: lead.id, start: 0, length: 32, notes: mixed });

    let r = await ok(s, 'project.review', {});
    const out = r.findings.filter((f) => f.kind === 'outOfKey');
    assert.equal(out.length, 1);
    assert.equal(out[0].track, lead.id);
    assert.equal(out[0].percent, 50);
    assert.ok(out[0].text.includes('C Major'));
    assert.ok(kinds(r).includes('noSections'));
    assert.ok(!kinds(r).includes('noKey') && !kinds(r).includes('noChords') && !kinds(r).includes('noInstrument'));

    // Three sections, the same two tracks in each.
    await ok(s, 'markers.writeForm', { text: 'Verse 2 | Chorus 2 | Verse 2 | Outro 2', clock: 'a' });
    r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('noSections'));
    assert.ok(kinds(r).includes('sameThroughout'));
    // The names say who could sit out, so the finding points at the tool that reads them.
    assert.equal(r.findings.find((f) => f.kind === 'sameThroughout').method, 'markers.arrangeByName');
    await ok(s, 'markers.writeForm', { text: 'One 2 | Two 2 | Three 2 | Four 2', clock: 'a', replace: true });
    r = await ok(s, 'project.review', {});
    assert.equal(r.findings.find((f) => f.kind === 'sameThroughout').method, 'markers.breakDown');
    await ok(s, 'markers.writeForm', { text: 'Verse 2 | Chorus 2 | Verse 2 | Outro 2', clock: 'a', replace: true });

    // With the lead out of the first verse the sections differ.
    const verse = (await ok(s, 'markers.list', {})).markers.find((m) => m.name === 'Verse');
    await ok(s, 'markers.muteTrack', { id: verse.id, track: lead.id });
    r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('sameThroughout'));
  }));

test('the low end: no bass among three parts, then two parts crowding it', () =>
  withServer([], async (s) => {
    const part = async (name, pitch) => {
      const t = await ok(s, 'tracks.add', { kind: 'midi', name, clock: 'a' });
      const clip = await ok(s, 'clips.addMidi', { track: t.id, start: 0, length: 4, notes: [{ start: 0, length: 4, pitch }] });
      return { track: t.id, clip: clip.id };
    };
    const pad = await part('Pad', 60);
    await part('Keys', 64);
    let r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('noBass'), 'two parts are not yet an arrangement');
    const lead = await part('Lead', 72);
    r = await ok(s, 'project.review', {});
    const none = r.findings.find((f) => f.kind === 'noBass');
    assert.equal(none.clock, 'a');
    assert.equal(none.method, 'clips.fromChords');

    await ok(s, 'clips.foldNotes', { track: pad.track, clip: pad.clip, low: 28, high: 43 });
    r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('noBass') && !kinds(r).includes('lowClash'));

    await ok(s, 'clips.foldNotes', { track: lead.track, clip: lead.clip, low: 28, high: 43 });
    r = await ok(s, 'project.review', {});
    const clash = r.findings.find((f) => f.kind === 'lowClash');
    assert.deepEqual(clash.tracks, [pad.track, lead.track]);
    assert.match(clash.text, /Pad and Lead both play mostly below C3/);
    assert.equal(clash.method, 'clips.foldNotes');
  }));

test('a part whose notes are all hit equally hard is pointed out', () =>
  withServer([], async (s) => {
    const t = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: 'a' });
    const notes = Array.from({ length: 16 }, (_, i) => ({ start: i * 0.5, length: 0.5, pitch: 60 + (i % 5), velocity: 0.8 }));
    const clip = await ok(s, 'clips.addMidi', { track: t.id, start: 0, length: 8, notes: notes.slice(0, 15) });
    let r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('flatDynamics'), 'fifteen notes are too few to tell');
    await ok(s, 'clips.setNotes', { track: t.id, clip: clip.id, notes });
    r = await ok(s, 'project.review', {});
    const flat = r.findings.find((f) => f.kind === 'flatDynamics');
    assert.equal(flat.track, t.id);
    assert.equal(flat.method, 'clips.humanize');
    assert.match(flat.text, /Every note of Keys is played equally hard/);
    // One accent is enough to count as played.
    notes[0].velocity = 1;
    await ok(s, 'clips.setNotes', { track: t.id, clip: clip.id, notes });
    r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('flatDynamics'));
  }));

test('drums that play straight into every section are noticed until a fill leads into one', () =>
  withServer([], async (s) => {
    const kit = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Kit', clock: 'a' });
    const beat = await ok(s, 'clips.addMidi', { track: kit.id, start: 0, length: 48 });
    await ok(s, 'clips.setPattern', { track: kit.id, clip: beat.id, pattern: 'bd*4', cycle: 4 });
    await ok(s, 'markers.writeForm', { text: 'Verse 4 | Chorus 4 | Verse 4', clock: 'a' });
    let r = await ok(s, 'project.review', {});
    const found = r.findings.find((f) => f.kind === 'noFills');
    assert.equal(found.track, kit.id);
    assert.equal(found.method, 'markers.fillBefore');
    assert.ok(found.text.startsWith('Kit plays straight into every section'));

    // The method it names deals with it.
    await ok(s, 'markers.fillBefore', {});
    r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('noFills'));

    // A song with one section change is too short to say.
    await ok(s, 'project.undo', {});
    await ok(s, 'markers.writeForm', { text: 'Verse 4 | Chorus 8', clock: 'a', replace: true });
    const markers = (await ok(s, 'markers.list', {})).markers;
    for (const m of markers.filter((x) => x.name === 'End')) await ok(s, 'markers.remove', { id: m.id });
    r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('noFills'));
  }));

test('a song that just stops is noticed until something closes it', () =>
  withServer([], async (s) => {
    const n = [{ start: 0, length: 1, pitch: 60 }];
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: 'a' });
    await ok(s, 'clips.addMidi', { track: 'drums', start: 0, length: 16, notes: n });
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 16, notes: n });
    let r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('abruptEnd'), 'four bars are a loop, not yet a song');

    await ok(s, 'clips.addMidi', { track: 'drums', start: 16, length: 16, notes: n });
    await ok(s, 'clips.addMidi', { track: keys.id, start: 16, length: 16, notes: n });
    r = await ok(s, 'project.review', {});
    const found = r.findings.find((f) => f.kind === 'abruptEnd');
    assert.equal(found.method, 'clips.addEnding');
    assert.ok(found.text.includes('2 tracks still playing'));

    // A fade to silence closes it, and so does a held last chord.
    await ok(s, 'markers.add', { seconds: 8, name: 'Outro' });
    await ok(s, 'markers.fadeSection', { id: (await ok(s, 'markers.list', {})).markers[0].id });
    r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('abruptEnd'));
    await ok(s, 'project.undo', {});
    r = await ok(s, 'project.review', {});
    assert.ok(kinds(r).includes('abruptEnd'));
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'C | F | G | C' });
    await ok(s, 'clips.addEnding', { clock: 'a' });
    r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('abruptEnd'));
  }));

test('sections that all play equally hard are noticed until their names set the levels', () =>
  withServer([], async (s) => {
    const notes = [];
    for (let i = 0; i < 24; i++) notes.push({ start: i, length: 0.5, pitch: 60 + (i % 3), velocity: 0.8 });
    await ok(s, 'clips.addMidi', { track: 'drums', start: 0, length: 24, notes });
    await ok(s, 'markers.add', { seconds: 0, name: 'A' });
    await ok(s, 'markers.add', { seconds: 4, name: 'B' });
    const third = await ok(s, 'markers.add', { seconds: 8, name: 'C' });
    let r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('evenSections'), 'names that say nothing give no levels to go by');

    const ids = (await ok(s, 'markers.list', {})).markers.map((m) => m.id);
    await ok(s, 'markers.update', { id: ids[0], name: 'Intro' });
    await ok(s, 'markers.update', { id: ids[1], name: 'Verse' });
    await ok(s, 'markers.update', { id: third.id, name: 'Chorus' });
    r = await ok(s, 'project.review', {});
    const found = r.findings.find((f) => f.kind === 'evenSections');
    assert.equal(found.method, 'markers.dynamicsByName');
    assert.ok(r.text.includes(found.text));

    await ok(s, 'markers.dynamicsByName', {});
    r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('evenSections'));
  }));

test('a mix nobody has started is noticed: one level everywhere, everything in the middle', () =>
  withServer([], async (s) => {
    const note = (pitch) => [{ start: 0, length: 1, pitch, velocity: 0.8 }];
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: 'a' });
    const pad = await ok(s, 'tracks.add', { kind: 'midi', name: 'Pad', clock: 'a' });
    for (const id of ['drums', 'bells', keys.id]) await ok(s, 'clips.addMidi', { track: id, start: 0, length: 4, notes: note(64) });
    let r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('evenFaders') && !kinds(r).includes('allCentre'), 'three tracks are not yet a mix');

    await ok(s, 'clips.addMidi', { track: pad.id, start: 0, length: 4, notes: note(67) });
    r = await ok(s, 'project.review', {});
    assert.equal(r.findings.find((f) => f.kind === 'evenFaders').method, 'tracks.roughLevels');
    assert.equal(r.findings.find((f) => f.kind === 'allCentre').method, 'tracks.spreadPans');
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Add clip', 'the review moved nothing');

    await ok(s, 'tracks.roughLevels', {});
    r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('evenFaders') && kinds(r).includes('allCentre'));
    await ok(s, 'tracks.spreadPans', {});
    r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('allCentre'));
  }));

test('a song that starts with every part at once is noticed until it has an intro', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', { template: 'band' });
    const clock = 'A';
    await ok(s, 'clocks.writeChart', { clock, text: 'Verse:\nC | Am | F | G\nChorus:\nF | G | C | G' });
    await ok(s, 'clips.partsFromChords', { clock });
    let r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('abruptStart'), 'eight bars are not yet a song');

    await ok(s, 'project.new', { template: 'band' });
    await ok(s, 'clocks.writeChart', { clock, text: 'Verse:\nC | Am | F | G\nChorus:\nF | G | C | G\nVerse:\nC | Am | F | G\nChorus:\nF | G | C | G' });
    await ok(s, 'clips.partsFromChords', { clock });
    r = await ok(s, 'project.review', {});
    const found = r.findings.find((f) => f.kind === 'abruptStart');
    assert.equal(found.method, 'markers.addIntro');
    assert.ok(found.text.includes('all 5 parts'));

    await ok(s, 'markers.addIntro', {});
    r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('abruptStart'));
  }));

test('a verse that repeats the first note for note is noticed until the sections are set apart', () =>
  withServer([], async (s) => {
    await ok(s, 'project.new', { template: 'band' });
    const clock = 'A';
    await ok(s, 'clocks.writeChart', { clock, text: 'Verse:\nC | Am | F | G\nChorus:\nF | G | C | G\nVerse 2:\nC | Am | F | G\nChorus:\nF | G | C | G' });
    await ok(s, 'clips.partsFromChords', { clock });
    let r = await ok(s, 'project.review', {});
    const found = r.findings.find((f) => f.kind === 'sameVerses');
    assert.equal(found.method, 'markers.varyByName');
    assert.equal(found.marker, (await ok(s, 'markers.list', {})).markers[2].id);
    assert.ok(found.text.startsWith('Verse 2 plays note for note'));

    await ok(s, 'markers.varyByName', {});
    r = await ok(s, 'project.review', {});
    assert.ok(!kinds(r).includes('sameVerses'));
  }));

test('chords and a bass with nothing to sing are noticed until a part moves a note at a time or something is recorded', () =>
  withServer([], async (s) => {
    const add = async (name) => (await ok(s, 'tracks.add', { kind: 'midi', name, clock: 'a' })).id;
    const [keys, pad, bass] = [await add('Keys'), await add('Pad'), await add('Bass')];
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'C | F | G | C' });
    await ok(s, 'clips.fromChords', { track: keys, part: 'chords' });
    await ok(s, 'clips.fromChords', { track: pad, part: 'line' });
    await ok(s, 'clips.fromChords', { track: bass, part: 'bass' });
    let r = await ok(s, 'project.review', {});
    const none = r.findings.find((f) => f.kind === 'noTune');
    assert.equal(none?.clock, 'a');
    assert.equal(none.method, 'clips.fromChords');
    assert.match(r.text, /tune/);

    const lead = await add('Lead');
    await ok(s, 'clips.fromChords', { track: lead, part: 'melody' });
    r = await ok(s, 'project.review', {});
    assert.ok(!r.findings.some((f) => f.kind === 'noTune'));
  }));

test('a chorus on the verse\'s chords is pointed out, and other chords for it clear the finding', () =>
  withServer([], async (s) => {
    const kind = async () => (await ok(s, 'project.review', {})).findings.find((f) => f.kind === 'sameChords');
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: 'a' });
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 32, notes: [{ start: 0, length: 1, pitch: 60, velocity: 0.8 }] });
    await ok(s, 'clocks.setKey', { clock: 'a', root: 0, scale: 'major' });
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'C | G | Am | F | C | G | Am | F' });
    await ok(s, 'markers.add', { seconds: 0, name: 'Verse' });
    assert.equal(await kind(), undefined);   // no chorus yet
    const chorus = await ok(s, 'markers.add', { seconds: 8, name: 'Chorus' });
    const found = await kind();
    assert.equal(found.marker, chorus.id);
    assert.equal(found.method, 'markers.setChords');
    assert.equal(found.text, 'Chorus has the same chords as Verse, bar for bar.');
    await ok(s, 'markers.setChords', { id: chorus.id, chords: 'IV | I | V | vi' });
    assert.equal(await kind(), undefined);
    // One chord throughout is a vamp, not a missed chance.
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'C | C | C | C | C | C | C | C' });
    assert.equal(await kind(), undefined);
  }));

test('verses and choruses with nothing else between them: a bridge is suggested, and adding one clears it', () =>
  withServer([], async (s) => {
    const kind = async () => (await ok(s, 'project.review', {})).findings.find((f) => f.kind === 'noBridge');
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: 'a' });
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 32, notes: [{ start: 0, length: 1, pitch: 60, velocity: 0.8 }] });
    await ok(s, 'clocks.writeChords', { clock: 'a', text: 'C | G | Am | F | F | G | C | C' });
    // Clock a is 120 BPM in 4/4: a section of two bars every four seconds.
    const ids = [];
    for (const [i, name] of ['Verse', 'Chorus', 'Verse 2', 'Chorus'].entries()) ids.push((await ok(s, 'markers.add', { seconds: i * 4, name })).id);
    assert.equal(await kind(), undefined);   // no key yet, so no bridge could be written
    await ok(s, 'clocks.setKey', { clock: 'a', root: 0, scale: 'major' });
    const found = await kind();
    assert.equal(found.marker, ids[3]);
    assert.equal(found.method, 'markers.addBridge');
    assert.equal(found.text, 'The song has 2 verses and 2 choruses and no bridge, break or solo between them.');
    await ok(s, 'markers.addBridge', { bars: 4 });
    assert.equal(await kind(), undefined);
  }));

test('three parts on the default instrument are named, and instruments by name deals with it', () =>
  withServer([], async (s) => {
    const ids = [];
    for (const name of ['Bass', 'Piano', 'Lead']) {
      const t = await ok(s, 'tracks.add', { kind: 'midi', name, clock: 'a' });
      ids.push(t.id);
      await ok(s, 'clips.addMidi', { track: t.id, start: 0, length: 4, notes: [{ start: 0, length: 1, pitch: 60, velocity: 0.8 }] });
      if (ids.length === 2) assert.equal((await ok(s, 'project.review', {})).findings.find((f) => f.kind === 'sameSound'), undefined);
    }
    const found = (await ok(s, 'project.review', {})).findings.find((f) => f.kind === 'sameSound');
    assert.deepEqual(found.tracks, ids);
    assert.equal(found.method, 'tracks.instrumentsByName');
    assert.match(found.text, /^Bass, Piano and Lead all play/);
    // Where this build can load the instruments, the method clears the finding.
    if ((await ok(s, 'session.hello', {})).capabilities.includes('faust')) {
      assert.equal((await ok(s, 'tracks.instrumentsByName', {})).tracks.filter((t) => ids.includes(t.id)).length, 3);
      assert.equal((await ok(s, 'project.review', {})).findings.find((f) => f.kind === 'sameSound'), undefined);
    }
  }));

test('a stock beat under a bar counted another way is noticed', () =>
  withServer([], async (s) => {
    const kit = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Kit', clock: 'a' });
    const beat = await ok(s, 'clips.addMidi', { track: kit.id, start: 0, length: 16 });
    await ok(s, 'clips.setPattern', { track: kit.id, clip: beat.id, pattern: 'bd ~ [bd bd] ~, ~ sn ~ sn, hh*8', cycle: 4 });
    assert.ok(!kinds(await ok(s, 'project.review', {})).includes('beatOffMeter'));

    // The meter changes under the song: the Backbeat is now squeezed into bars of 6/8.
    await ok(s, 'clocks.setMeter', { clock: 'a', numerator: 6, denominator: 8 });
    let r = await ok(s, 'project.review', {});
    const found = r.findings.find((f) => f.kind === 'beatOffMeter');
    assert.equal(found.track, kit.id);
    assert.equal(found.clip, beat.id);
    assert.equal(found.method, 'clips.setPattern');
    assert.equal(found.text, 'Kit plays Backbeat, a beat counted in four, in a bar of 6/8.');

    // The beat written for 6/8 settles it; a beat of one's own is never judged.
    await ok(s, 'clips.setPattern', { track: kit.id, clip: beat.id, pattern: 'bd ~ ~ sd ~ ~, hh*6', cycle: 3 });
    assert.ok(!kinds(await ok(s, 'project.review', {})).includes('beatOffMeter'));
    await ok(s, 'clocks.setMeter', { clock: 'a', numerator: 4, denominator: 4 });
    r = await ok(s, 'project.review', {});
    assert.equal(r.findings.find((f) => f.kind === 'beatOffMeter').text, 'Kit plays Six eight, a beat counted in six eighths, in a bar of 4/4.');
    await ok(s, 'clips.setPattern', { track: kit.id, clip: beat.id, pattern: 'bd*3 sn', cycle: 4 });
    assert.ok(!kinds(await ok(s, 'project.review', {})).includes('beatOffMeter'));
  }));
