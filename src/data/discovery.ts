import { getCollection } from 'astro:content';
import { releaseIndex } from './releases';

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
