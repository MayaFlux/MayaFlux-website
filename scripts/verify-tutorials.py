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
        "temporal_plurality": 8,
        "visual_materiality_i": 6,
    }
    for section, count in card_counts.items():
        page = DIST / "tutorials" / "sculpting-data" / section / "index.html"
        assert page.read_text().count('class="tutorial-lesson"') == count, section

    foundations = DIST / "tutorials/sculpting-data/foundations"
    standalone = (foundations / "03-cut-measure-recompose/index.html").read_text()
    embedded = (foundations / "index.html").read_text()
    for document in (standalone, embedded):
        assert 'data-mayaflux-compatibility="nightly"' in document
        assert 'Requires MayaFlux nightly' in document

    day_three = CodeBlocks()
    day_three.feed((DIST / "tutorials" / "workshops" / "theisro1" / "day_3" / "index.html").read_text())
    assert any("void compose() { day3_a_static_tint(); }" in block for block in day_three.blocks)

    print(f"Verified {len(built)} tutorial routes, card groups, and local links")


if __name__ == "__main__":
    main()
