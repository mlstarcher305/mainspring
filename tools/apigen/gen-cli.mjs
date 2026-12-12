// Generates the signalbox CLI's command table (cli/src/commands.generated.js)
// and its reference (docs/cli/reference.md) from the API schema: one command
// per method, `signalbox <namespace> <verb>`, required parameters positional
// in schema order, optional ones as --flags.
// SPDX-License-Identifier: MIT
import { HEADER, resolveRef } from './lib.mjs';

const SKIP = new Set(['events.subscribe', 'events.unsubscribe']); // `signalbox watch` covers these

export const kebab = (s) => s.replace(/[A-Z]/g, (c) => '-' + c.toLowerCase());

function kindOf(doc, schema) {
  let s = schema;
  while (s.$ref) s = resolveRef(doc, s.$ref);
  if (s.oneOf || s.anyOf) return { type: 'json' };
  const type = Array.isArray(s.type) ? 'json' : s.type;
  return {
    type: type === 'array' || type === 'object' ? 'json' : type,
    ...(s.enum ? { enum: s.enum } : {}),
  };
}

/** How a value is written on the command line. */
export function argText(v) {
  if (typeof v === 'string') return v;
  if (typeof v === 'number' || typeof v === 'boolean') return String(v);
  return JSON.stringify(v);
}

/** The argv (after `signalbox`) for calling `cmd` with `params`. */
export function exampleArgv(cmd, params) {
  const argv = [cmd.namespace, cmd.verb];
  for (const p of cmd.params.filter((x) => x.positional)) if (p.name in params) argv.push(argText(params[p.name]));
  for (const p of cmd.params.filter((x) => !x.positional)) {
    if (!(p.name in params)) continue;
    if (p.type === 'boolean' && params[p.name] === true) argv.push(`--${p.flag}`);
    else argv.push(`--${p.flag}`, argText(params[p.name]));
  }
  return argv;
}

export function shellQuote(a) {
  return /^[\w@%+=:,./-]+$/.test(a) ? a : `'${a.replace(/'/g, `'\\''`)}'`;
}

export function cliCommands(doc) {
  return doc.methods
    .filter((m) => !SKIP.has(m.name))
    .map((m) => {
      const [namespace, name] = m.name.split('.');
      const cmd = {
        namespace,
        verb: kebab(name),
        method: m.name,
        summary: m.summary,
        ...(m.description ? { description: m.description } : {}),
        ...(m['x-local-only'] ? { localOnly: true } : {}),
        params: m.params.map((p) => ({
          name: p.name,
          flag: kebab(p.name),
          required: !!p.required,
          positional: !!p.required,
          ...kindOf(doc, p.schema),
          description: p.description,
        })),
      };
      const ex = m.examples.find((e) => !e['x-error']);
      if (ex) cmd.example = { name: ex.name, argv: exampleArgv(cmd, Object.fromEntries(ex.params.map((p) => [p.name, p.value]))) };
      return cmd;
    });
}

export function usage(cmd) {
  const pos = cmd.params.filter((p) => p.positional).map((p) => `<${p.flag}>`);
  const opt = cmd.params.filter((p) => !p.positional).map((p) => (p.type === 'boolean' ? `[--${p.flag}]` : `[--${p.flag} <${p.type === 'json' ? 'json' : p.type}>]`));
  return ['signalbox', cmd.namespace, cmd.verb, ...pos, ...opt].join(' ');
}

export function generateCli(doc) {
  const out = [];
  out.push(`// ${HEADER('gen-cli.mjs')}`);
  out.push('// SPDX-License-Identifier: MIT');
  out.push('');
  out.push(`export const API_VERSION = ${JSON.stringify(doc.info.version)};`);
  out.push('');
  out.push('/** One command per API method. */');
  out.push(`export const commands = ${JSON.stringify(cliCommands(doc), null, 2)};`);
  out.push('');
  out.push('/** Every event, for `signalbox watch`. */');
  out.push(`export const events = ${JSON.stringify(doc['x-events'].map((e) => ({ name: e.name, summary: e.summary })), null, 2)};`);
  out.push('');
  return out.join('\n');
}

export function generateCliReference(doc) {
  const cmds = cliCommands(doc);
  const out = [];
  out.push(`<!-- ${HEADER('gen-cli.mjs')} -->`);
  out.push('');
  out.push('# signalbox command reference');
  out.push('');
  out.push(`Every API method as a command (API ${doc.info.version}). Required parameters are positional, in the order shown; optional ones are flags. Lists and objects are JSON (or \`@file.json\`, or \`-\` for stdin). Output is JSON unless you pass \`--human\`. See [the CLI guide](../guides/command-line.md) for options, exit codes and the extra commands (\`watch\`, \`call\`, \`eval\`, \`run\`, \`ext new\`, \`ext logs\`, \`project diff\`, \`project merge\`, \`daemon\`, \`render\`, \`mcp\`).`);
  out.push('');
  let ns = '';
  for (const c of cmds) {
    if (c.namespace !== ns) {
      ns = c.namespace;
      out.push(`## ${ns}`);
      out.push('');
    }
    out.push(`### signalbox ${c.namespace} ${c.verb}`);
    out.push('');
    out.push(c.summary + (c.localOnly ? ' Only from this computer.' : ''));
    out.push('');
    out.push('```');
    out.push(usage(c));
    out.push('```');
    out.push('');
    if (c.params.length) {
      for (const p of c.params) {
        const kind = p.enum ? p.enum.map((e) => JSON.stringify(e)).join(' | ') : p.type;
        out.push(`- \`${p.positional ? `<${p.flag}>` : `--${p.flag}`}\` (${kind}): ${p.description}`);
      }
      out.push('');
    }
    if (c.example) {
      out.push(`Example, ${c.example.name.charAt(0).toLowerCase() + c.example.name.slice(1)}:`);
      out.push('');
      out.push('```sh');
      out.push(['signalbox', ...c.example.argv].map(shellQuote).join(' '));
      out.push('```');
      out.push('');
    }
  }
  return out.join('\n');
}
