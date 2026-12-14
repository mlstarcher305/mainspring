// clocks.tempoFromClip: the tempo at which an audio clip lasts a number of bars.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const repo = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const bell = path.join(repo, 'modules', 'samples', 'bell-c4.wav');  // 1.6 seconds
const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

test('an audio clip of known length sets the tempo of its clock', () =>
  withServer([], async (s) => {
    const track = await ok(s, 'tracks.add', { kind: 'audio', name: 'Loop' });
    const clockId = (await ok(s, 'tracks.get', { track: track.id })).clock;
    const clip = await ok(s, 'clips.addAudio', { track: track.id, file: bell, start: 0 });
    const bpmNow = async () => (await ok(s, 'clocks.list', {})).clocks.find((c) => c.id === clockId).bpm;
    const before = await bpmNow();

    // One bar of 4/4 in 1.6 seconds is 150 BPM; two bars, 300.
    assert.equal((await ok(s, 'clocks.tempoFromClip', { track: track.id, clip: clip.id })).bpm, 150);
    assert.equal(await bpmNow(), 150);
    assert.equal((await ok(s, 'clocks.tempoFromClip', { track: track.id, clip: clip.id, bars: 2 })).bpm, 300);
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    assert.equal(await bpmNow(), before);

    // A clip that follows the tempo takes the new tempo as its own, so it still lasts 1.6 seconds.
    await ok(s, 'clips.setFollowTempo', { track: track.id, clip: clip.id, on: true });
    await ok(s, 'clocks.tempoFromClip', { track: track.id, clip: clip.id, bars: 1 });
    const now = (await ok(s, 'tracks.get', { track: track.id })).clips.find((c) => c.id === clip.id);
    assert.equal(now.followTempo.bpm, 150);
    assert.ok(Math.abs(now.length - 4) < 1e-6, `one bar long, got ${now.length}`);

    // Four bars would be 600 BPM; a MIDI clip has no length of its own; a clock with tempo changes is left alone.
    assert.match((await s.rpc('clocks.tempoFromClip', { track: track.id, clip: clip.id, bars: 4 })).error.message, /600 BPM/);
    const midi = await ok(s, 'tracks.add', { kind: 'midi', name: 'Keys' });
    const notes = await ok(s, 'clips.addMidi', { track: midi.id, start: 0, length: 4 });
    assert.ok((await s.rpc('clocks.tempoFromClip', { track: midi.id, clip: notes.id })).error);
    await ok(s, 'clocks.setTempoChanges', { clock: clockId, tempos: [{ at: 0, bpm: 120 }, { at: 16, bpm: 90 }] });
    assert.match((await s.rpc('clocks.tempoFromClip', { track: track.id, clip: clip.id })).error.message, /tempo changes/);
  }));
