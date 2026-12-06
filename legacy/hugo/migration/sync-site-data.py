"""Carry Hugo menu and page-list metadata into the Astro pilot."""

import json
import re
import tomllib
from pathlib import Path

PROJECT = Path(__file__).resolve().parents[1]
ROOT = PROJECT.parent
CONTENT = ROOT / "content"


def page_url(source):
    parts = list(source.relative_to(CONTENT).with_suffix("").parts)
    if parts[-1] in ("index", "_index"):
        parts.pop()
    return "/" + ("/".join(parts).lower() + "/" if parts else "")


def metadata(source):
    raw = source.read_text().split("---\n", 2)
    frontmatter = raw[1] if raw[0] == "" and len(raw) == 3 else ""
    result = {}
    for name in ("date", "weight"):
        value = re.search(rf"^{name}: *([^\n]+)", frontmatter, re.MULTILINE)
        if value:
            result[name] = int(value[1]) if name == "weight" else value[1].strip(' \'"')
    build = re.search(r"^build:\n(?: +[^\n]+\n)*? +list: *never\s*$", frontmatter, re.MULTILINE)
    cascade = re.search(r"^cascade:\n(?: +[^\n]+\n)*? +list: *never\s*$", frontmatter, re.MULTILINE)
    if build or cascade:
        result["unlisted"] = True
    return result, bool(cascade)


def menu_items(menu, parent=""):
    items = []
    for entry in sorted(menu, key=lambda entry: entry.get("weight", 0)):
        if entry.get("parent", "") != parent:
            continue
        item = {"label": entry["name"]}
        if url := entry.get("url"):
            item["href"] = url if not url.startswith("/") or url.endswith("/") else url + "/"
        if identifier := entry.get("identifier"):
            if children := menu_items(menu, identifier):
                item["children"] = children
        items.append(item)
    return items


def main():
    config = tomllib.loads((ROOT / "hugo.toml").read_text())
    pages = {url: {"kind": "section"} for url in ("/posters/", "/categories/", "/tags/")}
    cascades = []
    for source in sorted(CONTENT.rglob("*.md")):
        url = page_url(source)
        info, cascade = metadata(source)
        if cascade:
            cascades.append(url)
        kind = "home" if url == "/" else "section" if source.name == "_index.md" else "page"
        pages[url] = {"kind": kind, **info}
    for url, info in pages.items():
        if url != "/" and info["kind"] != "section":
            top = "/" + url.split("/")[1] + "/"
            if top not in pages:
                raise ValueError(f"Missing top-level section for {url}")
        if any(url.startswith(section) for section in cascades):
            info["unlisted"] = True
        ancestors = [
            section for section, candidate in pages.items()
            if candidate["kind"] == "section" and url != section and url.startswith(section)
        ]
        if url != "/":
            info["parent"] = max(ancestors, key=len, default="/")
    data = {"menu": menu_items(config["menu"]["main"]), "pages": pages}
    target = PROJECT / "src" / "data" / "hugo.json"
    target.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n")


if __name__ == "__main__":
    main()
