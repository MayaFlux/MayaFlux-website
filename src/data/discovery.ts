import { getCollection } from 'astro:content';
import { releaseIndex } from './releases';
import { seriesDiscovery } from './seriesDiscovery';

interface DiscoverySection {
  title: string;
  links: { title: string; url: string; description?: string }[];
}

/** The skill for AI assistants. scripts/build-skill.py puts it on the site. */
export const skill = {
  entry: '/.well-known/agent-skills/mayaflux/SKILL.md',
  index: '/.well-known/agent-skills/index.json',
  source: 'https://github.com/MayaFlux/autonomous-guide',
};

export function discoveryMarkdownPath(url: string) {
  return `${url}index.md`;
}

export function allowsMarkdownExport(data: object) {
  return !('markdownExport' in data) || data.markdownExport !== false;
}

export async function releaseDiscovery() {
  const entries = await getCollection('releases');
  const index = entries.find(({ data }) => data.url === releaseIndex);
  if (!index) throw new Error('Missing releases index');

  const notes = entries.filter(({ data }) => data.release).sort((left, right) => {
    const first = left.data.release;
    const second = right.data.release;
    return (second?.version ?? '').localeCompare(first?.version ?? '', 'en', { numeric: true }) ||
      left.data.url.localeCompare(right.data.url);
  });
  return [index, ...notes].filter(({ data }) => allowsMarkdownExport(data));
}

/** Single pages, such as the download page, that ask to be found. */
export async function pageDiscovery() {
  const pages = (await getCollection('pages')).filter(({ data }) => data.automatedDiscovery);
  for (const { id, data } of pages) {
    if (!data.description) throw new Error(`Automated discovery requires a description in ${id}`);
  }
  return pages;
}

export async function discoverySections(): Promise<DiscoverySection[]> {
  const [pages, series, releases] = await Promise.all([pageDiscovery(), seriesDiscovery(), releaseDiscovery()]);
  return [
    {
      title: 'Get MayaFlux',
      links: pages.map(({ data: { title, url, description } }) => ({ title, url, description })),
    },
    {
      title: 'Releases',
      links: releases.map(({ data: { title, url, summary } }) => ({ title, url, description: summary })),
    },
    ...series.map(({ entry, lessons }) => ({
      title: entry.data.title,
      links: [entry, ...lessons]
        .filter(({ data }) => allowsMarkdownExport(data))
        .map(({ data: { title, url, description, compatibility } }) => ({
          title,
          url,
          description: `${description} (MayaFlux ${compatibility})`,
        })),
    })),
  ].filter(({ links }) => links.length > 0);
}
