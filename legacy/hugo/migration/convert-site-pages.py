"""Refresh Astro copies of the landing, download, release, and guide pages."""

from __future__ import annotations

import html
import json
import re
from pathlib import Path
from hugo_markup import youtube_embed


PROJECT = Path(__file__).resolve().parents[1]
SOURCE = PROJECT.parent / "content"
CONTENT = PROJECT / "src" / "content"
YOUTUBE = re.compile(r"\{\{< youtube ([\w-]+) >\}\}")
DOWNLOAD_CARD = re.compile(
    r'<div class="card collapsible(?: download-details-card)?">\s*'
    r'<div class="collapsible-header">\s*(.*?)\s*</div>\s*'
    r'<div class="collapsible-body">\s*(.*?)\s*</div>\s*</div>',
    re.DOTALL,
)


def frontmatter(source: str) -> tuple[dict[str, str], str]:
    if not source.startswith("---\n"):
        return {}, source
    _, raw, body = source.split("---\n", 2)
    metadata = {}
    for field in ("title", "summary", "description"):
        match = re.search(rf"^{field}:\s*(.+)$", raw, re.MULTILINE)
        if match:
            value = match.group(1).strip()
            metadata[field] = value[1:-1] if value.startswith('"') and value.endswith('"') else value
    return metadata, body


def header(title: str, url: str, summary: str | None = None, description: str | None = None) -> str:
    fields = [f"title: {json.dumps(title, ensure_ascii=False)}", f"url: {json.dumps(url)}"]
    if summary:
        fields.append(f"summary: {json.dumps(summary, ensure_ascii=False)}")
    if description:
        fields.append(f"description: {json.dumps(description, ensure_ascii=False)}")
    return "---\n" + "\n".join(fields) + "\n---\n\n"


def youtube(match: re.Match[str]) -> str:
    return youtube_embed(match.group(1))


def externalize_unported_links(body: str) -> str:
    body = re.sub(r'href="/(?!$|download/|releases/|tutorials/|onboarding/|personas/|posters/)([^"]+)"', r'href="https://mayaflux.org/\1"', body)
    return re.sub(r'\]\(/(?!\)|download/|releases/|tutorials/|onboarding/|personas/|posters/)([^)]+)\)', r'](https://mayaflux.org/\1)', body)


def convert_home() -> None:
    _, body = frontmatter((SOURCE / "_index.md").read_text())
    body = externalize_unported_links(YOUTUBE.sub(youtube, body))
    output = CONTENT / "pages" / "home.md"
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(header("MayaFlux", "/") + body.lstrip("\n"))


def convert_download() -> None:
    metadata, body = frontmatter((SOURCE / "download" / "index.md").read_text())
    body = re.sub(r"<!--.*?-->", "", body, flags=re.DOTALL)
    versions = set(re.findall(r"releases/download/v(\d+\.\d+)\.\d+/Weave-", body))
    if len(versions) != 1 or len(DOWNLOAD_CARD.findall(body)) != 3:
        raise ValueError("Expected three download cards using the same Weave version")
    version = versions.pop()
    fragment = "download-weave-" + version.replace(".", "")
    body = re.sub(
        r"^# Download Weave [\d.]+$",
        f'<span id="download-weave-05" aria-hidden="true"></span>\n<h1 id="{fragment}">Download Weave {version}</h1>'
        if fragment != "download-weave-05" else f'<h1 id="{fragment}">Download Weave {version}</h1>',
        body,
        count=1,
        flags=re.MULTILINE,
    )
    if re.search(r"/Weave-windows\.exe\"", body):
        body = re.sub(r"1\. Extract `Weave-windows\.zip`\n2\. Open `Weave\.exe`(.*)\n3\.(.*)\n4\.(.*)",
                      r"1. Open `Weave-windows.exe`\1\n2.\2\n3.\3", body)
    output = CONTENT / "pages" / "download.mdx"
    output.write_text(header(metadata.get("title", "Download"), "/download/") + body.lstrip("\n"))


def release_url(source: Path) -> str:
    relative = source.relative_to(SOURCE / "releases")
    parts = list(relative.parts)
    if parts[-1] in {"_index.md", "index.md"}:
        parts.pop()
    else:
        parts[-1] = source.stem
    return "/releases/" + "/".join(parts).strip("/") + ("/" if parts else "")


def convert_releases() -> None:
    source_root = SOURCE / "releases"
    output_root = CONTENT / "releases"
    for source in sorted(source_root.rglob("*.md")):
        metadata, body = frontmatter(source.read_text())
        url = release_url(source)
        title = metadata.get("title", "Releases")
        body = re.sub(r"<!--.*?-->", "", body, flags=re.DOTALL)
        body = YOUTUBE.sub(youtube, body)
        body = re.sub(
            r"<pre><code>(.*?)</code></pre>",
            lambda match: "\n```text\n" + html.unescape(match.group(1)).strip("\n") + "\n```\n",
            body,
            flags=re.DOTALL,
        )
        body = re.sub(r"<br\s*/?>", "<br />", body)
        body = re.sub(r"<hr\s*/?>", "<hr />", body)
        body = re.sub(r"(<img\b[^>]*?)(?<!/)>", r"\1 />", body)
        if source == source_root / "_index.md":
            body = re.sub(r"^\s*<h1>\s*Releases\s*</h1>\s*", "", body)
            body = re.sub(r'href="(release|patch|news)/([^"]+)"', r'href="/releases/\1/\2/"', body)
        for asset in source.parent.iterdir():
            if asset.is_file() and asset.suffix != ".md":
                body = body.replace(f"]({asset.name})", f"]({url}{asset.name})")
        body = externalize_unported_links(body)
        output = output_root / source.relative_to(source_root).with_suffix(".mdx")
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_text(header(title, url, metadata.get("summary")) + body.lstrip("\n"))
    print(f"Converted {len(list(source_root.rglob('*.md')))} release pages")


def guide_url(source: Path, section: str) -> str:
    relative = source.relative_to(SOURCE / section)
    parts = list(relative.parts)
    if parts[-1] in {"_index.md", "index.md"}:
        parts.pop()
    else:
        parts[-1] = source.stem
    return f"/{section}/" + "/".join(parts).strip("/") + ("/" if parts else "")


def convert_guides() -> None:
    count = 0
    for section in ("onboarding", "personas", "posters"):
        source_root = SOURCE / section
        for source in sorted(source_root.rglob("*.md")):
            metadata, body = frontmatter(source.read_text())
            url = guide_url(source, section)
            title = metadata.get("title", source.stem.replace("_", " ").title())
            body = re.sub(r"<!--.*?-->", "", body, flags=re.DOTALL)
            body = re.sub(r"</br>", "<br />", body)
            body = re.sub(r"<br\s*/?>", "<br />", body)
            body = re.sub(r"<hr\s*/?>", "<hr />", body)
            body = re.sub(r"(<img\b[^>]*?)(?<!/)>", r"\1 />", body)
            body = re.sub(r"(<p\b[^>]*>)(?=\S)", r"\1\n", body)
            body = re.sub(r"(?<!\n)</p>", "\n</p>", body)
            if source == SOURCE / "onboarding" / "openframeworks" / "rendering-model.md":
                svg = re.search(r"<svg\b[\s\S]*?</svg>", body)
                if not svg:
                    raise ValueError("Rendering model SVG not found")
                body = body.replace(svg.group(0), '<img src="/onboarding/openframeworks/rendering-model/root-graphics-buffer.svg" alt="RootGraphicsBuffer processing pipeline" />')
            if source == SOURCE / "posters" / "cpponline-2026.md":
                body = body.replace("{audio, graphics, input}", "&#123;audio, graphics, input&#125;")
            body = re.sub(
                r'<a href="(?:from_supercollider/|from_p5js/|from_processing/|live-gpu-dialogue/|time-and-the-live-loop/|../programmer/)">([^<]+)</a>',
                r'<span class="planned-link">\1</span>',
                body,
            )
            body = externalize_unported_links(body)
            output = CONTENT / "guides" / section / source.relative_to(source_root).with_suffix(".mdx")
            output.parent.mkdir(parents=True, exist_ok=True)
            output.write_text(header(title, url, description=metadata.get("description")) + body.lstrip("\n"))
            count += 1

    poster_index = CONTENT / "guides" / "posters" / "_index.mdx"
    if not (SOURCE / "posters" / "_index.md").exists():
        poster_index.write_text(header("Posters", "/posters/"))
    for taxonomy in ("Tags", "Categories"):
        slug = taxonomy.lower()
        (CONTENT / "guides" / f"{slug}.md").write_text(
            header(taxonomy, f"/{slug}/")
        )
    print(f"Converted {count} guide pages, the Posters index, and empty taxonomy indexes")


def main() -> None:
    convert_home()
    convert_download()
    convert_releases()
    convert_guides()
    print("Converted landing and download pages")


if __name__ == "__main__":
    main()
