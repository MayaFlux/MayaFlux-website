"""Copy the Hugo tutorial tree into Astro MDX without Hugo shortcodes."""

from __future__ import annotations

import json
import re
import shlex
from pathlib import Path
from hugo_markup import youtube_embed


PROJECT = Path(__file__).resolve().parents[1]
SOURCE = PROJECT.parent / "content" / "tutorials"
TARGET = PROJECT / "src" / "content" / "tutorials"
COMPONENTS = PROJECT / "src" / "components"
SHORTCODE = re.compile(r"\{\{<\s*(/?)\s*([a-z-]+)(.*?)>\}\}")
ATTRIBUTE = re.compile(r'([\w-]+)="((?:[^"\\]|\\.)*)"')
TITLES = {}


def url_for(path: Path) -> str:
    relative = path.relative_to(SOURCE)
    parts = list(relative.parts)
    if parts[-1] in {"_index.md", "index.md"}:
        parts.pop()
    else:
        parts[-1] = relative.stem
    suffix = "/".join(part.lower() for part in parts)
    return f"/tutorials/{suffix}/" if suffix else "/tutorials/"


def frontmatter(source: str) -> tuple[dict[str, str], str]:
    if not source.startswith("---\n"):
        return {}, source
    _, raw, body = source.split("---\n", 2)
    values = {}
    for field in ("title", "description"):
        match = re.search(rf"^{field}:\s*(.+)$", raw, re.MULTILINE)
        if match:
            value = match.group(1).strip()
            values[field] = value[1:-1] if value.startswith('"') and value.endswith('"') else value
    return values, body


def attrs(raw: str) -> dict[str, str]:
    return {key: value.replace('\\"', '"') for key, value in ATTRIBUTE.findall(raw)}


def converted_shortcode(match: re.Match[str], imports: set[str], page_url: str, mdx: bool) -> str:
    closing, name, raw = match.groups()
    if name == "youtube":
        return "\n" + youtube_embed(shlex.split(raw.strip())[0]) + "\n"
    component = {
        "tutorial-card": "TutorialCard",
        "tutorial-detail": "Disclosure",
        "tutorial-subcard": "TutorialSubcard",
        "framing-card": "FramingCard",
        "tutorial-collection": "TutorialCollection",
        "figure": "TutorialFigure",
    }[name]
    if mdx:
        imports.add(component)
    if closing:
        return f"</{component}>"
    values = attrs(raw)
    if name == "figure":
        values["src"] = page_url + values["src"]
    if not mdx:
        if name == "figure":
            size = "; ".join(f"{key}: {values[key]}" for key in ("width", "height") if key in values)
            return f'\n<figure class="tutorial-figure"><img src="{values["src"]}" style="{size}" alt="Workshop illustration" loading="lazy"></figure>\n'
    formatted = " ".join(f"{key}={{{json.dumps(value, ensure_ascii=False)}}}" for key, value in values.items())
    if name in {"tutorial-collection", "figure"}:
        return f"<{component} {formatted} />"
    if name == "tutorial-card" and values.get("open") == "true":
        formatted = formatted.replace('open={"true"}', "open={true}")
    return f"<{component} {formatted}>" if formatted else f"<{component}>"


def convert_body(body: str, page_url: str, output: Path, mdx: bool, source: Path) -> str:
    imports: set[str] = set()
    lines = []
    in_fence = False
    for line in body.splitlines(keepends=True):
        if re.match(r"^\s*(```|~~~)", line):
            in_fence = not in_fence
        if not in_fence:
            line = SHORTCODE.sub(lambda match: converted_shortcode(match, imports, page_url, mdx), line)
        lines.append(line)
    body = "".join(lines)
    body = re.sub(r"<script>.*?</script>", "", body, flags=re.DOTALL)
    body = re.sub(r"<(\/?)em\s+>", r"<\1em>", body)
    body = body.replace("<!-- </div> -->", "").replace('<!-- <div class="card"> -->', "")
    body = re.sub(r"<br\s*>", "<br />", body)
    body = re.sub(r"<hr\s*>", "<hr />", body)
    body = re.sub(r"(<img\b[^>]*?)(?<!/)>", r"\1 />", body)
    body = body.replace('<audio id="player" controls src="/t4_c4.wav" loop>', '<audio controls src="/t4_c4.wav" loop data-initial-volume="0.2">')
    body = body.replace('<video id="player" controls', '<video controls')
    for asset in source.parent.iterdir():
        if not asset.is_file() or asset.suffix == ".md":
            continue
        body = body.replace(f"]({asset.name})", f"]({page_url}{asset.name})")
        body = body.replace(f'src="{asset.name}"', f'src="{page_url}{asset.name}"')
    import_lines = []
    for component in sorted(imports):
        relative = Path(__import__("os").path.relpath(COMPONENTS / f"{component}.astro", output.parent))
        import_path = relative.as_posix()
        if not import_path.startswith("."):
            import_path = "./" + import_path
        import_lines.append(f"import {component} from '{import_path}';")
    return "\n".join(import_lines) + "\n\n" + body.lstrip("\n") if import_lines else body.lstrip("\n")


def main() -> None:
    sources = sorted(SOURCE.rglob("*.md"))
    for path in sources:
        _, body = frontmatter(path.read_text())
        for match in SHORTCODE.finditer(body):
            if match.group(2) == "tutorial-card" and not match.group(1):
                values = attrs(match.group(3))
                if "page" in values and "title" in values:
                    TITLES[values["page"].rstrip("/") + "/"] = values["title"]

    for path in sources:
        original = path.read_text()
        metadata, body = frontmatter(original)
        url = url_for(path)
        title = metadata.get("title") or TITLES.get(url) or path.stem.replace("-", " ").replace("_", " ").title()
        mdx = any(token in body for token in ("tutorial-card", "tutorial-detail", "tutorial-subcard", "framing-card", "tutorial-collection"))
        output = TARGET / path.relative_to(SOURCE).with_suffix(".mdx" if mdx else ".md")
        output.parent.mkdir(parents=True, exist_ok=True)
        alternate = output.with_suffix(".md" if mdx else ".mdx")
        if alternate.exists():
            alternate.unlink()
        fields = [f"title: {json.dumps(title, ensure_ascii=False)}", f"url: {json.dumps(url)}"]
        if metadata.get("description"):
            fields.append(f"description: {json.dumps(metadata['description'], ensure_ascii=False)}")
        converted = convert_body(body, url, output, mdx, path)
        if path == SOURCE / "workshops" / "theisro1" / "_index.md":
            for day in (1, 2, 3):
                converted = converted.replace(f"/day{day}/day_{day}.zip", f"/tutorials/workshops/theisro1/day_{day}/day_{day}.zip")
        if path == SOURCE / "sculpting-data" / "foundations-old" / "index.md":
            converted = converted.replace("./ProcessingExpression.md", "/tutorials/sculpting-data/processing_expression/")
        converted = re.sub(r'\]\(/(?!tutorials/|releases/|download(?:/|\))|onboarding/|personas/|posters/)([^)]+)\)', r'](https://mayaflux.org/\1)', converted)
        converted = converted.replace("](/download)", "](/download/)")
        output.write_text("---\n" + "\n".join(fields) + "\n---\n\n" + converted)
        if SHORTCODE.search(converted):
            raise ValueError(f"Unconverted shortcode in {output}")
    print(f"Converted {len(sources)} tutorial pages")


if __name__ == "__main__":
    main()
