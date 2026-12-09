// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { mkdtempSync, writeFileSync, readdirSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { withExtension, waitFor } from '../../tests/harness/extension.mjs';
import { snapshotName, prune } from './rotate.js';

test('names sort by time and pruning keeps the newest', () => {
  const dir = mkdtempSync(join(tmpdir(), 'snap-'));
  const names = [1, 2, 3, 4].map((s) => snapshotName(new Date(Date.UTC(2026, 0, 1, 0, 0, s))));
  assert.deepEqual([...names].sort(), names);
  for (const n of names) writeFileSync(join(dir, n), '{}');
  writeFileSync(join(dir, 'notes.txt'), 'mine');
  assert.deepEqual(prune(dir, 2), names.slice(0, 2));
  assert.deepEqual(readdirSync(dir).sort(), ['notes.txt', ...names.slice(2)].sort());
  rmSync(dir, { recursive: true });
});

test('snapshots the project after a change, and only then', async () => {
  const out = mkdtempSync(join(tmpdir(), 'snap-out-'));
  try {
    await withExtension('snapshots', { config: { folder: out, intervalSeconds: 0.2, keep: 5 } }, async ({ ms }) => {
      await ms.tracks.add({ kind: 'midi', name: 'Snapshotted' });
      const files = await waitFor(() => readdirSync(out).filter((f) => f.startsWith('snapshot-')).length === 1 && readdirSync(out), 5000, 'a snapshot');
      const doc = JSON.parse(readFileSync(join(out, files[0]), 'utf8'));
      assert.match(JSON.stringify(doc), /Snapshotted/);
      await new Promise((r) => setTimeout(r, 800));
      assert.equal(readdirSync(out).length, 1, 'no change, no new snapshot');
      // The project's own save location is untouched.
      assert.equal((await ms.project.get({})).path, '');
    });
  } finally {
    rmSync(out, { recursive: true, force: true });
  }
});
