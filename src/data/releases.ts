import type { CollectionEntry } from 'astro:content';
import { getCollection } from 'astro:content';

export const releaseIndex = '/releases/';
export type ReleaseCategory = NonNullable<CollectionEntry<'releases'>['data']['release']>['category'];

export async function releaseEntries(category: ReleaseCategory) {
  const entries = (await getCollection('releases')).flatMap(({ data }) => {
    if (data.release?.category !== category) return [];
    const { version, menuLabel, landingLabel } = data.release;
    const defaultLabel = category === 'news' ? data.title : version;
    return [{
      href: data.url,
      version,
      menuLabel: menuLabel ?? defaultLabel,
      landingLabel: landingLabel ?? defaultLabel,
      markdownExport: data.markdownExport,
    }];
  });
  return entries.sort((left, right) => left.version.localeCompare(right.version, 'en', { numeric: true }) ||
    left.href.localeCompare(right.href));
}
