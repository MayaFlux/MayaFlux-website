import { feedFor } from '../../lib/feeds';
import { entryPageInfo, siteEntries } from '../../data/siteStructure';
import type { APIRoute } from 'astro';

export async function getStaticPaths() {
  return (await siteEntries())
    .filter((entry) => entryPageInfo(entry).kind === 'section')
    .map(({ data }) => ({ params: { section: data.url.slice(1, -1) } }));
}

export const GET: APIRoute = ({ params, site }) => feedFor(params.section ?? '', site);
