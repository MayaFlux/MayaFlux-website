#!/usr/bin/env python3
"""Zip each bundle in examples/bundles.json into public/downloads/examples/<id>-examples.zip.

A zip holds a README and the bundle's example folders, which Weave turns into projects. The zips are built, not
committed, and are the same bytes for the same examples.

A bundle with a lesson has no folders: its examples are made from the programs and shaders on the lesson's page, each with
the pictures and sounds it is shown with, from examples/foundations/.
"""

import json
import re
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


LESSON = """{title}: the programs of the lesson, ready to become MayaFlux projects.

You need Weave 0.6.2 or later with MayaFlux {needs} or later installed
(https://mayaflux.org/download/).

In Weave, choose Create Project, then under Start from a folder choose this unzipped
folder, pick where the projects go and create them. Or in a terminal:

    Weave new --from <this folder> <where the projects go>

Most programs ask for a picture or a sound when they start. Where one says path/to, write
the path of yours. Those it is shown with
are in the material folder here, and your own do as well. Who made them is on the page of
the lesson.
"""


def lesson_programs(bundle):
    """The files of each program on a lesson's page, by the path they have in their bundle."""
    page = (ROOT / bundle["lesson"]).read_text(encoding="utf-8")
    parts = dict(re.findall(r'<LessonProgram id="([^"]+)">\n(.*?)</LessonProgram>', page, re.S))
    codes = {key: re.findall(r"^```cpp\n(.*?)^```$", part.split('<Fragment slot="says">')[0], re.S | re.M) for key, part in parts.items()}
    files = {}
    for key, part in parts.items():
        code = codes[key]
        if key in bundle.get("same_as", {}):
            # It is shown as another program with a shader of its own.
            other, old, new = bundle["same_as"][key]
            code = [codes[other][0].replace(f'"{old}"', f'"{new}"')]
            assert f'"{new}"' in code[0], key
        code = ["\n".join(code)]
        assert code[0].count("void compose()") == 1, f"{key} has no program, or more than one"
        includes = [*dict.fromkeys(re.findall(r"^#include .*$", code[0], re.M))]
        body = re.sub(r"^#include .*\n\n?", "", code[0], flags=re.M)
        settings = "" if re.search(r"^void settings\(\)", body, re.M) else "void settings()\n{\n}\n\n"
        folder = key.replace("-", "_")
        files[f"{folder}/src/user_project.hpp"] = "\n".join(["#pragma once", "", '#include "MayaFlux/MayaFlux.hpp"', *includes, "", settings + body]).encode()
        for shader, text in re.findall(r"`data/shaders/(\w+\.\w+)`\"\}>\n\n```glsl\n(.*?)^```$", part, re.S | re.M):
            files[f"{folder}/data/shaders/{shader}"] = text.encode()
        for used in bundle["material"][key]:
            found = EXAMPLES / "foundations" / used
            for f in sorted(found.iterdir()) if found.is_dir() else [found]:
                files[f"material/{f.relative_to(EXAMPLES / 'foundations').as_posix()}"] = f.read_bytes()
    return files


def build(bundle):
    name = f"{bundle['id']}-examples"
    if "lesson" in bundle:
        files = lesson_programs(bundle)
        target = OUT / f"{name}.zip"
        with zipfile.ZipFile(target, "w") as archive:
            add(archive, f"{name}/README.txt", LESSON.format(title=bundle["title"], needs=bundle.get("needs", "0.6.1")).encode())
            for path, data in sorted(files.items()):
                add(archive, f"{name}/{path}", data)
        return target, len(files)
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
