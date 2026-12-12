// The signalbox command: every API method as a subcommand (generated from the
// schema into commands.generated.js), plus watch, call, schema, ext logs,
// daemon, render and mcp. Output is JSON by default so programs and agents
// can read it; --human prints it for people.
// SPDX-License-Identifier: MIT
import { readFileSync, existsSync, writeFileSync } from 'node:fs';
import { spawn } from 'node:child_process';
import { dirname, join, delimiter, resolve } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { Connection, SignalboxError, connect } from '@signalbox/sdk';
import { commands, events, API_VERSION } from './commands.generated.js';
import { KINDS, writeStarter } from './scaffold.js';
import { diffProjects, diffText, mergeProjects, readProject } from './projectdiff.js';

export { commands, events, API_VERSION };

const here = dirname(fileURLToPath(import.meta.url));
const repo = join(here, '..', '..');
export const VERSION = JSON.parse(readFileSync(join(here, '..', 'package.json'), 'utf8')).version;

/** Exit codes, documented in docs/guides/command-line.md. */
export const EXIT = { ok: 0, apiError: 1, usage: 2, unreachable: 3 };

export class UsageError extends Error {}

const SINGULAR = { clock: 'clocks', track: 'tracks', clip: 'clips', slot: 'slots', extension: 'extensions', ext: 'extensions' };
const kebab = (s) => s.replace(/[A-Z]/g, (c) => '-' + c.toLowerCase());

/** Finds the command for `namespace verb`, accepting singular namespaces and camelCase verbs. */
export function findCommand(ns, verb) {
  const n = SINGULAR[ns] ?? ns;
  const v = verb && kebab(verb);
  return commands.find((c) => c.namespace === n && c.verb === v);
}

function readValue(text, io) {
  if (text === '-') return io.readStdin();
  if (text.startsWith('@')) return readFileSync(text.slice(1), 'utf8');
  return text;
}

/** Turns one command-line value into the type the schema wants. */
export function convert(p, text, io = {}) {
  const fail = (why) => {
    throw new UsageError(`${p.positional ? `<${p.flag}>` : `--${p.flag}`}: ${why}`);
  };
  let v;
  switch (p.type) {
    case 'number':
    case 'integer': {
      v = Number(text);
      if (text === '' || !Number.isFinite(v)) fail(`"${text}" is not a number`);
      if (p.type === 'integer' && !Number.isInteger(v)) fail(`"${text}" is not a whole number`);
      break;
    }
    case 'boolean':
      if (/^(true|1|yes|on)$/i.test(text)) v = true;
      else if (/^(false|0|no|off)$/i.test(text)) v = false;
      else fail(`"${text}" is not true or false`);
      break;
    case 'json': {
      const raw = readValue(text, io);
      try {
        v = JSON.parse(raw);
      } catch {
        // A bare word is a string (for parameters that take a string or a list).
        v = raw;
      }
      break;
    }
    default:
      v = readValue(text, io);
  }
  if (p.enum && !p.enum.includes(v)) fail(`must be one of ${p.enum.map((e) => JSON.stringify(e)).join(', ')}`);
  return v;
}

const GLOBAL_FLAGS = new Set(['url', 'token', 'timeout']);
const GLOBAL_SWITCHES = new Set(['human', 'help', 'quiet']);
// Flags that are true/false: they take the next word only if it is a boolean.
// The same flag can be a switch in one command and take a value in another
// (samples preview --loop, signals set --loop 3.5), so once the command is
// known only its own flags count.
const booleanFlags = (list) => new Set(list.flatMap((c) => c.params.filter((p) => p.type === 'boolean' && !p.positional).map((p) => p.flag)));
const BOOLEAN_FLAGS = booleanFlags(commands);
const COMMAND_BOOLEAN_FLAGS = new Map(commands.map((c) => [c, booleanFlags([c])]));
const BOOLEAN_WORD = /^(true|false|1|0|yes|no|on|off)$/i;

/** Splits argv into words, --name value pairs and switches. */
export function splitArgs(argv) {
  const words = [];
  const flags = {};
  for (let i = 0; i < argv.length; i++) {
    const a = argv[i];
    if (a === '--') {
      words.push(...argv.slice(i + 1));
      break;
    }
    if (a === '-h') {
      flags.help = true;
      continue;
    }
    if (a.startsWith('--') && a.length > 2) {
      let [name, value] = a.slice(2).split(/=(.*)/s);
      name = kebab(name);
      if (value === undefined) {
        const next = argv[i + 1];
        const cmd = words.length >= 2 ? findCommand(words[0], words[1]) : undefined;
        const switches = cmd ? COMMAND_BOOLEAN_FLAGS.get(cmd) : BOOLEAN_FLAGS;
        const isSwitch =
          GLOBAL_SWITCHES.has(name) || next === undefined || (next.startsWith('--') && next.length > 2) || (switches.has(name) && !BOOLEAN_WORD.test(next));
        if (isSwitch) value = true;
        else value = argv[++i];
      }
      flags[name] = value;
      continue;
    }
    words.push(a);
  }
  return { words, flags };
}

/** Builds the params object for `cmd` from words and flags. */
export function buildParams(cmd, words, flags, io = {}) {
  const params = flags.params !== undefined ? JSON.parse(readValue(String(flags.params), io)) : {};
  const positional = cmd.params.filter((p) => p.positional);
  if (words.length > positional.length) throw new UsageError(`too many arguments: ${words.slice(positional.length).join(' ')}`);
  positional.forEach((p, i) => {
    if (i < words.length) params[p.name] = convert(p, words[i], io);
  });
  for (const [name, value] of Object.entries(flags)) {
    if (GLOBAL_FLAGS.has(name) || GLOBAL_SWITCHES.has(name) || name === 'params') continue;
    const p = cmd.params.find((x) => x.flag === name);
    if (!p) throw new UsageError(`unknown option --${name} for ${cmd.namespace} ${cmd.verb}`);
    params[p.name] = value === true && p.type === 'boolean' ? true : convert(p, String(value), io);
  }
  for (const p of positional) if (!(p.name in params)) throw new UsageError(`missing <${p.flag}>`);
  return params;
}

// ---------------------------------------------------------------- output

/** Readable output for people: nested values indented, lists of objects one per line. */
export function human(value, indent = '') {
  if (value === null || value === undefined) return `${indent}(nothing)`;
  if (typeof value !== 'object') return indent + String(value);
  if (Array.isArray(value)) {
    if (!value.length) return `${indent}(none)`;
    return value
      .map((v) => (v && typeof v === 'object' && !Array.isArray(v) ? `${indent}- ${oneLine(v)}` : `${indent}- ${typeof v === 'object' ? JSON.stringify(v) : v}`))
      .join('\n');
  }
  const lines = [];
  for (const [k, v] of Object.entries(value)) {
    if (v && typeof v === 'object' && (Array.isArray(v) ? v.length : Object.keys(v).length)) lines.push(`${indent}${k}:`, human(v, indent + '  '));
    else lines.push(`${indent}${k}: ${v && typeof v === 'object' ? (Array.isArray(v) ? '(none)' : '{}') : v}`);
  }
  return lines.join('\n');
}

function oneLine(o) {
  return Object.entries(o)
    .map(([k, v]) => `${k}=${v && typeof v === 'object' ? (Array.isArray(v) ? `[${v.length}]` : JSON.stringify(v)) : v}`)
    .join('  ');
}

// ---------------------------------------------------------------- help

function usageLine(cmd) {
  const pos = cmd.params.filter((p) => p.positional).map((p) => `<${p.flag}>`);
  const opt = cmd.params.filter((p) => !p.positional).map((p) => (p.type === 'boolean' ? `[--${p.flag}]` : `[--${p.flag} <${p.type}>]`));
  return ['signalbox', cmd.namespace, cmd.verb, ...pos, ...opt].join(' ');
}

const q = (a) => (/^[\w@%+=:,./-]+$/.test(a) ? a : `'${a.replace(/'/g, `'\\''`)}'`);

export function commandHelp(cmd) {
  const lines = [usageLine(cmd), '', cmd.summary + (cmd.localOnly ? ' Only from this computer.' : '')];
  if (cmd.description) lines.push('', cmd.description);
  if (cmd.params.length) {
    lines.push('');
    for (const p of cmd.params) {
      const kind = p.enum ? p.enum.map((e) => JSON.stringify(e)).join('|') : p.type;
      lines.push(`  ${(p.positional ? `<${p.flag}>` : `--${p.flag}`).padEnd(18)} ${kind.padEnd(8)} ${p.description}`);
    }
  }
  if (cmd.example) lines.push('', `Example (${cmd.example.name}):`, '  ' + ['signalbox', ...cmd.example.argv].map(q).join(' '));
  lines.push('', `API method: ${cmd.method}. Lists are JSON, @file.json or - for stdin. --params '<json>' passes them all at once.`);
  return lines.join('\n');
}

export function mainHelp() {
  const byNs = new Map();
  for (const c of commands) {
    if (!byNs.has(c.namespace)) byNs.set(c.namespace, []);
    byNs.get(c.namespace).push(c.verb);
  }
  return [
    `signalbox ${VERSION}: control Signalbox from the command line (API ${API_VERSION})`,
    '',
    'usage: signalbox <namespace> <command> [arguments] [--flags]',
    '',
    'API commands (signalbox <namespace> --help lists them with summaries):',
    ...[...byNs].map(([ns, verbs]) => `  ${ns.padEnd(11)} ${verbs.join(', ')}`),
    '',
    'More:',
    '  watch [event ...]      print events as JSON lines (--count N, --seconds S); default: transport and clocks',
    '  call <method> [json]   call any method by its API name with JSON params',
    '  commands               every command as JSON (for agents and scripts)',
    '  schema                 the API schema (OpenRPC JSON)',
    '  eval <code>            run JavaScript with `sb` connected and print the result: signalbox eval "sb.clocks.list()"',
    '  run <script.mjs> [args]  run a script file; its default export gets (sb, args)',
    '  ext logs [id]          recent extension output, then follow it (--lines N)',
    '  ext new <folder>       write a starter extension (--kind program|driver|panel|effect|instrument, --name, --id, --install)',
    '  project diff <a> <b>   what changed between two saved projects, in musical terms (no Signalbox needed)',
    '  project merge <base> <ours> <theirs>   keep both sets of changes (--out FILE; exit 1 on conflicts)',
    '  daemon [args]          run the headless engine (signalboxd)',
    '  render <scene> <wav>   render a scene offline (signalbox-render)',
    '  mcp                    run the MCP server for AI agents on stdio',
    '',
    'Options: --url ws://host:port/api (default $SIGNALBOX_URL or ws://127.0.0.1:7400/api), --token T,',
    '         --human (readable output), --timeout MS, --help',
    'Exit codes: 0 ok, 1 Signalbox refused the call, 2 bad arguments, 3 Signalbox not reachable.',
    'Reference: docs/cli/reference.md',
  ].join('\n');
}

// ---------------------------------------------------------------- tools beside the CLI

/** Finds an executable: $ENVVAR, then the build folder of this checkout, then next to the app, then PATH. */
export function findTool(name, envVar) {
  const candidates = [process.env[envVar], join(repo, 'build', 'tools', name), join(repo, name), join(here, '..', '..', name)];
  for (const dir of (process.env.PATH ?? '').split(delimiter)) if (dir) candidates.push(join(dir, name));
  return candidates.find((c) => c && existsSync(c));
}

function passThrough(bin, args) {
  return new Promise((resolve) => {
    const child = spawn(bin, args, { stdio: 'inherit' });
    child.on('exit', (code, signal) => resolve(signal ? 128 : code ?? 0));
    for (const s of ['SIGINT', 'SIGTERM']) process.on(s, () => child.kill(s));
  });
}

// ---------------------------------------------------------------- running

async function open(flags) {
  const c = new Connection({ url: flags.url, token: flags.token, client: 'signalbox-cli', reconnect: false, timeoutMs: flags.timeout ? Number(flags.timeout) : undefined });
  try {
    await c.open();
  } catch {
    const url = flags.url ?? process.env.SIGNALBOX_URL ?? 'ws://127.0.0.1:7400/api';
    const err = new Error(`Signalbox is not reachable at ${url}. Start the app, or run: signalbox daemon`);
    err.exit = EXIT.unreachable;
    throw err;
  }
  return c;
}

/**
 * Runs the CLI. io: { out(text), err(text), readStdin() }. Returns the exit code.
 */
export async function run(argv, io) {
  const { words, flags } = splitArgs(argv);
  const print = (value) => io.out(flags.human ? human(value) : JSON.stringify(value, null, 2));
  const [first, second, ...rest] = words;
  try {
    if (!first || first === 'help') {
      if (second) return run([second, ...rest, '--help'], io);
      io.out(mainHelp());
      return EXIT.ok;
    }
    if (first === 'version' || flags.version) {
      io.out(JSON.stringify({ cli: VERSION, api: API_VERSION }));
      return EXIT.ok;
    }
    if (first === 'commands') {
      print(commands.map(({ namespace, verb, method, summary, params }) => ({ command: `${namespace} ${verb}`, method, summary, params })));
      return EXIT.ok;
    }
    if (first === 'schema') {
      io.out(readFileSync(join(here, 'signalbox.openrpc.json'), 'utf8').trimEnd());
      return EXIT.ok;
    }
    if (first === 'daemon' || first === 'render') {
      const [name, env] = first === 'daemon' ? ['signalboxd', 'SIGNALBOXD'] : ['signalbox-render', 'SIGNALBOX_RENDER'];
      const bin = findTool(name, env);
      if (!bin) throw new UsageError(`cannot find ${name}: build it (see docs/BUILDING.md) or set ${env}`);
      return passThrough(bin, argv.slice(argv.indexOf(first) + 1));
    }
    if (first === 'mcp') {
      const bin = [join(repo, 'mcp', 'bin', 'signalbox-mcp.js')].find(existsSync);
      if (!bin) throw new UsageError('cannot find the MCP server (mcp/bin/signalbox-mcp.js)');
      return passThrough(process.execPath, [bin, ...argv.slice(argv.indexOf(first) + 1)]);
    }
    if (first === 'watch') return await watch([second, ...rest].filter(Boolean), flags, io);
    // `ext logs` follows output; `extensions logs` is the API method (recent lines, once).
    if (first === 'ext' && second === 'logs') return await extLogs(rest[0], flags, io);
    if (first === 'ext' && second === 'new') return await extNew(rest[0], flags, io, print);
    if (first === 'project' && second === 'diff' && !flags.help) return projectDiff(rest, flags, io, print);
    if (first === 'project' && second === 'merge' && !flags.help) return projectMerge(rest, flags, io);
    if (first === 'eval') return await evalCode(second, flags, io, print);
    if (first === 'run') return await runScript(second, rest, flags, io, print);
    if (first === 'call') {
      if (!second) throw new UsageError('usage: signalbox call <method> [json params]');
      const params = rest[0] !== undefined ? JSON.parse(readValue(rest[0], io)) : {};
      const c = await open(flags);
      try {
        print(await c.call(second, params));
      } finally {
        c.close();
      }
      return EXIT.ok;
    }

    const ns = SINGULAR[first] ?? first;
    if (!commands.some((c) => c.namespace === ns)) throw new UsageError(`unknown command "${first}". Try: signalbox help`);
    const cmd = findCommand(first, second);
    if (!cmd) {
      const list = commands.filter((c) => c.namespace === ns).map((c) => `  ${usageLine(c).padEnd(60)} ${c.summary}`);
      if (second && !flags.help) throw new UsageError(`unknown command "${first} ${second}". Commands:\n${list.join('\n')}`);
      io.out(list.join('\n'));
      return EXIT.ok;
    }
    if (flags.help) {
      io.out(commandHelp(cmd));
      return EXIT.ok;
    }
    const params = buildParams(cmd, rest, flags, io);
    const c = await open(flags);
    try {
      const result = await c.call(cmd.method, params);
      if (!flags.quiet) print(result);
    } finally {
      c.close();
    }
    return EXIT.ok;
  } catch (err) {
    if (err instanceof UsageError) {
      io.err(`signalbox: ${err.message}`);
      return EXIT.usage;
    }
    if (err instanceof SignalboxError) {
      io.err(JSON.stringify({ error: { code: err.code, message: err.message, ...(err.data !== undefined ? { data: err.data } : {}) } }));
      return err.code === -32602 ? EXIT.usage : EXIT.apiError;
    }
    if (err instanceof SyntaxError) {
      io.err(`signalbox: bad JSON: ${err.message}`);
      return EXIT.usage;
    }
    io.err(`signalbox: ${err.message}`);
    return err.exit ?? EXIT.apiError;
  }
}

async function watch(names, flags, io) {
  const known = events.map((e) => e.name);
  const list = names.length ? names : ['transport.changed', 'clocks.changed', 'clocks.tick'];
  for (const n of list) if (!known.includes(n)) throw new UsageError(`unknown event "${n}". Events: ${known.join(', ')}`);
  const max = flags.count ? Number(flags.count) : Infinity;
  const c = await open(flags);
  let n = 0;
  await new Promise((resolve) => {
    const timer = flags.seconds ? setTimeout(resolve, Number(flags.seconds) * 1000) : null;
    for (const name of list)
      c.on(name, (params) => {
        if (n >= max) return;
        n++;
        io.out(flags.human ? `${name}  ${JSON.stringify(params)}` : JSON.stringify({ event: name, params }));
        if (n >= max) {
          if (timer) clearTimeout(timer);
          resolve();
        }
      });
    c.onState((s) => s === 'closed' && resolve());
    process.once('SIGINT', resolve);
  });
  c.close();
  return EXIT.ok;
}

async function connected(flags, client) {
  try {
    return await connect({ url: flags.url, token: flags.token, client, reconnect: false, timeoutMs: flags.timeout ? Number(flags.timeout) : undefined });
  } catch (err) {
    if (err instanceof SignalboxError && err.code !== -32000) throw err;
    const url = flags.url ?? process.env.SIGNALBOX_URL ?? 'ws://127.0.0.1:7400/api';
    const e = new Error(`Signalbox is not reachable at ${url}. Start the app, or run: signalbox daemon`);
    e.exit = EXIT.unreachable;
    throw e;
  }
}

const AsyncFunction = (async () => {}).constructor;

/** Compiles code as an expression when it is one, else as statements (which `return` a result). */
export function compile(code) {
  try {
    return new AsyncFunction('sb', 'args', `return (${code}\n);`);
  } catch (err) {
    if (!(err instanceof SyntaxError)) throw err;
    return new AsyncFunction('sb', 'args', code);
  }
}

async function evalCode(code, flags, io, print) {
  if (!code || flags.help) {
    const text = [
      'signalbox eval <code>   (code, @file.js or - for stdin)',
      '',
      'Runs JavaScript with `sb`, the connected SDK, and prints what it gives back as JSON.',
      'An expression is awaited: signalbox eval "sb.clocks.list()"',
      'Statements work too, with return: signalbox eval "const t = await sb.tracks.list(); return t.tracks.length"',
    ].join('\n');
    if (!flags.help) throw new UsageError(text);
    io.out(text);
    return EXIT.ok;
  }
  let fn;
  try {
    fn = compile(readValue(code, io));
  } catch (err) {
    throw new UsageError(`the code does not parse: ${err.message}`);
  }
  const sb = await connected(flags, 'signalbox eval');
  try {
    const result = await fn(sb, []);
    if (result !== undefined && !flags.quiet) print(result);
  } finally {
    sb.close();
  }
  return EXIT.ok;
}

async function runScript(file, args, flags, io, print) {
  if (!file || flags.help) {
    const text = [
      'signalbox run <script.mjs> [args ...]',
      '',
      'Runs a script. When it has a default export, that function is called with (sb, args): sb is the',
      'connected SDK, and what it returns is printed as JSON. A script without one just runs; it can',
      'connect by itself with: const { connect } = await import(process.env.SIGNALBOX_SDK)',
    ].join('\n');
    if (!flags.help) throw new UsageError(text);
    io.out(text);
    return EXIT.ok;
  }
  const path = resolve(file);
  if (!existsSync(path)) throw new UsageError(`no such script: ${file}`);
  process.env.SIGNALBOX_SDK ??= import.meta.resolve('@signalbox/sdk');
  if (flags.url) process.env.SIGNALBOX_URL = flags.url;
  if (flags.token) process.env.SIGNALBOX_TOKEN = flags.token;
  const mod = await import(pathToFileURL(path).href);
  if (typeof mod.default !== 'function') return EXIT.ok;
  const sb = await connected(flags, `signalbox run ${file}`);
  try {
    const result = await mod.default(sb, args);
    if (result !== undefined && !flags.quiet) print(result);
  } finally {
    sb.close();
  }
  return EXIT.ok;
}

const reading = (path) => {
  try {
    return readProject(path);
  } catch (err) {
    throw new UsageError(err.message);
  }
};

function projectDiff(paths, flags, io, print) {
  if (paths.length !== 2) throw new UsageError('usage: signalbox project diff <a> <b>   (each a .signalbox folder or a project.json)');
  const changes = diffProjects(reading(paths[0]), reading(paths[1]));
  if (flags.human) io.out(diffText(changes));
  else print({ same: changes.length === 0, changes: changes.map(({ where, change, text }) => ({ where, change, text })) });
  return EXIT.ok;
}

function projectMerge(paths, flags, io) {
  if (paths.length !== 3 || flags.out === true)
    throw new UsageError('usage: signalbox project merge <base> <ours> <theirs> [--out FILE]   (each a .signalbox folder or a project.json)');
  const { project, conflicts } = mergeProjects(...paths.map(reading));
  const text = JSON.stringify(project, null, 2);
  if (flags.out) writeFileSync(flags.out, text + '\n');
  else io.out(text);
  for (const c of conflicts) io.err(`conflict: ${c.text}`);
  return conflicts.length ? EXIT.apiError : EXIT.ok;
}

async function extNew(folder, flags, io, print) {
  if (flags.help || !folder) {
    const text = [
      'signalbox ext new <folder> [--kind program|driver|panel|effect|instrument] [--name "My thing"] [--id org.example.my-thing] [--install]',
      '',
      'Writes a starter extension that installs and runs as it is: manifest, main.js (or, for a sound, a',
      'Faust module with presets), README.md and an AGENTS.md for coding agents. The folder must be new or',
      'empty. --install also installs it in the running Signalbox.',
      '',
      'Kinds:',
      ...Object.entries(KINDS).map(([k, v]) => `  ${k.padEnd(11)} ${v}`),
    ].join('\n');
    if (!flags.help) throw new UsageError(text);
    io.out(text);
    return EXIT.ok;
  }
  for (const f of ['kind', 'name', 'id']) if (flags[f] === true) throw new UsageError(`--${f} needs a value`);
  let made;
  try {
    made = writeStarter(folder, { kind: flags.kind, name: flags.name, id: flags.id, apiVersion: API_VERSION });
  } catch (err) {
    throw new UsageError(err.message);
  }
  if (flags.install) {
    const c = await open(flags);
    try {
      made.installed = await c.call('extensions.install', { path: made.folder });
    } finally {
      c.close();
    }
  } else made.next = `signalbox extensions install ${JSON.stringify(made.folder)}`;
  print(made);
  return EXIT.ok;
}

async function extLogs(id, flags, io) {
  const c = await open(flags);
  const show = (e) => io.out(flags.human ? `${e.extension} [${e.stream}] ${e.line}` : JSON.stringify(e));
  // Start with what was printed before we were listening.
  const ids = id ? [id] : (await c.call('extensions.list', {})).extensions.map((x) => x.id);
  for (const x of ids) {
    const { lines } = await c.call('extensions.logs', { extension: x, lines: Number(flags.lines ?? 20) });
    for (const l of lines) show({ extension: x, stream: l.stream, line: l.line });
  }
  await new Promise((resolve) => {
    c.on('extensions.log', (e) => {
      if (!id || e.extension === id) io.out(flags.human ? `${e.extension} [${e.stream}] ${e.line}` : JSON.stringify(e));
    });
    c.onState((s) => s === 'closed' && resolve());
    if (flags.seconds) setTimeout(resolve, Number(flags.seconds) * 1000);
    process.once('SIGINT', resolve);
  });
  c.close();
  return EXIT.ok;
}
