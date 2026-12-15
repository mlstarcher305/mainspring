// tracks.levelByListening over the API: a balance by ear, from a silent render in the background.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};

const heard = async (s) => {
  for (let i = 0; i < 800; ++i) {
    const st = await ok(s, 'tracks.listening', {});
    if (st.finished && !st.running) return st;
    await new Promise((r) => setTimeout(r, 25));
  }
  assert.fail('the listen did not finish');
};

test('the faders are set by how loud each part was heard, in one undo step, and a second listen moves nothing', () =>
  withServer([], async (s) => {
    assert.deepEqual(await ok(s, 'tracks.listening', {}), { running: false, finished: false, progress: 0, error: '', tracks: [] });
    assert.equal((await s.rpc('tracks.levelByListening', {})).error?.code, 1004);   // nothing on the timeline
    assert.equal((await s.rpc('tracks.levelByListening', { tracks: ['nope'] })).error?.code, 1001);
    const lead = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead', clock: 'a' });
    const spare = await ok(s, 'tracks.add', { kind: 'midi', name: 'Spare', clock: 'a' });
    const notes = (pitch, velocity) => [0, 1, 2, 3].map((start) => ({ start, length: 1, pitch, velocity }));
    // The accompaniment is played hard and the tune softly.
    await ok(s, 'clips.addMidi', { track: 'drums', start: 0, length: 4, notes: notes(60, 0.95) });
    await ok(s, 'clips.addMidi', { track: lead.id, start: 0, length: 4, notes: notes(72, 0.25) });
    await ok(s, 'tracks.update', { track: 'drums', solo: true });   // a solo does not get in the way
    const before = (await ok(s, 'project.history', {})).undo.length;

    const started = await ok(s, 'tracks.levelByListening', {});
    assert.equal(started.running, true);
    assert.equal((await s.rpc('tracks.levelByListening', {})).error?.code, 1004);   // one at a time
    const st = await heard(s);
    assert.equal(st.error, '');
    assert.deepEqual(st.tracks.map((t) => t.id), ['drums', lead.id]);   // the spare track and the other clock's are passed over
    const [d, l] = st.tracks;
    assert.equal(l.role, 'lead');
    assert.ok(d.loudness > l.loudness + 3, `heard ${d.loudness} and ${l.loudness} dB`);
    // The soft tune needs the most fader and takes the top of the scale; the loud part comes down under it.
    assert.equal(l.gain, 0.8);
    assert.ok(d.gain < 0.8 && d.changed);
    const role = { drums: 0.8, bass: 0.7, lead: 0.7, support: 0.5 };
    const behind = (t) => t.loudness + 20 * Math.log10(t.gain);
    assert.ok(Math.abs((behind(l) - behind(d)) - 20 * Math.log10(role[l.role] / role[d.role])) < 0.2);
    const gains = Object.fromEntries((await ok(s, 'tracks.list', {})).tracks.map((t) => [t.id, t.gain]));
    assert.ok(Math.abs(gains.drums - d.gain) < 1e-6);
    assert.ok(Math.abs(gains[lead.id] - l.gain) < 1e-6);
    assert.equal(gains[spare.id], 0.8);
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Levels by listening');

    await ok(s, 'tracks.levelByListening', {});
    const again = await heard(s);
    assert.ok(again.tracks.every((t) => !t.changed));
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);

    // Only the tracks named are weighed against each other; one is not enough.
    assert.equal((await s.rpc('tracks.levelByListening', { tracks: [lead.id] })).error?.code, 1004);
    await ok(s, 'project.undo', {});
    assert.equal((await ok(s, 'tracks.list', {})).tracks.find((t) => t.id === 'drums').gain, 0.8);
  }));
