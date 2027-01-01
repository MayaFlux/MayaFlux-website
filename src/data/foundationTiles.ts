// The lessons of Foundations, each with the film or the picture that stands for it. Shown under the program a lesson takes further, and all together.
import { getCollection } from 'astro:content';
import { tutorialPlacement } from './tutorials';
import films from './foundationsFilms.json';

export interface Tile {
  /** The number its page begins with. */
  page: string;
  accent: string;
  film?: string;
  still?: string;
  makes: string;
}

export async function foundationTiles(tiles: Tile[]) {
  const pages = await getCollection('tutorials'), all: Record<string, { src: string; still: string }> = films;
  return Promise.all(tiles.map(async ({ page, film, still, ...tile }) => {
    const entry = pages.find(({ data }) => data.url.startsWith(`/tutorials/sculpting-data/foundations/${page}-`));
    if (!entry) throw new Error(`There is no lesson ${page}`);
    const placed = await tutorialPlacement(entry, pages);
    return { ...tile, page, fragment: placed?.lesson.fragment, url: entry.data.url, title: entry.data.title, src: film && all[film].src, still: still ?? all[film!].still };
  }));
}
