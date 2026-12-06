"""Check migrated routes, media, feeds, and local links."""

from __future__ import annotations

import json
import os
import re
from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import urljoin, urlparse
from xml.etree import ElementTree


PROJECT = Path(__file__).resolve().parents[1]
DIST = PROJECT / "dist"
SITE = json.loads((PROJECT / "src/data/site.json").read_text())


class Links(HTMLParser):
    def __init__(self) -> None:
        super().__init__()
        self.values: list[str] = []

    def handle_starttag(self, tag: str, attrs: list[tuple[str, str | None]]) -> None:
        self.values.extend(value for key, value in attrs if key in {"href", "src"} and value)


def verify_links(page: Path) -> None:
    html = page.read_text()
    assert "{{<" not in html, f"Hugo shortcode in {page}"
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


def main() -> None:
    expected_pages = {Path(path.lstrip("/")) / "index.html" for path in SITE["pages"]}
    pages = list(DIST.rglob("index.html"))
    built_pages = {page.relative_to(DIST) for page in pages}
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
    assert locations == {
        "https://mayaflux.org" + path for path, info in SITE["pages"].items() if not info.get("unlisted")
    }, "Sitemap inclusion differs"

    home = (DIST / "index.html").read_text()
    download = (DIST / "download" / "index.html").read_text()
    news = (DIST / "releases" / "news" / "the_shape_of_material" / "index.html").read_text()
    assert home.count("www.youtube.com/embed/") == 6
    assert len(re.findall(r'class="card collapsible(?: download-details-card)?"', download)) == 3
    assert download.count("<strong>Requires:</strong>") == 3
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
    assert len(feed.findall("./channel/item")) == sum(
        info.get("parent") == "/releases/" and info["kind"] == "page" and not info.get("unlisted")
        for info in SITE["pages"].values()
    )
    print(f"Verified {len(pages)} HTML routes, {len(expected_feeds)} feeds, sitemap, poster panels, media, and local links")


if __name__ == "__main__":
    main()
