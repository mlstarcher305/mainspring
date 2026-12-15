// tracks.instrumentsByName: tracks that still play the default instrument get one that fits their name.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { test } from 'node:test';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const file = (path) => path.split('/').pop();

test('names pick the instruments, in one undo step, and a chosen instrument is left alone', () =>
  withServer([], async (s) => {
    const add = async (name) => (await ok(s, 'tracks.add', { kind: 'midi', name, clock: 'a' })).id;
    const bass = await add('Bass');
    const upright = await add('Upright Bass 2');
    const pad = await add('warm pad');
    const kit = await add('Drum Kit');
    const odd = await add('Thing');
    const sitar = await add('Sitar (take 1)');
    const chosen = await add('Piano');
    const faust = (await ok(s, 'session.hello', {})).capabilities.includes('faust');
    if (faust) await ok(s, 'slots.set', { track: chosen, slot: 0, kind: 'faust', path: `${process.cwd()}/modules/instruments/organ.dsp` });
    const before = (await ok(s, 'project.history', {})).undo.length;

    const { tracks } = await ok(s, 'tracks.instrumentsByName', { tracks: [bass, upright, pad, kit, odd, sitar, chosen] });
    const got = Object.fromEntries(tracks.map((t) => [t.id, t]));
    if (!faust) {
      // A build without Faust can only load the Drum Machine: the rest stay as they are.
      assert.deepEqual(tracks, [{ id: kit, instrument: 'Drum Machine', kind: 'drums', path: '' }]);
      assert.equal((await ok(s, 'project.history', {})).undo.at(-1), 'Instruments by name');
      return;
    }
    assert.equal(file(got[bass].path), 'bassguitar.dsp');
    assert.equal(file(got[upright].path), 'uprightbass.dsp');   // two words win over one
    assert.equal(file(got[pad].path), 'strings.dsp');
    assert.deepEqual([got[kit].kind, got[kit].instrument, got[kit].path], ['drums', 'Drum Machine', '']);
    assert.equal(file(got[sitar].path), 'sitar.dsp');
    assert.equal(got[odd], undefined);      // its name says nothing
    assert.equal(got[chosen], undefined);   // somebody chose the organ
    assert.ok(tracks.every((t) => t.instrument.length > 0));
    // The slots hold them.
    assert.equal((await ok(s, 'tracks.get', { track: bass })).slots[0].kind, 'faust');
    assert.equal((await ok(s, 'tracks.get', { track: kit })).slots[0].kind, 'drums');
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, before + 1);
    assert.equal(history.at(-1), 'Instruments by name');

    // Again: nothing left to do, and no undo step.
    assert.deepEqual((await ok(s, 'tracks.instrumentsByName', { tracks: [bass, upright, pad, kit, odd, sitar, chosen] })).tracks, []);
    assert.equal((await ok(s, 'project.history', {})).undo.length, before + 1);
    // With replace the chosen one changes too.
    const again = await ok(s, 'tracks.instrumentsByName', { tracks: [chosen, bass], replace: true });
    assert.deepEqual(again.tracks.map((t) => [t.id, file(t.path)]), [[chosen, 'piano.dsp']]);
    assert.equal((await s.rpc('tracks.instrumentsByName', { tracks: ['nope'] })).error?.code, 1001);

    // One undo takes the first batch back.
    await ok(s, 'project.undo', {});
    await ok(s, 'project.undo', {});
    assert.notEqual((await ok(s, 'tracks.get', { track: bass })).slots[0].kind, 'faust');
  }));

test('a chart with band brings the players an empty project lacks, inside the same undo step', () =>
  withServer([], async (s) => {
    const faust = (await ok(s, 'session.hello', {})).capabilities.includes('faust');
    const chart = 'C Major, 100 BPM, 4/4\nVerse:\nC | Am | F | G\nChorus:\nF | G | C | C';
    const before = (await ok(s, 'tracks.list', {})).tracks.map((t) => t.id);
    const steps = (await ok(s, 'project.history', {})).undo.length;
    // Clock a has one track, named drums: the other four players are added.
    const made = await ok(s, 'project.fromChart', { text: chart, clock: 'a', band: true });
    assert.equal(made.added.length, 4);
    const tracks = (await ok(s, 'tracks.list', {})).tracks;
    const names = made.added.map((id) => tracks.find((t) => t.id === id).name);
    assert.deepEqual(names, ['Bass', 'Piano', 'Strings', 'Lead']);
    // Every player got a part, the drums among them.
    assert.deepEqual(made.parts.map((x) => x.track).sort(), ['drums', ...made.added].sort());
    assert.equal(made.markers.length, 2);
    if (faust) {
      const bass = await ok(s, 'tracks.get', { track: made.added[0] });
      assert.equal(bass.slots[0].kind, 'faust');
      // Every added track also arrives with a first effect chain.
      assert.deepEqual(made.effects, [
        { id: made.added[0], preset: 'Low end', slot: 1 },
        { id: made.added[1], preset: 'Room', slot: 1 },
        { id: made.added[2], preset: 'Wide beside dry', slot: 1 },
        { id: made.added[3], preset: 'Space', slot: 1 },
      ]);
      assert.equal((await ok(s, 'tracks.get', { track: made.added[3] })).slots[1].kind, 'rack');
    } else assert.deepEqual(made.effects, []);
    // One step, and undoing it takes the tracks away with the song.
    const history = (await ok(s, 'project.history', {})).undo;
    assert.equal(history.length, steps + 1);
    assert.equal(history.at(-1), 'Song from a chart');
    await ok(s, 'project.undo', {});
    assert.deepEqual((await ok(s, 'tracks.list', {})).tracks.map((t) => t.id), before);

    // Without band nothing is added; with three players already there, band adds nothing either.
    assert.deepEqual((await ok(s, 'project.fromChart', { text: chart, clock: 'a' })).added, []);
    await ok(s, 'project.new', { template: 'band' });
    const full = await ok(s, 'project.fromChart', { text: chart, band: true });
    assert.deepEqual(full.added, []);
  }));
