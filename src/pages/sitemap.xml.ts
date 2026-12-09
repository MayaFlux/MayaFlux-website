import type { APIRoute } from 'astro';
import { entryPageInfo, isListed, siteEntries } from '../data/siteStructure';

export const GET: APIRoute = async ({ site }) => {
  const entries = (await siteEntries()).filter(isListed);
  const origin = site?.origin ?? 'https://mayaflux.org';
  const body = `<?xml version="1.0" encoding="utf-8"?><urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">${entries.map((entry) => {
    const date = entryPageInfo(entry)?.date;
    const url = new URL(entry.data.url, origin).href.replace(/&/g, '&amp;');
    return `<url><loc>${url}</loc>${date ? `<lastmod>${new Date(date).toISOString()}</lastmod>` : ''}</url>`;
  }).join('')}</urlset>`;
  return new Response(body, { headers: { 'Content-Type': 'application/xml; charset=utf-8' } });
};
