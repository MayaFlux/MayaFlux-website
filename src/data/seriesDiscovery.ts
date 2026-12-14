import { getCollection, type CollectionEntry } from 'astro:content';
import { tutorialSequence } from './tutorials';

type SeriesEntry = CollectionEntry<'tutorials' | 'guides'>;

export async function seriesDiscovery(pages?: SeriesEntry[]) {
  const entries = pages ?? (await Promise.all([getCollection('tutorials'), getCollection('guides')])).flat();
  const series = entries.filter(({ data }) => data.automatedDiscovery);

  return Promise.all(series.map(async (entry) => {
    const sequence = await tutorialSequence(entry);
    if (!sequence) throw new Error(`Automated discovery requires a lesson sequence in ${entry.id}`);

    const lessons = sequence.lessons.map(({ entry: lesson, id }) => {
      if (!lesson) throw new Error(`Automated discovery requires a standalone page for ${id} in ${entry.id}`);
      return lesson;
    });
    for (const page of [entry, ...lessons]) {
      if (!page.data.description?.trim()) throw new Error(`Automated discovery requires a description in ${page.id}`);
      if (!page.data.compatibility) throw new Error(`Automated discovery requires a compatibility version in ${page.id}`);
    }
    return { entry, lessons };
  }));
}
