import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parse } from 'parse5';

const dist = fileURLToPath(new URL('../dist/', import.meta.url));
const attr = (node, name) => node.attrs?.find((item) => item.name === name)?.value;

function* descendants(node) {
  for (const child of node.childNodes ?? []) {
    yield child;
    yield* descendants(child);
  }
}

const languages = new Set();
let blocks = 0;
for (const file of readdirSync(dist, { recursive: true }).filter((path) => path.endsWith('.html'))) {
  const document = parse(readFileSync(join(dist, file), 'utf8'));
  for (const node of descendants(document)) {
    const asset = node.tagName === 'script' ? attr(node, 'src') : node.tagName === 'link' ? attr(node, 'href') : '';
    assert.ok(!asset?.includes('/highlight.js/'), `Unexpected Highlight.js asset in ${file}`);
    if (node.tagName !== 'pre') continue;
    const code = node.childNodes.find((child) => child.tagName === 'code');
    if (!code) continue;
    const codeNodes = [...descendants(code)];
    const text = codeNodes.filter((child) => child.nodeName === '#text').map((child) => child.value).join('');
    const language = attr(node, 'data-language');
    assert.ok(attr(node, 'class')?.split(/\s+/).includes('astro-code'), `Code is not rendered by Shiki in ${file}`);
    assert.ok(language, `Missing code language in ${file}`);
    assert.ok(text.endsWith('\n'), `Code lost its final newline in ${file}`);
    if (codeNodes.some((child) => attr(child, 'style')?.includes('color:'))) languages.add(language);
    blocks++;
  }
}

for (const language of ['cpp', 'glsl', 'bash', 'powershell', 'javascript', 'json']) {
  assert.ok(languages.has(language), `Missing highlighted ${language} examples`);
}
console.log(`Verified build-time highlighting and copied line endings in ${blocks} code blocks`);
