// markers.muteTrack: one track silent over one section.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const pieces = async (s, track) =>
  (await ok(s, 'tracks.get', { track })).clips.map((c) => [c.start, c.length, c.muted]).sort((a, b) => a[0] - b[0]);

test('a track is muted over a section, the rest of it plays, and it comes back', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const drums = await ok(s, 'tracks.add', { kind: 'midi', name: 'Drums', clock: clock.id });
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    await ok(s, 'clips.addMidi', { track: drums.id, start: 0, length: 24 });  // 0 to 12 s
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 24 });
    await ok(s, 'markers.add', { seconds: 0, name: 'Intro' });
    const verse = await ok(s, 'markers.add', { seconds: 4, name: 'Verse' });
    await ok(s, 'markers.add', { seconds: 8, name: 'Chorus' });

    const muted = await ok(s, 'markers.muteTrack', { id: verse.id, track: drums.id });
    assert.equal(muted.clips, 1);
    assert.equal(muted.marker.name, 'Verse');
    assert.deepEqual(await pieces(s, drums.id), [[0, 8, false], [8, 8, true], [16, 8, false]]);
    assert.equal((await pieces(s, keys.id)).length, 1);
    assert.equal((await ok(s, 'markers.muteTrack', { id: verse.id, track: drums.id })).clips, 0);

    assert.equal((await ok(s, 'markers.muteTrack', { id: verse.id, track: drums.id, muted: false })).clips, 1);
    assert.deepEqual((await pieces(s, drums.id)).map((p) => p[2]), [false, false, false]);
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    assert.equal((await pieces(s, drums.id)).length, 1);

    assert.equal((await s.rpc('markers.muteTrack', { id: 'm99', track: drums.id })).error?.code, 1001);
    assert.equal((await s.rpc('markers.muteTrack', { id: verse.id, track: 'nothing' })).error?.code, 1001);
  }));

test('a section is thinned to its drums, to drums and bass, and brought back', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const kit = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Kit', clock: clock.id });
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Low', clock: clock.id });
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    const n = (pitch) => [{ start: 0, length: 1, pitch }];
    await ok(s, 'clips.addMidi', { track: kit.id, start: 0, length: 24, notes: n(36) });  // 0 to 12 s
    await ok(s, 'clips.addMidi', { track: bass.id, start: 0, length: 24, notes: n(36) });
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 24, notes: n(64) });
    await ok(s, 'markers.add', { seconds: 0, name: 'Intro' });
    const verse = await ok(s, 'markers.add', { seconds: 4, name: 'Verse' });
    await ok(s, 'markers.add', { seconds: 8, name: 'Chorus' });
    const middle = async (track) => (await pieces(s, track)).find((p) => p[0] === 8)?.[2] ?? false;
    const before = (await ok(s, 'project.history', {})).undo.length;

    assert.equal((await ok(s, 'markers.breakDown', { id: verse.id, keep: 'drums' })).clips, 2);
    assert.deepEqual([await middle(kit.id), await middle(bass.id), await middle(keys.id)], [false, true, true]);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);
    assert.equal((await ok(s, 'markers.breakDown', { id: verse.id, keep: 'drums' })).clips, 0);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);

    assert.equal((await ok(s, 'markers.breakDown', { id: verse.id, keep: 'rhythm' })).clips, 1);
    assert.deepEqual([await middle(kit.id), await middle(bass.id), await middle(keys.id)], [false, false, true]);
    assert.equal((await ok(s, 'markers.breakDown', { id: verse.id, keep: 'noDrums' })).clips, 2);
    assert.deepEqual([await middle(kit.id), await middle(bass.id), await middle(keys.id)], [true, false, false]);
    assert.equal((await ok(s, 'markers.breakDown', { id: verse.id, keep: 'all' })).clips, 1);
    assert.deepEqual([await middle(kit.id), await middle(bass.id), await middle(keys.id)], [false, false, false]);
    assert.deepEqual((await pieces(s, keys.id)).map((p) => p[0]), [0, 8, 16]);  // the rest of the song plays on

    await ok(s, 'tracks.remove', { track: kit.id });
    const refused = await s.rpc('markers.breakDown', { id: verse.id, keep: 'drums' });
    assert.equal(refused.error?.code, 1004);
    assert.match(refused.error.message, /drum/);
    assert.equal((await s.rpc('markers.breakDown', { id: verse.id, keep: 'some' })).error?.code, -32602);
    assert.equal((await s.rpc('markers.breakDown', { id: 'm99', keep: 'all' })).error?.code, 1001);
  }));

test("a section's drums go to half time and double time", () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const kit = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Kit', clock: clock.id });
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    const beat = Array.from({ length: 24 }, (_, q) => ({ start: q, length: 0.25, pitch: q % 2 ? 38 : 36 }));
    await ok(s, 'clips.addMidi', { track: kit.id, start: 0, length: 24, notes: beat });  // 0 to 12 s
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 24, notes: [{ start: 0, length: 24, pitch: 60 }] });
    await ok(s, 'markers.add', { seconds: 0, name: 'Intro' });
    const verse = await ok(s, 'markers.add', { seconds: 4, name: 'Verse' });
    await ok(s, 'markers.add', { seconds: 8, name: 'Chorus' });
    // The verse is quarters 8 to 16.
    const heard = async () => {
      const c = (await ok(s, 'tracks.get', { track: kit.id })).clips.find((x) => x.start === 8 && x.length === 8);
      const offset = c.offset ?? 0;
      return c.notes.filter((n) => n.start >= offset && n.start < offset + c.length).map((n) => `${n.start - offset}:${n.pitch}`);
    };
    const before = (await ok(s, 'project.history', {})).undo.length;

    assert.equal((await ok(s, 'markers.drumFeel', { id: verse.id })).clips, 1);
    assert.deepEqual(await heard(), ['0:36', '2:38', '4:36', '6:38']);
    assert.equal((await ok(s, 'tracks.get', { track: keys.id })).clips.length, 1, 'the other parts are not cut');
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Half-time drums');
    await ok(s, 'project.undo', {});

    assert.equal((await ok(s, 'markers.drumFeel', { id: verse.id, feel: 'double' })).clips, 1);
    assert.equal((await heard()).length, 16);
    assert.deepEqual((await heard()).slice(0, 3), ['0:36', '0.5:38', '1:36']);
    await ok(s, 'project.undo', {});

    // Simple: hats added over the verse go again, the kick and snare stay; a second call finds nothing to do.
    const hats = Array.from({ length: 16 }, (_, e) => ({ start: e / 2, length: 0.25, pitch: 42 }));
    const top = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Top', clock: clock.id });
    await ok(s, 'clips.addMidi', { track: top.id, start: 8, length: 8, notes: [...hats, { start: 0, length: 0.25, pitch: 36 }] });
    const steps = (await ok(s, 'project.history', {})).undo.length;
    assert.equal((await ok(s, 'markers.drumFeel', { id: verse.id, feel: 'simple' })).clips, 1);
    assert.deepEqual((await ok(s, 'tracks.get', { track: top.id })).clips[0].notes.map((n) => n.pitch), [36]);
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Simpler drums');
    assert.equal((await ok(s, 'markers.drumFeel', { id: verse.id, feel: 'simple' })).clips, 0);
    assert.equal((await ok(s, 'project.history', {})).undo.length, steps + 1);
    // Ride: the hats of another clip move to the ride cymbal, the kick stays, and a second call finds no hats.
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'markers.drumFeel', { id: verse.id, feel: 'ride' })).clips, 1);
    const pitches = (await ok(s, 'tracks.get', { track: top.id })).clips[0].notes.map((n) => n.pitch);
    assert.deepEqual([...new Set(pitches)].sort(), [36, 51]);
    assert.equal(pitches.length, 17);
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Ride cymbal');
    assert.equal((await ok(s, 'markers.drumFeel', { id: verse.id, feel: 'ride' })).clips, 0);
    await ok(s, 'tracks.remove', { track: top.id });

    assert.equal((await s.rpc('markers.drumFeel', { id: 'nothing' })).error?.code, 1001);
    assert.equal((await s.rpc('markers.drumFeel', { id: verse.id, feel: 'triple' })).error?.code, -32602);
    await ok(s, 'tracks.remove', { track: kit.id });
    assert.equal((await s.rpc('markers.drumFeel', { id: verse.id })).error?.code, 1004, 'no drums there');
  }));

test("a section's tracks come in one by one, or leave one by one", () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    const low = await ok(s, 'tracks.add', { kind: 'midi', name: 'Low', clock: clock.id });
    const kit = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Kit', clock: clock.id });
    const n = (pitch) => [{ start: 0, length: 1, pitch }];
    // Six bars: quarters 0 to 24, which is 0 to 12 seconds.
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 24, notes: n(64) });
    await ok(s, 'clips.addMidi', { track: low.id, start: 0, length: 24, notes: n(36) });
    await ok(s, 'clips.addMidi', { track: kit.id, start: 0, length: 24, notes: n(36) });
    const intro = await ok(s, 'markers.add', { seconds: 0, name: 'Intro' });
    const before = (await ok(s, 'project.history', {})).undo.length;

    // The kit from the start, the bass after two bars, the keys after four.
    assert.equal((await ok(s, 'markers.stagger', { id: intro.id })).clips, 2);
    assert.deepEqual(await pieces(s, kit.id), [[0, 24, false]]);
    assert.deepEqual(await pieces(s, low.id), [[0, 8, true], [8, 16, false]]);
    assert.deepEqual(await pieces(s, keys.id), [[0, 16, true], [16, 8, false]]);
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Bring the tracks in');
    // Every part comes back with markers.breakDown.
    await ok(s, 'markers.breakDown', { id: intro.id, keep: 'all' });
    assert.ok((await pieces(s, keys.id)).every((p) => !p[2]));
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});

    // Out: the keys leave first, the bass next, the kit plays to the end.
    assert.equal((await ok(s, 'markers.stagger', { id: intro.id, direction: 'out' })).clips, 2);
    assert.deepEqual(await pieces(s, keys.id), [[0, 8, false], [8, 16, true]]);
    assert.deepEqual(await pieces(s, low.id), [[0, 16, false], [16, 8, true]]);
    assert.deepEqual(await pieces(s, kit.id), [[0, 24, false]]);
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Take the tracks out');
    await ok(s, 'project.undo', {});

    assert.equal((await s.rpc('markers.stagger', { id: 'nothing' })).error?.code, 1001);
    assert.equal((await s.rpc('markers.stagger', { id: intro.id, direction: 'sideways' })).error?.code, -32602);
    await ok(s, 'tracks.remove', { track: keys.id });
    await ok(s, 'tracks.remove', { track: low.id });
    assert.equal((await s.rpc('markers.stagger', { id: intro.id })).error?.code, 1004, 'one track is nothing to stagger');
  }));

test('parts sit out by what the sections are called', () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const held = (pitch) => [{ start: 0, length: 4, pitch, velocity: 0.8 }];
    const add = async (name, pitch) => {
      const track = await ok(s, 'tracks.add', { kind: 'midi', name, clock: clock.id });
      await ok(s, 'clips.addMidi', { track: track.id, start: 0, length: 24, notes: held(pitch) });  // 0 to 12 s
      return track.id;
    };
    const bass = await add('Bass', 36);
    const keys = await add('Keys', 60);
    const lead = await add('Lead', 79);

    // Without named sections there is nothing to go by.
    assert.equal((await s.rpc('markers.arrangeByName', {})).error?.code, 1004);

    const intro = await ok(s, 'markers.add', { seconds: 0, name: 'Intro' });
    const verse = await ok(s, 'markers.add', { seconds: 4, name: 'Verse 1' });
    await ok(s, 'markers.add', { seconds: 8, name: 'Chorus' });

    const done = await ok(s, 'markers.arrangeByName', {});
    assert.equal(done.clips, 2);
    assert.deepEqual(done.sections, [
      { marker: intro.id, name: 'Intro', out: [bass] },
      { marker: verse.id, name: 'Verse 1', out: [lead] },
    ]);
    assert.deepEqual(await pieces(s, bass), [[0, 8, true], [8, 16, false]]);
    assert.deepEqual(await pieces(s, lead), [[0, 8, false], [8, 8, true], [16, 8, false]]);
    assert.equal((await pieces(s, keys)).length, 1);

    // A second run finds the parts already out and changes nothing.
    const again = await ok(s, 'markers.arrangeByName', {});
    assert.equal(again.clips, 0);
    assert.deepEqual(again.sections, []);

    // One undo step brings everything back.
    await ok(s, 'project.undo', {});
    assert.equal((await pieces(s, bass)).length, 1);
    assert.equal((await pieces(s, lead)).length, 1);
  }));

test('dynamics by section name set the verse and the intro under the chorus', () =>
  withServer([], async (s) => {
    assert.equal((await s.rpc('markers.dynamicsByName', {})).error?.code, 1004);  // no sections
    const notes = [];
    for (let i = 0; i < 24; i++) notes.push({ start: i, length: 0.5, pitch: 60, velocity: 0.8 });
    const clip = await ok(s, 'clips.addMidi', { track: 'drums', start: 0, length: 24, notes });
    await ok(s, 'markers.add', { seconds: 0, name: 'Intro' });
    await ok(s, 'markers.add', { seconds: 4, name: 'Verse 1' });    // quarter 8 at 120 BPM
    const solo = await ok(s, 'markers.add', { seconds: 8, name: 'Solo' });  // quarter 16: a name without a level
    assert.equal(clip.notes.length, 24);

    const done = await ok(s, 'markers.dynamicsByName', {});
    assert.equal(done.notes, 16);
    assert.deepEqual(done.sections.map((x) => [x.name, Math.round(x.gain * 100)]), [['Intro', 75], ['Verse 1', 82]]);
    const heard = [];
    for (const c of (await ok(s, 'tracks.get', { track: 'drums' })).clips)
      for (const n of c.notes) {
        const offset = c.offset ?? 0;
        if (n.start >= offset - 1e-6 && n.start < offset + c.length - 1e-6) heard.push([c.start + n.start - offset, n.velocity]);
      }
    heard.sort((a, b) => a[0] - b[0]);
    assert.equal(heard.length, 24);
    assert.ok(Math.abs(heard[0][1] - 0.6) < 1e-6);
    assert.ok(Math.abs(heard[8][1] - 0.656) < 1e-6);
    assert.ok(Math.abs(heard[16][1] - 0.8) < 1e-6);

    // Already shaped: nothing changes and there is no second undo step.
    assert.deepEqual(await ok(s, 'markers.dynamicsByName', {}), { notes: 0, sections: [] });
    await ok(s, 'project.undo', {});
    const back = (await ok(s, 'tracks.get', { track: 'drums' })).clips;
    assert.ok(back.every((c) => c.notes.every((n) => Math.abs(n.velocity - 0.8) < 1e-6)));

    // Without a section at full level that has notes there is nothing to measure against.
    await ok(s, 'markers.update', { id: solo.id, name: 'Outro' });
    assert.equal((await s.rpc('markers.dynamicsByName', {})).error?.code, 1004);
  }));

test("a section's parts are doubled an octave up", () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Bass', clock: clock.id });
    const kit = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Kit', clock: clock.id });
    const bars = [0, 4, 8, 12];
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 16, notes: bars.flatMap((q) => [60, 67].map((pitch) => ({ start: q, length: 4, pitch, velocity: 0.5 }))) });
    await ok(s, 'clips.addMidi', { track: bass.id, start: 0, length: 16, notes: bars.map((q) => ({ start: q, length: 4, pitch: 36 })) });
    await ok(s, 'clips.addMidi', { track: kit.id, start: 0, length: 16, notes: bars.map((q) => ({ start: q, length: 0.25, pitch: 36 })) });
    await ok(s, 'markers.add', { seconds: 0, name: 'Verse' });
    const chorus = await ok(s, 'markers.add', { seconds: 4, name: 'Chorus' });   // quarter 8
    const steps = (await ok(s, 'project.history', {})).undo.length;

    const made = await ok(s, 'markers.doubleOctave', { id: chorus.id });
    assert.equal(made.notes, 4);
    assert.equal(made.marker.name, 'Chorus');
    const clips = (await ok(s, 'tracks.get', { track: keys.id })).clips.sort((a, b) => a.start - b.start);
    assert.deepEqual(clips.map((c) => [c.start, c.length]), [[0, 8], [8, 8]]);
    const heard = (c) => c.notes.filter((n) => n.start >= (c.offset ?? 0) && n.start < (c.offset ?? 0) + c.length);
    assert.deepEqual(heard(clips[0]).map((n) => n.pitch).sort(), [60, 60, 67, 67]);
    assert.deepEqual(heard(clips[1]).map((n) => n.pitch).sort((a, b) => a - b), [60, 60, 67, 67, 72, 72, 79, 79]);
    assert.ok(heard(clips[1]).filter((n) => n.pitch > 70).every((n) => Math.abs(n.velocity - 0.4) < 1e-6));
    assert.equal((await ok(s, 'tracks.get', { track: bass.id })).clips.length, 1, 'the bass stays single');
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Octave doubling');

    assert.equal((await ok(s, 'markers.doubleOctave', { id: chorus.id })).notes, 0);
    assert.equal((await ok(s, 'project.history', {})).undo.length, steps + 1);
    assert.equal((await ok(s, 'markers.doubleOctave', { id: chorus.id, tracks: [bass.id] })).notes, 2);
    assert.equal((await s.rpc('markers.doubleOctave', { id: chorus.id, tracks: [kit.id] })).error?.code, 1004);
    assert.equal((await s.rpc('markers.doubleOctave', { id: 'm99' })).error?.code, 1001);
  }));

test("a section's chords are played in another shape", () =>
  withServer([], async (s) => {
    const clock = await ok(s, 'clocks.add', { bpm: 120 });
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: clock.id });
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Bass', clock: clock.id });
    const kit = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Kit', clock: clock.id });
    const bars = [0, 4, 8, 12];
    await ok(s, 'clips.addMidi', { track: keys.id, start: 0, length: 16, notes: bars.flatMap((q) => [60, 64, 67].map((pitch) => ({ start: q, length: 4, pitch }))) });
    await ok(s, 'clips.addMidi', { track: bass.id, start: 0, length: 16, notes: bars.map((q) => ({ start: q, length: 4, pitch: 36 })) });
    await ok(s, 'markers.add', { seconds: 0, name: 'Verse' });
    const second = await ok(s, 'markers.add', { seconds: 4, name: 'Verse' });   // quarter 8
    const steps = (await ok(s, 'project.history', {})).undo.length;
    const heard = async () => {
      const clips = (await ok(s, 'tracks.get', { track: keys.id })).clips.sort((a, b) => a.start - b.start);
      return clips.map((c) => [...new Set(c.notes.filter((n) => n.start >= (c.offset ?? 0) && n.start < (c.offset ?? 0) + c.length).map((n) => n.pitch))].sort((a, b) => a - b));
    };

    const up = await ok(s, 'markers.turnChords', { id: second.id });
    assert.equal(up.notes, 2);
    assert.equal(up.marker.name, 'Verse');
    assert.deepEqual(await heard(), [[60, 64, 67], [64, 67, 72]]);
    assert.equal((await ok(s, 'tracks.get', { track: bass.id })).clips.length, 1, 'single notes are left');
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Section voicings');
    await ok(s, 'markers.turnChords', { id: second.id, direction: 'down' });
    assert.deepEqual(await heard(), [[60, 64, 67], [60, 64, 67]]);
    await ok(s, 'markers.turnChords', { id: second.id, direction: 'open', tracks: [keys.id] });
    assert.deepEqual(await heard(), [[60, 64, 67], [52, 60, 67]]);

    const before = (await ok(s, 'project.history', {})).undo.length;
    assert.equal((await ok(s, 'markers.turnChords', { id: second.id, tracks: [bass.id] })).notes, 0);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before);
    assert.ok(before > steps);
    assert.equal((await s.rpc('markers.turnChords', { id: second.id, tracks: [kit.id] })).error?.code, 1004);
    assert.equal((await s.rpc('markers.turnChords', { id: second.id, direction: 'sideways' })).error?.code, -32602);
    assert.equal((await s.rpc('markers.turnChords', { id: 'm99' })).error?.code, 1001);
  }));
