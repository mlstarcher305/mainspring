#!/usr/bin/env node
// SPDX-License-Identifier: AGPL-3.0-or-later
// Zips every extension in extensions/ for the downloads page.
// Usage: node tools/package-extensions.mjs <out-dir>
// Writes <out-dir>/<folder>.zip for each folder with a signalbox-extension.json, leaving out tests,
// and prints one "path#label" line per zip, ready for `gh release upload`.
import { readdirSync, readFileSync, existsSync, mkdirSync } from 'node:fs';
import { join, resolve } from 'node:path';
import { execFileSync } from 'node:child_process';

const out = resolve(process.argv[2] ?? 'dist/extensions');
const root = resolve('extensions');
mkdirSync(out, { recursive: true });

for (const dir of readdirSync(root, { withFileTypes: true })) {
  if (!dir.isDirectory()) continue;
  const manifestPath = join(root, dir.name, 'signalbox-extension.json');
  if (!existsSync(manifestPath)) continue;
  const m = JSON.parse(readFileSync(manifestPath, 'utf8'));
  const zip = join(out, `${dir.name}.zip`);
  execFileSync('zip', ['-qr', zip, dir.name, '-x', '*.test.mjs', '*/node_modules/*', '*/.DS_Store'], { cwd: root });
  // The label is what the downloads page shows: name, version and the first sentence of the description.
  const first = (m.description ?? '').split(/(?<=\.)\s/)[0];
  const label = `${m.name ?? dir.name} ${m.version ?? ''} | ${first}`.replace(/\s+/g, ' ').trim();
  console.log(`${zip}#${label}`);
}
