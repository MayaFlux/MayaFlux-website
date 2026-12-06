import type { CollectionEntry } from 'astro:content';
import { getCollection } from 'astro:content';
import site from './site.json';

export interface MenuItem {
  label: string;
  href?: string;
  children?: MenuItem[];
}

interface PageInfo {
  kind: 'home' | 'section' | 'page';
  parent?: string;
  unlisted?: boolean;
  date?: string;
  weight?: number;
}

type Entry = CollectionEntry<'pages' | 'tutorials' | 'releases' | 'guides'>;

export const mainMenu: MenuItem[] = site.menu;
export const pageInfo = site.pages as Record<string, PageInfo | undefined>;

export function isListed(entry: Entry) {
  return !pageInfo[entry.data.url]?.unlisted;
}

export function ancestorUrls(url: string) {
  const ancestors = [];
  for (let parent = pageInfo[url]?.parent; parent && parent !== '/'; parent = pageInfo[parent]?.parent) {
    ancestors.unshift(parent);
  }
  return ancestors;
}

export async function siteEntries() {
  const entries = (await Promise.all([
    getCollection('pages'), getCollection('tutorials'), getCollection('releases'), getCollection('guides'),
  ])).flat();
  return entries.sort((left, right) => {
    const first = pageInfo[left.data.url];
    const second = pageInfo[right.data.url];
    const weight = (first?.weight || Infinity) - (second?.weight || Infinity);
    if (weight) return weight;
    const date = (second?.date ?? '').localeCompare(first?.date ?? '');
    return date || left.data.title.localeCompare(right.data.title, 'en') || left.data.url.localeCompare(right.data.url);
  });
}

export function sectionChildren(entries: Entry[], url: string) {
  return entries.filter((entry) => isListed(entry) && pageInfo[entry.data.url]?.parent === url);
}
