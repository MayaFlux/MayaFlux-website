#!/usr/bin/env python3
"""Publish the MayaFlux skill where AI tools look for a site's skills: public/.well-known/agent-skills/.

The skill is the newest one in MayaFlux/autonomous-guide. It is fetched, not committed. The folder holds an index,
the skill as one archive, and its files, so a tool can also read SKILL.md and follow its links.
The format is Agent Skills Discovery 0.2.0: https://github.com/cloudflare/agent-skills-discovery-rfc
"""

import gzip
import io
import json
import os
import re
import shutil
import tarfile
import time
import urllib.request
from hashlib import sha256
from pathlib import Path, PurePosixPath

SOURCE = "https://codeload.github.com/MayaFlux/autonomous-guide/tar.gz/refs/heads/main"
OUT = Path(__file__).resolve().parent.parent / "public" / ".well-known" / "agent-skills"
NAME = "mayaflux"
LIMIT = 8 * 1024 * 1024


def fetch():
    for attempt in range(3):
        try:
            with urllib.request.urlopen(SOURCE, timeout=20) as answer:
                return answer.read(LIMIT)
        except OSError as error:
            problem = error
            time.sleep(attempt)
    raise problem


def skill_files(archive):
    """The files of the skill by their path in it, with the two licences beside them."""
    files = {}
    with tarfile.open(fileobj=io.BytesIO(archive), mode="r:gz") as guide:
        for member in guide:
            path = PurePosixPath(*PurePosixPath(member.name).parts[1:])
            if not member.isfile() or ".." in path.parts:
                continue
            if path.parts[0] == NAME:
                files["/".join(path.parts[1:])] = guide.extractfile(member).read()
            elif path.name.startswith("LICENSE") and len(path.parts) == 1:
                files[path.name] = guide.extractfile(member).read()
    return dict(sorted(files.items()))


def pack(files):
    """The same bytes for the same files."""
    plain = io.BytesIO()
    with tarfile.open(fileobj=plain, mode="w", format=tarfile.USTAR_FORMAT) as archive:
        for path, data in files.items():
            info = tarfile.TarInfo(path)
            info.size, info.mode = len(data), 0o644
            archive.addfile(info, io.BytesIO(data))
    return gzip.compress(plain.getvalue(), mtime=0)


def main():
    try:
        files = skill_files(fetch())
    except OSError as error:
        if os.environ.get("MAYAFLUX_PUBLISH") == "1":
            raise SystemExit(f"Could not fetch the MayaFlux skill: {error}")
        print(f"The MayaFlux skill was not refreshed: {error}")
        return
    front = files["SKILL.md"].decode().split("---\n", 2)[1]
    description = re.search(r"^description: (.+)$", front, flags=re.M)[1]
    assert re.search(rf"^name: {NAME}$", front, flags=re.M) and len(description) <= 1024
    archive = pack(files)

    shutil.rmtree(OUT, ignore_errors=True)
    for path, data in files.items():
        target = OUT / NAME / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
    (OUT / f"{NAME}.tar.gz").write_bytes(archive)
    (OUT / "index.json").write_text(json.dumps({
        "$schema": "https://schemas.agentskills.io/discovery/0.2.0/schema.json",
        "skills": [{
            "name": NAME, "type": "archive", "description": description,
            "url": f"/.well-known/agent-skills/{NAME}.tar.gz", "digest": "sha256:" + sha256(archive).hexdigest(),
        }],
    }, indent=2) + "\n")
    print(f"MayaFlux skill: {len(files)} files, {len(archive)} bytes packed")


if __name__ == "__main__":
    main()
