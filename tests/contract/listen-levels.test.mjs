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
    assert.deepEqual(await ok(s, 'tracks.listening', {}), { running: false, finished: false, progress: 0, error: '', tracks: [], trim: 0, peak: -144 });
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

    await ok(s, 'events.subscribe', { events: ['tracks.listening'] });
    const started = await ok(s, 'tracks.levelByListening', {});
    assert.equal(started.running, true);
    // (A second listen while one runs is refused; the engine tests hold that, since here the first may already be over.)
    const st = await heard(s);
    assert.equal(st.error, '');
    assert.deepEqual(st.tracks.map((t) => t.id), ['drums', lead.id]);
    // The event says the same when the listen ends, for clients that would rather not ask.
    let told;
    for (let i = 0; i < 80 && !told; ++i) {
      told = s.events.find((e) => e.method === 'tracks.listening' && e.params.finished);
      if (!told) await new Promise((r) => setTimeout(r, 25));
    }
    assert.deepEqual(told?.params.tracks, st.tracks);   // the spare track and the other clock's are passed over
    const [d, l] = st.tracks;
    // Two quiet parts leave room at the top: no fader came down for headroom, and the estimate says so.
    assert.equal(st.trim, 0);
    assert.ok(st.peak < -1 && st.peak > -144, String(st.peak));
    assert.equal(told?.params.trim, 0);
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

test('the finishing touches end with the levels set by ear when asked to listen', () =>
  withServer([], async (s) => {
    // Four parts with their faders untouched, all in the middle: the review wants a first mix.
    const names = ['Kit', 'Bass', 'Keys', 'Lead'];
    const made = [];
    for (const name of names) made.push(await ok(s, 'tracks.add', { kind: name === 'Kit' ? 'trigger' : 'midi', name, clock: 'a' }));
    const [kit, bass, keys, lead] = made.map((t) => t.id);
    const notes = (pitch, velocity) => [0, 1, 2, 3].map((start) => ({ start, length: 1, pitch, velocity }));
    await ok(s, 'clips.addMidi', { track: kit, start: 0, length: 4, notes: notes(36, 0.8) });
    await ok(s, 'clips.addMidi', { track: bass, start: 0, length: 4, notes: notes(40, 0.8) });
    await ok(s, 'clips.addMidi', { track: keys, start: 0, length: 4, notes: notes(60, 0.95) });
    await ok(s, 'clips.addMidi', { track: lead, start: 0, length: 4, notes: notes(72, 0.3) });
    assert.ok((await ok(s, 'project.review', {})).findings.some((f) => f.kind === 'evenFaders'));
    const before = (await ok(s, 'project.history', {})).undo.length;

    const done = await ok(s, 'project.finish', { listen: true });
    assert.equal(done.listening, true);
    const levels = done.steps.find((x) => x.step === 'levels');
    assert.equal(levels.method, 'tracks.levelByListening');
    assert.equal(done.steps.at(-1), levels);   // it comes last, after the pans
    assert.ok(done.steps.some((x) => x.step === 'pans'));
    // The other steps are one undo step of their own, whether or not the listen has ended yet.
    assert.equal((await ok(s, 'project.history', {})).undo[before], 'Finishing touches');

    const st = await heard(s);
    assert.equal(st.error, '');
    assert.ok(st.tracks.length >= 3 && st.tracks.some((t) => t.changed));
    assert.deepEqual((await ok(s, 'project.history', {})).undo.slice(before), ['Finishing touches', 'Levels by listening']);
    assert.ok(!(await ok(s, 'project.review', {})).findings.some((f) => f.kind === 'evenFaders'));
    // Nothing is left to do: no steps, no new listen, no undo step.
    const again = await ok(s, 'project.finish', { listen: true });
    assert.deepEqual(again.steps, []);
    assert.equal(again.listening, false);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 2);

    // Without the option the levels are the rough ones, inside the one step.
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    const rough = await ok(s, 'project.finish', {});
    assert.equal(rough.listening, false);
    assert.equal(rough.steps.find((x) => x.step === 'levels').method, 'tracks.roughLevels');
    assert.deepEqual((await ok(s, 'project.history', {})).undo.slice(before), ['Finishing touches']);
  }));

test('with a marker only its section is heard, and a track that rests there keeps its fader', () =>
  withServer([], async (s) => {
    const lead = await ok(s, 'tracks.add', { kind: 'midi', name: 'Lead', clock: 'a' });
    const pad = await ok(s, 'tracks.add', { kind: 'midi', name: 'Pad', clock: 'a' });
    const notes = (from, pitch, velocity) => [0, 1, 2, 3].map((n) => ({ start: from + n, length: 1, pitch, velocity }));
    await ok(s, 'clips.addMidi', { track: 'drums', start: 0, length: 8, notes: [...notes(0, 60, 0.95), ...notes(4, 60, 0.95)] });
    await ok(s, 'clips.addMidi', { track: pad.id, start: 0, length: 4, notes: notes(0, 55, 0.5) });
    await ok(s, 'clips.addMidi', { track: lead.id, start: 4, length: 4, notes: notes(0, 72, 0.25) });   // note times count from the clip's start
    await ok(s, 'clocks.setTempo', { clock: 'a', bpm: 120 });
    const chorus = await ok(s, 'markers.add', { seconds: 2, name: 'Chorus' });   // bar 2
    assert.equal((await s.rpc('tracks.levelByListening', { marker: 'nope' })).error?.code, 1001);
    assert.equal((await ok(s, 'tracks.levelByListening', { marker: chorus.id })).running, true);
    const st = await heard(s);
    assert.equal(st.error, '');
    assert.deepEqual(st.tracks.map((t) => t.id), ['drums', lead.id]);
    assert.equal(st.tracks[1].gain, 0.8);
    assert.ok(st.tracks[0].gain < 0.8);
    const gains = Object.fromEntries((await ok(s, 'tracks.list', {})).tracks.map((t) => [t.id, t.gain]));
    assert.equal(gains[pad.id], 0.8);
    assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Levels by listening');
  }));
