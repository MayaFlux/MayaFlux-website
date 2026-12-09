import assert from 'node:assert/strict';
import { mkdir, mkdtemp, readFile, rm, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { buildKnowledgeIndex } from './knowledge-index.mjs';
import { filterKnowledgeConnections, indexKnowledgeGraph, knowledgeConnections } from '../src/data/knowledge.ts';

const directory = await mkdtemp(join(tmpdir(), 'mayaflux-knowledge-evidence-'));
const api = 'https://mayaflux.github.io/MayaFlux/namespaceMayaFlux_a33a45d474da91a83ed1c5e280b07d5bc.html#a33a45d474da91a83ed1c5e280b07d5bc';
try {
  await writeFile(join(directory, 'index.html'), `
    <main><article><h1>Evidence</h1>
      <p id="linked"><a href="${api}">See the API reference</a>.</p>
      <p id="both">Call <code>schedule_metro</code>. <a href="${api}">See the API reference</a>.</p>
      <p id="outgoing"><a href="/other/">Read the other article</a>.</p>
      <ul><li id="parent">Choose a scheduling function.
        <ul><li id="child"><a href="${api}">See the API reference</a>.</li></ul>
      </li></ul>
    </article></main>
  `);
  await mkdir(join(directory, 'other'));
  await writeFile(join(directory, 'other', 'index.html'), `
    <main><article><h1>Other article</h1><p id="incoming"><a href="/">Evidence</a></p></article></main>
  `);
  await buildKnowledgeIndex(directory);
  const index = JSON.parse(await readFile(join(directory, 'knowledge', 'index.json'), 'utf8'));
  const { edges } = index;
  const references = new Map(edges
    .filter(({ target, kind }) => target === 'symbol:MayaFlux::schedule_metro' && kind === 'reference')
    .map(({ source, evidence }) => [source, evidence]));
  assert.deepEqual(references, new Map([
    ['passage:/#linked', ['authored-link']],
    ['passage:/#both', ['prose', 'authored-link']],
    ['passage:/#child', ['authored-link']],
  ]));
  const graph = indexKnowledgeGraph(index);
  const article = knowledgeConnections(graph, graph.nodes.get('page:/'));
  const prose = filterKnowledgeConnections(article, 'reference', 'prose');
  assert.deepEqual(prose.map(({ node, edge }) => [node.id, edge.source]), [
    ['symbol:MayaFlux::schedule_metro', 'passage:/#both'],
  ]);
  const articleLinks = filterKnowledgeConnections(article, 'link', 'authored-link');
  assert.deepEqual(articleLinks.map(({ node, edge }) => [node.id, edge.source]).sort(), [
    ['page:/other/', 'passage:/#outgoing'],
    ['page:/other/', 'passage:/other/#incoming'],
  ]);
  console.log('Verified evidence attribution, article references in both directions, and connection filters');
} finally {
  await rm(directory, { recursive: true, force: true });
}
