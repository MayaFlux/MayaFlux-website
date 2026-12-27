// Run once, naming the project Weave made: node prepare.mjs <project folder>
// Fetches NASA's Perseverance rover unless it is already there, and writes a copy MayaFlux can read
// to data/models/perseverance.glb. NASA's file is Draco compressed.
import { execSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { dirname, join } from 'node:path';

const SOURCE = 'https://raw.githubusercontent.com/nasa/NASA-3D-Resources/'
    + '11ebb4ee043715aefbba6aeec8a61746fad67fa7/3D%20Models/'
    + 'Mars%202020%20Perseverance%20Rover/Mars%202020%20Perseverance%20Rover.glb';
const SHA256 = '10db7c03a5e63a5a3b3e7baa6243aa4918ba045fa8ff0a731d0217491adc727f';
const PACKAGES = '@gltf-transform/core@4.5.1 @gltf-transform/extensions@4.5.1 draco3dgltf@1.5.9';
const FETCHED = 'data/draco/perseverance.glb';
const PLAIN = 'data/models/perseverance.glb';
const TOOLS = '.prepare';

const project = process.argv[2] ?? '.';
if (!existsSync(join(project, 'CMakeLists.txt'))) {
    throw new Error('Name the project Weave made: node prepare.mjs <project folder>');
}
process.chdir(project);

if (!existsSync(FETCHED)) {
    const response = await fetch(SOURCE);
    if (!response.ok) throw new Error(`NASA's file could not be fetched: ${response.status}`);
    mkdirSync(dirname(FETCHED), { recursive: true });
    writeFileSync(FETCHED, Buffer.from(await response.arrayBuffer()));
}
if (createHash('sha256').update(readFileSync(FETCHED)).digest('hex') !== SHA256) {
    throw new Error(`${FETCHED} is not the file this program was written for`);
}

mkdirSync(TOOLS, { recursive: true });
execSync(`npm install --prefix ${TOOLS} --no-audit --no-fund --silent ${PACKAGES}`,
    { stdio: 'inherit' });
const load = createRequire(join(process.cwd(), TOOLS, 'package.json'));
const { NodeIO } = load('@gltf-transform/core');
const extensions = load('@gltf-transform/extensions');
const draco3d = load('draco3dgltf');

const io = new NodeIO()
    .registerExtensions(extensions.ALL_EXTENSIONS)
    .registerDependencies({ 'draco3d.decoder': await draco3d.createDecoderModule() });
const document = await io.read(FETCHED);
const unwanted = [extensions.KHRDracoMeshCompression, extensions.KHRMaterialsSpecular];
for (const extension of document.getRoot().listExtensionsUsed()) {
    if (unwanted.some((kind) => extension instanceof kind)) extension.dispose();
}
mkdirSync(dirname(PLAIN), { recursive: true });
await io.write(PLAIN, document);
console.log(`Wrote ${PLAIN}. Choose it when the program asks for a model.`);
