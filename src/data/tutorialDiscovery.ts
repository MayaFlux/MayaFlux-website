import { getCollection, type CollectionEntry } from 'astro:content';
import { tutorialSequence } from './tutorials';

type Tutorial = CollectionEntry<'tutorials'>;

export async function tutorialDiscovery(tutorials?: Tutorial[]) {
  const entries = tutorials ?? await getCollection('tutorials');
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
    }
    return { entry, lessons };
  }));
}
