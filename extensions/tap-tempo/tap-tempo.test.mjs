// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { withExtension } from '../../tests/harness/extension.mjs';
import { Tapper, tempoFromTaps } from './panel/tap.js';

test('tempo from taps', () => {
  assert.equal(tempoFromTaps([0]), null);
  assert.equal(tempoFromTaps([0, 500, 1000, 1500]), 120);
  assert.equal(tempoFromTaps([0, 500, 1000, 1700, 2200]), 120, 'one late tap is ignored');
  const t = new Tapper({ resetMs: 2000 });
  t.tap(0);
  assert.equal(t.tap(600), 100);
  assert.equal(t.tap(5000), null, 'a long pause starts over');
});

test('Signalbox serves the panel and its module', () =>
  withExtension('tap-tempo', {}, async ({ url, ext }) => {
    assert.equal(ext.panel, `/extensions/${ext.id}/`);
    const base = url.replace(/^ws/, 'http').replace(/\/api$/, '') + ext.panel;
    const html = await fetch(base);
    assert.equal(html.status, 200);
    assert.match(await html.text(), /Tap tempo/);
    assert.match(await (await fetch(base + 'tap.js')).text(), /export class Tapper/);
    assert.equal((await fetch(base + 'main.js')).status, 404, 'only the panel folder is served');
  }));
