import { execFileSync } from 'node:child_process';
import { existsSync } from 'node:fs';
import type { Entry } from './siteStructure';

const dates = new Map<string, string | undefined>();
const mediaPath = /(?:^|[\s"'(<])\/(?!\/)([\w./%+-]+\.(?:avif|gif|jpe?g|png|svg|webp|mp3|m4a|flac|wav|mp4|webm|zip))(?=[\s"')>#?]|$)/gi;

function trackedDate(path: string) {
  if (!dates.has(path)) {
    let date: string | undefined;
    try {
      const revisionDate = execFileSync('git', ['log', '-1', '--format=%cI', '--', path], {
        encoding: 'utf8', stdio: ['ignore', 'pipe', 'ignore'],
      }).trim();
      if (revisionDate) date = new Date(revisionDate).toISOString();
    } catch {
      // Source archives may omit Git or its history.
    }
    dates.set(path, date);
  }
  return dates.get(path);
}

export function sourceLastModified(entry: Entry) {
  if (!entry.filePath) return undefined;
  const sourceDate = trackedDate(entry.filePath);
  if (!sourceDate) return undefined;
  const media = `${entry.body ?? ''}\n${JSON.stringify(entry.data)}`;
  const inputs = [...media.matchAll(mediaPath)].flatMap(([, path]) => {
    // Only public, same-site assets in the authored content belong to this entry.
    if (path.split('/').some((part) => part === '..' || part === '.') || path.includes('%')) return [];
    const file = `public/${path}`;
    const date = existsSync(file) ? trackedDate(file) : undefined;
    return date ? [date] : [];
  });
  return [sourceDate, ...inputs].sort().at(-1);
}
