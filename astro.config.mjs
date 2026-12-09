import { defineConfig } from 'astro/config';
import mdx from '@astrojs/mdx';
import react from '@astrojs/react';
import knowledgeIndex from './scripts/knowledge-index.mjs';

export default defineConfig({
  site: 'https://mayaflux.org',
  output: 'static',
  integrations: [mdx(), react(), knowledgeIndex()],
  markdown: {
    syntaxHighlight: 'shiki',
    shikiConfig: {
      theme: 'github-dark-dimmed',
      wrap: false,
      transformers: [{
        name: 'mayaflux-preserve-copy-newline',
        code(node) {
          // Preserve the final newline supplied by the previous fenced-block renderer.
          node.children.push({ type: 'text', value: '\n' });
        },
      }],
    },
  },
});
