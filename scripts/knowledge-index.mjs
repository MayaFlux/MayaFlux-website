import { createHash } from 'node:crypto';
import { mkdir, readFile, readdir, writeFile } from 'node:fs/promises';
import { join, relative, sep } from 'node:path';
import { fileURLToPath } from 'node:url';
import { gunzipSync } from 'node:zlib';
import { parse } from 'parse5';

const API = 'https://mayaflux.github.io/MayaFlux/';
const SITE = 'https://mayaflux.org';
const ROUTE = '/knowledge/';
const HEADINGS = new Set(['h1', 'h2', 'h3', 'h4', 'h5', 'h6']);
const BLOCKS = new Set([...HEADINGS, 'p', 'li', 'pre', 'summary', 'figcaption', 'td', 'th', 'dt', 'dd']);
const SKIP = new Set(['script', 'style', 'nav', 'header', 'footer', 'aside', 'button', 'template', 'dialog']);
const WORKFLOWS = [
  ['window-scheduling', 'Independent window updates', /\b(?:windows? (?:updates?|renders?) independently|(?:windows?|renders?).{0,150}(?:own schedul|neither polls)|neither window polls)\b/i],
  ['time-maps', 'Time maps', /\btime maps?\b/i],
  ['live-coding', 'Live coding', /\blive[- ]cod(?:ing|ed|e)\b/i],
  ['input-routing', 'Audio input routing', /\b(?:audio input routing|rout(?:e|es|ing) (?:the )?(?:audio )?inputs?)\b/i],
  ['spectral-editing', 'Spectral editing', /\b(?:spectral edit(?:ing|s)?|time[-– ]frequency selection)\b/i],
  ['gpu-readback', 'GPU readback', /\b(?:GPU readback|read(?:ing)? back from the GPU)\b/i],
];

function* descend(node, excluded) {
  for (const child of node.childNodes ?? []) {
    if (excluded?.has(child.tagName)) continue;
    yield child;
    yield* descend(child, excluded);
  }
}

function attr(node, key) {
  return node.attrs?.find(({ name }) => name === key)?.value;
}

function textOf(node, excluded = SKIP) {
  if (node.nodeName === '#text') return node.value;
  if (excluded.has(node.tagName)) return '';
  return (node.childNodes ?? []).map((child) => textOf(child, excluded)).join('');
}

function clean(text) {
  return text.replace(/\s+/g, ' ').trim();
}

function routeOf(filename) {
  return '/' + filename.split(sep).slice(0, -1).map(encodeURIComponent).join('/') + (filename === 'index.html' ? '' : '/');
}

function inventory({ targets }) {
  const unique = new Map();
  const aliases = new Map();
  const urls = new Map();
  for (const [name, entries] of Object.entries(targets)) {
    if (entries.length !== 1) continue;
    const href = new URL(entries[0], API).href;
    unique.set(name, href);
    const sameUrl = urls.get(href) ?? [];
    sameUrl.push(name);
    urls.set(href, sameUrl);
    const short = name.split('::').at(-1);
    if (!entries[0].includes('#') && /[A-Z][a-z]/.test(short) && name.includes('::')) {
      const candidates = aliases.get(short) ?? [];
      candidates.push(name);
      aliases.set(short, candidates);
    }
  }
  return { unique, aliases, urls };
}

function references(elements, text, format, catalog) {
  const names = new Set(text.match(/\bMayaFlux(?:::[A-Za-z_]\w*)+\b/g) ?? []);
  const linked = new Set();
  if (format === 'code') {
    for (const [, path] of text.matchAll(/#[ \t]*include[ \t]*[<"](MayaFlux\/[^>"]+)[>"]/g)) names.add(path);
  }
  // Free functions require call syntax or inline code. A short member name
  // cannot identify its receiver in an excerpt.
  for (const [, name] of text.matchAll(/(?<![\w:.>])([a-z_]\w*)\s*\(/g)) {
    names.add('MayaFlux::' + name);
  }
  for (const item of elements) {
    if (format !== 'code' && item.tagName === 'code') {
      const name = clean(textOf(item));
      if (/^[a-z]\w*_\w*$/.test(name)) names.add('MayaFlux::' + name);
    }
    if (item.tagName === 'a') {
      const matches = catalog.urls.get(attr(item, 'href'));
      if (matches?.length === 1) linked.add(matches[0]);
    }
  }
  if (format !== 'code') {
    for (const [word] of text.matchAll(/\b[A-Z][A-Za-z0-9_]*\b/g)) {
      const matches = catalog.aliases.get(word);
      if (matches?.length === 1 && /[a-z][A-Z]/.test(word)) names.add(matches[0]);
    }
  }
  return [...new Set([...names, ...linked])].filter((name) => catalog.unique.has(name)).sort()
    .map((name) => [name, [...(names.has(name) ? [format] : []), ...(linked.has(name) ? ['authored-link'] : [])]]);
}

function localLinks(elements, route) {
  return elements.flatMap((node) => {
    const href = node.tagName === 'a' && attr(node, 'href');
    if (!href) return [];
    try {
      const url = new URL(href, SITE + route);
      if (url.origin !== SITE) return [];
      const page = url.pathname.replace(/\/?$/, '/');
      return page === route ? [] : [page];
    } catch {
      return [];
    }
  });
}

function sourceLinks(elements) {
  return elements.flatMap((node) => {
    const href = node.tagName === 'a' && attr(node, 'href');
    const path = href && /^https:\/\/github\.com\/MayaFlux\/MayaFlux\/(?:blob|tree)\/[^/]+\/(.+?)(?:[?#].*)?$/i.exec(href)?.[1];
    return path ? [{ href, label: path }] : [];
  });
}

// Use the established browser allocation order, including repeated lesson headings.
function outlineIds(elements, article) {
  const headings = [...descend(article)].filter((element) => {
    if (!['h1', 'h2', 'h3'].includes(element.tagName) || !textOf(element).trim()) return false;
    for (let parent = element.parentNode; parent && parent !== article; parent = parent.parentNode) {
      if (attr(parent, 'class')?.split(/\s+/).includes('collapsible-body')) return false;
    }
    return true;
  });
  const headingSet = new Set(headings);
  const reserved = new Set(headings.map((element) => attr(element, 'id')).filter(Boolean));
  const used = new Set(elements.filter((element) => !headingSet.has(element)).map((element) => attr(element, 'id')).filter(Boolean));
  const ids = new Map();
  for (const element of headings) {
    const original = attr(element, 'id');
    const base = original || textOf(element).trim().toLowerCase().replace(/[^\w]+/g, '-');
    let id = base;
    for (let suffix = 2; used.has(id) || (id !== original && reserved.has(id)); suffix++) id = base + '-' + suffix;
    used.add(id);
    ids.set(element, id);
  }
  return ids;
}

function escapeHtml(text) {
  return text.replaceAll('&', '&amp;').replaceAll('"', '&quot;').replaceAll('<', '&lt;').replaceAll('>', '&gt;');
}

function outlineList(outline) {
  const items = [...outline].map(([heading, id]) => {
    const padding = heading.tagName === 'h3' ? '1rem' : heading.tagName === 'h2' ? '0.5rem' : '0';
    return `<li style="padding-left: ${padding}"><a href="#${encodeURIComponent(id)}">${escapeHtml(textOf(heading))}</a></li>`;
  });
  return `<ul data-article-outline>${items.join('')}</ul>`;
}

function tutorialLesson(node) {
  const href = attr(node, 'data-lesson-href');
  return href ? {
    href,
    series: attr(node, 'data-lesson-series'),
    title: attr(node, 'data-lesson-title'),
    position: Number(attr(node, 'data-lesson-position')),
    total: Number(attr(node, 'data-lesson-total')),
  } : undefined;
}

function studyExample(node, route) {
  const anchor = attr(node, 'data-study-example');
  if (!anchor) return undefined;
  const elements = [...descend(node, SKIP)];
  const heading = elements.find((element) => HEADINGS.has(element.tagName) && attr(element, 'id') === anchor);
  const program = elements.find((element) => attr(element, 'data-program-kind'));
  if (!heading) throw new Error(`Missing study heading at ${route}#${anchor}`);
  // A variation that only shows the previous program on other material has none of its own and is not an example.
  if (!program) return undefined;
  if (!attr(program, 'id')) throw new Error(`Missing study program at ${route}#${anchor}`);
  return {
    href: route + '#' + encodeURIComponent(anchor),
    title: clean(textOf(heading)),
    programHref: route + '#' + encodeURIComponent(attr(program, 'id')),
    programKind: attr(program, 'data-program-kind'),
    recordings: elements.filter((element) => (element.tagName === 'audio' || element.tagName === 'video') && attr(element, 'src')).map((audio) => {
      const caption = elements.find((element) => attr(element, 'id') && attr(element, 'id') === attr(audio, 'aria-labelledby'));
      return {
        href: new URL(attr(audio, 'src'), SITE + route).href,
        label: attr(audio, 'aria-label') || (caption ? clean(textOf(caption)) : 'Recording'),
      };
    }),
  };
}

function scan(html, route, catalog) {
  const dom = parse(html, { sourceCodeLocationInfo: true });
  const elements = [...descend(dom)];
  const counts = new Map();
  for (const element of elements) {
    const id = attr(element, 'id');
    if (id) counts.set(id, (counts.get(id) ?? 0) + 1);
  }
  const main = elements.find(({ tagName }) => tagName === 'main');
  if (!main) return null;
  const root = [...descend(main)].find(({ tagName }) => tagName === 'article') ?? main;
  const expectedLessons = attr(root, 'data-lesson-sequence');
  if (expectedLessons) {
    const actualLessons = [...descend(root)].filter((node) => {
      const classes = attr(node, 'class')?.split(/\s+/) ?? [];
      return (node.tagName === 'details' && classes.includes('tutorial-lesson')) ||
        (node.tagName === 'section' && classes.includes('study-preview'));
    })
      .map((node) => attr(node, 'id')).join(' ');
    if (actualLessons !== expectedLessons) {
      throw new Error(`Tutorial cards must follow the lesson sequence on ${route}. Expected "${expectedLessons}", rendered "${actualLessons}".`);
    }
  }
  const title = clean(textOf([...descend(root)].find(({ tagName }) => tagName === 'h1') ??
    elements.find(({ tagName }) => tagName === 'title') ?? root));
  const page = {
    label: title,
    version: attr(root, 'data-release-version'),
    description: attr(root, 'data-release-summary'),
    compatibility: attr(root, 'data-mayaflux-compatibility'),
    lesson: tutorialLesson(root),
  };
  const patches = [];
  const passages = [];
  const panel = root.tagName === 'article' && elements.find((element) => attr(element, 'id') === 'toc-panel');
  const panelEnd = panel?.sourceCodeLocation?.endTag?.startOffset;
  const assignedHeadings = panelEnd === undefined ? new Map() : outlineIds(elements, root);
  const outlineAnchors = new Set(assignedHeadings.values());
  function patchHeadingId(heading, id) {
    const start = heading.sourceCodeLocation.startTag;
    const location = start.attrs?.id;
    const attribute = `id="${escapeHtml(id)}"`;
    patches.push(location
      ? [location.startOffset, attribute, location.endOffset]
      : [start.endOffset - 1, ' ' + attribute]);
  }
  for (const [heading, id] of assignedHeadings) {
    const original = attr(heading, 'id');
    if (!original) counts.set(id, 1);
    if (original !== id) patchHeadingId(heading, id);
  }
  // Deep headings in embedded lessons can share a rendered ID. Keep the
  // first destination and retain the existing indexed passage aliases.
  const headingIds = new Set();
  for (const heading of descend(root)) {
    if (!HEADINGS.has(heading.tagName) || assignedHeadings.has(heading)) continue;
    const original = attr(heading, 'id');
    if (!original || !heading.sourceCodeLocation?.startTag) continue;
    if (headingIds.has(original)) {
      let suffix = 2;
      while (counts.has(`${original}-${suffix}`) || outlineAnchors.has(`${original}-${suffix}`)) suffix++;
      const id = `${original}-${suffix}`;
      counts.set(id, 1);
      patchHeadingId(heading, id);
    }
    headingIds.add(original);
  }
  if (assignedHeadings.size) patches.push([panelEnd, outlineList(assignedHeadings)]);

  function visit(node, section, inheritedCompatibility, inheritedLesson, inheritedExample) {
    if (SKIP.has(node.tagName)) return section;
    const compatibility = attr(node, 'data-mayaflux-compatibility') ?? inheritedCompatibility;
    const lesson = tutorialLesson(node) ?? inheritedLesson;
    const example = studyExample(node, route) ?? inheritedExample;
    if (node.tagName === 'details') {
      const summary = node.childNodes.find(({ tagName }) => tagName === 'summary');
      if (summary) section = clean(textOf(summary));
      for (const child of node.childNodes) section = visit(child, section, compatibility, lesson, example);
      return null;
    }
    const format = node.tagName === 'pre' ? 'code' :
      HEADINGS.has(node.tagName) || node.tagName === 'summary' ? 'heading' : 'prose';
    const start = node.sourceCodeLocation?.startTag;
    // A summary with a heading should index the heading's existing fragment.
    const summaryHasHeading = node.tagName === 'summary' && node.childNodes.some((child) => HEADINGS.has(child.tagName));
    if (BLOCKS.has(node.tagName) && start && !summaryHasHeading) {
      const exclude = node.tagName === 'li' ? new Set([...SKIP, 'ol', 'ul', 'p', 'pre']) : SKIP;
      const sourceText = textOf(node, exclude);
      const text = clean(sourceText);
      if (text) {
        if (format === 'heading') section = text;
        const existing = attr(node, 'id');
        const assigned = assignedHeadings.get(node);
        let anchor = existing || assigned;
        if (!anchor || counts.get(anchor) !== 1) {
          const hash = createHash('sha256').update(section + '\0' + text).digest('hex').slice(0, 12);
          anchor = 'ki-' + hash;
          for (let suffix = 2; counts.has(anchor) || outlineAnchors.has(anchor); suffix++) anchor = 'ki-' + hash + '-' + suffix;
          counts.set(anchor, 1);
          // Keep the old index fragment when a repeated heading gains a distinct heading ID.
          patches.push(existing
            ? [start.endOffset, `<span id="${anchor}"></span>`]
            : [start.endOffset - 1, ` id="${anchor}"`]);
        }
        const elements = [...descend(node, exclude)];
        passages.push({
          anchor: assigned ?? anchor, section: example?.title ?? section,
          text: format === 'code' ? sourceText.trimEnd() : text,
          format, compatibility, lesson, example,
          symbols: references(elements, text, format, catalog),
          workflows: format === 'code' ? [] : WORKFLOWS.filter(([, , pattern]) => pattern.test(text)).map(([id]) => id),
          links: localLinks(elements, route),
          sources: sourceLinks(elements),
        });
      }
      if (node.tagName !== 'li') return section;
    }
    for (const child of node.childNodes ?? []) section = visit(child, section, compatibility, lesson, example) ?? section;
    return section;
  }

  visit(root, title, undefined, page.lesson);
  for (const [offset, insert, end = offset] of patches.sort(([a], [b]) => b - a)) {
    html = html.slice(0, offset) + insert + html.slice(end);
  }
  return { html, page, passages };
}

export async function buildKnowledgeIndex(directory) {
  const raw = JSON.parse(gunzipSync(await readFile(new URL('../src/data/knowledge-symbols.json.gz', import.meta.url))));
  const catalog = inventory(raw);
  const files = (await readdir(directory, { recursive: true })).filter((file) => /(?:^|[/\\])index\.html$/.test(file)).sort();
  const pages = new Set(files.map(routeOf).filter((route) => route !== ROUTE && route !== `${ROUTE}workspace/`));
  const nodes = new Map();
  const edges = new Map();
  const connect = (source, target, kind, evidence) =>
    edges.set(JSON.stringify([source, target, kind]), { source, target, kind, evidence });
  const labels = new Map(WORKFLOWS.map(([id, label]) => [id, label]));

  for (const file of files) {
    const route = routeOf(file);
    if (!pages.has(route)) continue;
    const path = join(directory, file);
    const original = await readFile(path, 'utf8');
    const scanned = scan(original, route, catalog);
    if (!scanned) {
      pages.delete(route);
      continue;
    }
    const page = { id: 'page:' + route, kind: 'page', href: route, ...scanned.page };
    nodes.set(page.id, page);
    for (const { anchor, section, text, format, compatibility, lesson, example, symbols, workflows, links, sources } of scanned.passages) {
      const href = route + '#' + encodeURIComponent(anchor);
      const passage = { id: 'passage:' + href, kind: 'passage', label: section, text, format, compatibility, lesson, example, href, page: page.id };
      nodes.set(passage.id, passage);
      connect(page.id, passage.id, 'contains', [format]);
      for (const [label, evidence] of symbols) {
        const id = 'symbol:' + label;
        nodes.set(id, { id, kind: 'symbol', label, href: catalog.unique.get(label) });
        connect(passage.id, id, 'reference', evidence);
      }
      for (const key of workflows) {
        const id = 'workflow:' + key;
        nodes.set(id, { id, kind: 'workflow', label: labels.get(key) });
        connect(passage.id, id, 'workflow', [format]);
      }
      for (const { href: url, label } of sources) {
        const id = 'source:' + url;
        nodes.set(id, { id, kind: 'source', label, href: url });
        connect(passage.id, id, 'source', ['authored-link']);
      }
      for (const link of links) if (pages.has(link)) connect(passage.id, 'page:' + link, 'link', ['authored-link']);
    }
    if (scanned.html !== original) await writeFile(path, scanned.html);
  }
  const activeEdges = [...edges.values()].filter(({ target }) => nodes.has(target));
  const destination = join(directory, relative('/', ROUTE));
  await mkdir(destination, { recursive: true });
  await writeFile(join(destination, 'index.json'), JSON.stringify({
    catalog: { source: raw.source, sha256: raw.sha256 },
    nodes: [...nodes.values()],
    edges: activeEdges,
  }));
  return { pages: pages.size, passages: activeEdges.filter(({ kind }) => kind === 'contains').length };
}

export default function knowledgeIndex() {
  return {
    name: 'mayaflux-knowledge-index',
    hooks: {
      'astro:build:done': async ({ dir, logger }) => {
        const result = await buildKnowledgeIndex(fileURLToPath(dir));
        logger.info(`Indexed ${result.passages} passages across ${result.pages} pages`);
      },
    },
  };
}
