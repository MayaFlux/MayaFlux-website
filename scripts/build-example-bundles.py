#!/usr/bin/env python3
"""Zip each bundle in examples/bundles.json into public/downloads/examples/<id>-examples.zip.

A zip holds make_projects.py, a README and the bundle's example folders. The zips
are built, not committed, and are the same bytes for the same examples.
"""

import json
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXAMPLES = ROOT / "examples"
OUT = ROOT / "public" / "downloads" / "examples"
STAMP = (1980, 1, 1, 0, 0, 0)

README = """{title}: the programs of the study, ready to become MayaFlux projects.

Run, from this folder:

    python3 make_projects.py        (Windows: py make_projects.py)

It needs Weave on PATH (run `Weave install-cli` once) and MayaFlux installed with Weave.
For every example it makes a Weave project with the Claude skill, copies in the program
(src/user_project.hpp) and its shaders (data/shaders), and asks whether Weave should fetch
the free pictures the example's assets.json lists, or whether you will use your own.

Then, in each project folder:

    cmake --preset release
    cmake --build --preset release
    ./build/<name>                  (Windows: .\\build\\<name>.exe)

`python3 make_projects.py --help` lists the options: where the projects go, another agent
skill or none, pictures fetched or your own, and making only some examples.
"""


def add(archive, path, data, executable=False):
    info = zipfile.ZipInfo(path, STAMP)
    info.compress_type = zipfile.ZIP_DEFLATED
    info.external_attr = (0o755 if executable else 0o644) << 16
    archive.writestr(info, data)


def build(bundle):
    name = f"{bundle['id']}-examples"
    folder = EXAMPLES / bundle["folder"]
    files = sorted(p for p in folder.rglob("*") if p.is_file() and "__pycache__" not in p.parts)
    target = OUT / f"{name}.zip"
    with zipfile.ZipFile(target, "w") as archive:
        add(archive, f"{name}/make_projects.py", (EXAMPLES / "make_projects.py").read_bytes(), executable=True)
        add(archive, f"{name}/README.txt", README.format(title=bundle["title"]).encode())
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
