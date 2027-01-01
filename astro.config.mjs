import { defineConfig } from 'astro/config';
import mdx from '@astrojs/mdx';
import { unified } from '@astrojs/markdown-remark';
import react from '@astrojs/react';
import knowledgeIndex from './scripts/knowledge-index.mjs';
import discoveryMarkdown from './scripts/discovery-markdown.mjs';
import media from './scripts/media.mjs';
import releaseInlineCode from './scripts/release-inline-code.mjs';

export default defineConfig({
  site: 'https://mayaflux.org',
  output: 'static',
  redirects: {
    // The first lesson of Foundations is now its opening.
    '/tutorials/sculpting-data/foundations/01-bring-it-in/': '/tutorials/sculpting-data/foundations/',
    ...Object.fromEntries(['', 'ghosts/', 'vision/', 'form/', 'influence/'].map((card) => [
      `/personas/visual_artist_draft/${card}`, `/personas/visual_artist_starting/${card}`,
    ])),
    ...Object.fromEntries(['next/', 'rendering-model/'].map((page) => [
      `/onboarding/openframeworks/${page}`, '/onboarding/openframeworks/',
    ])),
  },
  integrations: [mdx({ processor: unified({ remarkPlugins: [releaseInlineCode] }) }), react(), media(), knowledgeIndex(), discoveryMarkdown()],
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
