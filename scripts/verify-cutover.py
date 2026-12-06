"""Check download behavior, public assets, and Hugo discovery parity."""

import re
from pathlib import Path
from urllib.parse import urlparse
from xml.etree import ElementTree

PROJECT = Path(__file__).resolve().parents[1]
LEGACY = PROJECT / "legacy" / "hugo"
HUGO = LEGACY / "public"
DIST = PROJECT / "dist"


def paths(document, selector):
    return [urlparse(node.text).path for node in document.findall(selector)]


def main():
    download = (DIST / "download/index.html").read_text()
    source = (LEGACY / "content/download/index.md").read_text()
    links = re.findall(r"https://github\.com/MayaFlux/Weave/releases/download/[^\"]+", source)
    assert len(links) == 3 and all(link in download for link in links), "Stale Weave installers"
    assert 'id="download-weave-05"' in download, "Lost published download fragment"
    assert len(re.findall(r'class="card collapsible(?: download-details-card)?"', download)) == 3
    assert download.count("Click to expand") == 3
    assert "Extract `Weave-windows.zip`" not in download and "Extract <code>Weave-windows.zip" not in download
    assert "<meta name=\"robots\" content=\"noindex\"" in download, "Local builds must stay unindexed"
    assert "gc.zgo.at/count.js" not in download, "Do not count local validation traffic"
    assert (DIST / "logo.html").is_file(), "Missing legacy logo URL"
    assets = (
        "logo.svg", "textures/dark_paper.png", "t4_c4.wav", "t4_c6.mp4",
        "releases/news/the_shape_of_material/output.gif",
        *(f"tutorials/workshops/theisro1/day_{day}/day_{day}.zip" for day in (1, 2, 3)),
    )
    for asset in assets:
        assert (DIST / asset).read_bytes() == (HUGO / asset).read_bytes(), asset

    release = (DIST / "releases/release/040/index.html").read_text()
    assert "vertex_layout_for&amp;lt;Vertex&amp;gt;" not in release, "Double-escaped C++"

    for reference in sorted(HUGO.rglob("index.xml")):
        path = reference.relative_to(HUGO)
        expected = ElementTree.parse(reference)
        actual = ElementTree.parse(DIST / path)
        assert paths(expected, "./channel/item/link") == paths(actual, "./channel/item/link"), path
        assert [item.text for item in expected.findall("./channel/item/pubDate")] == [
            item.text for item in actual.findall("./channel/item/pubDate")
        ], path
        assert all(item.findtext("description") for item in actual.findall("./channel/item")), path
    assert set(paths(ElementTree.parse(HUGO / "sitemap.xml"), ".//{*}loc")) == set(
        paths(ElementTree.parse(DIST / "sitemap.xml"), ".//{*}loc")
    ), "Sitemap inclusion differs"
    print("Verified installer URLs, download UI markup, local publishing defaults, legacy logo, feed entries, and sitemap")


if __name__ == "__main__":
    main()
