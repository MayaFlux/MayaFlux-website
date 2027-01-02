"""Send video and audio to the R2 bucket behind media.mayaflux.org, and check what the site uses.

push [path ...]  Upload what is new or changed in media/ and record it in src/data/media.json.
keys             Make this machine's R2 keys from a Cloudflare API token, test them, and save them.
check            Fail if the site names media that is not recorded, if a recorded object does not
                 answer at its public address, or if dist/ is too large for GitHub Pages.

An object's name holds its hash, so an object is never overwritten and never deleted here.
"""

from __future__ import annotations

import argparse
import getpass
import hashlib
import http.client
import json
import re
import subprocess
import time
import urllib.error
import urllib.request
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path


PROJECT = Path(__file__).resolve().parents[1]
MEDIA = PROJECT / "media"
MANIFEST = PROJECT / "src/data/media.json"
KEYS = Path.home() / ".config/mayaflux/r2.env"
HOST = "media.mayaflux.org"
BUCKET = "mayaflux-media"
TYPES = {".mp4": "video/mp4", ".webm": "video/webm", ".wav": "audio/wav", ".m4a": "audio/mp4", ".flac": "audio/flac"}
NAME = re.compile(r"/(?:video|audio)/(?:[A-Za-z0-9_-]+/)*[A-Za-z0-9_-]+\.(?:mp4|webm|wav|m4a|flac)")
REFERENCE = re.compile(r"(?<![A-Za-z0-9_.-])" + NAME.pattern)
DIST_LIMIT = 500_000_000


def load_manifest() -> dict[str, dict]:
    return json.loads(MANIFEST.read_text()) if MANIFEST.is_file() else {}


def describe(file: Path) -> tuple[str, dict]:
    path = "/" + file.relative_to(MEDIA).as_posix()
    if not NAME.fullmatch(path):
        raise SystemExit(f"Name media/{path[1:]} with letters, digits, - and _, as {', '.join(TYPES)} in video/ or audio/.")
    hashed = hashlib.sha256()
    with file.open("rb") as stream:
        while block := stream.read(1 << 20):
            hashed.update(block)
    digest = hashed.hexdigest()
    stem, extension = path[1:].rsplit(".", 1)
    return path, {"object": f"{stem}.{digest[:12]}.{extension}", "size": file.stat().st_size, "sha256": digest}


def keys() -> dict[str, str]:
    if not KEYS.is_file():
        raise SystemExit(f"No R2 keys in {KEYS}")
    values = dict(line.split("=", 1) for line in KEYS.read_text().splitlines() if "=" in line)
    return {name: values[name].strip() for name in ("R2_ENDPOINT", "R2_ACCESS_KEY_ID", "R2_SECRET_ACCESS_KEY")}


def token_id(account: str, token: str) -> str:
    """The token's id, which R2 takes as the access key. Account and user tokens are asked at different addresses."""
    refusals = []
    for owner in (f"accounts/{account}", "user"):
        request = urllib.request.Request(f"https://api.cloudflare.com/client/v4/{owner}/tokens/verify",
                                         headers={"Authorization": f"Bearer {token}", "User-Agent": "mayaflux-media"})
        try:
            with urllib.request.urlopen(request, timeout=20) as answer:
                return json.load(answer)["result"]["id"]
        except urllib.error.HTTPError as error:
            refusals.append(f"as {owner.split('/')[0]} token: HTTP {error.code} {error.read(200).decode(errors='replace')}")
    raise SystemExit("\n".join(["Cloudflare does not accept this token.", *refusals]))


def make_keys() -> None:
    """Ask for the account and the token, and write the keys only if the bucket accepts them."""
    account = input("Cloudflare account ID: ").strip()
    token = getpass.getpass("R2 token value, or the Access Key ID (not shown): ").strip()
    if re.fullmatch("[0-9a-f]{32}", token):
        access = token
        key = getpass.getpass("That is an Access Key ID. Now the Secret Access Key (not shown): ").strip()
    else:
        print(f"Read {len(token)} characters. Asking Cloudflare about them.")
        access = token_id(account, token)
        key = hashlib.sha256(token.encode()).hexdigest()
    secret = {"R2_ENDPOINT": f"https://{account}.r2.cloudflarestorage.com",
              "R2_ACCESS_KEY_ID": access, "R2_SECRET_ACCESS_KEY": key}
    known = next(iter(load_manifest().values()))["object"]
    answer = signed(secret, known, ["head", 'output = "/dev/null"'])
    if answer != "200":
        raise SystemExit(f"The bucket answered HTTP {answer}. Nothing was written.")
    KEYS.parent.mkdir(parents=True, exist_ok=True)
    KEYS.touch(mode=0o600)
    KEYS.chmod(0o600)
    KEYS.write_text("".join(f"{name}={value}\n" for name, value in secret.items()))
    print(f"The bucket accepts these keys. Saved in {KEYS}")


def signed(secret: dict[str, str], name: str, options: list[str]) -> str:
    """Run curl on an object. The keys go through stdin, so they never show in the process list."""
    config = "\n".join([
        f'url = "{secret["R2_ENDPOINT"].rstrip("/")}/{BUCKET}/{name}"',
        f'user = "{secret["R2_ACCESS_KEY_ID"]}:{secret["R2_SECRET_ACCESS_KEY"]}"',
        'aws-sigv4 = "aws:amz:auto:s3"', "silent", "show-error", 'write-out = "%{http_code}"', *options])
    result = subprocess.run(["curl", "--config", "-"], input=config, text=True, capture_output=True)
    if result.returncode:
        raise RuntimeError(f"{name}: {result.stderr.strip()}")
    return result.stdout


def public_size(name: str) -> int | str:
    """The size at the public address, or what went wrong."""
    problem = "no answer"
    for attempt in range(4):
        if attempt:
            time.sleep(2 ** attempt)
        connection = http.client.HTTPSConnection(HOST, timeout=20)
        try:
            connection.request("HEAD", "/" + name, headers={"User-Agent": "mayaflux-media-check"})
            answer = connection.getresponse()
            if answer.status == 200:
                return int(answer.headers.get("Content-Length", -1))
            problem = f"HTTP {answer.status}"
        except OSError as error:
            problem = str(error)
        finally:
            connection.close()
    return problem


def upload(secret: dict[str, str], path: str, entry: dict) -> str:
    name = entry["object"]
    stored = signed(secret, name, ["head", 'output = "/dev/null"'])
    if stored == "404":
        answer = signed(secret, name, [
            f'upload-file = "{MEDIA / path[1:]}"', f'header = "Content-Type: {TYPES[Path(path).suffix]}"',
            'header = "Cache-Control: public, max-age=31536000, immutable"',
            f'header = "x-amz-content-sha256: {entry["sha256"]}"'])
        if answer != "200":
            raise RuntimeError(f"{path}: upload refused: {answer}")
    elif stored != "200":
        raise RuntimeError(f"{path}: the bucket answered HTTP {stored}")
    size = public_size(name)
    if size != entry["size"]:
        raise RuntimeError(f"{path}: expected {entry['size']} bytes at https://{HOST}/{name}, got {size}")
    return "uploaded" if stored == "404" else "already there"


def push(chosen: list[str]) -> None:
    files = [MEDIA / name.removeprefix("media/") for name in chosen] or sorted(
        file for file in MEDIA.rglob("*") if file.is_file() and not file.name.startswith("."))
    manifest = load_manifest()
    found = dict(describe(file) for file in files)
    waiting = {path: entry for path, entry in found.items() if manifest.get(path) != entry}
    print(f"{len(found)} files in media/, {len(waiting)} new or changed", flush=True)
    if not waiting:
        return
    secret, failed = keys(), []

    def send(item: tuple[str, dict]) -> tuple[str, dict, str | None]:
        try:
            print(f"{upload(secret, *item)}: {item[0]}", flush=True)
            return *item, None
        except (RuntimeError, OSError) as error:
            return *item, str(error)

    with ThreadPoolExecutor(4) as pool:
        for path, entry, problem in pool.map(send, waiting.items()):
            if problem:
                failed.append(problem)
            else:
                manifest[path] = entry
    MANIFEST.write_text(json.dumps(dict(sorted(manifest.items())), indent=2) + "\n")
    if failed:
        raise SystemExit("\n".join(failed))


def check() -> None:
    manifest = load_manifest()
    problems = []
    for file in sorted((PROJECT / "src").rglob("*")):
        if file.suffix not in {".mdx", ".md", ".astro", ".ts", ".tsx", ".json"} or file == MANIFEST:
            continue
        for path in sorted(set(REFERENCE.findall(file.read_text(encoding="utf-8")))):
            if path not in manifest and not (PROJECT / "public" / path[1:]).is_file():
                problems.append(f"{file.relative_to(PROJECT)} names {path}, which is not on R2. Run npm run media:push.")
    with ThreadPoolExecutor(16) as pool:
        sizes = pool.map(public_size, (entry["object"] for entry in manifest.values()))
        for (path, entry), size in zip(manifest.items(), sizes):
            if size != entry["size"]:
                problems.append(f"{path}: expected {entry['size']} bytes at https://{HOST}/{entry['object']}, got {size}")
    total = sum(file.stat().st_size for file in (PROJECT / "dist").rglob("*") if file.is_file())
    if not total:
        problems.append("dist/ is empty. Build the site first.")
    if total > DIST_LIMIT:
        problems.append(f"dist/ is {total / 1e6:.0f} MB, over {DIST_LIMIT / 1e6:.0f} MB. GitHub Pages takes 1 GB.")
    if problems:
        raise SystemExit("\n".join(problems))
    print(f"Media: {len(manifest)} objects answer at {HOST}; dist/ is {total / 1e6:.0f} MB")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("push").add_argument("paths", nargs="*")
    commands.add_parser("keys")
    commands.add_parser("check")
    arguments = parser.parse_args()
    if arguments.command == "push":
        push(arguments.paths)
    elif arguments.command == "keys":
        make_keys()
    else:
        check()
