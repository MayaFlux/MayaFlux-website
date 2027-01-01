"""Check route, card, and media parity after an Astro build."""

from __future__ import annotations

from html.parser import HTMLParser
from pathlib import Path
import re


PROJECT = Path(__file__).resolve().parents[1]
SOURCE = PROJECT / "src" / "content" / "tutorials"
DIST = PROJECT / "dist"


def page_url(source: Path) -> str:
    frontmatter = source.read_text().split("---", 2)[1]
    match = re.search(r"^url:\s*['\"]?(/tutorials/[^\s'\"]*)", frontmatter, re.MULTILINE)
    assert match, f"Missing tutorial URL: {source}"
    return match[1]


class CodeBlocks(HTMLParser):
    def __init__(self) -> None:
        super().__init__()
        self.in_pre = False
        self.blocks: list[str] = []

    def handle_starttag(self, tag: str, attrs: list[tuple[str, str | None]]) -> None:
        if tag == "pre":
            self.in_pre = True
            self.blocks.append("")

    def handle_endtag(self, tag: str) -> None:
        if tag == "pre":
            self.in_pre = False

    def handle_data(self, value: str) -> None:
        if self.in_pre:
            self.blocks[-1] += value


class LessonCards(HTMLParser):
    def __init__(self, html: str):
        super().__init__()
        self.cards = []
        self.neighbors = {}
        self.feed(html)

    def handle_starttag(self, tag, attrs):
        attributes = dict(attrs)
        classes = attributes.get("class", "").split()
        if tag == "details" and "tutorial-lesson" in classes:
            self.cards.append((attributes, []))
        if "tp-dot" in classes:
            self.cards[-1][1].append("current" if "tp-current" in classes else "done" if "tp-done" in classes else "next")
        if tag == "a" and "prev-next__prev" in classes:
            self.neighbors["previous"] = attributes.get("href")
        if tag == "a" and "prev-next__next" in classes:
            self.neighbors["next"] = attributes.get("href")


def main() -> None:
    expected = {page_url(path) for path in SOURCE.rglob("*") if path.suffix in {".md", ".mdx"}}
    built = {"/" + str(path.relative_to(DIST).parent).strip("/") + "/" for path in (DIST / "tutorials").rglob("index.html")}
    # The first lesson became the opening page, and its old address leads there.
    moved = "/tutorials/sculpting-data/foundations/01-bring-it-in/"
    assert 'url=/tutorials/sculpting-data/foundations/"' in (DIST / moved.strip("/") / "index.html").read_text()
    built.remove(moved)
    assert expected == built, f"Missing routes: {expected - built}; extra routes: {built - expected}"

    for page in (DIST / "tutorials").rglob("index.html"):
        html = page.read_text()
        cards = LessonCards(html).cards
        count = len(cards)
        for index, (attributes, dots) in enumerate(cards):
            assert dots == ["done"] * index + ["current"] + ["next"] * (count - index - 1), (page, index)
            assert attributes["id"].startswith("lesson-"), (page, index)
            assert f'href="#{attributes["id"]}"' in html, (page, attributes["id"])

    foundations = DIST / "tutorials/sculpting-data/foundations"
    standalone = (foundations / "03-cut-measure-recompose/index.html").read_text()
    embedded = (foundations / "index.html").read_text()
    for document in (standalone, embedded):
        assert 'data-mayaflux-compatibility="0.6.1"' in document
        assert 'Requires MayaFlux nightly' not in document
    assert LessonCards(standalone).neighbors == {
        "previous": "/tutorials/sculpting-data/foundations/02-sampling-and-taps/",
        "next": "/tutorials/sculpting-data/foundations/04-sound-moves-the-picture/",
    }

    day_three = CodeBlocks()
    day_three.feed((DIST / "tutorials" / "workshops" / "theisro1" / "day_3" / "index.html").read_text())
    assert any("void compose() { day3_a_static_tint(); }" in block for block in day_three.blocks)

    print(f"Verified {len(built)} tutorial routes and lesson card groups")


if __name__ == "__main__":
    main()
