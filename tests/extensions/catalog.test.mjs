// Every example extension has a sound manifest, a test, and a line in
// extensions/README.md.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readdirSync, readFileSync, existsSync, statSync } from 'node:fs';
import { join } from 'node:path';
import { repoRoot } from '../harness/daemon.mjs';
import { loadSchema } from '../../tools/apigen/lib.mjs';

const root = join(repoRoot, 'extensions');
const folders = readdirSync(root).filter((f) => statSync(join(root, f)).isDirectory());
const permissions = loadSchema().components.schemas.Permission.enum;
const catalog = readFileSync(join(root, 'README.md'), 'utf8');

test('there are at least ten example extensions', () => assert.ok(folders.length >= 10, `${folders.length}`));

for (const f of folders) {
  test(`${f}: manifest, test and catalog entry`, () => {
    const m = JSON.parse(readFileSync(join(root, f, 'signalbox-extension.json'), 'utf8'));
    assert.match(m.id, /^[a-z0-9-]+(\.[a-z0-9-]+)+$/);
    assert.equal(m.id, `org.signalbox.${f}`, 'id is org.signalbox.<folder>');
    for (const k of ['name', 'version', 'description', 'licence', 'api']) assert.ok(m[k], `missing ${k}`);
    // An extension that only brings files (themes, layouts, sound modules) has no program to run.
    const bringsFiles = ['themes', 'layouts', 'modules'].some((k) => Array.isArray(m[k]) && m[k].length);
    if (!bringsFiles || m.entry) {
      assert.ok(m.entry, 'missing entry');
      assert.ok(existsSync(join(root, f, m.entry)), 'entry file exists');
    }
    for (const file of m.modules ?? []) assert.ok(existsSync(join(root, f, file)), `module ${file} exists`);
    if (m.panel) assert.ok(existsSync(join(root, f, m.panel, 'index.html')), 'panel/index.html exists');
    for (const p of m.permissions ?? []) assert.ok(permissions.includes(p), `unknown permission ${p}`);
    assert.ok(readdirSync(join(root, f)).some((x) => x.endsWith('.test.mjs')), 'has a .test.mjs');
    assert.ok(catalog.includes(`(${f}/)`), 'listed in extensions/README.md');
  });
}
