#!/usr/bin/env python3
"""Check that the downloadable examples are the programs their cards show.

For every bundle in examples/bundles.json: each C++ and GLSL code block on its cards
is one of the bundle's files (blocks in a variation marked programKind="patch" are changes, not programs, and are skipped), each program and each shader is one of the code blocks
(shaders copied from the library are listed in from_library instead), and each
assets.json is a Weave project asset list that cites a licence page or carries its notice.
"""

import importlib.util
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EXAMPLES = ROOT / "examples"
FENCE = re.compile(r"```(cpp|glsl)\n(.*?)\n```", re.S)
# A variation marked programKind="patch" shows a change to the program above it, not a program.
PATCH = re.compile(r'<StudyVariation\b[^>]*\bprogramKind="patch"[^>]*>.*?</StudyVariation>', re.S)
# ProgramFiles shows files of an example by path, read when the page is built.
PROGRAM_FILES = re.compile(r'<ProgramFiles\b[^>]*?\bexample="([^"]+)" files=\{\[(.*?)\]\}', re.S)
# GrowingProgram shows the program of each of its steps, by folder.
GROWING = re.compile(r'<GrowingProgram\b.*?\bexample="([^"]+)"(.*?)\n  \]\}', re.S)
SHADER_SUFFIXES = {".vert", ".frag", ".comp", ".geom", ".tesc", ".tese", ".glsl"}

# Functions of a project's own main.cpp. With no arguments and outside a class, one of these names is defined twice.
TAKEN = re.compile(r"^(?:inline |static )*[A-Za-z][\w:<>,&* ]* \*?&?(initialize|run)\(\)", re.M)


_builder = importlib.util.spec_from_file_location("bundles", Path(__file__).with_name("build-example-bundles.py"))
_bundles = importlib.util.module_from_spec(_builder)
_builder.loader.exec_module(_bundles)
lesson_programs = _bundles.lesson_programs


def text(path):
    return path.read_text(encoding="utf-8").rstrip("\n")


def check(bundle):
    errors = []
    folder = EXAMPLES / bundle["folder"]
    fences = [
        m.group(2)
        for card in bundle["cards"]
        for m in FENCE.finditer(PATCH.sub("", (ROOT / card).read_text(encoding="utf-8")))
    ]
    by_path = {
        EXAMPLES / m.group(1) / path
        for card in bundle["cards"]
        for m in PROGRAM_FILES.finditer((ROOT / card).read_text(encoding="utf-8"))
        for path in re.findall(r"\bpath: '([^']+)'", m.group(2))
    }
    steps = {
        EXAMPLES / m.group(1) / step
        for card in bundle["cards"]
        for m in GROWING.finditer((ROOT / card).read_text(encoding="utf-8"))
        for step in re.findall(r"\{ id: '([^']+)'", m.group(2))
    }
    # A card shows a file its steps share once, as the last of them has it.
    shared = {path.name for path in by_path if path.parents[1] in steps or path.parents[2] in steps}
    by_path |= {step / "src" / "user_project.hpp" for step in steps}
    by_path |= {f for step in steps for f in step.rglob("*") if f.name in shared}
    library = set(bundle.get("from_library", []))
    shown = {}
    for f in sorted(folder.rglob("*")):
        rel = f.relative_to(folder).as_posix()
        if (f.suffix == ".hpp" and f.parent.name == "src") or (f.suffix in SHADER_SUFFIXES and f.parent.name == "shaders" and rel not in library):
            shown[rel] = text(f)
    examples = sorted({p.parent.parent for p in folder.rglob("src/user_project.hpp")})
    if not examples:
        errors.append(f"{bundle['id']}: no examples in {folder}")
    bodies = set(shown.values())
    for i, fence in enumerate(fences):
        # A part shares its card with the other parts of a page, so it answers only for its own files.
        if fence not in bodies and not bundle.get("part"):
            errors.append(f"{bundle['id']}: code block {i + 1} on its cards is in no example file")
    for rel, body in shown.items():
        if body not in fences and folder / rel not in by_path:
            errors.append(f"{bundle['id']}: {rel} is not shown on its cards")
    for f in folder.rglob("src/*.hpp"):
        if clash := TAKEN.search(text(f)):
            errors.append(f"{f.relative_to(EXAMPLES).as_posix()}: {clash.group(1)}() is a function of the main.cpp that Weave writes, so this does not build")
    for rel in library:
        if not (folder / rel).is_file():
            errors.append(f"{bundle['id']}: from_library file {rel} is missing")
    for manifest in sorted(folder.rglob("assets.json")):
        data = json.loads(manifest.read_text(encoding="utf-8"))
        where = manifest.relative_to(EXAMPLES).as_posix()
        if data.get("schema_version") != 1 or not data.get("assets"):
            errors.append(f"{where}: not a schema_version 1 asset list")
        for asset in data.get("assets", []):
            licence = asset.get("license", {})
            notice = licence.get("notice")
            if notice is None and not licence.get("url", "").startswith("https://"):
                errors.append(f"{where}: {asset.get('id')} has neither a licence notice nor a licence page")
            if notice is not None and notice not in {f.get("to") for f in asset.get("files", [])}:
                errors.append(f"{where}: {asset.get('id')} has a licence notice that is not among its files")
    return errors, len(examples), len(fences)


def main():
    errors = []
    summary = []
    for bundle in json.loads((EXAMPLES / "bundles.json").read_text())["bundles"]:
        if "lesson" in bundle:
            # Made from the page itself when the zips are built, which stops when a program has no place in its bundle.
            summary.append(f"{bundle['id']} ({len(lesson_programs(bundle))} files from its lesson)")
            continue
        found, examples, fences = check(bundle)
        errors += found
        summary.append(f"{bundle['id']} ({examples} examples, {fences} code blocks)")
    if errors:
        print("\n".join(errors))
        return 1
    print("Verified downloadable examples against their cards: " + ", ".join(summary))
    return 0


if __name__ == "__main__":
    sys.exit(main())
