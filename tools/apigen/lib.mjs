// Mainspring API generators: shared helpers.
// SPDX-License-Identifier: MIT
//
// Everything generated from api/mainspring.openrpc.json goes through here, so
// the SDK, the docs and the contract tests read the schema the same way.

import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

export const repoRoot = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
export const schemaPath = join(repoRoot, 'api', 'mainspring.openrpc.json');

export function loadSchema() {
  return JSON.parse(readFileSync(schemaPath, 'utf8'));
}

// Keywords the C++ validator implements. A schema that uses any other
// keyword could promise something the server does not enforce, so it fails.
const KNOWN = new Set([
  'type', 'enum', 'const', 'required', 'properties', 'additionalProperties', 'items', 'minItems', 'maxItems',
  'minLength', 'maxLength', 'minimum', 'maximum', 'exclusiveMinimum', 'exclusiveMaximum', 'oneOf', 'anyOf',
  '$ref', 'description', 'title', 'default', 'examples',
]);

export function resolveRef(doc, ref) {
  if (!ref.startsWith('#/')) throw new Error(`only local $ref is supported: ${ref}`);
  let cur = doc;
  for (const part of ref.slice(2).split('/')) {
    cur = cur?.[part.replace(/~1/g, '/').replace(/~0/g, '~')];
    if (cur === undefined) throw new Error(`$ref points nowhere: ${ref}`);
  }
  return cur;
}

export function refName(ref) {
  return ref.split('/').pop();
}

function lintSchema(doc, s, where, problems) {
  if (typeof s === 'boolean' || s == null) return;
  for (const k of Object.keys(s)) if (!KNOWN.has(k)) problems.push(`${where}: unsupported keyword "${k}"`);
  if (s.$ref) resolveRef(doc, s.$ref);
  for (const [k, v] of Object.entries(s.properties ?? {})) lintSchema(doc, v, `${where}.${k}`, problems);
  if (s.items) lintSchema(doc, s.items, `${where}[]`, problems);
  if (typeof s.additionalProperties === 'object') lintSchema(doc, s.additionalProperties, `${where}{}`, problems);
  for (const sub of [...(s.oneOf ?? []), ...(s.anyOf ?? [])]) lintSchema(doc, sub, where, problems);
}

// Checks the rules the generators and the server rely on. Returns a list of problems.
export function lint(doc) {
  const problems = [];
  const names = new Set();
  for (const [name, s] of Object.entries(doc.components?.schemas ?? {})) lintSchema(doc, s, `schemas.${name}`, problems);
  for (const m of doc.methods) {
    if (!/^[a-z]+\.[a-zA-Z]+$/.test(m.name)) problems.push(`${m.name}: method names are namespace.verb`);
    if (names.has(m.name)) problems.push(`${m.name}: duplicate`);
    names.add(m.name);
    if (!m.summary) problems.push(`${m.name}: needs a summary`);
    if (!m.examples?.length) problems.push(`${m.name}: needs at least one example (the contract tests run them)`);
    if (m['x-local-only'] && m['x-osc']) problems.push(`${m.name}: local-only methods cannot be reachable over OSC`);
    if (!('x-osc' in m)) problems.push(`${m.name}: say whether it is reachable over OSC ("x-osc": {"args": [...]} or null)`);
    const paramNames = m.params.map((p) => p.name);
    for (const p of m.params) {
      if (!p.description) problems.push(`${m.name}(${p.name}): needs a description`);
      lintSchema(doc, p.schema, `${m.name}(${p.name})`, problems);
    }
    lintSchema(doc, m.result.schema, `${m.name} result`, problems);
    for (const a of m['x-osc']?.args ?? []) if (!paramNames.includes(a)) problems.push(`${m.name}: OSC arg ${a} is not a param`);
    for (const ex of m.examples ?? []) {
      for (const step of ex['x-setup'] ?? []) if (!doc.methods.some((x) => x.name === step.method)) problems.push(`${m.name} example "${ex.name}": setup calls unknown method ${step.method}`);
      for (const p of ex.params) if (!paramNames.includes(p.name)) problems.push(`${m.name} example "${ex.name}": unknown param ${p.name}`);
      const params = Object.fromEntries(ex.params.map((p) => [p.name, p.value]));
      const err = validate(doc, params, paramsSchema(m));
      if (err) problems.push(`${m.name} example "${ex.name}" params: ${err.path} ${err.message}`);
      if (!ex.result && !ex['x-error']) problems.push(`${m.name} example "${ex.name}": needs a result or an x-error code`);
      if (ex['x-error'] && !Object.values(doc.components.errors).some((e) => e.code === ex['x-error']) && ex['x-error'] > -32000)
        problems.push(`${m.name} example "${ex.name}": x-error ${ex['x-error']} is not in components.errors`);
      const rerr = ex.result ? validate(doc, ex.result.value, m.result.schema) : null;
      if (rerr) problems.push(`${m.name} example "${ex.name}" result: ${rerr.path} ${rerr.message}`);
    }
    for (const e of m['x-emits'] ?? []) if (!doc['x-events'].some((x) => x.name === e)) problems.push(`${m.name}: emits unknown event ${e}`);
  }
  for (const e of doc['x-events'] ?? []) {
    lintSchema(doc, e.schema, `event ${e.name}`, problems);
    const err = validate(doc, e.example, e.schema);
    if (err) problems.push(`event ${e.name} example: ${err.path} ${err.message}`);
  }
  return problems;
}

export function paramsSchema(m) {
  return {
    type: 'object',
    properties: Object.fromEntries(m.params.map((p) => [p.name, p.schema])),
    required: m.params.filter((p) => p.required).map((p) => p.name),
    additionalProperties: false,
  };
}

// A JavaScript twin of the C++ validator (server/src/Schema.cpp). The two are
// written independently on purpose; the contract tests check the server with
// this one.
export function validate(doc, v, s, path = '') {
  if (s === true || s == null) return null;
  if (s === false) return { path, message: 'no value is allowed here' };
  while (s.$ref) s = resolveRef(doc, s.$ref);
  const typeOf = (x) => (x === null ? 'null' : Array.isArray(x) ? 'array' : Number.isInteger(x) ? 'integer' : typeof x);
  const is = (x, t) => (t === 'number' ? typeof x === 'number' : t === 'integer' ? Number.isInteger(x) : typeOf(x) === t || (t === 'object' && typeOf(x) === 'object'));
  const fail = (message) => ({ path, message });
  if (s.type) {
    const types = Array.isArray(s.type) ? s.type : [s.type];
    if (!types.some((t) => is(v, t))) return fail(`must be ${types.join(' or ')}, not ${typeOf(v)}`);
  }
  if ('const' in s && JSON.stringify(v) !== JSON.stringify(s.const)) return fail(`must be ${JSON.stringify(s.const)}`);
  if (s.enum && !s.enum.some((e) => JSON.stringify(e) === JSON.stringify(v))) return fail(`must be one of ${JSON.stringify(s.enum)}`);
  if (typeof v === 'number') {
    if (s.minimum !== undefined && v < s.minimum) return fail(`must be at least ${s.minimum}`);
    if (s.maximum !== undefined && v > s.maximum) return fail(`must be at most ${s.maximum}`);
    if (s.exclusiveMinimum !== undefined && v <= s.exclusiveMinimum) return fail(`must be more than ${s.exclusiveMinimum}`);
    if (s.exclusiveMaximum !== undefined && v >= s.exclusiveMaximum) return fail(`must be less than ${s.exclusiveMaximum}`);
  }
  if (typeof v === 'string') {
    const n = [...v].length;
    if (s.minLength !== undefined && n < s.minLength) return fail(`must be at least ${s.minLength} characters`);
    if (s.maxLength !== undefined && n > s.maxLength) return fail(`must be at most ${s.maxLength} characters`);
  }
  if (Array.isArray(v)) {
    if (s.minItems !== undefined && v.length < s.minItems) return fail(`must have at least ${s.minItems} items`);
    if (s.maxItems !== undefined && v.length > s.maxItems) return fail(`must have at most ${s.maxItems} items`);
    if (s.items) for (let i = 0; i < v.length; i++) { const e = validate(doc, v[i], s.items, `${path}/${i}`); if (e) return e; }
  }
  if (typeOf(v) === 'object') {
    for (const r of s.required ?? []) if (!(r in v)) return { path: `${path}/${r}`, message: `'${r}' is required` };
    for (const [k, val] of Object.entries(v)) {
      if (s.properties && k in s.properties) {
        const e = validate(doc, val, s.properties[k], `${path}/${k}`);
        if (e) return e;
      } else if (s.additionalProperties === false) {
        return { path: `${path}/${k}`, message: `'${k}' is not a known property` };
      } else if (typeof s.additionalProperties === 'object') {
        const e = validate(doc, val, s.additionalProperties, `${path}/${k}`);
        if (e) return e;
      }
    }
  }
  if (s.oneOf) {
    const errs = s.oneOf.map((sub) => validate(doc, v, sub, path));
    const ok = errs.filter((e) => !e).length;
    if (ok === 0) return errs[0];
    if (ok > 1) return fail('matches more than one allowed form');
  }
  if (s.anyOf) {
    const errs = s.anyOf.map((sub) => validate(doc, v, sub, path));
    if (!errs.some((e) => !e)) return errs[0];
  }
  return null;
}

// ------------------------------------------------------------------ TypeScript types

export function tsType(doc, s, indent = '') {
  if (s === true || s == null) return 'unknown';
  if (s.$ref) return refName(s.$ref);
  if ('const' in s) return JSON.stringify(s.const);
  if (s.enum) return s.enum.map((e) => JSON.stringify(e)).join(' | ');
  if (s.oneOf || s.anyOf) return (s.oneOf ?? s.anyOf).map((x) => tsType(doc, x, indent)).join(' | ');
  const types = Array.isArray(s.type) ? s.type : [s.type];
  const parts = types.map((t) => {
    switch (t) {
      case 'string': return 'string';
      case 'number':
      case 'integer': return 'number';
      case 'boolean': return 'boolean';
      case 'null': return 'null';
      case 'array': {
        const inner = tsType(doc, s.items ?? true, indent);
        return /[|&]/.test(inner) ? `Array<${inner}>` : `${inner}[]`;
      }
      case 'object': return tsObject(doc, s, indent);
      default: return 'unknown';
    }
  });
  return parts.join(' | ');
}

export function tsObject(doc, s, indent = '') {
  const props = Object.entries(s.properties ?? {});
  if (!props.length) return s.additionalProperties === false ? 'Record<string, never>' : 'Record<string, unknown>';
  const req = new Set(s.required ?? []);
  const inner = indent + '  ';
  const lines = props.map(([k, v]) => {
    const doc_ = v.description ? `${inner}/** ${v.description} */\n` : '';
    return `${doc_}${inner}${k}${req.has(k) ? '' : '?'}: ${tsType(doc, v, inner)};`;
  });
  return `{\n${lines.join('\n')}\n${indent}}`;
}

// OSC arguments for an example: positional, with null (OSC nil) for skipped
// optional parameters before the last one given.
export function oscArgsFor(m, params) {
  const names = m['x-osc']?.args ?? [];
  let last = -1;
  names.forEach((n, i) => { if (n in params) last = i; });
  return names.slice(0, last + 1).map((n) => (n in params ? params[n] : null));
}

export function camel(s) {
  return s.replace(/[.-](\w)/g, (_, c) => c.toUpperCase());
}

export function pascal(s) {
  const c = camel(s);
  return c[0].toUpperCase() + c.slice(1);
}

export const HEADER = (what) =>
  `Generated from api/mainspring.openrpc.json by tools/apigen (${what}). Do not edit: change the schema and run npm run generate.`;
