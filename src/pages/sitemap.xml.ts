import type { APIRoute } from 'astro';
import { entryPageInfo, isListed, sectionChildren, siteEntries } from '../data/siteStructure';
import { seriesDiscovery } from '../data/seriesDiscovery';
import { sourceLastModified } from '../data/sourceLastModified';
import { tutorialSequence } from '../data/tutorials';

export const GET: APIRoute = async ({ site }) => {
  const [allEntries, series] = await Promise.all([siteEntries(), seriesDiscovery()]);
  const discovered = new Set(series.flatMap(({ entry, lessons }) => [entry, ...lessons].map(({ data }) => data.url)));
  const entries = allEntries.filter((entry) => isListed(entry) || discovered.has(entry.data.url));
  const origin = site?.origin ?? 'https://mayaflux.org';
  const locations = await Promise.all(entries.map(async (entry) => {
    const sequence = entry.collection === 'tutorials' || entry.collection === 'guides' ? await tutorialSequence(entry) : undefined;
    const embedded = sequence?.lessons.flatMap(({ entry: lesson }) => lesson ? [lesson] : []) ?? [];
    const companions = series.find(({ entry: root }) => root.data.url === entry.data.url)?.lessons ?? [];
    const dates = [entry, ...sectionChildren(allEntries, entry.data.url), ...embedded, ...companions,
      ...(sequence?.groups.values() ?? []),
    ].map(sourceLastModified).filter((date) => date !== undefined);
    const date = dates.sort().at(-1) ?? entryPageInfo(entry).date;
    const url = new URL(entry.data.url, origin).href.replace(/&/g, '&amp;');
    return `<url><loc>${url}</loc>${date ? `<lastmod>${new Date(date).toISOString()}</lastmod>` : ''}</url>`;
  }));
  const body = `<?xml version="1.0" encoding="utf-8"?><urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">${locations.join('')}</urlset>`;
  return new Response(body, { headers: { 'Content-Type': 'application/xml; charset=utf-8' } });
};
