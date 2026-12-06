import { defineCollection } from 'astro:content';
import { glob } from 'astro/loaders';
import { z } from 'astro/zod';

const tutorials = defineCollection({
  loader: glob({ base: './src/content/tutorials', pattern: '**/*.{md,mdx}' }),
  schema: z.object({
    title: z.string().min(1),
    url: z.string().startsWith('/tutorials/').endsWith('/'),
    description: z.string().optional(),
  }),
});

const pages = defineCollection({
  loader: glob({ base: './src/content/pages', pattern: '**/*.{md,mdx}' }),
  schema: z.object({
    title: z.string().min(1),
    url: z.string().startsWith('/'),
  }),
});

const releases = defineCollection({
  loader: glob({ base: './src/content/releases', pattern: '**/*.{md,mdx}' }),
  schema: z.object({
    title: z.string().min(1),
    url: z.string().startsWith('/releases/').endsWith('/'),
    summary: z.string().optional(),
  }),
});

const guides = defineCollection({
  loader: glob({ base: './src/content/guides', pattern: '**/*.{md,mdx}' }),
  schema: z.object({
    title: z.string().min(1),
    url: z.string().startsWith('/').endsWith('/'),
    description: z.string().optional(),
  }),
});

export const collections = { tutorials, pages, releases, guides };
