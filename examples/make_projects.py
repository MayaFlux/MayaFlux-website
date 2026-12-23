#!/usr/bin/env python3
"""Make a MayaFlux project with Weave for every example in this folder.

Run it from the unzipped folder:

    ./make_projects.py

Each example is a folder holding src/user_project.hpp, any headers beside it, and perhaps data/shaders/
and an assets.json. For each one this asks Weave for a new project, copies the
example's program and shaders into it, and has Weave fetch what its assets.json lists:
the models and fonts the program needs, and, if you want them, the pictures. Weave does
the asset downloads; this script does none. An example with a prepare.mjs has it run once its
files are in place; that needs Node.

Options:
    --dest DIR          where the projects go (default: a "projects" folder here)
    --agent NAME        agent skill Weave installs in each project: claude (default),
                        codex, copilot or none
    --pictures CHOICE   fetch (the listed free pictures) or own (bring your own);
                        asked when not given
    --only NAME         make only this example (repeatable)
"""

import argparse
import json
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent


def find_weave():
    weave = shutil.which("Weave")
    if weave:
        return weave
    print("Weave's command line tool was not found.")
    print("Download Weave (https://github.com/MayaFlux/Weave/releases), install MayaFlux with it,")
    print("open a new terminal and run this again.")
    sys.exit(1)


def find_examples(only):
    examples = sorted(p.parent.parent for p in HERE.rglob("src/user_project.hpp"))
    if only:
        examples = [e for e in examples if e.name in only]
    return examples


def split_assets(manifest):
    """The ids of an asset list: (pictures, which are yours to choose; everything else, which the program needs)."""
    assets = json.loads(manifest.read_text(encoding="utf-8")).get("assets", [])
    pictures = [a["id"] for a in assets if "textures" in a.get("tags", [])]
    return pictures, [a["id"] for a in assets if a["id"] not in pictures]


def picture_folders(manifest):
    data = json.loads(manifest.read_text(encoding="utf-8"))
    folders = set()
    for asset in data.get("assets", []):
        if "textures" not in asset.get("tags", []):
            continue
        notice = asset.get("license", {}).get("notice")
        for f in asset.get("files", []):
            if f["to"] != notice:
                folders.add(str(Path("data") / Path(f["to"]).parent))
    return sorted(folders)


def ask_pictures():
    if not sys.stdin.isatty():
        return "fetch"
    print("Some examples show pictures. You are free to use the pictures their assets.json lists,")
    print("or to supply your own.")
    answer = input("Fetch the listed pictures with Weave? [Y/n] ").strip().lower()
    return "own" if answer in ("n", "no") else "fetch"


def run(command, cwd=None):
    print("  $ " + " ".join(f'"{c}"' if " " in c else c for c in command), flush=True)
    return subprocess.run(command, cwd=cwd).returncode == 0


def make(weave, example, dest, agent, pictures):
    project = dest / example.name
    print(f"\n== {example.relative_to(HERE)}", flush=True)
    if project.exists():
        print(f"  {project} already exists, left as it is.")
        return False

    command = [weave, "new", example.name, str(dest)]
    if agent != "none":
        command += ["--with-agent-skill", agent]
    if not run(command):
        print("  Weave could not make the project.")
        return False

    shutil.copytree(example / "src", project / "src", dirs_exist_ok=True)
    shaders = example / "data" / "shaders"
    if shaders.is_dir():
        shutil.copytree(shaders, project / "data" / "shaders", dirs_exist_ok=True)

    prepare = example / "prepare.mjs"
    if prepare.is_file():
        shutil.copy2(prepare, project / "prepare.mjs")

    manifest = example / "assets.json"
    if manifest.is_file():
        shutil.copy2(manifest, project / "assets.json")
        listed = str((project / "assets.json").resolve())
        optional, needed = split_assets(manifest)
        ids = needed + (optional if pictures == "fetch" else [])
        if ids:
            command = [weave, "manage", str(project), "--fetch-project-assets", listed]
            for asset_id in ids:
                command += ["--asset", asset_id]
            if not run(command):
                print("  Weave could not fetch every file. Run the same command again later.")
        if optional and pictures != "fetch":
            print("  Put your own pictures in: " + ", ".join(picture_folders(manifest)))
            print(f'  To fetch the listed ones later: Weave manage "{project}" --fetch-project-assets "{listed}"')

    if prepare.is_file():
        node = shutil.which("node")
        if not node or not run([node, "prepare.mjs"], cwd=project):
            print("  This example needs Node (https://nodejs.org). Then, in the project folder:")
            print("  node prepare.mjs")
    return True


def main():
    parser = argparse.ArgumentParser(description="Make a MayaFlux project with Weave for every example here.")
    parser.add_argument("--dest", type=Path, default=HERE / "projects")
    parser.add_argument("--agent", choices=["claude", "codex", "copilot", "none"], default="claude")
    parser.add_argument("--pictures", choices=["fetch", "own"])
    parser.add_argument("--only", action="append", default=[])
    args = parser.parse_args()

    weave = find_weave()
    examples = find_examples(args.only)
    if not examples:
        print("No examples found next to this script.")
        return 1

    pictures = args.pictures
    if pictures is None and any(split_assets(e / "assets.json")[0] for e in examples if (e / "assets.json").is_file()):
        pictures = ask_pictures()

    args.dest.mkdir(parents=True, exist_ok=True)
    made = [e for e in examples if make(weave, e, args.dest.resolve(), args.agent, pictures)]

    print(f"\nMade {len(made)} of {len(examples)} projects in {args.dest.resolve()}.")
    print("In each project folder: cmake --preset release, then cmake --build --preset release,")
    print("then run build/<name> (Windows: build\\<name>.exe) from the project folder.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
