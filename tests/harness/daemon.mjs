// Starts a throwaway signalboxd for a test.
// SPDX-License-Identifier: MIT
import { spawn } from 'node:child_process';
import { existsSync, mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

export const repoRoot = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const daemon = process.env.SIGNALBOXD ?? join(repoRoot, 'build', 'tools', 'signalboxd');

/** Runs fn({ url, tmp }) with a fresh signalboxd (empty project unless scene is given). */
export async function withDaemon(fn, { scene } = {}) {
  if (!existsSync(daemon)) throw new Error(`signalboxd not found at ${daemon}; build it or set SIGNALBOXD`);
  const tmp = mkdtempSync(join(tmpdir(), 'signalbox-mcp-'));
  const args = [...(scene ? [scene] : []), '--port', '0', '--osc-port', '-1', '--ready-json', '--extensions-file', join(tmp, 'extensions.json'), '--kinds-dir', join(tmp, 'kinds'), '--modules-dir', join(tmp, 'modules'), '--samples-dir', join(tmp, 'samples'), '--themes-dir', join(tmp, 'themes')];
  const proc = spawn(daemon, args, { stdio: ['ignore', 'pipe', 'pipe'] });
  let stderr = '';
  proc.stderr.on('data', (d) => (stderr += d));
  try {
    const ports = await new Promise((resolve, reject) => {
      let buf = '';
      proc.stdout.on('data', (d) => {
        buf += d;
        if (buf.includes('\n')) resolve(JSON.parse(buf.split('\n')[0]));
      });
      proc.on('exit', (code) => reject(new Error(`signalboxd exited with ${code}: ${stderr}`)));
    });
    return await fn({ url: `ws://127.0.0.1:${ports.httpPort}/api`, tmp, stderr: () => stderr });
  } finally {
    proc.kill('SIGTERM');
    await new Promise((r) => (proc.exitCode !== null ? r() : proc.on('exit', r)));
    rmSync(tmp, { recursive: true, force: true });
  }
}
