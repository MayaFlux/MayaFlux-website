import type { CollectionEntry } from 'astro:content';
import { getCollection } from 'astro:content';

export const releaseIndex = '/releases/';
export type ReleaseCategory = NonNullable<CollectionEntry<'releases'>['data']['release']>['category'];

export function releaseFamily(version: string) {
  return version.split('.').slice(0, 2).join('.');
}

export async function releaseEntries(category: ReleaseCategory) {
  const entries = (await getCollection('releases')).flatMap((entry) => {
    const { data } = entry;
    if (data.release?.category !== category) return [];
    const { version, menuLabel, landingLabel } = data.release;
    const defaultLabel = category === 'news' ? data.title : version;
    return [{
      href: data.url,
      id: entry.id,
      title: data.title,
      summary: data.summary,
      version,
      menuLabel: menuLabel ?? defaultLabel,
      landingLabel: landingLabel ?? defaultLabel,
      markdownExport: data.markdownExport,
    }];
  });
  return entries.sort((left, right) => left.version.localeCompare(right.version, 'en', { numeric: true }) ||
    left.href.localeCompare(right.href));
}
