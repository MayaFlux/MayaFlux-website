// Run once, naming the project Weave made: node prepare.mjs <project folder>
// Crops each picture in data/textures to the centred 3:4 card the recording shows, at 768 by 1024,
// which trims the page margins and captions of the plates. Pictures already that size are left alone.
import { execSync } from 'node:child_process';
import { existsSync, mkdirSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { join } from 'node:path';

const PICTURES = 'data/textures';
const TOOLS = '.prepare';
const PACKAGES = 'sharp@0.35.6';
const CARD = { width: 768, height: 1024 };
const KEPT = 0.82;

const project = process.argv[2] ?? '.';
if (!existsSync(join(project, 'CMakeLists.txt'))) {
    throw new Error('Name the project Weave made: node prepare.mjs <project folder>');
}
process.chdir(project);
if (!existsSync(PICTURES)) throw new Error(`${PICTURES} is missing: fetch the project's assets first`);

mkdirSync(TOOLS, { recursive: true });
execSync(`npm install --prefix ${TOOLS} --no-audit --no-fund --silent ${PACKAGES}`,
    { stdio: 'inherit' });
const sharp = createRequire(join(process.cwd(), TOOLS, 'package.json'))('sharp');

for (const name of readdirSync(PICTURES).filter((file) => /\.(jpe?g|png)$/i.test(file))) {
    const path = join(PICTURES, name);
    const source = readFileSync(path);
    const { width, height } = await sharp(source).metadata();
    if (width === CARD.width && height === CARD.height) continue;

    const ratio = CARD.width / CARD.height;
    const region = {
        width: Math.floor(Math.min(width * KEPT, height * KEPT * ratio)),
        height: Math.floor(Math.min(height * KEPT, (width * KEPT) / ratio)),
    };
    region.left = Math.floor((width - region.width) / 2);
    region.top = Math.floor((height - region.height) / 2);

    const card = await sharp(source).extract(region)
        .resize(CARD.width, CARD.height, { fit: 'fill' }).jpeg({ quality: 95 }).toBuffer();
    writeFileSync(path, card);
    console.log(`Cropped ${path}`);
}
