"""Verify the experimental graph against its built pages."""

from html.parser import HTMLParser
import json
import re
from pathlib import Path
from urllib.parse import quote, unquote, urlsplit


DIST = Path(__file__).resolve().parents[1] / "dist"
OPENFRAMEWORKS = "/onboarding/openframeworks/"
RAW_ROUTINES = "/tutorials/sculpting-data/temporal_plurality/08-raw-routines/"
SAMPLING_AND_TAPS = "/tutorials/sculpting-data/foundations/02-sampling-and-taps/"
FOUNDATIONS = "/tutorials/sculpting-data/foundations/"
GRANULAR_LESSON = FOUNDATIONS + "03-cut-measure-recompose/"


class Anchors(HTMLParser):
    def __init__(self, html):
        super().__init__()
        self.counts = {}
        self.locations = {}
        self.disclosure_depth = 0
        self.in_contents = False
        self.has_contents_panel = False
        self.contents = []
        self.in_highlighted_pre = False
        self.highlighted_anchors = set()
        self.feed(html)

    def handle_starttag(self, tag, attrs):
        if tag == "details":
            self.disclosure_depth += 1
        attributes = dict(attrs)
        anchor = attributes.get("id")
        if tag == "pre":
            self.in_highlighted_pre = "astro-code" in attributes.get("class", "").split()
        if tag == "div" and anchor == "toc-panel":
            self.has_contents_panel = True
            self.in_contents = True
        href = attributes.get("href", "")
        if self.in_contents and tag == "a" and href.startswith("#"):
            self.contents.append(unquote(href[1:]))
        if anchor:
            self.counts[anchor] = self.counts.get(anchor, 0) + 1
            self.locations[anchor] = (tag, self.disclosure_depth)
            if self.in_highlighted_pre:
                self.highlighted_anchors.add(anchor)

    def handle_endtag(self, tag):
        if tag == "div":
            self.in_contents = False
        if tag == "details":
            self.disclosure_depth -= 1
        if tag == "pre":
            self.in_highlighted_pre = False


def main():
    path = DIST / "knowledge" / "index.json"
    assert path.is_file(), "Missing experimental knowledge index"
    index = json.loads(path.read_text())
    nodes = {node["id"]: node for node in index["nodes"]}
    assert len(nodes) == len(index["nodes"]), "Duplicate node IDs"
    links = {(edge["source"], edge["target"], edge["kind"]) for edge in index["edges"]}
    assert len(links) == len(index["edges"]), "Duplicate edges"
    assert all(source in nodes and target in nodes for source, target, _ in links)
    evidence = {
        (edge["source"], edge["target"], edge["kind"]): edge.get("evidence", [])
        for edge in index["edges"]
    }
    anchors = {}
    for node in nodes.values():
        if node["kind"] != "passage":
            continue
        url = urlsplit(node["href"])
        if url.path not in anchors:
            html = DIST / url.path.strip("/") / "index.html"
            anchors[url.path] = Anchors(html.read_text())
        fragment = unquote(url.fragment)
        assert anchors[url.path].counts.get(fragment) == 1, node["href"]
        if node.get("format") == "code":
            assert fragment in anchors[url.path].highlighted_anchors, f"Preview source is missing: {node['href']}"

    for route, fragment, title in (
        (OPENFRAMEWORKS, "a-marsh-at-night", "A marsh at night"),
        (SAMPLING_AND_TAPS, "taps-on-a-sound", "Taps on a Sound"),
    ):
        href = route + "#" + fragment
        heading = nodes.get("passage:" + href)
        assert heading and heading["format"] == "heading" and heading["text"] == title, href
        assert fragment in anchors[route].contents, f"Missing static Contents link: {href}"
        page_html = (DIST / route.strip("/") / "index.html").read_text()
        reference_link = "/knowledge/workspace/#node=" + quote("page:" + route, safe="")
        assert f'href="{reference_link}"' in page_html, f"Missing article References link on {route}"

    outlines = {route: page for route, page in anchors.items() if page.has_contents_panel}
    for route, outline in outlines.items():
        assert outline.contents and len(outline.contents) == len(set(outline.contents)), route
        for fragment in outline.contents:
            assert outline.counts.get(fragment) == 1, (route, fragment)
            assert outline.locations[fragment][0] in {"h1", "h2", "h3"}, (route, fragment)
            href = route + "#" + quote(fragment, safe="-_.!~*'()")
            target = nodes.get("passage:" + href)
            assert target and target["format"] == "heading", href
    for fragment in ("a-sound", "a-vdb", "an-alembic", "sound-explained"):
        assert fragment in anchors[FOUNDATIONS].contents, f"Missing heading of the opening: {fragment}"
    embedded = anchors["/tutorials/sculpting-data/foundations-old/"]
    for fragment in ("what-you-achieved", "what-you-achieved-2"):
        assert fragment in embedded.contents, f"Missing embedded lesson heading: {fragment}"
        assert embedded.locations[fragment][1] > 0, f"Heading is outside its lesson: {fragment}"
    assert embedded.counts.get("ki-0486b0415eef-2") == 1, "Lost a published index link to a repeated heading"

    musician = "/personas/musician_starting/"
    for study, count in (("grains", 5), ("lines", 6), ("past", 8), ("words", 6), ("pictures", 2)):
        route = musician + study + "/"
        examples = [node for node in nodes.values() if node.get("page") == "page:" + route and node.get("format") == "code"]
        assert len(examples) == count, route
        assert len({node["label"] for node in examples}) == count, f"Program labels are ambiguous on {route}"
        for node in examples:
            example = node["example"]
            assert node["label"] == example["title"]
            assert nodes["passage:" + example["href"]]["text"] == example["title"]
            assert example["programHref"].startswith(route)
            assert anchors[route].counts[example["programHref"].split("#", 1)[1]] == 1
            assert example["recordings"] and all(recording["label"] for recording in example["recordings"])
            if example["href"] == musician + "grains/#grains-mirror":
                assert example["programKind"] == "patch"
                assert example["recordings"][0]["href"].startswith("https://media.mayaflux.org/audio/musician/grains-mirror.")
            else:
                assert example["programKind"] == "complete"

    steps = [node for node in nodes.values() if node.get("page") == "page:" + OPENFRAMEWORKS and node.get("example")
             and node.get("format") == "code"]
    page = (DIST.parent / "src/content/guides/onboarding/openframeworks/_index.mdx").read_text(encoding="utf-8")
    listed = [re.findall(r"\bpath: '", files) for files in re.findall(r"<ProgramFiles\b[^>]*? files=\{\[([\s\S]*?)\]\}", page)]
    assert len(listed) == 11, "Its sets about time have eleven programs, each of several files"
    assert len({node["example"]["href"] for node in steps}) == 21 + 11, "Its graphics are three sets of seven programs"
    assert len(steps) == 21 + sum(map(len, listed)), "Every file of a program has its place in the index"
    for node in steps:
        example = node["example"]
        assert nodes["passage:" + example["href"]]["text"] == example["title"]
        assert example["programKind"] == "complete" and example["programHref"].startswith(OPENFRAMEWORKS)
        assert len(example["recordings"]) == 1 and example["recordings"][0]["href"].startswith("https://media.mayaflux.org/video/onboarding/")

    def related(target, relationship):
        return [
            nodes[source] for source, to, kind in links
            if to == target and kind == relationship
        ]

    schedule = related("symbol:MayaFlux::schedule_metro", "reference")
    assert any(
        p["href"].startswith(RAW_ROUTINES + "#")
        and "callback fires at one fixed interval" in p["text"]
        and p["format"] == "prose"
        and anchors[RAW_ROUTINES].locations[unquote(urlsplit(p["href"]).fragment)][0] == "p"
        for p in schedule
    )
    assert any("visual_materiality_i" in p["href"] and p["format"] == "code" for p in schedule)
    schedule_id = "symbol:MayaFlux::schedule_metro"
    assert any(
        p["href"].startswith(RAW_ROUTINES + "#") and "callback fires at one fixed interval" in p["text"]
        and evidence[p["id"], schedule_id, "reference"] == ["prose"]
        for p in schedule
    ), "The schedule_metro explanation must be marked as prose evidence"
    assert any(
        "visual_materiality_i" in p["href"] and evidence[p["id"], schedule_id, "reference"] == ["code"]
        and "\n" in p["text"]
        for p in schedule
    ), "The schedule_metro snippet must retain its code evidence and line breaks"
    assert not any(node["kind"] == "workflow" for node in nodes.values()), "No hand-picked topics"
    assert any(
        kind == "link" and target == "page:/personas/musician_starting/pictures/"
        and nodes[source]["href"] == "/personas/musician_starting/grains/#elsewhere"
        for source, target, kind in links
    ), "Elsewhere must keep its links between studies"
    assert not any("What this study works with also turns up" in node.get("text", "") for node in nodes.values())
    maps = [node for node in nodes.values() if node["kind"] == "passage" and "time map" in node["text"].lower()]
    assert any(
        p["href"].startswith(SAMPLING_AND_TAPS + "#")
        and "A time map is a function" in p["text"]
        and anchors[SAMPLING_AND_TAPS].locations[unquote(urlsplit(p["href"]).fragment)] == ("p", 1)
        for p in maps
    ), "The time-map explanation should resolve to its paragraph inside the nested disclosure"
    architecture = "source:https://github.com/MayaFlux/MayaFlux/blob/main/docs/Digital_Architecture.md"
    assert any(p["href"].startswith("/#") for p in related(architecture, "source"))
    assert any(
        p["href"].startswith("/#") and evidence[p["id"], architecture, "source"] == ["authored-link"]
        for p in related(architecture, "source")
    ), "The repository reference must be marked as an authored link"
    assert any(
        "Download MayaFlux" in p["text"] and evidence[p["id"], "page:/download/", "link"] == ["authored-link"]
        for p in related("page:/download/", "link")
    ), "The authored link to the download page must retain its source passage"
    assert all(kinds and len(set(kinds)) == len(kinds) for kinds in evidence.values())
    assert not any(
        target == "symbol:MayaFlux::Kriya::Course::compose"
        and "02-sampling-and-taps" in nodes[source].get("href", "")
        for source, target, _ in links
    )
    release = nodes["page:/releases/release/050/"]
    assert release.get("version") == "0.5.0" and release.get("description", "").startswith("MayaFlux 0.5.0")
    assert nodes["page:" + GRANULAR_LESSON].get("compatibility") == "0.6.1"
    assert nodes["page:" + SAMPLING_AND_TAPS].get("compatibility") == "0.6.1"
    assert nodes["page:/onboarding/pure_data/"].get("compatibility") == "0.6.1"
    assert nodes["page:/onboarding/max_msp/"].get("compatibility") == "0.6.1"
    assert nodes["page:/onboarding/p5js/"].get("compatibility") == "0.6.1"
    assert nodes["page:" + OPENFRAMEWORKS].get("compatibility") == "0.6.1"
    for href in (GRANULAR_LESSON + "#the-next-step",):
        assert nodes["passage:" + href].get("compatibility") == "0.6.1", href
        lesson = nodes["passage:" + href].get("lesson", {})
        assert (lesson.get("position"), lesson.get("total")) == (2, 6), href
        assert lesson.get("href") == FOUNDATIONS + "#lesson-cut-measure-recompose", href
    processing = "/tutorials/sculpting-data/processing_expression/"
    for route, total in ((processing, 7), (processing + "01-processing-expressions/", 5)):
        href = route + "#lesson-polynomial-waveshaping"
        lesson = next(node.get("lesson") for node in nodes.values() if node.get("lesson", {}).get("href") == href)
        assert (lesson["position"], lesson["total"]) == (1, total), href
    preview = (DIST / "knowledge" / "index.html").read_text()
    assert 'name="robots" content="noindex"' in preview
    assert 'data-overview' in preview and 'data-graph' in preview
    assert 'data-code-preview' in preview and 'data-code-body' in preview
    workspace = DIST / "knowledge" / "workspace" / "index.html"
    assert workspace.is_file(), "Missing static React workspace route"
    workspace_html = workspace.read_text()
    assert 'name="robots" content="noindex"' in workspace_html
    assert 'data-knowledge-workspace' in workspace_html and '<astro-island' in workspace_html
    assert 'page:/knowledge/workspace/' not in nodes
    print(f"Verified static Contents links against indexed headings on {len(outlines)} article routes")
    print(f"Verified {len(nodes)} knowledge nodes, {len(links)} edges, and {len(anchors)} source pages")


if __name__ == "__main__":
    main()
