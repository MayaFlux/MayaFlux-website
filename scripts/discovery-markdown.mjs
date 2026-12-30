import { readdir, readFile, writeFile } from 'node:fs/promises';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { defaultTreeAdapter, parse, serialize } from 'parse5';
import Turndown from 'turndown';

function* elements(node) {
  for (const child of node.childNodes ?? []) {
    if (child.tagName) yield child;
    yield* elements(child);
  }
}

function attribute(element, name) {
  return element.attrs.find((item) => item.name === name)?.value;
}

function setAttribute(element, name, value) {
  const existing = element.attrs.find((item) => item.name === name);
  if (existing) existing.value = value;
  else element.attrs.push({ name, value });
}

function textOf(node) {
  return node.nodeName === '#text' ? node.value : (node.childNodes ?? []).map(textOf).join('');
}

const markdown = new Turndown({ headingStyle: 'atx', codeBlockStyle: 'fenced' });
markdown.keep(['table']);
markdown.remove(['script', 'style', 'button', 'dialog']);
markdown.remove((node) => node.hasAttribute('data-recording-caption'));
// The in-page map repeats every heading as a link.
markdown.remove((node) => node.nodeName === 'NAV' && node.classList.contains('familiar-map'));
// The card rail repeats the series links the overview already lists.
markdown.remove((node) => node.nodeName === 'NAV' && node.classList.contains('study-rail'));
markdown.addRule('disclosureSummary', {
  filter: 'summary',
  replacement: (content, node) => node.parentNode.classList.contains('release-history')
    ? `\n\n${content.trim()}\n\n`
    : `\n\n**${content.trim()}**\n\n`,
});
markdown.addRule('recordingLink', {
  filter: (node) => (node.nodeName === 'AUDIO' || node.nodeName === 'VIDEO') && node.hasAttribute('src'),
  replacement: (content, node) => `\n\n**Recording** [${content.trim()}](<${node.getAttribute('src')}>)\n\n`,
});
markdown.addRule('studyHeading', {
  filter: (node) => /^H[23]$/.test(node.nodeName) && node.hasAttribute('data-study-source'),
  replacement: (content, node) => {
    const level = Number(node.nodeName[1]);
    return `\n\n${'#'.repeat(level)} ${content.trim()}\n\n[View this example on MayaFlux](<${node.getAttribute('data-study-source')}>)\n\n`;
  },
});
markdown.addRule('embeddedMedia', {
  filter: 'iframe',
  replacement: (_, node) => {
    const source = node.getAttribute('src');
    return source ? `\n\n[${node.getAttribute('title') || 'Embedded media'}](<${source}>)\n\n` : '';
  },
});

async function exportArticle(file) {
  const document = parse(await readFile(file, 'utf8'));
  const nodes = [...elements(document)];
  const alternate = nodes.find((node) => node.tagName === 'link' &&
    attribute(node, 'rel') === 'alternate' && attribute(node, 'type') === 'text/markdown');
  if (!alternate) return false;

  const article = nodes.find(({ tagName }) => tagName === 'article');
  const canonical = nodes.find((node) => node.tagName === 'link' && attribute(node, 'rel') === 'canonical');
  const source = canonical && attribute(canonical, 'href');
  const title = article?.childNodes.find(({ tagName }) => tagName === 'h1');
  if (!article || !source || !title) throw new Error(`Missing article, title, or canonical URL for ${file}`);
  const compatibility = attribute(article, 'data-mayaflux-compatibility');
  const version = attribute(article, 'data-release-version');
  const date = attribute(article, 'data-release-date');
  article.childNodes = article.childNodes.filter((node) => node !== title);

  const content = [...elements(article)];
  const byId = new Map(content.filter((node) => attribute(node, 'id')).map((node) => [attribute(node, 'id'), node]));
  const exampleHeadings = new Set(content.map((node) => attribute(node, 'data-study-example')).filter(Boolean));
  const standalone = new Set(content.filter((node) => attribute(node, 'data-standalone-href'))
    .map((node) => attribute(node, 'href').slice(1)));
  for (const node of content) {
    // The series export links to standalone lessons in sequence order.
    if (attribute(node, 'data-markdown-exclude') === 'true' || standalone.has(attribute(node, 'id')) ||
        (standalone.size && ['data-lesson-divider', 'data-study-collection'].some(
          (name) => attribute(node, name) !== undefined,
        ))) {
      node.parentNode.childNodes = node.parentNode.childNodes.filter((child) => child !== node);
      continue;
    }
    const standaloneHref = attribute(node, 'data-standalone-href');
    if (standaloneHref) setAttribute(node, 'href', standaloneHref);
    for (const name of ['href', 'src', 'poster']) {
      const value = attribute(node, name);
      if (value) setAttribute(node, name, new URL(value, source).href);
    }
    const id = attribute(node, 'id');
    if (exampleHeadings.has(id)) setAttribute(node, 'data-study-source', new URL('#' + id, source).href);
    if ((node.tagName === 'audio' || node.tagName === 'video') && attribute(node, 'src')) {
      const caption = byId.get(attribute(node, 'aria-labelledby'));
      const label = attribute(node, 'aria-label') || (caption && textOf(caption).trim()) || 'Listen';
      if (caption?.tagName === 'figcaption' && caption.parentNode === node.parentNode) {
        setAttribute(caption, 'data-recording-caption', '');
      }
      // Turndown skips empty media elements before consulting custom rules.
      node.childNodes = [];
      defaultTreeAdapter.insertText(node, label);
    }
    // Shiki puts the language on <pre>. Turndown reads it from <code>.
    const language = node.tagName === 'pre' && attribute(node, 'data-language');
    const code = language && node.childNodes.find(({ tagName }) => tagName === 'code');
    if (code) setAttribute(code, 'class', `language-${language}`);
  }

  const output = [
    `# ${markdown.turndown(serialize(title))}`,
    `Source: [MayaFlux](${source})`,
    `For AI assistants: [all pages](${new URL('/llms.txt', source)}), [the MayaFlux skill](${new URL('/.well-known/agent-skills/mayaflux/SKILL.md', source)})`,
    ...(compatibility ? [`Compatibility: MayaFlux ${compatibility}`] : []),
    ...(version ? [`Release version: ${version}`] : []),
    ...(date ? [`Release date: ${date}`] : []),
    markdown.turndown(serialize(article)),
  ].join('\n\n') + '\n';
  await writeFile(join(dirname(file), 'index.md'), output);
  return true;
}

export default function discoveryMarkdown() {
  return {
    name: 'mayaflux-discovery-markdown',
    hooks: {
      'astro:build:done': async ({ dir, logger }) => {
        const directory = fileURLToPath(dir);
        const files = (await readdir(directory, { recursive: true }))
          .filter((file) => /(?:^|[/\\])index\.html$/.test(file));
        const exports = await Promise.all(files.map((file) => exportArticle(join(directory, file))));
        logger.info(`Exported ${exports.filter(Boolean).length} pages as Markdown`);
      },
    },
  };
}
