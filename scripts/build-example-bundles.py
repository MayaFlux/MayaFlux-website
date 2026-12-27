#!/usr/bin/env python3
"""Zip each bundle in examples/bundles.json into public/downloads/examples/<id>-examples.zip.

A zip holds a README and the bundle's example folders, which Weave turns into projects. The zips are built, not
committed, and are the same bytes for the same examples.
"""

import json
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXAMPLES = ROOT / "examples"
OUT = ROOT / "public" / "downloads" / "examples"
STAMP = (1980, 1, 1, 0, 0, 0)

README = """{title}: the programs of the study, ready to become MayaFlux projects.

You need Weave 0.6.2 or later with MayaFlux 0.6.1 or later installed
(https://mayaflux.org/download/).

In Weave, choose Create Project, then under Start from a folder choose this unzipped
folder, pick where the projects go and create them. Or in a terminal:

    Weave new --from <this folder> <where the projects go>

Weave makes one project for each example and fetches the pictures, films, sounds and
models its assets.json lists. Unticking the fetch (or --no-assets) skips all of them,
models included.
The MayaFlux skill is added only if you ask: --with-skill claude, codex or copilot.

Then open a project in VS Code and run it, or in the project folder:

    cmake --preset release
    cmake --build --preset release
    ./build/<name>                  (Windows: .\\build\\<name>.exe)
{prepare}"""

PREPARE = """
These examples need one more step, with Node (https://nodejs.org), after their project
is made. In the example's folder here, run:

    node prepare.mjs <the project folder>

    {folders}
"""


def add(archive, path, data):
    info = zipfile.ZipInfo(path, STAMP)
    info.compress_type = zipfile.ZIP_DEFLATED
    info.external_attr = 0o644 << 16
    archive.writestr(info, data)


def build(bundle):
    name = f"{bundle['id']}-examples"
    folder = EXAMPLES / bundle["folder"]
    files = sorted(p for p in folder.rglob("*") if p.is_file() and "__pycache__" not in p.parts)
    target = OUT / f"{name}.zip"
    with zipfile.ZipFile(target, "w") as archive:
        prepared = sorted(f.parent.relative_to(folder).as_posix() for f in files if f.name == "prepare.mjs")
        prepare = PREPARE.format(folders="\n    ".join(prepared)) if prepared else ""
        add(archive, f"{name}/README.txt", README.format(title=bundle["title"], prepare=prepare).encode())
        for f in files:
            add(archive, f"{name}/{f.relative_to(folder).as_posix()}", f.read_bytes())
    return target, len(files)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for bundle in json.loads((EXAMPLES / "bundles.json").read_text())["bundles"]:
        target, count = build(bundle)
        print(f"Built {target.relative_to(ROOT)} ({count} example files)")


if __name__ == "__main__":
    main()
