"""Check migrated routes, media, feeds, and local links."""

from __future__ import annotations

import json
import os
import re
from collections import Counter
from hashlib import sha256
from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import parse_qs, unquote, urljoin, urlparse
from xml.etree import ElementTree


PROJECT = Path(__file__).resolve().parents[1]
DIST = PROJECT / "dist"
SITE = json.loads((PROJECT / "src/data/site.json").read_text())
RELEASE_BASELINE = json.loads((PROJECT / "scripts/fixtures/release-public-baseline.json").read_text())
PUBLIC_BASELINE = json.loads((PROJECT / "scripts/fixtures/site-public-baseline.json").read_text())


class Links(HTMLParser):
    def __init__(self) -> None:
        super().__init__()
        self.values: list[tuple[str, str]] = []
        self.ids: Counter[str] = Counter()

    def handle_starttag(self, tag: str, attrs: list[tuple[str, str | None]]) -> None:
        for key, value in attrs:
            if not value:
                continue
            if key == "id":
                self.ids[value] += 1
            if key in {"href", "src", "poster"}:
                self.values.append((key, value))
            if key == "srcset":
                self.values.extend(("src", variant.strip().split()[0]) for variant in value.split(",") if variant.strip())


def parse_page(page: Path) -> Links:
    html = page.read_text()
    outside_code = re.sub(r"<pre\b[^>]*>.*?</pre>", "", html, flags=re.S | re.I)
    assert "{{<" not in outside_code, f"Hugo shortcode in {page}"
    links = Links()
    links.feed(html)
    duplicates = [identifier for identifier, count in links.ids.items() if count > 1]
    assert not duplicates, f"Duplicate IDs in {page}: {duplicates}"
    return links


def verify_links(page: Path, links: Links, documents: dict[Path, Links], knowledge_nodes: set[str]) -> None:
    directory = page.relative_to(DIST).parent
    current_url = "/" if directory == Path(".") else f"/{directory.as_posix()}/"
    for attribute, value in links.values:
        url = urlparse(urljoin("https://mayaflux.org" + current_url, value))
        if url.scheme not in {"http", "https"} or url.netloc != "mayaflux.org":
            continue
        target = DIST / unquote(url.path).lstrip("/")
        if target.is_dir():
            target /= "index.html"
        assert target.is_file(), f"Broken local {attribute} in {page}: {value}"
        if attribute != "href" or not url.fragment or target not in documents:
            continue
        if url.path in {"/knowledge/", "/knowledge/workspace/"}:
            selected = parse_qs(url.fragment).get("node")
            if selected is not None:
                assert len(selected) == 1 and selected[0] in knowledge_nodes, f"Missing knowledge node in {page}: {value}"
                continue
            if url.path == "/knowledge/" and url.fragment == "map":
                continue
        assert unquote(url.fragment) in documents[target].ids, f"Broken fragment in {page}: {value}"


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
    expected_pages = {Path(path) for path in PUBLIC_BASELINE["pages"]} | {
        Path(path.lstrip("/")) / "index.html" for path in SITE["pages"]
    }
    pages = list(DIST.rglob("index.html"))
    built_pages = {page.relative_to(DIST) for page in pages}
    release_pages = {
        path for path in built_pages
        if path.parts[0] == "releases" and path != Path("releases/index.html")
    }
    assert expected_pages <= built_pages, f"Missing published HTML routes: {expected_pages - built_pages}"
    documents = {page: parse_page(page) for page in pages}
    knowledge = json.loads((DIST / "knowledge" / "index.json").read_text())
    knowledge_nodes = {node["id"] for node in knowledge["nodes"]}
    for page, links in documents.items():
        verify_links(page, links, documents, knowledge_nodes)

    expected_feeds = {Path(path) for path in PUBLIC_BASELINE["feeds"]}
    actual_feeds = {path.relative_to(DIST) for path in DIST.rglob("index.xml")}
    assert expected_feeds <= actual_feeds, f"Missing published RSS routes: {expected_feeds - actual_feeds}"
    for feed_path in actual_feeds:
        feed = ElementTree.parse(DIST / feed_path)
        assert (DIST / feed_path.parent / "index.html").is_file(), f"Feed has no section page: {feed_path}"
        assert feed.find("channel") is not None, f"Missing feed channel: {feed_path}"
    sitemap = ElementTree.parse(DIST / "sitemap.xml")
    locations = {node.text for node in sitemap.findall("{http://www.sitemaps.org/schemas/sitemap/0.9}url/{http://www.sitemaps.org/schemas/sitemap/0.9}loc")}
    verify_release_baseline(locations)
    verify_public_baseline(locations)
    expected_locations = set(PUBLIC_BASELINE["sitemap"])
    known_locations = {
        "https://mayaflux.org/" + (page.parent.as_posix() + "/" if page.parent != Path(".") else "")
        for page in expected_pages
    }
    assert locations & known_locations == expected_locations, "Published sitemap inclusion differs"
    assert not locations - {
        "https://mayaflux.org/" + (page.parent.as_posix() + "/" if page.parent != Path(".") else "")
        for page in built_pages
    }, "Sitemap points to a missing page"

    home = (DIST / "index.html").read_text()
    download = (DIST / "download" / "index.html").read_text()
    news = (DIST / "releases" / "news" / "the_shape_of_material" / "index.html").read_text()
    assert home.count("www.youtube.com/embed/") == 6
    assert len(re.findall(r'class="card collapsible(?: download-details-card)?"', download)) == 3
    assert download.count("<strong>Requires:</strong>") == 3
    assert 'id="download-weave-05"' in download, "Published installer fragment is missing"
    assert 'id="download-weave-06"' in download, "Current installer fragment is missing"
    for platform in ("macos", "linux", "windows"):
        assert f'aria-controls="weave-{platform}-details"' in download, f"Missing installer details control: {platform}"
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
    assert poster.count('aria-controls="poster-example-') == 10, "Poster cards must render keyboard controls"
    assert (DIST / "onboarding" / "openframeworks" / "rendering-model" / "root-graphics-buffer.svg").is_file()
    workshop = DIST / "tutorials" / "workshops" / "theisro1"
    for filename in ("Workshop.png", "day_3/texture.png", "day_3/tint.png"):
        original = workshop / filename
        published = PROJECT / "public" / original.relative_to(DIST)
        assert original.read_bytes() == published.read_bytes(), f"Published image bytes changed: {filename}"
        page = (original.parent / "index.html").read_text()
        assert re.search(r'<source type="image/webp" srcset="[^"]+ \d+w, [^"]+ \d+w"', page), filename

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
