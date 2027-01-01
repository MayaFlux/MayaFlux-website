import { defineCollection, reference } from 'astro:content';
import { glob } from 'astro/loaders';
import { z } from 'astro/zod';

const navigation = z.strictObject({
  kind: z.literal('section').optional(),
  parent: z.string().startsWith('/').endsWith('/').optional(),
  unlisted: z.boolean().optional(),
  weight: z.number().int().optional(),
}).optional();

const lesson = z.strictObject({
  id: z.string().regex(/^[a-z0-9]+(?:-[a-z0-9]+)*$/),
  title: z.string().min(1),
  open: z.boolean().default(false),
  summary: z.string().optional(),
  outcome: z.string().optional(),
});

const tutorials = defineCollection({
  loader: glob({ base: './src/content/tutorials', pattern: '**/*.{md,mdx}' }),
  schema: z.object({
    title: z.string().min(1),
    url: z.string().startsWith('/tutorials/').endsWith('/'),
    description: z.string().optional(),
    navigation,
    automatedDiscovery: z.literal(true).optional(),
    compatibility: z.enum(['0.5', '0.6.1', 'nightly']).default('0.5'),
    // An older tutorial, kept at its address: one that waits for its rewrite, or one that has been replaced.
    legacy: z.enum(['awaiting', 'replaced']).optional(),
    lessonSequence: z.array(z.union([
      lesson.extend({ page: reference('tutorials').optional() }),
      z.strictObject({
        id: z.string().regex(/^[a-z0-9]+(?:-[a-z0-9]+)*$/),
        group: reference('tutorials'),
      }),
    ])).min(1).optional(),
  }),
});

const pages = defineCollection({
  loader: glob({ base: './src/content/pages', pattern: '**/*.{md,mdx}' }),
  schema: z.object({
    title: z.string().min(1),
    url: z.string().startsWith('/'),
    description: z.string().min(1).optional(),
    automatedDiscovery: z.literal(true).optional(),
    navigation,
  }),
});

const releases = defineCollection({
  loader: glob({ base: './src/content/releases', pattern: '**/*.{md,mdx}' }),
  schema: z.object({
    title: z.string().min(1),
    url: z.string().startsWith('/releases/').endsWith('/'),
    summary: z.string().optional(),
    markdownExport: z.literal(false).optional(),
    release: z.object({
      category: z.enum(['stable', 'patch', 'news']),
      version: z.string().regex(/^\d+\.\d+(?:\.\d+)?$/),
      menuLabel: z.string().min(1).optional(),
      landingLabel: z.string().min(1).optional(),
      date: z.iso.date().optional(),
    }).optional(),
  }).superRefine(({ url, release }, context) => {
    if (url === '/releases/') {
      if (release) context.addIssue({ code: 'custom', path: ['release'], message: 'Landing page cannot declare release metadata' });
      return;
    }
    if (!release) {
      context.addIssue({ code: 'custom', path: ['release'], message: 'Release entries require release metadata' });
      return;
    }
    if (release.category === 'stable' && release.version.split('.').length !== 3) {
      context.addIssue({ code: 'custom', path: ['release', 'version'], message: 'Stable releases require major.minor.patch' });
    }
  }),
});

const studyKey = z.string().regex(/^[a-z0-9]+(?:-[a-z0-9]+)*$/);
const studyAccent = z.enum(['amber', 'lavender', 'blue', 'coral', 'mint', 'rose', 'lime']);
const studyAudio = z.strictObject({
  src: z.string().startsWith('/audio/'),
  label: z.string().min(1),
});
const studyMedia = z.discriminatedUnion('kind', [
  z.strictObject({
    kind: z.literal('still'),
    src: z.string().startsWith('/images/'),
    label: z.string().min(1),
    caption: z.string().min(1).optional(),
    ratio: z.string().optional(),
  }),
  z.strictObject({
    kind: z.literal('loop'),
    src: z.string().startsWith('/video/'),
    poster: z.string().startsWith('/images/').optional(),
    sound: z.boolean().optional(),
    label: z.string().min(1),
    caption: z.string().min(1).optional(),
    ratio: z.string().optional(),
  }),
  z.strictObject({
    kind: z.literal('planned'),
    label: z.string().min(1),
    caption: z.string().min(1).optional(),
    ratio: z.string().optional(),
  }),
]);
const studyMediaSet = z.union([studyMedia, z.array(studyMedia).min(1)]);
const hasRecording = (entry: { audio?: unknown; media?: unknown }) => Boolean(entry.audio || entry.media);
const needsRecording = { message: 'A study entry needs audio, media or both.' };

const guides = defineCollection({
  loader: glob({ base: './src/content/guides', pattern: '**/*.{md,mdx}' }),
  schema: z.object({
    title: z.string().min(1),
    url: z.string().startsWith('/').endsWith('/'),
    description: z.string().optional(),
    automatedDiscovery: z.literal(true).optional(),
    markdownExport: z.literal(false).optional(),
    companions: z.array(reference('guides')).min(1).optional(),
    study: z.strictObject({
      id: studyKey,
      accent: studyAccent,
      layout: z.enum(['branches', 'deck']).optional(),
      // The variation the study's card on its guide shows first. The opening when absent.
      showcase: studyKey.optional(),
      opening: z.strictObject({
        question: z.string().min(1),
        anchor: studyKey,
        audio: studyAudio.optional(),
        media: studyMedia.optional(),
        result: studyAudio.optional(),
      }).refine(hasRecording, needsRecording),
      variations: z.record(studyKey, z.strictObject({
        title: z.string().min(1),
        accent: studyAccent,
        audio: studyAudio.optional(),
        media: studyMediaSet.optional(),
      }).refine(hasRecording, needsRecording)),
    }).optional(),
    navigation,
    compatibility: z.enum(['0.5', '0.6.1', 'nightly']).optional(),
    lessonSequence: z.array(lesson.extend({ page: reference('guides') })).min(1).optional(),
  }),
});

export const collections = { tutorials, pages, releases, guides };
