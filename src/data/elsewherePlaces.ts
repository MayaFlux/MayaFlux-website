import { getEntry } from 'astro:content';
import type { Place } from './elsewhere';

export interface Destination {
  href: string;
  guide: string;
  study?: string;
  name: string;
  accent?: string;
  poster?: string;
  sound?: string;
  does: string;
}

const base = import.meta.env.BASE_URL.replace(/\/$/, '');
const url = (path: string) => (path.startsWith('/') ? `${base}${path}` : path);

/** What the site knows of a place, taken from the study it names. A place that names a missing study or variation fails the build. */
export async function destination(place: Place): Promise<Destination> {
  if (!place.page) {
    return { href: url(place.href!), guide: place.guide!, name: place.title!, accent: place.accent,
      poster: place.poster && url(place.poster), does: place.does };
  }
  const entry = await getEntry('guides', place.page);
  const study = entry?.data.study;
  if (!entry || !study) throw new Error(`Elsewhere names a page with no study: ${place.page}`);
  const branch = place.section ? study.variations[place.section] : undefined;
  if (place.section && !branch) throw new Error(`Elsewhere names no variation ${place.section} in ${place.page}`);

  const media = branch ? branch.media : study.opening.media;
  const still = (Array.isArray(media) ? media : media ? [media] : []).find((item) => 'poster' in item || item.kind === 'still');
  const audio = branch ? branch.audio : (study.opening.result ?? study.opening.audio);
  const poster = still && ('poster' in still && still.poster ? still.poster : 'src' in still ? still.src : undefined);
  return {
    href: url(`${entry.data.url}#${place.section ? `${study.id}-${place.section}` : study.opening.anchor}`),
    guide: place.page.includes('/musician/') ? 'Musician guide' : 'Visual artist guide',
    study: branch ? entry.data.title : undefined,
    name: branch ? branch.title : entry.data.title,
    accent: branch?.accent ?? study.accent,
    poster: poster ? url(poster) : undefined,
    sound: audio ? url(audio.src) : undefined,
    does: place.does,
  };
}
