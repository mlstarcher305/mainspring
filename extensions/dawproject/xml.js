// A small XML reader and writer for project files: elements and attributes.
// Text between tags is kept only as `text`; comments, declarations and
// doctypes are skipped; entities are not expanded beyond the five built in
// and numeric ones. SPDX-License-Identifier: MIT

const named = { lt: '<', gt: '>', amp: '&', quot: '"', apos: "'" };

function unescape(s) {
  return s.replace(/&(#x[0-9a-fA-F]+|#[0-9]+|[a-zA-Z]+);/g, (all, e) => {
    if (e[0] === '#') {
      const code = e[1] === 'x' ? parseInt(e.slice(2), 16) : parseInt(e.slice(1), 10);
      return code > 0 && code <= 0x10ffff ? String.fromCodePoint(code) : '';
    }
    return named[e] ?? all;
  });
}

export function escape(s) {
  return String(s).replace(/[<>&"]/g, (c) => ({ '<': '&lt;', '>': '&gt;', '&': '&amp;', '"': '&quot;' })[c]);
}

/** Parses a document into { name, attrs, children, text }. */
export function parseXml(text) {
  let i = 0;
  const root = { name: '', attrs: {}, children: [], text: '' };
  const stack = [root];
  const fail = (what) => {
    throw new Error(`XML: ${what} near character ${i}`);
  };
  while (i < text.length) {
    const lt = text.indexOf('<', i);
    if (lt < 0) break;
    if (lt > i) stack[stack.length - 1].text += unescape(text.slice(i, lt));
    i = lt;
    if (text.startsWith('<!--', i)) {
      const e = text.indexOf('-->', i);
      if (e < 0) fail('a comment without an end');
      i = e + 3;
    } else if (text.startsWith('<![CDATA[', i)) {
      const e = text.indexOf(']]>', i);
      if (e < 0) fail('CDATA without an end');
      stack[stack.length - 1].text += text.slice(i + 9, e);
      i = e + 3;
    } else if (text[i + 1] === '?' || text[i + 1] === '!') {
      const e = text.indexOf('>', i);
      if (e < 0) fail('a declaration without an end');
      i = e + 1;
    } else if (text[i + 1] === '/') {
      const e = text.indexOf('>', i);
      if (e < 0) fail('a closing tag without an end');
      const name = text.slice(i + 2, e).trim();
      const top = stack.pop();
      if (stack.length === 0 || top.name !== name) fail(`</${name}> does not close <${top.name}>`);
      i = e + 1;
    } else {
      const m = /^<([^\s/>]+)/.exec(text.slice(i, i + 256));
      if (!m) fail('a tag without a name');
      const node = { name: m[1], attrs: {}, children: [], text: '' };
      i += m[0].length;
      for (;;) {
        while (i < text.length && /\s/.test(text[i])) ++i;
        if (i >= text.length) fail(`<${node.name}> without an end`);
        if (text[i] === '>') {
          ++i;
          stack[stack.length - 1].children.push(node);
          stack.push(node);
          break;
        }
        if (text[i] === '/' && text[i + 1] === '>') {
          i += 2;
          stack[stack.length - 1].children.push(node);
          break;
        }
        const eq = text.indexOf('=', i);
        if (eq < 0) fail('an attribute without a value');
        const key = text.slice(i, eq).trim();
        let q = eq + 1;
        while (q < text.length && /\s/.test(text[q])) ++q;
        const quote = text[q];
        if (quote !== '"' && quote !== "'") fail('an attribute value without quotes');
        const close = text.indexOf(quote, q + 1);
        if (close < 0) fail('an attribute value without an end');
        node.attrs[key] = unescape(text.slice(q + 1, close));
        i = close + 1;
      }
      if (stack.length > 200) fail('tags nested too deep');
    }
  }
  if (stack.length !== 1) fail(`<${stack[stack.length - 1].name}> is never closed`);
  if (root.children.length !== 1) fail('expected one root element');
  return root.children[0];
}

/** el('Note', { key: 60 }, [children]) */
export function el(name, attrs = {}, children = []) {
  return { name, attrs, children, text: '' };
}

export function writeXml(node, indent = '') {
  const attrs = Object.entries(node.attrs)
    .filter(([, v]) => v !== undefined && v !== null)
    .map(([k, v]) => ` ${k}="${escape(v)}"`)
    .join('');
  if (node.children.length === 0 && !node.text) return `${indent}<${node.name}${attrs}/>\n`;
  if (node.children.length === 0) return `${indent}<${node.name}${attrs}>${escape(node.text)}</${node.name}>\n`;
  return `${indent}<${node.name}${attrs}>\n${node.children.map((c) => writeXml(c, indent + '  ')).join('')}${indent}</${node.name}>\n`;
}

export const child = (node, name) => node?.children.find((c) => c.name === name);
export const children = (node, name) => (node ? node.children.filter((c) => c.name === name) : []);
