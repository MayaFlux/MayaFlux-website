import { feedFor } from '../../lib/feeds';
import { pageInfo } from '../../data/siteStructure';
import type { APIRoute } from 'astro';

export function getStaticPaths() {
  return Object.entries(pageInfo)
    .filter(([, info]) => info?.kind === 'section')
    .map(([path]) => ({ params: { section: path.slice(1, -1) } }));
}

export const GET: APIRoute = ({ params, site }) => feedFor(params.section ?? '', site);
