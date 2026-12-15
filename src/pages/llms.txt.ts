import type { APIRoute } from 'astro';
import { discoveryMarkdownPath, discoverySections } from '../data/discovery';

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
    ...sections,
  ].join('\n\n') + '\n', { headers: { 'Content-Type': 'text/plain; charset=utf-8' } });
};
