// Test helper for example extensions: copies an extension to a temporary
// folder (with an optional config.json), starts a fresh signalboxd, installs
// the extension there and hands the test a connected SDK.
// SPDX-License-Identifier: MIT
import { cpSync, writeFileSync, mkdirSync } from 'node:fs';
import { basename, isAbsolute, join } from 'node:path';
import { connect } from '../../sdk/dist/index.js';
import { withDaemon, repoRoot } from './daemon.mjs';

export { repoRoot };

/** Polls fn until it returns something truthy, or fails after ms. */
export async function waitFor(fn, ms = 5000, what = 'condition') {
  const deadline = Date.now() + ms;
  let last;
  for (;;) {
    try {
      last = await fn();
      if (last) return last;
    } catch (err) {
      last = err;
    }
    if (Date.now() > deadline) throw new Error(`timed out waiting for ${what}${last instanceof Error ? `: ${last.message}` : ''}`);
    await new Promise((r) => setTimeout(r, 50));
  }
}

/**
 * Runs fn({ ms, dir, ext, logs, url, tmp }) with the named extension (a folder
 * under extensions/, or an absolute path to one) installed and running.
 *   config: written to config.json in the copy
 *   before(ms): runs before the install, to set up the project
 *   scene: a scene for signalboxd; default '-' (a new, empty project)
 */
export async function withExtension(name, { config, before, scene = '-' } = {}, fn) {
  return withDaemon(
    async ({ url, tmp }) => {
      const source = isAbsolute(name) ? name : join(repoRoot, 'extensions', name);
      const dir = join(tmp, basename(source));
      mkdirSync(dir, { recursive: true });
      cpSync(source, dir, { recursive: true, filter: (src) => !src.endsWith('.test.mjs') });
      if (config) writeFileSync(join(dir, 'config.json'), JSON.stringify(config, null, 2));
      const ms = await connect({ url, client: `test ${name}` });
      const logs = [];
      ms.on('extensions.log', (e) => logs.push(e));
      try {
        if (before) await before(ms);
        const installed = await ms.extensions.install({ path: dir });
        const ext = await waitFor(
          async () => (await ms.extensions.list()).extensions.find((x) => x.id === installed.id && (x.state === 'running' || (x.state === 'stopped' && !x.error))),
          8000,
          `${name} to run`,
        );
        await fn({ ms, dir, ext, logs, url, tmp });
      } catch (err) {
        const text = logs.map((l) => `[${l.stream}] ${l.line}`).join('\n');
        err.message += `\n--- ${name} log ---\n${text}`;
        throw err;
      } finally {
        ms.close();
      }
    },
    { scene },
  );
}

/** Finds a track by name (tracks.list), or undefined. */
export async function trackNamed(ms, name) {
  const { tracks } = await ms.tracks.list();
  const t = tracks.find((x) => x.name === name);
  return t ? ms.tracks.get({ track: t.id }) : undefined;
}
