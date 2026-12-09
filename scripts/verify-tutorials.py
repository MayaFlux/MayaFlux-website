"""Check route, card, and media parity after an Astro build."""

from __future__ import annotations

from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import urljoin, urlparse


PROJECT = Path(__file__).resolve().parents[1]
SOURCE = PROJECT / "src" / "content" / "tutorials"
DIST = PROJECT / "dist"


def page_url(source: Path) -> str:
    parts = list(source.relative_to(SOURCE).parts)
    if source.stem in {"index", "_index"}:
        parts.pop()
    else:
        parts[-1] = source.stem
    return "/tutorials/" + "/".join(part.lower() for part in parts).strip("/") + ("/" if parts else "")


class Links(HTMLParser):
    def __init__(self) -> None:
        super().__init__()
        self.values: list[str] = []

    def handle_starttag(self, tag: str, attrs: list[tuple[str, str | None]]) -> None:
        for key, value in attrs:
            if key in {"href", "src"} and value:
                self.values.append(value)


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
    assert expected == built, f"Missing routes: {expected - built}; extra routes: {built - expected}"

    for page in (DIST / "tutorials").rglob("index.html"):
        html = page.read_text()
        assert "{{<" not in html, f"Hugo shortcode in {page}"
        links = Links()
        links.feed(html)
        current_url = "/" + str(page.relative_to(DIST).parent).strip("/") + "/"
        for value in links.values:
            url = urlparse(urljoin(current_url, value))
            if url.scheme or not url.path.startswith(("/tutorials/", "/releases/", "/download/", "/t4_c")):
                continue
            target = DIST / url.path.lstrip("/")
            assert target.is_file() or (target / "index.html").is_file(), f"Broken local link in {page}: {value}"

    card_counts = {
        "foundations": 7,
        "foundations-old": 5,
        "processing_expression": 7,
        "processing_expression/01-processing-expressions": 5,
        "temporal_plurality": 8,
        "visual_materiality_i": 6,
    }
    for section, count in card_counts.items():
        page = DIST / "tutorials" / "sculpting-data" / section / "index.html"
        html = page.read_text()
        cards = LessonCards(html).cards
        assert len(cards) == count, section
        for index, (attributes, dots) in enumerate(cards):
            assert dots == ["done"] * index + ["current"] + ["next"] * (count - index - 1), (section, index)
            assert "open" in attributes, (section, index)
            assert attributes["id"].startswith("lesson-"), (section, index)
            assert f'href="#{attributes["id"]}"' in html, (section, attributes["id"])

    foundations = DIST / "tutorials/sculpting-data/foundations"
    standalone = (foundations / "03-cut-measure-recompose/index.html").read_text()
    embedded = (foundations / "index.html").read_text()
    for document in (standalone, embedded):
        assert 'data-mayaflux-compatibility="nightly"' in document
        assert 'Requires MayaFlux nightly' in document
    assert LessonCards(standalone).neighbors == {
        "previous": "/tutorials/sculpting-data/foundations/02-sampling-and-taps/",
        "next": "/tutorials/sculpting-data/foundations/04-sound-moves-the-picture/",
    }

    day_three = CodeBlocks()
    day_three.feed((DIST / "tutorials" / "workshops" / "theisro1" / "day_3" / "index.html").read_text())
    assert any("void compose() { day3_a_static_tint(); }" in block for block in day_three.blocks)

    print(f"Verified {len(built)} tutorial routes, card groups, and local links")


if __name__ == "__main__":
    main()
