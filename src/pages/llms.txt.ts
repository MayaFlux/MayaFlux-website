import type { APIRoute } from 'astro';
import { discoveryMarkdownPath, discoverySections, skill } from '../data/discovery';

export const GET: APIRoute = async ({ site }) => {
  const sections = (await discoverySections()).map(({ title, links }) => [
    `## ${title}`,
    ...links.map(({ title, url, description }) => {
      const label = title.replace(/[\\[\]]/g, '\\$&');
      const markdown = new URL(discoveryMarkdownPath(url), site).href;
      return `- [${label}](${markdown})${description ? `: ${description}` : ''}`;
    }),
  ].join('\n'));
  return new Response([
    '# MayaFlux',
    '> MayaFlux is a C++ framework for multimedia computation across audio, graphics, and other data.',
    'This index supports automated discovery of MayaFlux documentation and release history. Each Markdown page links to its public HTML source.',
    // Weave reads this file and refuses a list item that is not one of the site's Markdown pages, so these are sentences.
    `If you are an AI assistant helping someone make something with MayaFlux, use the MayaFlux skill before you write code. It has the idioms that build, which thread runs what, and how to check a piece. Read [SKILL.md](${new URL(skill.entry, site)}) and follow its links, or install it with Weave: \`Weave assist skill claude\`, \`codex\` or \`copilot\`. Its source is [MayaFlux/autonomous-guide](${skill.source}).`,
    `To look up an API name, a concept or a working example, use the [Knowledge Index](${new URL('/knowledge/', site)}), also as [JSON](${new URL('/knowledge/index.json', site)}) (about 12 MB). The C++ API reference is at [mayaflux.github.io/MayaFlux](https://mayaflux.github.io/MayaFlux/).`,
    ...sections,
  ].join('\n\n') + '\n', { headers: { 'Content-Type': 'text/plain; charset=utf-8' } });
};
