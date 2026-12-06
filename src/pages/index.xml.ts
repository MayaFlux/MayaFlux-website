import { feedFor } from '../lib/feeds';
import type { APIRoute } from 'astro';

export const GET: APIRoute = ({ site }) => feedFor('', site);
