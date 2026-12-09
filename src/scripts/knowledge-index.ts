import { addCopyButton } from './code-copy';

type Kind = 'page' | 'passage' | 'symbol' | 'source' | 'workflow';
type KnowledgeNode = {
  id: string;
  kind: Kind;
  label: string;
  text?: string;
  description?: string;
  version?: string;
  compatibility?: '0.5' | 'nightly';
  lesson?: { href: string; title: string; series: string; position: number; total: number };
  format?: 'heading' | 'prose' | 'code';
  href?: string;
  page?: string;
};
type Edge = { source: string; target: string; kind: 'contains' | 'reference' | 'source' | 'workflow' | 'link' };
type Index = { nodes: KnowledgeNode[]; edges: Edge[] };
type Neighbor = { node: KnowledgeNode; edge: Edge };
type Point = { node: KnowledgeNode; x: number; y: number };

const root = document.querySelector<HTMLElement>('[data-knowledge-index]')!;
const field = <T extends HTMLElement = HTMLElement>(selector: string) => root.querySelector<T>(selector)!;
const query = field<HTMLInputElement>('#knowledge-query');
const statusMessage = field('[data-status]');
const selection = field('[data-selection]');
const results = field('[data-results]');
const connections = field('[data-connections]');
const columns = field('.knowledge-columns');
const overview = field('[data-overview]');
const moreResults = field<HTMLButtonElement>('[data-more-results]');
const moreConnections = field<HTMLButtonElement>('[data-more-connections]');
const graph = field('[data-graph]');
const canvas = field<HTMLCanvasElement>('[data-graph] canvas');
const graphNodes = field('[data-graph] .knowledge-graph-nodes');
const codePreview = field<HTMLDetailsElement>('[data-code-preview]');
const codeStatus = field('[data-code-status]');
const codeBody = field('[data-code-body]');
const kinds: Record<Kind, string> = { page: 'Article', passage: 'Passage', symbol: 'API reference', source: 'Repository source', workflow: 'Workflow' };
const connectionLabels: Record<Edge['kind'], string> = {
  contains: 'Article or passage',
  reference: 'API reference',
  source: 'Repository link',
  workflow: 'Workflow mention',
  link: 'Article link',
};
const variants = new Map([
  ['independently', /independent|separat|own schedule|own pace/],
  ['update', /updat|refresh|render|resum|poll/],
]);
const batchSize = 24;
let resultLimit = batchSize;
let connectionLimit = batchSize;
let selected: KnowledgeNode | undefined;
let points: Point[] = [];
let cachedArticle: { path: string; content: Promise<DocumentFragment> } | undefined;

function articleContent(path: string) {
  if (cachedArticle?.path === path) return cachedArticle.content;
  const pending = fetch(path, { mode: 'same-origin' }).then(async (response) => {
    if (!response.ok) throw new Error('Article unavailable');
    // Keep article images and embeds inert while extracting the rendered code.
    const template = document.createElement('template');
    template.innerHTML = await response.text();
    return template.content;
  });
  cachedArticle = { path, content: pending };
  void pending.catch(() => {
    if (cachedArticle?.content === pending) cachedArticle = undefined;
  });
  return pending;
}

function updateCodePreview(node: KnowledgeNode | undefined) {
  const href = node?.format === 'code' ? node.href : undefined;
  codePreview.hidden = !href;
  if (href === codePreview.dataset.source) return;
  codePreview.open = false;
  if (href) codePreview.dataset.source = href;
  else delete codePreview.dataset.source;
  codeBody.replaceChildren();
  codeStatus.textContent = '';
}

codePreview.addEventListener('toggle', async () => {
  const href = codePreview.dataset.source;
  if (!codePreview.open || !href || codeBody.firstElementChild) return;
  codeStatus.textContent = 'Loading code…';
  try {
    const url = new URL(href, location.href);
    if (url.origin !== location.origin || !url.hash) throw new Error('Invalid code source');
    const source = await articleContent(url.pathname);
    const block = source.getElementById(decodeURIComponent(url.hash.slice(1)))?.closest<HTMLPreElement>('pre.astro-code');
    const code = block?.querySelector('code');
    if (!block || !code) throw new Error('Code block unavailable');
    if (href !== codePreview.dataset.source || !codePreview.open) return;
    const preview = document.createElement('pre');
    preview.className = 'astro-code';
    preview.style.cssText = block.style.cssText;
    preview.append(document.importNode(code, true));
    addCopyButton(preview);
    codeBody.replaceChildren(preview);
    codeStatus.textContent = '';
  } catch {
    if (href === codePreview.dataset.source && codePreview.open) {
      codeStatus.textContent = 'Code preview unavailable. Use Read this passage to open the source.';
    }
  }
});

function clip(text: string, limit: number) {
  return text.length > limit ? text.slice(0, limit).trimEnd() + '…' : text;
}

function versionLabel(node: KnowledgeNode) {
  if (node.compatibility === 'nightly') return 'Requires MayaFlux nightly';
  const version = node.compatibility ?? node.version;
  return version ? 'MayaFlux ' + version : '';
}

function lessonLabel(node: KnowledgeNode) {
  const lesson = node.lesson;
  return lesson ? `${lesson.series} · Lesson ${lesson.position} of ${lesson.total}` : '';
}

function nodeLink(node: KnowledgeNode, compact = false) {
  const link = document.createElement('a');
  link.href = '#node=' + encodeURIComponent(node.id);
  const compactLabel = node.kind === 'passage' ? node.text ?? node.label : node.label.split('::').at(-1)!;
  link.textContent = compact ? clip(compactLabel, 32) : node.label;
  if (compact) link.title = kinds[node.kind] + ' · ' + node.label;
  if (node.id === selected?.id) link.setAttribute('aria-current', 'true');
  return link;
}

function drawEdges() {
  const bounds = graph.getBoundingClientRect();
  if (!bounds.width || !bounds.height) return;
  const scale = window.devicePixelRatio || 1;
  canvas.width = bounds.width * scale;
  canvas.height = bounds.height * scale;
  const context = canvas.getContext('2d');
  if (!context) return;
  context.scale(scale, scale);
  context.strokeStyle = getComputedStyle(graph).getPropertyValue('--text-light').trim();
  context.globalAlpha = .55;
  context.lineWidth = 1.1;
  context.beginPath();
  for (const { x, y } of points.slice(1)) {
    context.moveTo(bounds.width / 2, bounds.height / 2);
    context.lineTo(x * bounds.width, y * bounds.height);
  }
  context.stroke();
}

function showGraph(center: KnowledgeNode, neighbors: Neighbor[]) {
  const visible = neighbors.slice(0, 8);
  points = [{ node: center, x: .5, y: .5 }];
  for (const [i, { node }] of visible.entries()) {
    const angle = -Math.PI / 2 + i * Math.PI * 2 / visible.length;
    points.push({ node, x: .5 + Math.cos(angle) * .36, y: .5 + Math.sin(angle) * .39 });
  }
  graphNodes.replaceChildren(...points.map(({ node, x, y }) => {
    const link = nodeLink(node, true);
    link.className = 'knowledge-graph-node';
    link.dataset.kind = node.kind;
    link.style.left = x * 100 + '%';
    link.style.top = y * 100 + '%';
    return link;
  }));
  drawEdges();
}

function showOverview(index: Index, nodes: Map<string, KnowledgeNode>, startingPoints: KnowledgeNode[]) {
  const map = field('[data-map]');
  const diagram = field('[data-map] .knowledge-graph-nodes');
  const surface = field<HTMLCanvasElement>('[data-map] canvas');
  const cellWidth = 144;
  const cellHeight = 67;
  const columnCount = 7;
  const lanes = new Map<string, KnowledgeNode[]>();
  for (const node of startingPoints) {
    const group = node.kind === 'workflow' ? 'workflows' : (node.href?.split('/')[1] || 'site');
    const lane = lanes.get(group) ?? [];
    lane.push(node);
    lanes.set(group, lane);
  }
  const places = new Map<string, Point>();
  let row = 0;
  for (const lane of lanes.values()) {
    for (const [i, node] of lane.entries()) {
      const x = (i % columnCount + .5) * cellWidth;
      const y = (row + Math.floor(i / columnCount) + .5) * cellHeight;
      places.set(node.id, { node, x, y });
    }
    row += Math.ceil(lane.length / columnCount);
  }
  const width = cellWidth * columnCount;
  const height = cellHeight * row;
  map.style.width = width + 'px';
  map.style.height = height + 'px';
  diagram.replaceChildren(...[...places.values()].map(({ node, x, y }) => {
    const link = nodeLink(node, true);
    link.className = 'knowledge-graph-node';
    link.dataset.kind = node.kind;
    link.style.left = x + 'px';
    link.style.top = y + 'px';
    return link;
  }));

  const scale = window.devicePixelRatio || 1;
  surface.width = width * scale;
  surface.height = height * scale;
  const context = surface.getContext('2d');
  if (!context) return;
  context.scale(scale, scale);
  const palette = getComputedStyle(map);
  const workflowStroke = palette.getPropertyValue('--heading').trim();
  const linkStroke = palette.getPropertyValue('--text-light').trim();
  const drawn = new Set<string>();
  for (const edge of index.edges) {
    if (edge.kind !== 'workflow' && edge.kind !== 'link') continue;
    const from = places.get(nodes.get(edge.source)?.page ?? '');
    const to = places.get(edge.target);
    if (!from || !to || from === to) continue;
    const key = [from.node.id, to.node.id].sort().join('\0');
    if (drawn.has(key)) continue;
    drawn.add(key);
    context.strokeStyle = edge.kind === 'workflow' ? workflowStroke : linkStroke;
    context.globalAlpha = edge.kind === 'workflow' ? .45 : .3;
    context.beginPath();
    context.moveTo(from.x, from.y);
    context.lineTo(to.x, to.y);
    context.stroke();
  }
}

function display(index: Index) {
  const nodes = new Map(index.nodes.map((node) => [node.id, node]));
  const neighbors = new Map<string, Neighbor[]>();
  for (const edge of index.edges) {
    const source = nodes.get(edge.source);
    const target = nodes.get(edge.target);
    if (!source || !target) continue;
    const from = neighbors.get(source.id) ?? [];
    const to = neighbors.get(target.id) ?? [];
    from.push({ node: target, edge });
    to.push({ node: source, edge });
    neighbors.set(source.id, from);
    neighbors.set(target.id, to);
  }
  const searchable = index.nodes.map((node) => ({
    node,
    label: node.label.toLowerCase(),
    text: [node.text ?? node.description, versionLabel(node), node.lesson?.title, lessonLabel(node)].filter(Boolean).join(' ').toLowerCase(),
  }));
  const startingPoints = index.nodes.filter(({ kind }) => kind === 'workflow' || kind === 'page')
    .sort((a, b) => Number(b.kind === 'workflow') - Number(a.kind === 'workflow') || a.label.localeCompare(b.label));
  let overviewRendered = false;

  function listItem(node: KnowledgeNode, edge?: Edge) {
    const item = document.createElement('li');
    const label = document.createElement('small');
    label.className = 'knowledge-meta';
    const page = node.page && nodes.get(node.page);
    label.textContent = [node.format === 'code' ? 'Code example' : kinds[node.kind], lessonLabel(node) || (page ? page.label : ''),
      versionLabel(node), edge ? connectionLabels[edge.kind] : '']
      .filter(Boolean).join(' · ');
    item.append(nodeLink(node), document.createElement('br'), label);
    const summary = node.text ?? node.description;
    if (summary) {
      const excerpt = document.createElement('p');
      excerpt.textContent = clip(summary, 240);
      item.append(excerpt);
    }
    return item;
  }

  function search() {
    const terms = query.value.toLowerCase().match(/[\p{L}\p{N}_:]+/gu) ?? [];
    const matches = terms.length ? searchable.flatMap(({ node, label, text }) => {
      const weights = terms.map((term) =>
        Number(text.includes(term)) * 4 +
        Number(label.includes(term)) * (node.kind === 'passage' ? 2 : 7) +
        Number(variants.get(term)?.test(text) || false) * 2);
      return weights.every(Boolean) ? [{ node, score: weights.reduce((sum, weight) => sum + weight, 0) }] : [];
    }).sort((a, b) => b.score - a.score).map(({ node }) => node) : startingPoints;
    field('[data-results-title]').textContent = terms.length ? 'Search results' : 'Explore';
    statusMessage.textContent = terms.length
      ? matches.length + (matches.length === 1 ? ' result' : ' results')
      : 'Select an article or workflow to explore its connections.';
    results.replaceChildren(...matches.slice(0, resultLimit).map((node) => listItem(node)));
    moreResults.hidden = matches.length <= resultLimit;
  }

  function neighborhood(node: KnowledgeNode) {
    const unique = new Map((neighbors.get(node.id) ?? []).map((entry) => [entry.node.id, entry]));
    return [...unique.values()].sort((a, b) => {
      const priority = ({ node: candidate, edge }: Neighbor) =>
        Number(edge.kind !== 'contains') * 4 + Number(candidate.format === 'prose') * 2 +
        Number(candidate.kind === 'workflow');
      return priority(b) - priority(a);
    });
  }

  function renderSelection() {
    selection.hidden = !selected;
    updateCodePreview(selected);
    if (!selected) return;
    const node = selected;
    field('[data-kind]').textContent = [kinds[node.kind], lessonLabel(node), versionLabel(node)].filter(Boolean).join(' · ');
    const lessonLink = field<HTMLAnchorElement>('[data-lesson-source]');
    lessonLink.hidden = !node.lesson;
    lessonLink.href = node.lesson?.href ?? '#';
    field('[data-selection-title]').textContent = node.label;
    const excerpt = field('[data-excerpt]');
    const summary = node.text ?? node.description;
    excerpt.hidden = !summary || node.format === 'code';
    excerpt.textContent = summary ?? '';
    const source = field<HTMLAnchorElement>('[data-source]');
    source.hidden = !node.href;
    source.href = node.href ?? '#';
    source.textContent = ({
      symbol: 'Open API documentation',
      page: 'Read the article',
      passage: 'Read this passage',
      source: 'Open repository source',
      workflow: '',
    })[node.kind];
    const nearby = neighborhood(node);
    showGraph(node, nearby);
    connections.replaceChildren(...nearby.slice(0, connectionLimit).map(({ node: item, edge }) => listItem(item, edge)));
    moreConnections.hidden = nearby.length <= connectionLimit;
  }

  function route() {
    const showMap = location.hash === '#map';
    overview.hidden = !showMap;
    columns.hidden = showMap;
    root.querySelectorAll<HTMLAnchorElement>('[data-view]').forEach((link) => {
      if (link.dataset.view === (showMap ? 'map' : 'explore')) link.setAttribute('aria-current', 'true');
      else link.removeAttribute('aria-current');
    });
    if (showMap) {
      if (!overviewRendered) {
        showOverview(index, nodes, startingPoints);
        overviewRendered = true;
      }
      statusMessage.textContent = startingPoints.length + ' articles and workflows';
      return;
    }
    const id = new URLSearchParams(location.hash.slice(1)).get('node');
    selected = id ? nodes.get(id) : nodes.get('workflow:window-scheduling');
    connectionLimit = batchSize;
    renderSelection();
    search();
    if (id && selected) field('[data-selection-title]').scrollIntoView({ block: 'nearest' });
  }

  query.disabled = false;
  query.addEventListener('input', () => {
    resultLimit = batchSize;
    if (location.hash === '#map') location.hash = '#explore';
    else search();
  });
  moreResults.addEventListener('click', () => { resultLimit += batchSize; search(); });
  moreConnections.addEventListener('click', () => { connectionLimit += batchSize; renderSelection(); });
  window.addEventListener('hashchange', route);
  new ResizeObserver(drawEdges).observe(graph);
  route();
}

fetch('/knowledge/index.json')
  .then((response) => {
    if (!response.ok) throw new Error('Knowledge index unavailable');
    return response.json() as Promise<Index>;
  })
  .then(display)
  .catch(() => { statusMessage.textContent = 'The knowledge index is unavailable. It is generated during the site build.'; });
