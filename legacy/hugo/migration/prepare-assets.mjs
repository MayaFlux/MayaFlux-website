import { cp, mkdir, readFile, writeFile } from 'node:fs/promises';
import { dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = new URL('../../', import.meta.url);
const output = new URL('../public/', import.meta.url);
const copy = (source, destination, options = {}) => cp(
  new URL(source, root),
  new URL(destination, output),
  { recursive: true, ...options },
);
const skipMarkdown = (path) => !path.endsWith('.md');

await mkdir(output, { recursive: true });
await Promise.all([
  copy('static/', './'),
  copy('themes/mayaflux-minimal/static/', './'),
  copy('content/tutorials/', 'tutorials/', { filter: skipMarkdown }),
  copy('content/releases/', 'releases/', { filter: skipMarkdown }),
]);

const renderingModel = await readFile(new URL('content/onboarding/openframeworks/rendering-model.md', root), 'utf8');
const diagram = renderingModel.match(/<svg\b[\s\S]*?<\/svg>/)?.[0];
if (!diagram) throw new Error('Rendering model SVG not found');
const destination = new URL('onboarding/openframeworks/rendering-model/root-graphics-buffer.svg', output);
await mkdir(dirname(fileURLToPath(destination)), { recursive: true });
await writeFile(destination, diagram);
