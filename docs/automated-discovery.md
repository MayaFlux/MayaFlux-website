# Automated discovery

Set `automatedDiscovery: true` on a tutorial or guide series to publish the overview and its standalone entries for discovery. Add a short `description` to the overview and to each entry. Use the existing `lessonSequence` to set the order and `compatibility` to specify which version of MayaFlux the examples use. Every slot in an opted-in sequence must resolve to a standalone page. A guide without a lesson sequence is listed on its own, and a guide can name `companions`, standalone pages that are listed after its lessons.

The release index, stable releases, patch notes, and release articles are included automatically. Release entries use their existing titles, summaries, versions, and dates where provided. Publish a new entry in the releases collection to include it in discovery.

The build adds the HTML pages to `sitemap.xml` and advertises the sitemap in `robots.txt`. It lists opted-in series and releases in `llms.txt` and writes an `index.md` beside each HTML page. Overviews link to their standalone entries. Article exports preserve examples and link back to the HTML source.

Musician study exports group recordings and C++ under their musical examples. Each opening and variation links to its heading on the HTML page. The Knowledge index includes that same source link, the recordings, and whether the program is complete or a change to another example.

`navigation.unlisted` still controls menus and section lists independently. The existing production indexing checks apply to the public HTML pages. `npm test` verifies the generated discovery files against the site's rendered routes.
