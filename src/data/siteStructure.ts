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

type Entry = CollectionEntry<'pages' | 'tutorials' | 'releases' | 'guides'>;

export const pageInfo = site.pages as Record<string, PageInfo | undefined>;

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

export function pageInfoFor(url: string): PageInfo | undefined {
  return url !== releaseIndex && url.startsWith(releaseIndex)
    ? { kind: 'page', parent: releaseIndex }
    : pageInfo[url];
}

export function entryPageInfo(entry: Entry): PageInfo | undefined {
  const info = pageInfoFor(entry.data.url);
  return info && entry.collection === 'releases' && entry.data.release?.date
    ? { ...info, date: entry.data.release.date }
    : info;
}

export function isListed(entry: Entry) {
  return !entryPageInfo(entry)?.unlisted;
}

export function ancestorUrls(url: string) {
  const ancestors = [];
  for (let parent = pageInfoFor(url)?.parent; parent && parent !== '/'; parent = pageInfoFor(parent)?.parent) {
    ancestors.unshift(parent);
  }
  return ancestors;
}

export async function siteEntries() {
  const entries = (await Promise.all([
    getCollection('pages'), getCollection('tutorials'), getCollection('releases'), getCollection('guides'),
  ])).flat();
  return entries.sort((left, right) => {
    const first = entryPageInfo(left);
    const second = entryPageInfo(right);
    const weight = (first?.weight || Infinity) - (second?.weight || Infinity);
    if (weight) return weight;
    const date = (second?.date ?? '').localeCompare(first?.date ?? '');
    return date || left.data.title.localeCompare(right.data.title, 'en') || left.data.url.localeCompare(right.data.url);
  });
}

export function sectionChildren(entries: Entry[], url: string) {
  return entries.filter((entry) => isListed(entry) && entryPageInfo(entry)?.parent === url);
}
