"""Keep published navigation routes and embeds covered by the site build."""

from __future__ import annotations

from html.parser import HTMLParser
import json
from pathlib import Path
from urllib.parse import urljoin, urlparse


PROJECT = Path(__file__).resolve().parents[1]
DIST = PROJECT / "dist"
BASELINE = json.loads((PROJECT / "scripts/fixtures/site-public-baseline.json").read_text())


def normalize_link(href: str, page: Path) -> str:
    parent = page.parent.as_posix()
    base = "https://mayaflux.org/" + (parent + "/" if parent != "." else "")
    parsed = urlparse(urljoin(base, href))
    if parsed.hostname == "mayaflux.org":
        return "/" + parsed.path.strip("/") + ("/" if parsed.path.strip("/") else "")
    return parsed.geturl()


class Features(HTMLParser):
    def __init__(self, page: Path) -> None:
        super().__init__()
        self.page = page
        self.navbar = False
        self.section_index = False
        self.prev_next = False
        self.menu_links: list[str] = []
        self.section_links: list[str] = []
        self.page_links: list[str] = []
        self.embeds: list[list[str]] = []

    def handle_starttag(self, tag: str, attrs: list[tuple[str, str | None]]) -> None:
        attributes = dict(attrs)
        src = attributes.get("src") or ""
        if tag == "iframe" and urlparse(src).hostname == "www.youtube.com":
            self.embeds.append([src, attributes.get("allow") or "", attributes.get("referrerpolicy") or ""])
        classes = attributes.get("class", "").split()
        if tag == "nav" and "navbar" in classes:
            self.navbar = True
        if tag == "nav" and "prev-next" in classes:
            self.prev_next = True
        if tag == "ul" and "section-index" in classes:
            self.section_index = True
        href = attributes.get("href")
        if tag == "a" and href:
            link = normalize_link(href, self.page)
            if self.navbar:
                self.menu_links.append(link)
            if self.section_index:
                self.section_links.append(link)
            if self.prev_next:
                self.page_links.append(link)

    def handle_endtag(self, tag: str) -> None:
        if tag == "nav":
            self.navbar = False
            self.prev_next = False
        if tag == "ul" and self.section_index:
            self.section_index = False


def in_baseline_order(actual: list, expected: list) -> bool:
    return [item for item in actual if item in expected] == expected


def main() -> None:
    for filename, expected in BASELINE["pages"].items():
        page = Path(filename)
        assert (DIST / page).is_file(), f"Published route missing: {page}"
        current = Features(page)
        current.feed((DIST / page).read_text())
        assert in_baseline_order(current.menu_links, BASELINE["menu"]), f"Menu links differ on {page}"
        assert current.menu_links.count("/knowledge/workspace/") == 1, f"Missing Knowledge menu link on {page}"
        assert in_baseline_order(current.section_links, expected.get("sections", [])), f"Section index differs on {page}"
        if "neighbors" in expected:
            assert current.page_links == expected["neighbors"], f"Previous/next links differ on {page}"
        assert in_baseline_order(current.embeds, expected.get("embeds", [])), f"YouTube destinations or permissions differ on {page}"
    print(f"Verified published navigation and embeds on {len(BASELINE['pages'])} routes")


if __name__ == "__main__":
    main()
