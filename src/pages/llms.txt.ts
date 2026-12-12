import type { APIRoute } from 'astro';
import { discoveryMarkdownPath, releaseDiscovery } from '../data/discovery';
import { tutorialDiscovery } from '../data/tutorialDiscovery';

export const GET: APIRoute = async ({ site }) => {
  const [series, releases] = await Promise.all([tutorialDiscovery(), releaseDiscovery()]);
  function link(data: { title: string; url: string }, description?: string) {
    const title = data.title.replace(/[\\[\]]/g, '\\$&');
    const markdown = new URL(discoveryMarkdownPath(data.url), site).href;
    return `- [${title}](${markdown})${description ? `: ${description}` : ''}`;
  }
  const sections = series.map(({ entry, lessons }) => {
    const links = [entry, ...lessons].map(({ data }) => {
      const version = data.compatibility === 'nightly' ? 'MayaFlux nightly' : `MayaFlux ${data.compatibility}`;
      return link(data, `${data.description} (${version})`);
    });
    return [`## ${entry.data.title}`, ...links].join('\n');
  });
  return new Response([
    '# MayaFlux',
    '> MayaFlux is a C++ framework for multimedia computation across audio, graphics, and other data.',
    'This index supports automated discovery of MayaFlux documentation and release history. Each Markdown page links to its public HTML source.',
    ['## Releases', ...releases.map(({ data }) => link(data, data.summary))].join('\n'),
    ...sections,
  ].join('\n\n') + '\n', { headers: { 'Content-Type': 'text/plain; charset=utf-8' } });
};
