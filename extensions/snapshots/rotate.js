// Project snapshots: file naming and pruning. No API code here.
// SPDX-License-Identifier: MIT
import { readdirSync, rmSync } from 'node:fs';
import { join } from 'node:path';

/** A sortable file name for a snapshot taken at `date`. */
export function snapshotName(date) {
  return `snapshot-${date.toISOString().replace(/[:.]/g, '-')}.json`;
}

/** Deletes all but the newest `keep` snapshots in `folder`. Returns the names deleted. */
export function prune(folder, keep) {
  const files = readdirSync(folder).filter((f) => /^snapshot-.*\.json$/.test(f)).sort();
  const old = files.slice(0, Math.max(0, files.length - keep));
  for (const f of old) rmSync(join(folder, f));
  return old;
}
