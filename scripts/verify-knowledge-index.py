"""Verify the experimental graph against its built pages."""

from html.parser import HTMLParser
import json
from pathlib import Path
from urllib.parse import unquote, urlsplit


DIST = Path(__file__).resolve().parents[1] / "dist"
RENDERING_MODEL = "/onboarding/openframeworks/rendering-model/"
SAMPLING_AND_TAPS = "/tutorials/sculpting-data/foundations/02-sampling-and-taps/"
FOUNDATIONS = "/tutorials/sculpting-data/foundations/"
GRANULAR_LESSON = FOUNDATIONS + "03-cut-measure-recompose/"


class Anchors(HTMLParser):
    def __init__(self, html):
        super().__init__()
        self.counts = {}
        self.locations = {}
        self.disclosure_depth = 0
        self.feed(html)

    def handle_starttag(self, tag, attrs):
        if tag == "details":
            self.disclosure_depth += 1
        anchor = dict(attrs).get("id")
        if anchor:
            self.counts[anchor] = self.counts.get(anchor, 0) + 1
            self.locations[anchor] = (tag, self.disclosure_depth)

    def handle_endtag(self, tag):
        if tag == "details":
            self.disclosure_depth -= 1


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
            anchors[url.path] = Anchors(html.read_text())
        assert anchors[url.path].counts.get(unquote(url.fragment)) == 1, node["href"]

    for route, fragment, title in (
        (RENDERING_MODEL, "a-window-watching-itself", "A window watching itself"),
        (SAMPLING_AND_TAPS, "taps-on-a-sound", "Taps on a Sound"),
    ):
        href = route + "#" + fragment
        heading = nodes.get("passage:" + href)
        assert heading and heading["format"] == "heading" and heading["text"] == title, href

    def related(target, relationship):
        return [
            nodes[source] for source, to, kind in links
            if to == target and kind == relationship
        ]

    schedule = related("symbol:MayaFlux::schedule_metro", "reference")
    assert any(
        p["href"].startswith(RENDERING_MODEL + "#")
        and "Neither window polls" in p["text"]
        and p["format"] == "prose"
        and anchors[RENDERING_MODEL].locations[unquote(urlsplit(p["href"]).fragment)] == ("p", 0)
        for p in schedule
    )
    assert any("visual_materiality_i" in p["href"] and p["format"] == "code" for p in schedule)
    maps = related("workflow:time-maps", "workflow")
    assert len({urlsplit(p["href"]).path for p in maps}) > 1, "Time maps should link across pages"
    assert any(
        p["href"].startswith(SAMPLING_AND_TAPS + "#")
        and "A time map is a function" in p["text"]
        and anchors[SAMPLING_AND_TAPS].locations[unquote(urlsplit(p["href"]).fragment)] == ("p", 2)
        for p in maps
    ), "The time-map explanation should resolve to its paragraph inside the nested disclosure"
    architecture = "source:https://github.com/MayaFlux/MayaFlux/blob/main/docs/Digital_Architecture.md"
    assert any(p["href"].startswith("/#") for p in related(architecture, "source"))
    assert not any(
        target == "symbol:MayaFlux::Kriya::Course::compose"
        and "02-sampling-and-taps" in nodes[source].get("href", "")
        for source, target, _ in links
    )
    release = nodes["page:/releases/release/050/"]
    assert release.get("version") == "0.5.0" and release.get("description", "").startswith("MayaFlux 0.5.0")
    assert nodes["page:" + GRANULAR_LESSON].get("compatibility") == "nightly"
    assert nodes["page:" + SAMPLING_AND_TAPS].get("compatibility") == "0.5"
    assert nodes["page:" + RENDERING_MODEL].get("compatibility") == "0.5"
    for route in (FOUNDATIONS, GRANULAR_LESSON):
        href = route + "#the-next-step-warn-needs-mayaflux-development-version"
        assert nodes["passage:" + href].get("compatibility") == "nightly", href
    preview = (DIST / "knowledge" / "index.html").read_text()
    assert 'name="robots" content="noindex"' in preview
    assert 'data-overview' in preview and 'data-graph' in preview
    print(f"Verified {len(nodes)} knowledge nodes, {len(links)} edges, and {len(anchors)} source pages")


if __name__ == "__main__":
    main()
