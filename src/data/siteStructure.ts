import type { CollectionEntry } from 'astro:content';
import { getCollection } from 'astro:content';
import site from './site.json';
import { releaseEntries, releaseIndex, type ReleaseCategory } from './releases';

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

export type Entry = CollectionEntry<'pages' | 'tutorials' | 'releases' | 'guides'>;

const releaseMenuGroups = [
  ['News', 'news'],
  ['Stable Releases', 'stable'],
  ['Patch Releases', 'patch'],
] as const satisfies ReadonlyArray<readonly [string, ReleaseCategory]>;

export async function mainMenu(): Promise<MenuItem[]> {
  const groups = await Promise.all(releaseMenuGroups.map(async ([label, category]) => {
    const entries = await releaseEntries(category);
    return { label, children: entries.reverse().map(({ href, menuLabel }) => ({ label: menuLabel, href })) };
  }));
  return site.menu.map((item) => item.href === releaseIndex
    ? { ...item, children: groups.filter(({ children }) => children.length) }
    : item);
}

export function entryPageInfo(entry: Entry): PageInfo {
  const { url } = entry.data;
  if (url === '/') return { kind: 'home' };
  if (entry.collection === 'releases') return url === releaseIndex
    ? { kind: 'section', parent: '/' }
    : { kind: 'page', parent: releaseIndex, date: entry.data.release?.date };
  const navigation = entry.data.navigation;
  return {
    ...navigation,
    kind: navigation?.kind ?? 'page',
    parent: navigation?.parent ?? url.slice(0, url.lastIndexOf('/', url.length - 2) + 1),
  };
}

export function isListed(entry: Entry) {
  return !entryPageInfo(entry)?.unlisted;
}

export function articleAncestors(entry: Entry, entries: Entry[]) {
  const byUrl = new Map(entries.map((item) => [item.data.url, item]));
  const ancestors: Entry[] = [];
  for (let item: Entry | undefined = entry; item;) {
    const parent = entryPageInfo(item).parent;
    if (!parent || parent === '/') break;
    item = byUrl.get(parent);
    if (item) ancestors.unshift(item);
  }
  return ancestors;
}

export async function siteEntries() {
  const entries = (await Promise.all([
    getCollection('pages'), getCollection('tutorials'), getCollection('releases'), getCollection('guides'),
  ])).flat();
  const urls = new Set<string>();
  for (const entry of entries) {
    const { url } = entry.data;
    if (urls.has(url)) throw new Error(`Duplicate content URL: ${url}`);
    urls.add(url);
  }
  for (const entry of entries) {
    const { url } = entry.data;
    const { parent } = entryPageInfo(entry);
    if (parent && (parent === url || !url.startsWith(parent) || !urls.has(parent))) {
      throw new Error(`Invalid navigation parent ${parent} for ${url}`);
    }
  }
  return entries.sort((left, right) => {
    const first = entryPageInfo(left);
    const second = entryPageInfo(right);
    const weight = (first.weight ?? Infinity) - (second.weight ?? Infinity);
    if (weight) return weight;
    const date = (second?.date ?? '').localeCompare(first?.date ?? '');
    return date || left.data.title.localeCompare(right.data.title, 'en') || left.data.url.localeCompare(right.data.url);
  });
}

export function sectionChildren(entries: Entry[], url: string) {
  return entries.filter((entry) => isListed(entry) && entryPageInfo(entry)?.parent === url);
}
