// The built-in project templates: every one opens as a new, unsaved project with its sounds loaded and set as written.
// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { test } from 'node:test';
import { repoRoot } from '../../tools/apigen/lib.mjs';
import { withServer } from './harness.mjs';

const ok = async (s, name, params) => {
  const reply = await s.rpc(name, params);
  assert.equal(reply.error, undefined, `${name}: ${JSON.stringify(reply.error)}`);
  return reply.result;
};
const pause = (ms) => new Promise((r) => setTimeout(r, ms));
const files = readdirSync(join(repoRoot, 'templates')).filter((f) => f.endsWith('.json')).sort();

test('every built-in template is listed with its name and description', () =>
  withServer([], async (s) => {
    const { templates } = await ok(s, 'project.templates', {});
    assert.deepEqual(templates.map((t) => t.id), files.map((f) => f.replace(/\.json$/, '')));
    for (const t of templates) {
      const doc = JSON.parse(readFileSync(join(repoRoot, 'templates', `${t.id}.json`), 'utf8'));
      assert.equal(t.name, doc.template.name);
      assert.equal(t.description, doc.template.description);
      assert.ok(t.builtin);
      assert.ok(t.description.length <= 120, `${t.id}: the description fits a menu`);
    }
    assert.equal(new Set(templates.map((t) => t.name)).size, templates.length, 'no two share a name');
  }));

for (const file of files) {
  const id = file.replace(/\.json$/, '');
  const doc = JSON.parse(readFileSync(join(repoRoot, 'templates', file), 'utf8'));
  test(`the ${doc.template.name} template opens with its sounds loaded and set`, () =>
    withServer([], async (s) => {
      // The sounds a template names are in the bundled modules folder.
      const wanted = [];  // { strip, slot, path }
      for (const t of doc.tracks)
        for (const slot of t.slots ?? []) if (slot.path) wanted.push({ strip: t.id, slot: slot.slot, path: slot.path });
      for (const g of doc.mixer?.groups ?? [])
        (g.slots ?? []).forEach((slot, i) => slot.path && wanted.push({ strip: g.id, slot: i, path: slot.path }));
      for (const w of wanted) {
        assert.ok(!w.path.startsWith('/') && !w.path.includes('..'), `${w.path} is inside the bundled modules folder`);
        assert.ok(existsSync(join(repoRoot, 'modules', w.path)), `${w.path} is a bundled module`);
      }

      await ok(s, 'project.new', { template: id });
      const project = await ok(s, 'project.get', {});
      assert.equal(project.path, '');
      assert.equal(project.dirty, false);

      // Tracks as written, every slot loaded without an error.
      let tracks = [];
      for (let i = 0; i < 300; ++i) {
        tracks = [];
        for (const t of doc.tracks) tracks.push(await ok(s, 'tracks.get', { track: t.id }));
        if (tracks.every((t) => t.slots.every((x) => !x.loading))) break;
        await pause(100);
      }
      assert.equal((await ok(s, 'tracks.list', {})).tracks.length, doc.tracks.length);
      assert.deepEqual(tracks.map((t) => [t.id, t.name, t.kind]), doc.tracks.map((t) => [t.id, t.name, t.kind]));
      for (const t of doc.tracks) {
        const got = tracks.find((x) => x.id === t.id);
        for (const slot of t.slots ?? []) {
          const now = got.slots[slot.slot];
          assert.equal(now.kind, slot.kind, `${t.name} slot ${slot.slot}`);
          assert.equal(now.error, '', `${t.name} slot ${slot.slot}`);
          assert.ok(now.loaded, `${t.name} slot ${slot.slot} loaded`);
        }
        // A MIDI or trigger track has something to play.
        if (t.kind !== 'audio') assert.ok(got.slots[0].loaded, `${t.name} has an instrument`);
      }

      // Every parameter a template sets is one the sound has, in range, and is where the template put it.
      const strips = { ...(doc.mixer?.tracks ?? {}) };
      for (const g of doc.mixer?.groups ?? []) strips[g.id] = g;
      for (const [strip, m] of Object.entries(strips)) {
        const bySlot = {};
        for (const [key, value] of Object.entries(m.parameters ?? {})) {
          const at = key.indexOf(':');
          (bySlot[key.slice(0, at)] ??= {})[key.slice(at + 1)] = value;
        }
        for (const [slot, values] of Object.entries(bySlot)) {
          let params = [];
          for (let i = 0; i < 100 && !params.length; ++i) {
            params = (await ok(s, 'mixer.parameters', { strip, slot: Number(slot) })).parameters;
            if (!params.length) await pause(100);
          }
          for (const [name, value] of Object.entries(values)) {
            const p = params.find((x) => x.id === name);
            assert.ok(p, `${strip} slot ${slot} has a parameter '${name}'`);
            assert.ok(value >= p.min - 1e-6 && value <= p.max + 1e-6, `${strip} ${slot}:${name} = ${value} is in range`);
            assert.ok(Math.abs(p.value - value) < 1e-4 * Math.max(1, Math.abs(value)), `${strip} ${slot}:${name} is ${p.value}, wanted ${value}`);
          }
        }
      }

      // Groups and sends as written.
      if (doc.mixer) {
        const mixer = await ok(s, 'mixer.get', {});
        for (const g of doc.mixer.groups) {
          const got = mixer.buses.find((x) => x.id === g.id);
          assert.ok(got, `group ${g.id}`);
          assert.equal(got.name, g.name);
          assert.equal(got.output, g.output);
          (g.slots ?? []).forEach((slot, i) => {
            if (!slot.path) return;
            assert.equal(got.slots[i].error, '', `${g.name} slot ${i}`);
            assert.ok(got.slots[i].loaded, `${g.name} slot ${i} loaded`);
          });
        }
        for (const [track, m] of Object.entries(doc.mixer.tracks)) {
          const strip = await ok(s, 'mixer.strip', { strip: track });
          assert.equal(strip.output, m.output, `${track} goes to ${m.output}`);
          (m.sends ?? []).forEach((send, i) => {
            assert.equal(strip.sends[i].bus, send.bus, `${track} send ${i}`);
            assert.ok(Math.abs(strip.sends[i].level - send.level) < 1e-6, `${track} send ${i} level`);
          });
        }
      }
    }));
}
