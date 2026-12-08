# Legacy Hugo site

This is the pre-cutover Hugo site, retained until the Astro deployment is
validated on GitHub Pages. Its configuration, theme, content, and assets stay
together here. Astro does not read them when building or serving the site.

If needed, run `hugo --source legacy/hugo` from the repository root to
regenerate the archived site in `legacy/hugo/public/`. That generated output is
ignored by Git. The original one-off conversion tools in `migration/` are
kept for reference; they target the former pilot layout.
