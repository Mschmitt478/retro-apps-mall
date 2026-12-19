#!/usr/bin/env python3
"""Fetch and verify the starter installers on an Internet-connected modern PC."""
import os
import shutil
import sys
import tempfile
from pathlib import Path
from urllib.request import Request, urlopen

from mall import SITE, file_sha256, load_catalog

LIMIT = 128 * 1024 * 1024


def fetch(url, path):
    if not url.startswith("https://"):
        raise ValueError("Expected an HTTPS publisher source")
    with urlopen(Request(url, headers={"User-Agent": "RetroAppsMall/1.0"}), timeout=15) as response:
        if not response.geturl().startswith("https://"):
            raise ValueError("Publisher download redirected away from HTTPS")
        with path.open("wb") as sink:
            total = 0
            while True:
                chunk = response.read(128 * 1024)
                if not chunk:
                    break
                total += len(chunk)
                if total > LIMIT:
                    raise ValueError("Download exceeds the staging limit")
                sink.write(chunk)


def main():
    manual = Path(sys.argv[1]).expanduser() if len(sys.argv) == 2 else None
    root = SITE / "downloads"
    if not root.is_dir() or root.is_symlink():
        sys.exit("The downloads directory must be a normal directory.")
    all_ready = True
    for app in load_catalog():
        name, expected = app["filename"], app["sha256"]
        dest = root / name
        if dest.is_symlink():
            sys.exit(f"Refusing to stage over a symlink: {name}")
        if dest.is_file() and file_sha256(dest) == expected:
            print(f"Already verified: {name}")
            continue
        local = manual / name if manual else None
        if manual and not local.is_file():
            print(f"Missing from the import folder: {name}", file=sys.stderr)
            all_ready = False
            continue
        with tempfile.TemporaryDirectory(dir=root) as temp:
            scratch = Path(temp) / name
            for source in ([local] if local else app["mirrors"] + [app["source"]]):
                try:
                    if local:
                        shutil.copyfile(source, scratch)
                    else:
                        fetch(source, scratch)
                    if file_sha256(scratch) != expected:
                        raise ValueError("publisher SHA-256 does not match")
                    os.chmod(scratch, 0o644)
                    scratch.replace(dest)
                    print(f"Staged and verified: {name}")
                    break
                except (OSError, ValueError) as error:
                    print(f"{source}: {error}", file=sys.stderr)
            else:
                all_ready = False
                print(f"Not staged: {name}. Trusted source: {app['source']}", file=sys.stderr)
    return 0 if all_ready else 1


if __name__ == "__main__":
    sys.exit(main())
