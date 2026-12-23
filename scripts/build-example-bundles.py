#!/usr/bin/env python3
"""Zip each bundle in examples/bundles.json into public/downloads/examples/<id>-examples.zip.

A zip holds make_projects.py, its launchers (examples/launchers, temporary), a README and the bundle's example folders. The zips
are built, not committed, and are the same bytes for the same examples.
"""

import json
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXAMPLES = ROOT / "examples"
OUT = ROOT / "public" / "downloads" / "examples"
LAUNCHERS = EXAMPLES / "launchers"
STAMP = (1980, 1, 1, 0, 0, 0)

README = """{title}: the programs of the study, ready to become MayaFlux projects.

First make sure you have downloaded Weave and installed MayaFlux. Then double-click the
launcher for your system:

    make_projects.command           macOS
    make_projects.bat               Windows
    make_projects.sh                Linux

or, in a terminal opened in this folder, run:

    ./make_projects.py

For every example it makes a Weave project with the Claude skill, copies in the program
(src/user_project.hpp) and its shaders (data/shaders), has Weave fetch the models and fonts
its assets.json lists for the program, and asks whether Weave should fetch the free pictures
it lists too, or whether you will use your own. A project with a prepare.mjs runs it after
the fetch, which needs Node (https://nodejs.org).

Then, in each project folder:

    cmake --preset release
    cmake --build --preset release
    ./build/<name>                  (Windows: .\\build\\<name>.exe)

`./make_projects.py --help` lists the options: where the projects go, another agent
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
        for launcher in sorted(LAUNCHERS.iterdir()):
            add(archive, f"{name}/{launcher.name}", launcher.read_bytes(), executable=launcher.suffix != ".bat")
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
