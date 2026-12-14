import type { CollectionEntry } from 'astro:content';

export type Study = NonNullable<CollectionEntry<'guides'>['data']['study']>;
