# Automated discovery

Set `automatedDiscovery: true` on a tutorial or guide series to publish the overview and its standalone entries for discovery. Add a short `description` to the overview and to each entry. Use the existing `lessonSequence` to set the order and `compatibility` to specify which version of MayaFlux the examples use. Every slot in an opted-in sequence must resolve to a standalone page. A guide without a lesson sequence is listed on its own, and a guide can name `companions`, standalone pages that are listed after its lessons.

The release index, stable releases, patch notes, and release articles are included automatically. Release entries use their existing titles, summaries, versions, and dates where provided. Set `markdownExport: false` on a release or guide to exclude it from Markdown and its discovery indexes while keeping its public HTML route. Use `data-markdown-exclude="true"` on references intended for the HTML edition only.

The build adds the HTML pages to `sitemap.xml` and advertises the sitemap in `robots.txt`. It lists opted-in series and releases in `llms.txt` and writes an `index.md` beside each HTML page. Overviews link to their standalone entries. Article exports preserve examples and link back to the HTML source.

Musician study exports group recordings and C++ under their musical examples. Each opening and variation links to its heading on the HTML page. The Knowledge index includes that same source link, the recordings, and whether the program is complete or a change to another example.

`navigation.unlisted` still controls menus and section lists independently. The existing production indexing checks apply to the public HTML pages. `npm test` verifies the generated discovery files against the site's rendered routes.

## The skill for AI assistants

`scripts/build-skill.py` runs before each build and publishes the newest `mayaflux` skill from [MayaFlux/autonomous-guide](https://github.com/MayaFlux/autonomous-guide) in `/.well-known/agent-skills/`, in the [Agent Skills Discovery](https://github.com/cloudflare/agent-skills-discovery-rfc) format. A change to the skill reaches the site with the next deploy. To bring it sooner, run **Build and deploy Astro to Pages** on `main`. A published build stops when the skill cannot be fetched.

`llms.txt`, the documentation index and every Markdown export point to the skill.

`Weave --fetch-docs` reads `llms.txt` and refuses it when a list item links to anything but a Markdown page of this site. Write any other link there in a sentence. `npm test` checks this.

## Crawl freshness

The sitemap derives `lastmod` from the latest Git commit for a page's authored source and the content it uses. That includes listed children, embedded lessons and groups, guide companions, and referenced public media. The Pages workflow checks out full history. Rebuilding the site keeps those dates stable. Release dates still control release ordering and feeds.

Set the repository Actions secret `INDEXNOW_KEY` to a random verification key. The production build publishes the required key file at the root and compares its sitemap with the live sitemap. A batch includes added URLs, removed URLs, and URLs whose `lastmod` changed. The first rollout may include existing pages that gain a modification date.

After Pages deploys, the notification job confirms that the expected sitemap and verification file are live, then submits the batch to IndexNow. The batch artifact contains URLs and a sitemap checksum. It can be reused by rerunning the failed notification job within seven days. Build-time comparison and notification failures are separate from publishing the site. The workflow logs a warning when the secret is absent or the comparison fails.

When the sitemap is unchanged, the notification job is skipped. To resubmit the live sitemap, run **Build and deploy Astro to Pages** on `main` with **Submit all sitemap URLs to IndexNow after deploying** selected.

## Verify the deployed site

- Fetch `/robots.txt`, `/sitemap.xml` and `/llms.txt` from the public domain. Check the intended crawl policy and confirm that each canonical guide and its Markdown alternate are discoverable.
- Fetch a study's raw HTML and Markdown export. Confirm that its headings, program fences and recording links are present. Check the HTTP and HTML robots directives on the public HTML, and follow an older link to its canonical URL.
- In a verified [Google Search Console](https://search.google.com/search-console/) property, submit `https://mayaflux.org/sitemap.xml` and use URL Inspection's live test for the guide and an individual study. The API reports the indexed copy. Use the dashboard for the live test.
- In a verified [Bing Webmaster Tools](https://www.bing.com/webmasters/) property, confirm the sitemap is listed and can be read. Review the IndexNow job's accepted response after a production deployment.
- Compare a direct fetch with a search result when testing freshness. OpenAI documents separate search and user-initiated fetchers. Follow [OpenAI's crawler guidance](https://developers.openai.com/api/docs/bots) when testing ChatGPT Search access.
