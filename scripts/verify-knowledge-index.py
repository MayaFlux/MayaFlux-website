"""Verify the experimental graph against its built pages."""

from html.parser import HTMLParser
import json
from pathlib import Path
from urllib.parse import unquote, urlsplit


DIST = Path(__file__).resolve().parents[1] / "dist"


class Anchors(HTMLParser):
    def __init__(self, html):
        super().__init__()
        self.counts = {}
        self.feed(html)

    def handle_starttag(self, tag, attrs):
        anchor = dict(attrs).get("id")
        if anchor:
            self.counts[anchor] = self.counts.get(anchor, 0) + 1


def main():
    path = DIST / "knowledge" / "index.json"
    assert path.is_file(), "Missing experimental knowledge index"
    index = json.loads(path.read_text())
    nodes = {node["id"]: node for node in index["nodes"]}
    assert len(nodes) == len(index["nodes"]), "Duplicate node IDs"
    links = {(edge["source"], edge["target"], edge["kind"]) for edge in index["edges"]}
    assert len(links) == len(index["edges"]), "Duplicate edges"
    assert all(source in nodes and target in nodes for source, target, _ in links)
    anchors = {}
    for node in nodes.values():
        if node["kind"] != "passage":
            continue
        url = urlsplit(node["href"])
        if url.path not in anchors:
            html = DIST / url.path.strip("/") / "index.html"
            anchors[url.path] = Anchors(html.read_text()).counts
        assert anchors[url.path].get(unquote(url.fragment)) == 1, node["href"]

    def related(target, relationship):
        return [
            nodes[source] for source, to, kind in links
            if to == target and kind == relationship
        ]

    schedule = related("symbol:MayaFlux::schedule_metro", "reference")
    assert any("Neither window polls" in p["text"] and p["format"] == "prose" for p in schedule)
    assert any("visual_materiality_i" in p["href"] and p["format"] == "code" for p in schedule)
    maps = related("workflow:time-maps", "workflow")
    assert len({urlsplit(p["href"]).path for p in maps}) > 1, "Time maps should link across pages"
    assert any("A time map is a function" in p["text"] for p in maps)
    architecture = "source:https://github.com/MayaFlux/MayaFlux/blob/main/docs/Digital_Architecture.md"
    assert any(p["href"].startswith("/#") for p in related(architecture, "source"))
    assert not any(
        target == "symbol:MayaFlux::Kriya::Course::compose"
        and "02-sampling-and-taps" in nodes[source].get("href", "")
        for source, target, _ in links
    )
    preview = (DIST / "knowledge" / "index.html").read_text()
    assert 'name="robots" content="noindex"' in preview
    assert 'data-overview' in preview and 'data-graph' in preview
    print(f"Verified {len(nodes)} knowledge nodes, {len(links)} edges, and {len(anchors)} source pages")


if __name__ == "__main__":
    main()
