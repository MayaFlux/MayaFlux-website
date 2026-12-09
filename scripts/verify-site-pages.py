"""Check migrated routes, media, feeds, and local links."""

from __future__ import annotations

import json
import os
import re
from hashlib import sha256
from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import urljoin, urlparse
from xml.etree import ElementTree


PROJECT = Path(__file__).resolve().parents[1]
DIST = PROJECT / "dist"
SITE = json.loads((PROJECT / "src/data/site.json").read_text())
RELEASE_BASELINE = json.loads((PROJECT / "scripts/fixtures/release-public-baseline.json").read_text())
PUBLIC_BASELINE = json.loads((PROJECT / "scripts/fixtures/site-public-baseline.json").read_text())


class Links(HTMLParser):
    def __init__(self) -> None:
        super().__init__()
        self.values: list[str] = []

    def handle_starttag(self, tag: str, attrs: list[tuple[str, str | None]]) -> None:
        self.values.extend(value for key, value in attrs if key in {"href", "src"} and value)


def verify_links(page: Path) -> None:
    html = page.read_text()
    outside_code = re.sub(r"<pre\b[^>]*>.*?</pre>", "", html, flags=re.S | re.I)
    assert "{{<" not in outside_code, f"Hugo shortcode in {page}"
    links = Links()
    links.feed(html)
    directory = page.relative_to(DIST).parent
    current_url = "/" if directory == Path(".") else f"/{directory.as_posix()}/"
    for value in links.values:
        url = urlparse(urljoin(current_url, value))
        if url.scheme or url.netloc:
            continue
        target = DIST / url.path.lstrip("/")
        assert target.is_file() or (target / "index.html").is_file(), f"Broken local link in {page}: {value}"


def verify_release_baseline(sitemap_urls: set[str]) -> None:
    origin = "https://mayaflux.org"
    published = [(title, origin + path) for title, path in RELEASE_BASELINE["feedItems"]]
    expected_urls = {url for _, url in published}
    feed_path = RELEASE_BASELINE["feed"]
    feed = ElementTree.parse(DIST / feed_path.lstrip("/"))
    items = [
        (item.findtext("title"), item.findtext("link"), item.findtext("guid"))
        for item in feed.findall("./channel/item")
        if item.findtext("link") in expected_urls
    ]
    assert items == [(title, url, url) for title, url in published], f"Published release feed changed: {items}"
    for url in expected_urls | {origin + "/releases/"}:
        assert url in sitemap_urls, f"Published release missing from sitemap: {url}"
        assert (DIST / urlparse(url).path.strip("/") / "index.html").is_file(), f"Published release route missing: {url}"


def verify_public_baseline(sitemap_urls: set[str]) -> None:
    assert set(PUBLIC_BASELINE["sitemap"]) <= sitemap_urls, "Published sitemap entries are missing"
    for filename, published in PUBLIC_BASELINE["feeds"].items():
        items = ElementTree.parse(DIST / filename).findall("./channel/item")
        for item in items:
            assert item.findtext("description"), f"Missing feed item description in {filename}"
        links = {url for url, _ in published}
        retained = [
            [item.findtext("link"), item.findtext("pubDate")]
            for item in items if item.findtext("link") in links
        ]
        assert retained == published, f"Published feed entries or dates changed in {filename}"
    for path, digest in PUBLIC_BASELINE["assets"].items():
        assert sha256((DIST / path).read_bytes()).hexdigest() == digest, f"Published asset changed: {path}"


def main() -> None:
    expected_pages = {Path(path.lstrip("/")) / "index.html" for path in SITE["pages"]}
    pages = list(DIST.rglob("index.html"))
    built_pages = {page.relative_to(DIST) for page in pages}
    release_pages = {
        path for path in built_pages
        if path.parts[0] == "releases" and path != Path("releases/index.html")
    }
    # New releases are discovered through Astro content. The fixed baseline
    # independently protects already-published URLs below.
    expected_pages.update(release_pages)
    assert expected_pages == built_pages, f"HTML route mismatch: {expected_pages ^ built_pages}"
    for page in pages:
        verify_links(page)

    expected_feeds = {Path("index.xml")} | {
        Path(path.lstrip("/")) / "index.xml"
        for path, info in SITE["pages"].items() if info["kind"] == "section"
    }
    actual_feeds = {path.relative_to(DIST) for path in DIST.rglob("index.xml")}
    assert expected_feeds == actual_feeds, f"RSS route mismatch: {expected_feeds ^ actual_feeds}"
    for feed_path in expected_feeds:
        ElementTree.parse(DIST / feed_path)
    sitemap = ElementTree.parse(DIST / "sitemap.xml")
    locations = {node.text for node in sitemap.findall("{http://www.sitemaps.org/schemas/sitemap/0.9}url/{http://www.sitemaps.org/schemas/sitemap/0.9}loc")}
    verify_release_baseline(locations)
    verify_public_baseline(locations)
    assert locations == {
        "https://mayaflux.org" + path for path, info in SITE["pages"].items() if not info.get("unlisted")
    } | {"https://mayaflux.org/" + page.parent.as_posix() + "/" for page in release_pages}, "Sitemap inclusion differs"

    home = (DIST / "index.html").read_text()
    download = (DIST / "download" / "index.html").read_text()
    news = (DIST / "releases" / "news" / "the_shape_of_material" / "index.html").read_text()
    assert home.count("www.youtube.com/embed/") == 6
    assert len(re.findall(r'class="card collapsible(?: download-details-card)?"', download)) == 3
    assert download.count("<strong>Requires:</strong>") == 3
    assert 'id="download-weave-05"' in download, "Published installer fragment is missing"
    installers = re.findall(r'https://github\.com/MayaFlux/Weave/releases/download/([^/]+)/([^"]+)', download)
    assert sorted(asset for _, asset in installers) == ["Weave-linux.AppImage", "Weave-macos.dmg", "Weave-windows.exe"]
    assert len({version for version, _ in installers}) == 1, "Weave installers should use the same release"
    assert download.count("Click to expand") == 3
    release = (DIST / "releases/release/040/index.html").read_text()
    assert "vertex_layout_for&amp;lt;Vertex&amp;gt;" not in release, "Double-escaped C++"
    assert news.count("www.youtube.com/embed/") == 6
    assert (DIST / "releases" / "news" / "the_shape_of_material" / "output.gif").is_file()
    poster = (DIST / "posters" / "cpponline-2026" / "index.html").read_text()
    assert poster.count('class="card collapsible"') == 10
    assert 'collapsible-body' in poster
    assert (DIST / "onboarding" / "openframeworks" / "rendering-model" / "root-graphics-buffer.svg").is_file()

    publish = os.environ.get("MAYAFLUX_PUBLISH") == "1"
    assert ('name="robots" content="noindex"' in home) != publish, "Incorrect indexing policy"
    assert ("https://gc.zgo.at/count.js" in home) == publish, "Incorrect analytics policy"
    for asset in ("logo.html", "logo.svg", "css/style.css", "textures/dark_paper.png", "t4_c4.wav", "t4_c6.mp4"):
        assert (DIST / asset).is_file(), f"Missing asset: {asset}"

    feed = ElementTree.parse(DIST / "releases" / "index.xml")
    release_links = [item.findtext("link") for item in feed.findall("./channel/item")]
    assert len(release_links) == len(release_pages)
    assert set(release_links) == {"https://mayaflux.org/" + page.parent.as_posix() + "/" for page in release_pages}
    print(f"Verified {len(pages)} HTML routes, {len(expected_feeds)} feeds, sitemap, poster panels, media, and local links")


if __name__ == "__main__":
    main()
