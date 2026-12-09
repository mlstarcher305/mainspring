#!/usr/bin/env node
// signalbox: control Signalbox from the command line. `signalbox help` for usage.
// SPDX-License-Identifier: MIT
import { readFileSync } from 'node:fs';
import { run } from '../src/cli.js';

// `signalbox watch ... | head` closes the pipe early: that is a normal end.
process.stdout.on('error', (err) => process.exit(err.code === 'EPIPE' ? 0 : 1));

const code = await run(process.argv.slice(2), {
  out: (t) => process.stdout.write(t + '\n'),
  err: (t) => process.stderr.write(t + '\n'),
  readStdin: () => readFileSync(0, 'utf8'),
});
process.exitCode = code;
