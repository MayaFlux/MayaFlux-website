import { createReadStream } from 'node:fs';
import { readFile, readdir, stat, writeFile } from 'node:fs/promises';
import { extname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const HOST = 'https://media.mayaflux.org/';
const LOCAL = fileURLToPath(new URL('../media', import.meta.url));
const MANIFEST = new URL('../src/data/media.json', import.meta.url);
const TYPES = { '.mp4': 'video/mp4', '.webm': 'video/webm', '.wav': 'audio/wav', '.m4a': 'audio/mp4', '.flac': 'audio/flac' };
// A path on this site, not the end of a full address.
const PATHS = /(?<![A-Za-z0-9_.-])\/(?:video|audio)\/(?:[A-Za-z0-9_-]+\/)*[A-Za-z0-9_-]+\.(?:mp4|webm|wav|m4a|flac)/g;

const manifest = async () => JSON.parse(await readFile(MANIFEST, 'utf8'));

/** While writing, a film in media/ is played from there, and any other comes from R2. */
async function serve(request, response, next) {
  const path = new URL(request.url, 'http://localhost').pathname;
  if (path.match(PATHS)?.[0] !== path) return next();
  const file = join(LOCAL, path);
  const size = await stat(file).then((found) => found.size, () => undefined);
  if (size === undefined) {
    const entry = (await manifest())[path];
    if (!entry) return next();
    response.writeHead(302, { Location: HOST + entry.object, 'Cache-Control': 'no-store' });
    return response.end();
  }
  const range = /^bytes=(\d+)-(\d*)$/.exec(request.headers.range ?? '');
  const start = range ? Number(range[1]) : 0;
  const end = range?.[2] ? Math.min(Number(range[2]), size - 1) : size - 1;
  if (start > end) {
    response.writeHead(416, { 'Content-Range': `bytes */${size}` });
    return response.end();
  }
  response.writeHead(range ? 206 : 200, {
    'Content-Type': TYPES[extname(file)], 'Content-Length': end - start + 1, 'Accept-Ranges': 'bytes', 'Cache-Control': 'no-store',
    ...(range && { 'Content-Range': `bytes ${start}-${end}/${size}` }),
  });
  if (request.method === 'HEAD') return response.end();
  createReadStream(file, { start, end }).on('error', () => response.destroy()).pipe(response);
}

/** Pages name video and audio by their path on this site. The built pages name them by their address on R2. */
export default function media() {
  return {
    name: 'mayaflux-media',
    hooks: {
      'astro:server:setup': ({ server }) => {
        server.middlewares.use((request, response, next) => { serve(request, response, next).catch(next); });
      },
      'astro:build:done': async ({ dir, logger }) => {
        const objects = await manifest();
        const directory = fileURLToPath(dir);
        const used = new Set();
        const pages = (await readdir(directory, { recursive: true })).filter((file) => file.endsWith('.html'));
        await Promise.all(pages.map(async (page) => {
          const html = await readFile(join(directory, page), 'utf8');
          const moved = html.replace(PATHS, (path) => {
            if (!objects[path]) return path;
            used.add(path);
            return HOST + objects[path].object;
          });
          if (moved !== html) await writeFile(join(directory, page), moved);
        }));
        logger.info(`Pointed pages at ${used.size} films and recordings on R2`);
      },
    },
  };
}
