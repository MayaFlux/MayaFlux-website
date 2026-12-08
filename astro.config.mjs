import { defineConfig } from 'astro/config';
import mdx from '@astrojs/mdx';
import knowledgeIndex from './scripts/knowledge-index.mjs';

export default defineConfig({
  site: 'https://mayaflux.org',
  output: 'static',
  integrations: [mdx(), knowledgeIndex()],
  markdown: { syntaxHighlight: 'prism' },
});
