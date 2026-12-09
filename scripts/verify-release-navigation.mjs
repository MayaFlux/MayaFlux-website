import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parse } from 'parse5';

const dist = process.argv[2] ?? fileURLToPath(new URL('../dist/', import.meta.url));
const baseline = JSON.parse(readFileSync(new URL('./fixtures/release-public-baseline.json', import.meta.url), 'utf8'));
const releasePath = '/releases/';
const knownPaths = new Set(baseline.feedItems.map(([, href]) => href));
const attr = (node, key) => node?.attrs?.find(({ name }) => name === key)?.value;
const children = (node, tag) => (node.childNodes ?? []).filter((child) => child.tagName === tag);
const hasClass = (node, name) => attr(node, 'class')?.split(/\s+/).includes(name);
const readPage = (file) => parse(readFileSync(join(dist, file), 'utf8'));

function* descendants(node, skip = () => false) {
  for (const child of node.childNodes ?? []) {
    if (skip(child)) continue;
    yield child;
    yield* descendants(child, skip);
  }
}

function text(node) {
  return [...descendants(node)].filter(({ nodeName }) => nodeName === '#text')
    .map(({ value }) => value).join('').replace(/\s+/g, ' ').trim();
}

function knownLinks(root) {
  return [...descendants(root)].filter((node) => node.tagName === 'a' && knownPaths.has(attr(node, 'href')))
    .map((node) => [text(node), attr(node, 'href')]);
}

function checkMenu(page) {
  const nav = [...descendants(page)].find((node) => node.tagName === 'nav' && attr(node, 'aria-label') === 'Main navigation');
  assert.ok(nav, 'Main navigation is missing');
  const list = [...descendants(nav)].find((node) => hasClass(node, 'nav-links'));
  assert.ok(list, 'Main navigation list is missing');
  const item = children(list, 'li').find((node) => children(node, 'a').some((link) => attr(link, 'href') === releasePath));
  assert.ok(item, 'The release menu is missing');
  assert.equal(text(children(item, 'a')[0]), 'Releases');
  const groups = children(item, 'ul').flatMap((submenu) => children(submenu, 'li'));
  const actual = groups.flatMap((group) => {
    const links = children(group, 'ul').flatMap(knownLinks);
    if (!links.length) return [];
    const heading = children(group, 'span')[0] ?? children(group, 'a')[0];
    assert.ok(heading, 'A release menu group is missing its label');
    return [[text(heading), links]];
  });
  assert.deepEqual(actual, baseline.menu, 'Published release menu labels, groups, or order changed');
}

function checkLanding(page) {
  const article = [...descendants(page)].find((node) => node.tagName === 'article');
  assert.ok(article, 'The release landing article is missing');
  const actual = [];
  let heading = '';
  for (const node of descendants(article, (item) => hasClass(item, 'section-index'))) {
    if (node.tagName === 'h2') heading = text(node);
    if (node.tagName === 'a' && knownPaths.has(attr(node, 'href'))) {
      actual.push([heading, text(node), attr(node, 'href')]);
    }
  }
  assert.deepEqual(actual, baseline.landing, 'Published release landing labels, sections, or order changed');
  const index = [...descendants(article)].find((node) => hasClass(node, 'section-index'));
  assert.ok(index, 'The release landing section index is missing');
  assert.deepEqual(knownLinks(index), baseline.feedItems, 'Published release section index labels or order changed');
}

checkMenu(readPage('index.html'));
const landing = readPage('releases/index.html');
checkMenu(landing);
checkLanding(landing);
console.log('Verified published release menu and landing-page navigation');
