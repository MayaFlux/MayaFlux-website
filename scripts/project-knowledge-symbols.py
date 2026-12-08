"""Project a downloaded MayaFlux Doxygen tag file into the knowledge inventory."""

import argparse
from collections import defaultdict
import gzip
from hashlib import sha256
import json
from pathlib import Path
import re
from xml.etree import ElementTree


def project(source):
    targets = defaultdict(set)
    for compound in ElementTree.parse(source).getroot().findall("compound"):
        name = compound.findtext("name", "")
        page = compound.findtext("filename", "")
        kind = compound.get("kind")
        if kind == "file":
            path = compound.findtext("path", "") + name
            if path.startswith("src/MayaFlux/") and page:
                targets[path.removeprefix("src/")].add(page)
        if not re.fullmatch(r"MayaFlux(?:::[A-Za-z_]\w*)*", name):
            continue
        if kind in {"class", "struct", "namespace", "union"} and page:
            targets[name].add(page)
        for member in compound.findall("member"):
            if member.get("kind") not in {"function", "typedef", "enumeration", "enumvalue", "define", "variable"}:
                continue
            member_name = member.findtext("name", "")
            target = member.findtext("anchorfile")
            anchor = member.findtext("anchor")
            if re.fullmatch(r"[A-Za-z_]\w*", member_name) and target and anchor:
                targets[f"{name}::{member_name}"].add(f"{target}#{anchor}")
    return {
        "source": "https://mayaflux.github.io/MayaFlux/MayaFlux.tag",
        "sha256": sha256(source.read_bytes()).hexdigest(),
        "targets": {
            name: sorted(urls) for name, urls in sorted(targets.items())
        },
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("tag", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    inventory = project(args.tag)
    encoded = json.dumps(inventory, separators=(",", ":")).encode()
    args.output.write_bytes(gzip.compress(encoded, mtime=0))
    print(f"Projected {len(inventory['targets'])} symbol and file names")
