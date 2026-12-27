import { z } from 'astro/zod';

const release = z.strictObject({
  version: z.string().regex(/^\d+\.\d+\.\d+$/),
  macos: z.string().regex(/^[\w.-]+\.dmg$/),
  linux: z.string().regex(/^[\w.-]+\.AppImage$/),
  windows: z.string().regex(/^[\w.-]+\.exe$/),
}).parse({
  version: '0.6.2',
  macos: 'Weave-macos.dmg',
  linux: 'Weave-linux.AppImage',
  windows: 'Weave-windows.exe',
});

const labels = { macos: 'macOS', linux: 'Linux', windows: 'Windows' };
export type WeavePlatform = keyof typeof labels;
export const weaveVersion = release.version.replace(/\.0$/, '');
export const weaveFragment = 'download-weave-' + weaveVersion.replaceAll('.', '');
export const weaveInstallerFragments = ['download-weave-05', 'download-weave-06', 'download-weave-061'];

export function weaveInstaller(platform: WeavePlatform) {
  const filename = release[platform];
  return {
    label: labels[platform],
    filename,
    href: `https://github.com/MayaFlux/Weave/releases/download/v${release.version}/${filename}`,
  };
}
