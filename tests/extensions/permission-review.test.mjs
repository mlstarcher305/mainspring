// Permissions are reviewed: what a manifest asks for after the install waits
// until extensions.grant, and the extension runs without it meanwhile.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { writeStarter } from '../../cli/src/scaffold.js';
import { withExtension, waitFor } from '../harness/extension.mjs';

// An extension that tries a tempo change on every start and says how it went.
const MAIN = `
const { connect } = await import(process.env.SIGNALBOX_SDK);
const sb = await connect({ client: 'asker' });
const hello = await sb.session.hello({});
console.log('has: ' + (hello.permissions ?? []).join(','));
try {
  const { clocks } = await sb.clocks.list();
  await sb.clocks.setTempo({ clock: clocks[0].id, bpm: 77 });
  console.log('tempo set');
} catch (err) {
  console.log('refused ' + err.code);
}
try {
  await sb.extensions.grant({ extension: process.env.SIGNALBOX_EXTENSION_ID });
  console.log('granted itself');
} catch (err) {
  console.log('grant refused ' + err.code);
}
setInterval(() => {}, 1 << 30);
process.on('SIGTERM', () => process.exit(0));
`;

function asker(permissions) {
  const { folder, id } = writeStarter(join(mkdtempSync(join(tmpdir(), 'sb-review-')), 'asker'));
  writeFileSync(join(folder, 'main.js'), MAIN);
  setPermissions(folder, permissions);
  return { folder, id };
}

function setPermissions(folder, permissions) {
  const file = join(folder, 'signalbox-extension.json');
  const m = JSON.parse(readFileSync(file, 'utf8'));
  writeFileSync(file, JSON.stringify({ ...m, permissions }, null, 2));
}

const count = (logs, text) => logs.filter((l) => l.line === text).length;
const find = async (ms, id) => (await ms.extensions.list()).extensions.find((x) => x.id === id);

test('installing allows what the manifest asks for then', async () => {
  const { folder, id } = asker(['clocks']);
  await withExtension(folder, {}, async ({ ms, ext, logs }) => {
    assert.deepEqual(ext.permissions, ['clocks']);
    assert.deepEqual(ext.pendingPermissions, []);
    await waitFor(() => count(logs, 'tempo set') === 1, 5000, 'the tempo change');
    // An extension cannot grant, even with nothing waiting.
    await waitFor(() => count(logs, 'grant refused 1009') === 1, 5000, 'the refused grant');
    const again = await ms.extensions.grant({ extension: id });
    assert.deepEqual(again.pendingPermissions, []);
    await assert.rejects(ms.extensions.grant({ extension: id, permissions: ['mixer'] }), (e) => e.code === 1004);
    await assert.rejects(ms.extensions.grant({ extension: 'org.example.nobody' }), (e) => e.code === 1001);
  });
});

test('what the manifest asks for later waits for a yes', async () => {
  const { folder, id } = asker([]);
  await withExtension(folder, {}, async ({ ms, dir, logs }) => {
    await waitFor(() => count(logs, 'refused 1009') === 1, 5000, 'the first refusal');
    assert.equal((await ms.clocks.list()).clocks[0].bpm, 120);

    // The copy Signalbox runs asks for more: hot reload restarts it, still without.
    setPermissions(dir, ['clocks', 'extensions']);
    await waitFor(async () => (await find(ms, id)).pendingPermissions.length === 2, 8000, 'the permissions to wait');
    await waitFor(() => count(logs, 'refused 1009') === 2, 8000, 'the second refusal');
    assert.ok(logs.some((l) => /now asks for more: clocks, extensions/.test(l.line)), 'the log says so');
    assert.ok(logs.filter((l) => l.line.startsWith('has: ')).every((l) => l.line === 'has: '));
    assert.equal(count(logs, 'granted itself'), 0);
    assert.equal((await ms.clocks.list()).clocks[0].bpm, 120);

    // Allow one of the two.
    const some = await ms.extensions.grant({ extension: id, permissions: ['clocks'] });
    assert.deepEqual(some.permissions, ['clocks', 'extensions']);
    assert.deepEqual(some.pendingPermissions, ['extensions']);
    await waitFor(() => count(logs, 'tempo set') === 1, 8000, 'the tempo change');
    assert.equal((await ms.clocks.list()).clocks[0].bpm, 77);
    assert.ok(logs.some((l) => l.line === 'has: clocks'));

    // Dropping a permission forgets the yes, so asking again waits again.
    setPermissions(dir, ['extensions']);
    await waitFor(async () => (await find(ms, id)).permissions.length === 1, 8000, 'the smaller manifest');
    setPermissions(dir, ['clocks', 'extensions']);
    await waitFor(async () => (await find(ms, id)).pendingPermissions.length === 2, 8000, 'both to wait again');

    // Allow everything that waits. Even with "extensions" it cannot grant.
    const all = await ms.extensions.grant({ extension: id });
    assert.deepEqual(all.pendingPermissions, []);
    await waitFor(() => logs.some((l) => l.line === 'has: clocks,extensions'), 8000, 'both permissions');
    assert.equal(count(logs, 'granted itself'), 0);
  });
});

test('the yes is remembered in the extensions file', async () => {
  const { folder } = asker(['clocks']);
  await withExtension(folder, {}, async ({ tmp }) => {
    const saved = JSON.parse(readFileSync(join(tmp, 'extensions.json'), 'utf8'));
    assert.deepEqual(saved.extensions[0].granted, ['clocks']);
  });
});

test('the list says which permissions were used and which calls were refused', async () => {
  const { folder, id } = asker(['clocks', 'mixer']);
  await withExtension(folder, {}, async ({ ms, logs, dir, tmp }) => {
    await waitFor(() => count(logs, 'grant refused 1009') === 1, 5000, 'the first run');
    const ext = await find(ms, id);
    // It asked for the mixer and never touched it.
    assert.deepEqual(ext.usedPermissions, ['clocks']);
    assert.deepEqual(ext.refusedCalls, [{ permission: 'extensions', method: 'extensions.grant', calls: 1 }]);

    const item = (await ms.library.list()).items.find((x) => x.type === 'extension' && x.name === 'Asker');
    assert.ok(item, 'the library lists it');
    assert.deepEqual(item.usedPermissions, ['clocks']);
    assert.equal(item.refusedCalls[0].method, 'extensions.grant');

    // Used permissions are written down, so they are known after a restart of the app.
    const saved = JSON.parse(readFileSync(join(tmp, 'extensions.json'), 'utf8'));
    assert.deepEqual(saved.extensions[0].used, ['clocks']);

    // The same refused call again is counted, not listed twice.
    await ms.extensions.restart({ extension: id });
    await waitFor(() => count(logs, 'grant refused 1009') === 2, 8000, 'the second run');
    assert.deepEqual((await find(ms, id)).refusedCalls, [{ permission: 'extensions', method: 'extensions.grant', calls: 2 }]);

    // A permission the manifest stops asking for is forgotten.
    setPermissions(dir, ['mixer']);
    await waitFor(async () => (await find(ms, id)).permissions.length === 1, 8000, 'the new manifest');
    await waitFor(() => count(logs, 'refused 1009') >= 1, 8000, 'the refused tempo change');
    const after = await find(ms, id);
    assert.deepEqual(after.usedPermissions, []);
    assert.ok(after.refusedCalls.some((r) => r.permission === 'clocks'));
  });
});
