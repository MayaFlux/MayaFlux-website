import { isListed, pageInfo, siteEntries } from '../data/siteStructure';
import { summaryHtml } from './summaries';

const xml = (value: string) => value.replace(/[<>&"']/g, (character) => ({
  '<': '&lt;', '>': '&gt;', '&': '&amp;', '"': '&quot;', "'": '&apos;',
})[character] ?? character);

export async function feedFor(section: string, site: URL | undefined) {
  const all = await siteEntries();
  const path = section ? `/${section}/` : '/';
  const origin = site?.origin ?? 'https://mayaflux.org';
  const entries = all.filter((entry) => {
    const info = pageInfo[entry.data.url];
    return info?.kind === 'page' && isListed(entry) && (!section || info.parent === path);
  });
  const items = entries.map((entry) => {
    const link = xml(origin + entry.data.url);
    const summary = 'summary' in entry.data ? entry.data.summary : undefined;
    const sourceDate = pageInfo[entry.data.url]?.date;
    const date = sourceDate ? new Date(sourceDate).toUTCString().replace('GMT', '+0000') : 'Mon, 01 Jan 0001 00:00:00 +0000';
    return `<item><title>${xml(entry.data.title)}</title><link>${link}</link><pubDate>${date}</pubDate><guid>${link}</guid><description>${xml(summary || summaryHtml(entry.body))}</description></item>`;
  }).join('');
  const url = xml(origin + path);
  const page = all.find((entry) => entry.data.url === path);
  const titled = section && section !== 'releases';
  const title = titled ? `${page?.data.title ?? section} on MayaFlux` : 'MayaFlux';
  const description = titled ? `Recent content in ${title}` : 'Recent content on MayaFlux';
  const body = `<?xml version="1.0" encoding="utf-8"?><rss version="2.0" xmlns:atom="http://www.w3.org/2005/Atom"><channel><title>${xml(title)}</title><link>${url}</link><description>${xml(description)}</description><language>en-us</language><atom:link href="${url}index.xml" rel="self" type="application/rss+xml"/>${items}</channel></rss>`;
  return new Response(body, { headers: { 'Content-Type': 'application/rss+xml; charset=utf-8' } });
}
