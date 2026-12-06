"""Compare visible navigation and interactive page structure with Hugo output."""

from __future__ import annotations

from collections import Counter
from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import urljoin, urlparse


PROJECT = Path(__file__).resolve().parents[1]
HUGO = PROJECT / "legacy" / "hugo" / "public"
ASTRO = PROJECT / "dist"


def normalize_link(href: str, page: Path) -> str:
    parsed = urlparse(urljoin(f"https://mayaflux.org/{page.parent.as_posix().strip('./')}/", href))
    if parsed.hostname in {"mayaflux.org", "localhost"}:
        return "/" + parsed.path.strip("/") + ("/" if parsed.path.strip("/") else "")
    return parsed.geturl()


class Features(HTMLParser):
    def __init__(self, page: Path) -> None:
        super().__init__()
        self.page = page
        self.classes: Counter[str] = Counter()
        self.tags: Counter[str] = Counter()
        self.navbar = False
        self.section_index = False
        self.prev_next = False
        self.menu_links: list[str] = []
        self.section_links: list[str] = []
        self.page_links: list[str] = []
        self.embeds: list[tuple[str, str, str]] = []

    def handle_starttag(self, tag: str, attrs: list[tuple[str, str | None]]) -> None:
        attributes = dict(attrs)
        src = attributes.get("src") or ""
        if tag == "iframe" and urlparse(src).hostname == "www.youtube.com":
            self.embeds.append((src, attributes.get("allow") or "", attributes.get("referrerpolicy") or ""))
        classes = attributes.get("class", "").split()
        self.classes.update(classes)
        self.tags[tag] += 1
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


def features(root: Path, page: Path) -> Features:
    result = Features(page)
    result.feed((root / page).read_text())
    return result


def main() -> None:
    pages = sorted(page.relative_to(HUGO) for page in HUGO.rglob("index.html"))
    assert pages, "Missing archived Hugo public snapshot"
    for page in pages:
        old = features(HUGO, page)
        new = features(ASTRO, page)
        assert old.menu_links == new.menu_links, f"Menu links differ on {page}"
        assert old.section_links == new.section_links, f"Section index differs on {page}"
        assert old.page_links == new.page_links, f"Previous/next links differ on {page}"
        assert old.embeds == new.embeds, f"YouTube destinations or permissions differ on {page}"
        for class_name in ("section-index", "prev-next", "scroll-context", "tutorial-framing-card"):
            assert old.classes[class_name] == new.classes[class_name], f"{class_name} differs on {page}"
        for tag in ("iframe", "video", "audio"):
            assert old.tags[tag] == new.tags[tag], f"{tag} count differs on {page}"
        assert old.tags["details"] == new.tags["details"], f"Details count differs on {page}"
    print(f"Verified menu, section indexes, page navigation, scroll context, media, and disclosures on {len(pages)} routes")


if __name__ == "__main__":
    main()
