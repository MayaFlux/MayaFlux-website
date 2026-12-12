# Automated discovery

Set `automatedDiscovery: true` on a tutorial series to publish the overview and its standalone lessons for discovery. Add a short `description` to the overview and to each lesson. Use the existing `lessonSequence` to set the order and `compatibility` to specify which version of MayaFlux the examples use. Every slot in an opted-in sequence must resolve to a standalone lesson page.

The release index, stable releases, patch notes, and release articles are included automatically. Release entries use their existing titles, summaries, versions, and dates where provided. Publish a new entry in the releases collection to include it in discovery.

The build adds the HTML pages to `sitemap.xml` and advertises the sitemap in `robots.txt`. It lists the tutorial series and releases in `llms.txt` and writes an `index.md` beside each HTML page. Tutorial overviews link to their standalone lessons. Article exports preserve examples and link back to the HTML source.

`navigation.unlisted` still controls menus and section lists independently. The existing production indexing checks apply to the public HTML pages. `npm test` verifies the generated discovery files against the site's rendered routes.
