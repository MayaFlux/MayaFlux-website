import { getCollection } from 'astro:content';
import { releaseIndex } from './releases';
import { seriesDiscovery } from './seriesDiscovery';

interface DiscoverySection {
  title: string;
  links: { title: string; url: string; description?: string }[];
}

export function discoveryMarkdownPath(url: string) {
  return `${url}index.md`;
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
  return [index, ...notes];
}

export async function discoverySections(): Promise<DiscoverySection[]> {
  const [series, releases] = await Promise.all([seriesDiscovery(), releaseDiscovery()]);
  return [
    {
      title: 'Releases',
      links: releases.map(({ data: { title, url, summary } }) => ({ title, url, description: summary })),
    },
    ...series.map(({ entry, lessons }) => ({
      title: entry.data.title,
      links: [entry, ...lessons].map(({ data: { title, url, description, compatibility } }) => ({
        title,
        url,
        description: `${description} (MayaFlux ${compatibility})`,
      })),
    })),
  ];
}
