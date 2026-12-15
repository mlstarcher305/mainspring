// tracks.transpose over the API: every note on one track moves, and nothing else does.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const note = (start, pitch) => ({ start, length: 1, pitch, velocity: 0.8 });
const pitches = (clip) => clip.notes.map((n) => n.pitch);

test('a track moves an octave down in one undo step and the other tracks stay', () =>
  withServer([], async (s) => {
    const lead = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead' });
    const other = await ok(s, 'tracks.add', { kind: 'midi', name: 'Other' });
    const a = await ok(s, 'clips.addMidi', { track: lead.id, start: 0, length: 4, notes: [note(0, 72), note(1, 76)] });
    const b = await ok(s, 'clips.addMidi', { track: lead.id, start: 4, length: 4, notes: [note(0, 79)] });
    // A linked copy of the first clip on the track itself, and one on the other track.
    const twin = await ok(s, 'clips.duplicate', { track: lead.id, clip: a.id, start: 8 });
    await ok(s, 'clips.link', { clips: [{ track: lead.id, clip: a.id }, { track: lead.id, clip: twin.id }] });
    const far = await ok(s, 'clips.duplicate', { track: lead.id, clip: b.id, start: 12 });
    const kept = await ok(s, 'clips.addMidi', { track: other.id, start: 0, length: 4, notes: [note(0, 60)] });
    await ok(s, 'clocks.writeChords', { clock: lead.clock, text: 'C F' });
    const before = (await ok(s, 'project.history', {})).undo.length;

    const moved = await ok(s, 'tracks.transpose', { track: lead.id, semitones: -12 });
    const byId = Object.fromEntries(moved.track.clips.map((c) => [c.id, c]));
    assert.deepEqual(pitches(byId[a.id]), [60, 64]);
    assert.deepEqual(pitches(byId[b.id]), [67]);
    assert.deepEqual(pitches(byId[twin.id]), [60, 64], 'a linked copy moves once, with its twin');
    assert.deepEqual(pitches(byId[far.id]), [67]);
    assert.equal(moved.clips, 3, 'the linked pair counts once');
    assert.deepEqual(pitches((await ok(s, 'tracks.get', { track: other.id })).clips[0]), [60]);
    assert.equal((await ok(s, 'clocks.get', { clock: lead.clock })).chords[0].name, 'C', 'the chords stay');
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Transpose track');
    await ok(s, 'project.undo', {});
    assert.deepEqual(pitches((await ok(s, 'tracks.get', { track: lead.id })).clips.find((c) => c.id === a.id)), [72, 76]);
    assert.ok(kept.id);

    // Refused: nothing to move, a drum track, no move at all.
    assert.equal((await s.rpc('tracks.transpose', { track: other.id, semitones: 0 })).error?.code, 1004);
    const empty = await ok(s, 'tracks.add', { kind: 'midi', name: 'Empty' });
    assert.equal((await s.rpc('tracks.transpose', { track: empty.id, semitones: 12 })).error?.code, 1004);
    await ok(s, 'slots.set', { track: other.id, slot: 0, kind: 'drums', code: 'boom' });
    assert.equal((await s.rpc('tracks.transpose', { track: other.id, semitones: 12 })).error?.code, 1004);
    assert.equal((await s.rpc('tracks.transpose', { track: 'nothing', semitones: 12 })).error?.code, 1001);
  }));

test('a clip linked to one on another track is unlinked, so the other track stays', () =>
  withServer([], async (s) => {
    const lead = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead' });
    const other = await ok(s, 'tracks.add', { kind: 'midi', name: 'Other' });
    const mine = await ok(s, 'clips.addMidi', { track: lead.id, start: 0, length: 4, notes: [note(0, 60), note(2, 67)] });
    const theirs = await ok(s, 'clips.addMidi', { track: other.id, start: 0, length: 4, notes: [note(0, 60), note(2, 67)] });
    await ok(s, 'clips.link', { clips: [{ track: lead.id, clip: mine.id }, { track: other.id, clip: theirs.id }] });
    const moved = await ok(s, 'tracks.transpose', { track: lead.id, semitones: 12 });
    assert.equal(moved.clips, 1);
    assert.deepEqual(pitches(moved.track.clips[0]), [72, 79]);
    assert.deepEqual(pitches((await ok(s, 'tracks.get', { track: other.id })).clips[0]), [60, 67]);
  }));

test('two tracks trade their parts and trade them back', () =>
  withServer([], async (s) => {
    const keys = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys', clock: 'a' });
    const bass = await ok(s, 'tracks.add', { kind: 'midi', name: 'Bass', clock: 'a' });
    const line = await ok(s, 'clips.addMidi', { track: bass.id, start: 0, length: 4, notes: [{ start: 0, length: 1, pitch: 36 }] });
    const chords = await ok(s, 'clips.addMidi', { track: keys.id, start: 4, length: 4, notes: [{ start: 0, length: 4, pitch: 64 }] });
    const before = (await ok(s, 'project.history', {})).undo.length;

    const r = await ok(s, 'tracks.swapClips', { track: keys.id, with: bass.id });
    assert.equal(r.clips, 2);
    assert.deepEqual(r.tracks.map((t) => t.id), [keys.id, bass.id]);
    assert.deepEqual(r.tracks[0].clips.map((c) => [c.id, c.start]), [[line.id, 0]]);
    assert.deepEqual(r.tracks[1].clips.map((c) => [c.id, c.start]), [[chords.id, 4]]);
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Trade parts');
    await ok(s, 'project.undo', {});
    assert.deepEqual((await ok(s, 'tracks.get', { track: bass.id })).clips.map((c) => c.id), [line.id]);

    assert.equal((await s.rpc('tracks.swapClips', { track: keys.id, with: keys.id })).error?.code, 1004);
    assert.equal((await s.rpc('tracks.swapClips', { track: keys.id, with: 'bells' })).error?.code, 1004, 'another clock');
    assert.equal((await s.rpc('tracks.swapClips', { track: keys.id, with: 'nothing' })).error?.code, 1001);
    const kit = await ok(s, 'tracks.add', { kind: 'trigger', name: 'Kit', clock: 'a' });
    assert.equal((await s.rpc('tracks.swapClips', { track: keys.id, with: kit.id })).error?.code, 1004, 'drums and notes');
  }));
