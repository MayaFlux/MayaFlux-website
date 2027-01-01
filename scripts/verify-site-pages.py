"""Check migrated routes, media, feeds, and local links."""

from __future__ import annotations

import json
import os
import re
import tarfile
from collections import Counter
from datetime import datetime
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
    # Text typed straight into <code> gets typographic dashes and quotes, which break a copied command. Write <code>{'...'}</code>.
    changed = re.findall(r"<code\b[^>]*>[^<]*[\u2013\u2014\u2018\u2019\u201c\u201d\u2026][^<]*</code>", outside_code)
    assert not changed, f"Typographic characters in code in {page}: {changed}"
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


def verify_skill(llms: str) -> None:
    folder = DIST / ".well-known/agent-skills"
    index = json.loads((folder / "index.json").read_text())
    assert index["$schema"] == "https://schemas.agentskills.io/discovery/0.2.0/schema.json"
    [skill] = index["skills"]
    archive = DIST / skill["url"].lstrip("/")
    assert skill["name"] == "mayaflux" and skill["type"] == "archive" and 0 < len(skill["description"]) <= 1024
    assert skill["digest"] == "sha256:" + sha256(archive.read_bytes()).hexdigest()
    with tarfile.open(archive) as packed:
        names = packed.getnames()
    assert "SKILL.md" in names and {"LICENSE-CODE", "LICENSE-TEXT"} <= set(names)
    assert sorted(names) == sorted(path.relative_to(folder / "mayaflux").as_posix() for path in (folder / "mayaflux").rglob("*") if path.is_file())
    assert "https://mayaflux.org/.well-known/agent-skills/mayaflux/SKILL.md" in llms


def verify_automated_discovery(sitemap_urls: set[str], publish: bool) -> None:
    origin = "https://mayaflux.org"
    foundations = origin + "/tutorials/sculpting-data/foundations/"
    musician = origin + "/personas/musician_starting/"
    visual = origin + "/personas/visual_artist_starting/"
    releases = origin + "/releases/"
    openframeworks = origin + "/onboarding/openframeworks/"
    pure_data = origin + "/onboarding/pure_data/"
    max_msp = origin + "/onboarding/max_msp/"
    p5js = origin + "/onboarding/p5js/"
    download = origin + "/download/"
    archived_article = "/releases/news/the_shape_of_material/"
    home = (DIST / "index.html").read_text(encoding="utf-8")
    for path in ("/discovery/", "/llms.txt", "/sitemap.xml", "/robots.txt"):
        assert re.search(rf'<a\b[^>]*\shref="{re.escape(path)}"', home), f"Missing homepage link to {path}"
    robots = (DIST / "robots.txt").read_text(encoding="utf-8").splitlines()
    assert robots[:3] == ["User-agent: *", "User-agent: Google-Extended", "Allow: /"]
    assert f"Sitemap: {origin}/sitemap.xml" in robots
    llms = (DIST / "llms.txt").read_text(encoding="utf-8")
    assert llms.startswith("# MayaFlux\n")
    # Weave --fetch-docs refuses the whole index when a list item is not one of the site's Markdown pages.
    listed = [line for line in llms.splitlines() if line.startswith("- [")]
    assert all(re.match(r"- \[.+?\]\(https://mayaflux\.org/[A-Za-z0-9/_.-]+/index\.md\)", line) for line in listed), "Weave cannot read llms.txt"
    assert "https://github.com/MayaFlux/autonomous-guide" in llms and "Weave assist skill" in llms
    verify_skill(llms)
    urls = re.findall(r"^- \[.+?\]\((https://mayaflux\.org/.+?/index\.md)\)(?:: .+)?$", llms, flags=re.M)
    assert len(urls) == len(set(urls)), "Duplicate Markdown URLs in llms.txt"
    discovery_html = (DIST / "discovery/index.html").read_text(encoding="utf-8")
    discovery = Links()
    discovery.feed(discovery_html.split("<main>", 1)[1].split("</main>", 1)[0])
    discovery_links = [value for attribute, value in discovery.values if attribute == "href"]
    markdown_paths = [urlparse(url).path for url in urls]
    assert [url for url in discovery_links if url.endswith("/index.md")] == markdown_paths
    assert all(url.removesuffix("index.md") in discovery_links for url in markdown_paths)
    assert archived_article not in discovery_links
    assert {url for url in urls if url.startswith(releases)} == {
        url + "index.md" for url in sitemap_urls if url.startswith(releases) and url != origin + archived_article
    }, "Release discovery index differs from the public release routes"
    foundation_pages = sorted(url for url in PUBLIC_BASELINE["sitemap"] if url.startswith(foundations))
    expected = [url + "index.md" for url in foundation_pages]
    assert [url for url in urls if url.startswith(foundations)] == expected, "Missing or misordered Foundations lessons"
    study_ids = ("grains", "lines", "past", "words", "pictures")
    study_pages = [musician + name + "/" for name in study_ids]
    familiar = musician + "familiar/"
    assert [url for url in urls if url.startswith(musician)] == [
        url + "index.md" for url in [musician, *study_pages, familiar]
    ], "Missing or misordered musician studies"
    assert sorted(url for url in urls if url.startswith(visual)) == [
        visual + "familiar/index.md", visual + "form/index.md", visual + "ghosts/index.md", visual + "index.md",
        visual + "influence/index.md", visual + "living/index.md", visual + "motion/index.md",
        visual + "touch/index.md",
        visual + "vision/index.md",
    ], "The visual artist guide, its familiar page and its Form, Ghosts, Influence, Living, Motion, Touch and Vision cards are in discovery"
    assert visual in sitemap_urls
    assert sorted(url for url in urls if url.startswith(origin + "/onboarding/")) == [
        max_msp + "index.md", openframeworks + "index.md", p5js + "index.md", pure_data + "index.md",
    ], "The Max, openFrameworks, p5.js and Pure Data pages are in discovery"
    assert {max_msp, openframeworks, p5js, pure_data} <= sitemap_urls
    assert urls[0] == download + "index.md", "The download page comes first in discovery"
    landings = [origin + "/tutorials/", origin + "/tutorials/sculpting-data/"]
    assert {url + "index.md" for url in landings} <= set(urls), "The pages of all tutorials and of Sculpting Data are in discovery"
    assert all(url.startswith((download, releases, foundations, musician, visual, openframeworks, pure_data, max_msp, p5js)) or url.removesuffix("index.md") in landings for url in urls)

    for path in (archived_article, "/personas/"):
        directory = DIST / path.strip("/")
        assert origin + path in sitemap_urls, path
        assert (directory / "index.html").is_file(), path
        assert not (directory / "index.md").exists(), path
        assert 'type="text/markdown"' not in (directory / "index.html").read_text(encoding="utf-8"), path

    for url in urls:
        route = urlparse(url).path.removesuffix("index.md")
        source = origin + route
        directory = DIST / route.strip("/")
        html = (directory / "index.html").read_text(encoding="utf-8")
        markdown = (directory / "index.md").read_text(encoding="utf-8")
        assert archived_article not in markdown, f"Archived article linked from {url}"
        assert source in sitemap_urls, source
        assert f'rel="canonical" href="{source}"' in html, source
        assert f'type="text/markdown" href="{route}index.md"' in html, source
        assert 'rel="describedby" type="text/plain" href="/llms.txt"' in html, source
        assert ('name="robots" content="noindex"' in html) != publish, source
        assert f"Source: [MayaFlux]({source})" in markdown, url
        assert "/.well-known/agent-skills/mayaflux/SKILL.md)" in markdown, url
        if url.startswith((foundations, musician, visual, openframeworks, pure_data, max_msp, p5js)):
            assert "Compatibility: MayaFlux 0.6" in markdown, url
        if url.startswith(releases) and source != releases:
            version = re.search(r'data-release-version="([^"]+)"', html)
            assert version and f"Release version: {version[1]}\n" in markdown, url
            date = re.search(r'data-release-date="([^"]+)"', html)
            if date:
                assert f"Release date: {date[1]}\n" in markdown, url
    overview = (DIST / urlparse(foundations).path.strip("/") / "index.md").read_text(encoding="utf-8")
    assert all(f"]({url})" in overview for url in foundation_pages[1:])
    opening = (PROJECT / "src/content/tutorials/sculpting-data/foundations.mdx").read_text(encoding="utf-8")
    fences = r"^```cpp\n[\s\S]*?^```$"
    assert re.findall(fences, overview, flags=re.M) == re.findall(fences, opening, flags=re.M), "The opening's programs changed in Markdown"
    granular = (DIST / urlparse(foundations).path.strip("/") / "03-cut-measure-recompose/index.md").read_text(encoding="utf-8")
    assert '```cpp\n#include "MayaFlux/WorkflowIncludes.hpp"' in granular, "C++ example changed in Markdown"
    musician_directory = DIST / urlparse(musician).path.strip("/")
    musician_overview = (musician_directory / "index.md").read_text(encoding="utf-8")
    assert all(f"]({url})" in musician_overview for url in [*study_pages, familiar])
    assert "```cpp" not in musician_overview and "/audio/musician/" not in musician_overview and "media.mayaflux.org" not in musician_overview
    for name in (*study_ids, "familiar"):
        source = PROJECT / f"src/content/guides/personas/musician/{name}.mdx"
        export = (musician_directory / name / "index.md").read_text(encoding="utf-8")
        fences = r"^```cpp\n[\s\S]*?^```$"
        assert re.findall(fences, export, flags=re.M) == re.findall(fences, source.read_text(), flags=re.M), name
        assert "Open wide view" not in export and "Dock on page" not in export
    media = {path: "https://media.mayaflux.org/" + entry["object"]
             for path, entry in json.loads((PROJECT / "src/data/media.json").read_text()).items()}
    grains = (musician_directory / "grains/index.md").read_text(encoding="utf-8")
    mirror = grains.split("### Walk the path, then walk it back", 1)[1].split("\n### ", 1)[0]
    assert all(value in mirror for value in (
        musician + "grains/#grains-mirror", musician + "grains/#grains-cloud",
        media["/audio/musician/grains-mirror.wav"], "**program change**",
    ))
    for name in ("form", "ghosts", "influence", "living", "motion", "touch", "vision"):
        export = (DIST / "personas/visual_artist_starting" / name / "index.md").read_text(encoding="utf-8")
        assert "**Recording** [" in export and "https://media.mayaflux.org/video/visual/" in export, name
        assert "Open wide view" not in export and "Dock on page" not in export, name
    source = (PROJECT / "src/content/guides/onboarding/openframeworks/_index.mdx").read_text(encoding="utf-8")
    export = (DIST / "onboarding/openframeworks/index.md").read_text(encoding="utf-8")
    # A program is either written in the page or read from the files a ProgramFiles names, in that order.
    programs = []
    for match in re.finditer(r"^```cpp\n[\s\S]*?^```$|<ProgramFiles\b[^>]*?\bexample=\"([^\"]+)\" files=\{\[([\s\S]*?)\]\}", source, flags=re.M):
        if match[1] is None:
            programs.append(match[0])
            continue
        for path in re.findall(r"\bpath: '([^']+\.[ch]pp)'", match[2]):
            code = (PROJECT / "examples" / match[1] / path).read_text(encoding="utf-8").rstrip()
            programs.append(f"```cpp\n{code}\n```")
    # The ideas show some lines of a program, and film it, which is not an example to open.
    beside_films = ("```cpp\ninline Vruta::SoundRoutine talk(", "```cpp\n    schedule_metro(1.0 / life.steps, live(scene)", "```cpp\nconst float down = side", "```cpp\n        const float across", "```cpp\n        frame[i] = {", "```cpp\n{ Second, {", "```cpp\nconst double u = x / length", "```cpp\nbores.emplace_back(")
    shown = [one for one in re.findall(r"^```cpp\n[\s\S]*?^```$", export, flags=re.M) if not one.startswith(beside_films)]
    assert shown == programs
    assert "/video/onboarding/time-calls" in export and "/video/onboarding/time-paces" in export and "/video/onboarding/relations-sheet" in export and "/video/onboarding/relations-body" in export
    # Four films, and the places of the sheet by themselves
    assert export.count("**Recording** [") - 5 == export.count("[View this example on MayaFlux]") == 32
    assert "Open wide view" not in export and "Full screen" not in export
    words = (musician_directory / "words/index.md").read_text(encoding="utf-8")
    drone = words.split("### A drone with nothing struck", 1)[1]
    assert all(value in drone for value in (
        musician + "words/#words-drone", media["/audio/musician/words-drone.wav"], "grown once and read around",
    ))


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
    assert home.count('class="made__film" href="https://youtu.be/') == 6
    for reading in ("A row of numbers", "As a sound, read from left to right", "As a picture, sixteen to a line"):
        assert reading in home, f"The landing page lost one reading of its numbers: {reading}"
    for guide in ("/personas/", "/personas/musician_starting/", "/personas/visual_artist_starting/", "/onboarding/", "/onboarding/openframeworks/",
                  "/onboarding/pure_data/", "/onboarding/max_msp/", "/onboarding/p5js/", "/tutorials/sculpting-data/foundations/"):
        assert f'href="{guide}"' in home, f"The landing page does not lead to {guide}"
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
    for old in ("next", "rendering-model"):
        moved = (DIST / "onboarding" / "openframeworks" / old / "index.html").read_text()
        assert 'content="0;url=/onboarding/openframeworks/"' in moved, f"The old openFrameworks page {old} should redirect"
    workshop = DIST / "tutorials" / "workshops" / "theisro1"
    for filename in ("Workshop.png", "day_3/texture.png", "day_3/tint.png"):
        original = workshop / filename
        published = PROJECT / "public" / original.relative_to(DIST)
        assert original.read_bytes() == published.read_bytes(), f"Published image bytes changed: {filename}"
        page = (original.parent / "index.html").read_text()
        assert re.search(r'<source type="image/webp" srcset="[^"]+ \d+w, [^"]+ \d+w"', page), filename

    publish = os.environ.get("MAYAFLUX_PUBLISH") == "1"
    if publish:
        namespace = "{http://www.sitemaps.org/schemas/sitemap/0.9}"
        for entry in sitemap.findall(f"{namespace}url"):
            modified = entry.findtext(f"{namespace}lastmod")
            assert modified, f"Missing Git modification date for {entry.findtext(f'{namespace}loc')}"
            assert datetime.fromisoformat(modified).tzinfo is not None, modified
    verify_automated_discovery(locations, publish)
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
