// Generates the API reference (docs/api/index.html and docs/api/reference.md)
// from the schema. Nothing in docs/api is edited by hand.
// SPDX-License-Identifier: MIT
import { HEADER, oscArgsFor, refName, resolveRef, tsType } from './lib.mjs';

const esc = (s) => String(s).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

function constraints(doc, s) {
  if (!s) return '';
  if (s.$ref) {
    const target = resolveRef(doc, s.$ref);
    return constraints(doc, target);
  }
  const c = [];
  if (s.enum) c.push(`one of ${s.enum.map((e) => JSON.stringify(e)).join(', ')}`);
  if (s.minimum !== undefined) c.push(`≥ ${s.minimum}`);
  if (s.exclusiveMinimum !== undefined) c.push(`> ${s.exclusiveMinimum}`);
  if (s.maximum !== undefined) c.push(`≤ ${s.maximum}`);
  if (s.exclusiveMaximum !== undefined) c.push(`< ${s.exclusiveMaximum}`);
  if (s.minLength !== undefined) c.push(`${s.minLength} to ${s.maxLength ?? '∞'} characters`);
  else if (s.maxLength !== undefined) c.push(`up to ${s.maxLength} characters`);
  if (s.minItems !== undefined) c.push(`at least ${s.minItems} item${s.minItems === 1 ? '' : 's'}`);
  if (s.items) {
    const inner = constraints(doc, s.items);
    if (inner) c.push(`each ${inner}`);
  }
  return c.join(', ');
}

function typeLabel(doc, s) {
  return tsType(doc, s).replace(/\s+/g, ' ');
}

function errorsOf(doc, m) {
  return (m.errors ?? []).map((e) => (e.$ref ? { name: refName(e.$ref), ...resolveRef(doc, e.$ref) } : e));
}

function errorName(doc, code) {
  return Object.entries(doc.components.errors).find(([, e]) => e.code === code)?.[0] ?? 'error';
}

function requestJson(m, ex) {
  const params = Object.fromEntries(ex.params.map((p) => [p.name, p.value]));
  return JSON.stringify({ jsonrpc: '2.0', id: 1, method: m.name, params }, null, 2);
}

function oscLine(m, ex) {
  if (!m['x-osc']) return null;
  const params = Object.fromEntries(ex.params.map((p) => [p.name, p.value]));
  const args = oscArgsFor(m, params).map((a) => (a === null ? 'nil' : typeof a === 'string' ? `"${a}"` : JSON.stringify(a)));
  return ['/signalbox/' + m.name.replace('.', '/'), ...args].join(' ');
}

function sdkLine(m, ex) {
  const [ns, verb] = m.name.split('.');
  const params = Object.fromEntries(ex.params.map((p) => [p.name, p.value]));
  const arg = Object.keys(params).length ? JSON.stringify(params).replace(/"(\w+)":/g, '$1: ').replace(/,/g, ', ').replace(/^\{/, '{ ').replace(/\}$/, ' }') : '';
  return `await ms.${ns}.${verb}(${arg});`;
}

// ------------------------------------------------------------------ Markdown

export function generateMarkdown(doc) {
  const L = [];
  L.push(`<!-- ${HEADER('gen-docs.mjs')} -->`);
  L.push('');
  L.push(`# ${doc.info.title} ${doc.info.version}`);
  L.push('');
  L.push(doc.info.description);
  L.push('');
  L.push('Machine-readable schema: [`signalbox.openrpc.json`](signalbox.openrpc.json) (OpenRPC 1.3). A running Signalbox also serves it at `/api/schema`.');
  L.push('');
  for (const c of doc.info['x-concepts']) {
    L.push(`## ${c.title}`);
    L.push('');
    L.push(c.body);
    L.push('');
  }
  L.push('## Methods');
  L.push('');
  for (const m of doc.methods) {
    L.push(`### ${m.name}`);
    L.push('');
    L.push(m.summary + (m.description ? ' ' + m.description : ''));
    L.push('');
    if (m.params.length) {
      L.push('| Parameter | Type | Required | Description |');
      L.push('|---|---|---|---|');
      for (const p of m.params) {
        const c = constraints(doc, p.schema);
        L.push(`| \`${p.name}\` | \`${typeLabel(doc, p.schema).replace(/\|/g, '\\|')}\` | ${p.required ? 'yes' : 'no'} | ${p.description}${c ? ` (${c})` : ''} |`);
      }
    } else {
      L.push('No parameters.');
    }
    L.push('');
    L.push(`Result: \`${typeLabel(doc, m.result.schema).replace(/\n/g, ' ')}\``);
    L.push('');
    const errs = errorsOf(doc, m);
    if (errs.length) {
      L.push('Errors: ' + errs.map((e) => `${e.code} ${e.message} (${e.data})`).join('; '));
      L.push('');
    }
    L.push(m['x-osc'] ? `OSC: \`/signalbox/${m.name.replace('.', '/')}\`${m['x-osc'].args.length ? ' with arguments ' + m['x-osc'].args.map((a) => '`' + a + '`').join(', ') : ''}` : 'OSC: not available.');
    L.push('');
    if (m['x-emits']?.length) {
      L.push('Sends: ' + m['x-emits'].map((e) => `\`${e}\``).join(', '));
      L.push('');
    }
    for (const ex of m.examples) {
      L.push(`Example, ${ex.name}${ex['x-setup']?.length ? ` (after ${ex['x-setup'].map((x) => x.method).join(', ')})` : ''}:`);
      L.push('');
      L.push('```ts');
      L.push(sdkLine(m, ex));
      L.push('```');
      L.push('');
      L.push('```json');
      L.push(requestJson(m, ex));
      L.push('```');
      L.push('');
      L.push('```json');
      L.push(ex['x-error'] ? `// error ${ex['x-error']}` : JSON.stringify(ex.result.value, null, 2));
      L.push('```');
      L.push('');
    }
  }
  L.push('## Events');
  L.push('');
  for (const e of doc['x-events']) {
    L.push(`### ${e.name}`);
    L.push('');
    L.push(e.summary);
    L.push('');
    L.push(`Data: \`${typeLabel(doc, e.schema)}\``);
    L.push('');
    L.push('```json');
    L.push(JSON.stringify({ jsonrpc: '2.0', method: e.name, params: e.example }, null, 2));
    L.push('```');
    L.push('');
  }
  L.push('## Types');
  L.push('');
  for (const [name, s] of Object.entries(doc.components.schemas)) {
    L.push(`### ${name}`);
    L.push('');
    if (s.description) {
      L.push(s.description);
      L.push('');
    }
    L.push('```ts');
    L.push(`type ${name} = ${tsType(doc, s)};`);
    L.push('```');
    L.push('');
  }
  L.push('## Error codes');
  L.push('');
  L.push('| Code | Name | Meaning |');
  L.push('|---|---|---|');
  for (const [name, e] of Object.entries(doc.components.errors)) L.push(`| ${e.code} | ${name} | ${e.message}: ${e.data} |`);
  L.push('');
  return L.join('\n');
}

// ------------------------------------------------------------------ HTML

const CSS = `
:root{--bg:#f7f5f0;--fg:#1d1b18;--muted:#6b665d;--line:#e2ddd2;--card:#fff;--accent:#b4501e;--code:#f1ede4;--mono:ui-monospace,SFMono-Regular,Menlo,monospace}
@media (prefers-color-scheme:dark){:root{--bg:#141311;--fg:#ece8e0;--muted:#9a948a;--line:#2c2a26;--card:#1c1b18;--accent:#e58a55;--code:#23211d}}
*{box-sizing:border-box}html{scroll-padding-top:16px}
body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.55 -apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif}
a{color:var(--accent);text-decoration:none}a:hover{text-decoration:underline}
.layout{display:grid;grid-template-columns:250px 1fr;max-width:1200px;margin:0 auto}
nav{position:sticky;top:0;height:100vh;overflow:auto;padding:28px 18px;border-right:1px solid var(--line);font-size:13.5px}
nav h1{font-size:17px;margin:0 0 2px}nav .v{color:var(--muted);font-size:12px;margin-bottom:18px}
nav h2{font-size:11px;text-transform:uppercase;letter-spacing:.08em;color:var(--muted);margin:18px 0 6px}
nav a{display:block;padding:2px 0;color:var(--fg);font-family:var(--mono);font-size:12.5px}nav a.c{font-family:inherit;font-size:13.5px}
main{padding:32px 44px 80px;min-width:0}
h1.title{font-size:30px;margin:0 0 8px;letter-spacing:-.01em}.lead{color:var(--muted);max-width:720px;margin-bottom:28px}
h2.sec{font-size:13px;text-transform:uppercase;letter-spacing:.08em;color:var(--muted);margin:44px 0 12px;border-bottom:1px solid var(--line);padding-bottom:6px}
.concept{max-width:760px;margin:0 0 18px}.concept h3{margin:0 0 4px;font-size:16px}
.m{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:20px 22px;margin:0 0 18px}
.m h3{font-family:var(--mono);font-size:17px;margin:0 0 4px}.m .sum{margin:0 0 8px}.m .desc{color:var(--muted);margin:0 0 12px}
.tags{display:flex;gap:6px;flex-wrap:wrap;margin:6px 0 12px}.tag{font-size:11.5px;padding:2px 8px;border-radius:99px;background:var(--code);color:var(--muted)}
table{border-collapse:collapse;width:100%;font-size:13.5px;margin:6px 0 12px}th,td{text-align:left;padding:6px 8px;border-top:1px solid var(--line);vertical-align:top}
th{font-weight:600;color:var(--muted);font-size:12px;border-top:0}
code,pre{font-family:var(--mono);font-size:12.5px}td code{background:var(--code);padding:1px 5px;border-radius:4px}
pre{background:var(--code);padding:12px 14px;border-radius:8px;overflow:auto;margin:6px 0}
.ex{display:grid;grid-template-columns:1fr 1fr;gap:10px}.ex .lbl{font-size:11.5px;color:var(--muted);margin-top:8px}
.req{color:var(--accent);font-size:12px}
@media (max-width:860px){.layout{grid-template-columns:1fr}nav{position:static;height:auto;border-right:0;border-bottom:1px solid var(--line)}main{padding:20px}.ex{grid-template-columns:1fr}}
`;

export function generateHtml(doc) {
  const H = [];
  const byNs = new Map();
  for (const m of doc.methods) {
    const ns = m.name.split('.')[0];
    if (!byNs.has(ns)) byNs.set(ns, []);
    byNs.get(ns).push(m);
  }
  H.push('<!DOCTYPE html>');
  H.push(`<!-- ${HEADER('gen-docs.mjs')} -->`);
  H.push('<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">');
  H.push(`<title>${esc(doc.info.title)} ${esc(doc.info.version)} reference</title><style>${CSS}</style></head><body><div class="layout">`);
  H.push('<nav>');
  H.push(`<h1>Signalbox API</h1><div class="v">v${esc(doc.info.version)} · <a style="display:inline" href="signalbox.openrpc.json">schema</a> · <a style="display:inline" href="reference.md">markdown</a></div>`);
  H.push('<h2>Concepts</h2>');
  for (const c of doc.info['x-concepts']) H.push(`<a class="c" href="#c-${esc(c.title.toLowerCase().replace(/\W+/g, '-'))}">${esc(c.title)}</a>`);
  for (const [ns, ms] of byNs) {
    H.push(`<h2>${esc(ns)}</h2>`);
    for (const m of ms) H.push(`<a href="#${esc(m.name)}">${esc(m.name)}</a>`);
  }
  H.push('<h2>Event notifications</h2>');
  for (const e of doc['x-events']) H.push(`<a href="#event-${esc(e.name)}">${esc(e.name)}</a>`);
  H.push('<h2>Types</h2>');
  for (const name of Object.keys(doc.components.schemas)) H.push(`<a href="#type-${esc(name)}">${esc(name)}</a>`);
  H.push('</nav><main>');
  H.push(`<h1 class="title">${esc(doc.info.title)}</h1><p class="lead">${esc(doc.info.description)}</p>`);
  H.push('<h2 class="sec">Concepts</h2>');
  for (const c of doc.info['x-concepts'])
    H.push(`<div class="concept" id="c-${esc(c.title.toLowerCase().replace(/\W+/g, '-'))}"><h3>${esc(c.title)}</h3><p>${esc(c.body)}</p></div>`);

  H.push('<h2 class="sec">Quick start</h2>');
  H.push(`<pre>import { connect } from '@signalbox/sdk';

const ms = await connect();                       // ws://127.0.0.1:7400/api
await ms.transport.play();
await ms.clocks.setTempo({ clock: 'a', bpm: 140 });
ms.on('clocks.tick', (t) =&gt; console.log(t.clocks.map((c) =&gt; \`\${c.id} \${c.bar}.\${c.beat}\`)));</pre>`);

  for (const [ns, ms] of byNs) {
    H.push(`<h2 class="sec">${esc(ns)}</h2>`);
    for (const m of ms) {
      H.push(`<section class="m" id="${esc(m.name)}"><h3>${esc(m.name)}</h3><p class="sum">${esc(m.summary)}</p>`);
      if (m.description) H.push(`<p class="desc">${esc(m.description)}</p>`);
      const tags = [];
      if (m['x-local-only']) tags.push('this computer only');
      if (m['x-show-lock']) tags.push('refused in show-safe mode');
      tags.push(m['x-osc'] ? `OSC /signalbox/${m.name.replace('.', '/')}${m['x-osc'].args.length ? ' ' + m['x-osc'].args.join(' ') : ''}` : 'WebSocket only');
      for (const e of m['x-emits'] ?? []) tags.push(`sends ${e}`);
      H.push(`<div class="tags">${tags.map((t) => `<span class="tag">${esc(t)}</span>`).join('')}</div>`);
      if (m.params.length) {
        H.push('<table><tr><th>Parameter</th><th>Type</th><th>Description</th></tr>');
        for (const p of m.params) {
          const c = constraints(doc, p.schema);
          H.push(`<tr><td><code>${esc(p.name)}</code>${p.required ? ' <span class="req">required</span>' : ''}</td><td><code>${esc(typeLabel(doc, p.schema))}</code></td><td>${esc(p.description)}${c ? ` <span style="color:var(--muted)">(${esc(c)})</span>` : ''}</td></tr>`);
        }
        H.push('</table>');
      }
      const rs = m.result.schema;
      H.push(`<div>Result: <code>${rs.$ref ? `<a href="#type-${esc(refName(rs.$ref))}">${esc(refName(rs.$ref))}</a>` : esc(typeLabel(doc, rs))}</code></div>`);
      const errs = errorsOf(doc, m);
      if (errs.length) H.push(`<div style="margin-top:6px">Errors: ${errs.map((e) => `<code>${e.code}</code> ${esc(e.message)}`).join(', ')}</div>`);
      for (const ex of m.examples) {
        H.push(`<div class="lbl" style="margin-top:14px;font-weight:600">${esc(ex.name)}${ex['x-setup']?.length ? ` <span style="font-weight:400">(after ${esc(ex['x-setup'].map((x) => x.method).join(', '))})</span>` : ''}</div>`);
        H.push(`<pre>${esc(sdkLine(m, ex))}</pre>`);
        H.push('<div class="ex"><div><div class="lbl">Request</div>');
        H.push(`<pre>${esc(requestJson(m, ex))}</pre></div><div><div class="lbl">${ex['x-error'] ? 'Error' : 'Result'}</div><pre>${esc(ex['x-error'] ? `error ${ex['x-error']} (${errorName(doc, ex['x-error'])})` : JSON.stringify(ex.result.value, null, 2))}</pre></div></div>`);
        const osc = oscLine(m, ex);
        if (osc) H.push(`<div class="lbl">OSC</div><pre>${esc(osc)}</pre>`);
      }
      H.push('</section>');
    }
  }
  H.push('<h2 class="sec">Events</h2>');
  for (const e of doc['x-events']) {
    H.push(`<section class="m" id="event-${esc(e.name)}"><h3>${esc(e.name)}</h3><p class="sum">${esc(e.summary)}</p>`);
    H.push(`<pre>${esc(`ms.on('${e.name}', (data) => { ... });`)}</pre>`);
    H.push(`<pre>${esc(JSON.stringify({ jsonrpc: '2.0', method: e.name, params: e.example }, null, 2))}</pre></section>`);
  }
  H.push('<h2 class="sec">Types</h2>');
  for (const [name, s] of Object.entries(doc.components.schemas)) {
    H.push(`<section class="m" id="type-${esc(name)}"><h3>${esc(name)}</h3>${s.description ? `<p class="desc">${esc(s.description)}</p>` : ''}`);
    H.push(`<pre>${esc(`type ${name} = ${tsType(doc, s)};`)}</pre></section>`);
  }
  H.push('<h2 class="sec">Error codes</h2><table><tr><th>Code</th><th>Name</th><th>Meaning</th></tr>');
  for (const [name, e] of Object.entries(doc.components.errors)) H.push(`<tr><td><code>${e.code}</code></td><td>${esc(name)}</td><td>${esc(e.message)}: ${esc(e.data)}</td></tr>`);
  H.push('</table></main></div></body></html>');
  return H.join('\n') + '\n';
}
