import { getEntry, type CollectionEntry } from 'astro:content';

type Tutorial = CollectionEntry<'tutorials'>;
type LessonPage = Tutorial | CollectionEntry<'guides'>;
type Slot = NonNullable<LessonPage['data']['lessonSequence']>[number];
type Lesson = Extract<Slot, { title: string }> & {
  entry?: LessonPage;
  fragment: string;
  position: number;
};

export interface TutorialSequence {
  title: string;
  url: string;
  slots: Slot[];
  lessons: Lesson[];
  groups: Map<string, Tutorial>;
}

export async function tutorialSequence(root: LessonPage): Promise<TutorialSequence | undefined> {
  if (!root.data.lessonSequence) return undefined;
  const lessons: Lesson[] = [];
  const groups = new Map<string, Tutorial>();
  const ids = new Set<string>();

  async function append(parent: LessonPage, ancestors: string[]) {
    if (ancestors.includes(parent.id)) throw new Error(`Circular tutorial group: ${[...ancestors, parent.id].join(' → ')}`);
    if (!parent.data.lessonSequence) throw new Error(`Tutorial group has no lessons: ${parent.id}`);
    for (const item of parent.data.lessonSequence) {
      if (ids.has(item.id)) throw new Error(`Repeated tutorial slot ${item.id} in ${root.id}`);
      ids.add(item.id);
      if ('group' in item) {
        const group = await getEntry(item.group);
        if (!group) throw new Error(`Unknown tutorial group ${item.group.id} in ${parent.id}`);
        groups.set(item.id, group);
        await append(group, [...ancestors, parent.id]);
      } else {
        const entry = item.page ? await getEntry(item.page) : undefined;
        if (item.page && !entry) throw new Error(`Unknown tutorial lesson ${item.page.id} in ${parent.id}`);
        if (entry?.data.lessonSequence) throw new Error(`Use a tutorial group for ${entry.id} in ${parent.id}`);
        lessons.push({ ...item, entry, fragment: 'lesson-' + item.id, position: lessons.length + 1 });
      }
    }
  }

  await append(root, []);
  return { title: root.data.title, url: root.data.url, slots: root.data.lessonSequence, lessons, groups };
}

export async function tutorialPlacement(entry: LessonPage, pages: LessonPage[]) {
  const parent = pages.find(({ collection, data }) => collection === entry.collection && data.lessonSequence?.some(
    (item) => 'page' in item && item.page?.id === entry.id,
  ));
  const sequence = parent && await tutorialSequence(parent);
  const lesson = sequence && sequence.lessons.find(({ entry: candidate }) => candidate?.id === entry.id);
  return sequence && lesson ? { sequence, lesson } : undefined;
}

export function tutorialLessonAttributes(sequence: TutorialSequence, lesson: Lesson) {
  return {
    'data-lesson-series': sequence.title,
    'data-lesson-title': lesson.title,
    'data-lesson-href': sequence.url + '#' + lesson.fragment,
    'data-lesson-position': lesson.position,
    'data-lesson-total': sequence.lessons.length,
  };
}

export function tutorialLessonLink(sequence: TutorialSequence, lesson: Lesson | undefined) {
  if (!lesson) return undefined;
  return { title: lesson.title, href: lesson.entry?.data.url ?? sequence.url + '#' + lesson.fragment };
}
