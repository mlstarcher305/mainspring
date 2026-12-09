// Runs the code in the guides, so they stay true.
// - build-an-extension.md: the files marked <!-- file: name --> are written to
//   a folder, installed into signalboxd, and the result checked.
// - first-script.md: the first two scripts run against signalboxd.
// SPDX-License-Identifier: MIT
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync, writeFileSync, mkdtempSync, rmSync, mkdirSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { spawnSync } from 'node:child_process';
import { withExtension, waitFor, trackNamed, repoRoot } from '../harness/extension.mjs';
import { withDaemon } from '../harness/daemon.mjs';

const guide = (name) => readFileSync(join(repoRoot, 'docs', 'guides', name), 'utf8');
const files = (md) => Object.fromEntries([...md.matchAll(/<!-- file: (\S+) -->\n```\w*\n([\s\S]*?)```/g)].map((m) => [m[1], m[2]]));
const blocks = (md, lang) => [...md.matchAll(new RegExp('```' + lang + '\\n([\\s\\S]*?)```', 'g'))].map((m) => m[1]);

test('the build-an-extension tutorial works as written', async () => {
  const f = files(guide('build-an-extension.md'));
  assert.deepEqual(Object.keys(f).sort(), ['config.json', 'main.js', 'signalbox-extension.json', 'stabs.js']);
  const dir = join(mkdtempSync(join(tmpdir(), 'guide-')), 'chord-stabs');
  mkdirSync(dir);
  try {
    for (const [name, text] of Object.entries(f)) if (name !== 'config.json') writeFileSync(join(dir, name), text);
    await withExtension(dir, {}, async ({ ms }) => {
      const t = await waitFor(async () => (await trackNamed(ms, 'Stabs'))?.clips[0]?.notes.length === 3 * 32 && trackNamed(ms, 'Stabs'), 5000, 'the stabs');
      assert.equal(t.clips[0].notes[0].start, 0.5);
    });
    // Step 5: the config from the guide.
    writeFileSync(join(dir, 'config.json'), f['config.json']);
    await withExtension(dir, {}, async ({ ms }) => {
      const config = JSON.parse(f['config.json']);
      const t = await waitFor(async () => (await trackNamed(ms, 'Stabs'))?.clips[0] && trackNamed(ms, 'Stabs'), 5000, 'the stabs');
      assert.equal(t.clips[0].length, config.bars * 4);
      assert.deepEqual([...new Set(t.clips[0].notes.map((n) => n.pitch))].sort(), config.chord);
    });
  } finally {
    rmSync(join(dir, '..'), { recursive: true, force: true });
  }
});

test('the first-script examples run', () =>
  withDaemon(async ({ url }) => {
    const [hello, notes] = blocks(guide('first-script.md'), 'js');
    const run = (code) => {
      const file = join(repoRoot, `.guide-${process.pid}-${Math.random().toString(36).slice(2)}.mjs`);
      writeFileSync(file, code);
      try {
        return spawnSync(process.execPath, [file], { env: { ...process.env, SIGNALBOX_URL: url }, encoding: 'utf8', timeout: 15000 });
      } finally {
        rmSync(file);
      }
    };
    const a = run(hello);
    assert.equal(a.status, 0, a.stderr);
    assert.match(a.stdout, /^Signalbox .*, API \d/m);
    assert.match(a.stdout, /^clock a: /m);
    const b = run(notes);
    assert.equal(b.status, 0, b.stderr);
  }));

test('every signalbox command line in the CLI guide parses', async () => {
  const { splitArgs, buildParams, findCommand } = await import('../../cli/src/cli.js');
  const md = guide('command-line.md');
  const lines = [...md.matchAll(/```sh\n([\s\S]*?)```/g)].flatMap((m) => m[1].split('\n')).filter((l) => l.startsWith('signalbox '));
  assert.ok(lines.length >= 6);
  for (const line of lines) {
    const argv = [...line.matchAll(/'([^']*)'|(\S+)/g)].map((m) => m[1] ?? m[2]).slice(1);
    const cut = argv.indexOf('|');
    const args = cut >= 0 ? argv.slice(0, cut) : argv;
    if (['watch', 'call', 'help', 'daemon', 'render', 'mcp'].includes(args[0])) continue;
    const cmd = findCommand(args[0], args[1]);
    assert.ok(cmd, line);
    const { words, flags } = splitArgs(args.slice(2));
    buildParams(cmd, words, flags);
  }
});
