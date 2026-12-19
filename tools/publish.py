#!/usr/bin/env python3
"""Publish one trusted local download to the isolated Retro Apps Mall."""
import argparse
from contextlib import contextmanager
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import sys
import tempfile
import time
from urllib.error import URLError
from urllib.request import build_opener, ProxyHandler
from xml.etree import ElementTree
from zipfile import BadZipFile, ZipFile

ROOT = Path("/srv/retro-apps-mall")
DOWNLOADS = Path(__file__).resolve().parent.parent / "downloads"
URL = "http://192.168.77.1:8080"
SERVICE = "retro-apps-mall.service"
CLIENT_ZIP = "RetroAppsMall-0.3.0-XP-x86.zip"
CLIENT_EXE = "RetroAppsMall-0.3.exe"
CLIENT_SHA = "b868360efc469e82a2ce13364601857a6ed51865587336f8ff5eecd8b7d4169d"
CLIENT_METADATA = {
    "name": "Retro Apps Mall for XP", "version": "0.3", "year": "2026",
    "category": "Mall Tools",
    "description": "Native 32-bit XP desktop client. Save to your desktop and open; no installation required.",
}
FILENAME = re.compile(r"[A-Za-z0-9][A-Za-z0-9._-]{0,100}")
CHUNK = 128 * 1024


@contextmanager
def regular_file(path):
    fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK | os.O_NOFOLLOW)
    with os.fdopen(fd, "rb") as stream:
        if not stat.S_ISREG(os.fstat(stream.fileno()).st_mode):
            raise ValueError("Not a regular file: " + path.name)
        yield stream


def checksum(stream, output=None, limit=None):
    digest = hashlib.sha256()
    size = 0
    for block in iter(lambda: stream.read(CHUNK), b""):
        size += len(block)
        if limit is not None and size > limit:
            raise ValueError("Unexpected file size")
        digest.update(block)
        if output is not None:
            output.write(block)
    return digest.hexdigest(), size


@contextmanager
def client_or_file(path, is_bundle):
    with regular_file(path) as stream:
        if not is_bundle:
            yield stream
            return
        with ZipFile(stream) as archive:
            member = archive.getinfo("RetroAppsMall.exe")
            if member.file_size > 1024 * 1024:
                raise ValueError("Unexpected portable client size")
            with archive.open(member) as binary:
                yield binary


def write_catalog(path, content):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as stream:
        temporary = Path(stream.name)
        try:
            stream.write(content)
            stream.flush()
            os.fchmod(stream.fileno(), 0o644)
            os.fsync(stream.fileno())
            temporary.replace(path)
        finally:
            temporary.unlink(missing_ok=True)


def publish(root, source, name, metadata, check, reload_service, verify_http):
    if not FILENAME.fullmatch(name):
        raise ValueError("Use only a filename with letters, numbers, dots, underscores or hyphens.")
    site = root / "site"
    listing = site / "catalog.json"
    folder = site / "downloads"
    if any(p.is_symlink() or not p.is_dir() for p in (root, site, folder)):
        raise ValueError("A normal installed Retro Apps Mall directory is required.")
    destination = folder / name
    # Serialize publisher runs without introducing a file into the catalog.
    fd = os.open(folder, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
    try:
        fcntl.flock(fd, fcntl.LOCK_EX)
        with regular_file(listing) as stream:
            original = stream.read()
        catalog = json.loads(original)
        if not isinstance(catalog, list) or not all(isinstance(app, dict) for app in catalog):
            raise ValueError("The existing catalog is not an app list.")
        matches = [app for app in catalog if str(app.get("filename", "")).lower() == name.lower()]
        with tempfile.NamedTemporaryFile(dir=folder) as scratch:
            bundle = source.name == CLIENT_ZIP
            with client_or_file(source, bundle) as stream:
                digest, size = checksum(stream, scratch, 1024 * 1024 if name == CLIENT_EXE else None)
            if size == 0:
                raise ValueError("The input file is empty.")
            if name == CLIENT_EXE and digest != CLIENT_SHA:
                raise ValueError("The portable client does not match the distributed release.")
            if matches and (len(matches) != 1 or matches[0].get("filename") != name
                            or matches[0].get("sha256") != digest):
                raise ValueError("A different catalog entry already uses that filename.")
            new_file = not (destination.exists() or destination.is_symlink())
            if not new_file:
                with regular_file(destination) as stream:
                    if checksum(stream) != (digest, size):
                        raise ValueError("A different file already uses that filename.")
            if not new_file and matches:
                verify_http(name, digest, size)
                return
            file_added = catalog_changed = False
            try:
                if new_file:
                    scratch.flush()
                    os.fchmod(scratch.fileno(), 0o644)
                    os.fsync(scratch.fileno())
                    os.link(scratch.name, destination)
                    file_added = True
                if not matches:
                    entry = dict(metadata, filename=name, sha256=digest)
                    write_catalog(listing, (json.dumps(catalog + [entry], indent=2, ensure_ascii=False)
                                            + "\n").encode("utf-8"))
                    catalog_changed = True
                check()
                reload_service()
                verify_http(name, digest, size)
            except BaseException:
                if catalog_changed:
                    write_catalog(listing, original)
                if file_added:
                    destination.unlink()
                if file_added or catalog_changed:
                    reload_service()
                raise
    finally:
        os.close(fd)


def http_check(name, digest, size, url=URL):
    opener = build_opener(ProxyHandler({}))
    for _ in range(12):
        try:
            with opener.open(url + "/catalog.xml", timeout=3) as response:
                root = ElementTree.parse(response).getroot()
                if not any(app.get("available") == "1" and app.findtext("filename") == name
                           for app in root.findall("app")):
                    raise ValueError("The file is not available in the running catalog.")
            with opener.open(url + "/downloads/" + name, timeout=15) as response:
                if checksum(response, limit=size) != (digest, size):
                    raise ValueError("HTTP download verification failed.")
            return
        except (URLError, OSError, ValueError, ElementTree.ParseError):
            time.sleep(0.5)
    raise ValueError("The running mall did not serve the verified file.")


def request(argv, stdin, downloads=DOWNLOADS, legacy_dir=Path(__file__).resolve().parent):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("filename", nargs="?", help="filename in downloads/ (or pipe one line on stdin)")
    parser.add_argument("--name", help="catalog display name")
    parser.add_argument("--version")
    parser.add_argument("--year")
    parser.add_argument("--category")
    parser.add_argument("--description")
    args = parser.parse_args(argv)
    selection = args.filename
    if selection is None and not stdin.isatty():
        data = stdin.readline(104)
        if data:
            selection = data.rstrip("\r\n")
    if selection is None:
        # The earlier standalone publisher bundle remains supported.
        legacy = legacy_dir / CLIENT_EXE
        if legacy.is_file() and not legacy.is_symlink():
            selection, source = CLIENT_EXE, legacy
        else:
            selection, source = CLIENT_ZIP, downloads / CLIENT_ZIP
    else:
        if not FILENAME.fullmatch(selection):
            parser.error("use a single filename, not a path; rename files containing spaces")
        source = downloads / selection
    target = CLIENT_EXE if selection == CLIENT_ZIP else selection
    if source.parent.is_symlink() or not source.parent.is_dir():
        parser.error("the source directory must be a normal downloads directory")
    metadata = dict(CLIENT_METADATA) if target == CLIENT_EXE else {
        "name": Path(target).stem, "version": "Unspecified", "year": "Unknown",
        "category": "Tools", "description": "Local download for the retro LAN.",
    }
    for field in metadata:
        value = getattr(args, field)
        if value is not None:
            if not value.strip() or len(value) > 500 or any(ord(c) < 32 for c in value):
                parser.error("invalid --" + field)
            metadata[field] = value.strip()
    return source, target, metadata


def main():
    source, name, metadata = request(sys.argv[1:], sys.stdin)
    if os.geteuid() != 0:
        raise SystemExit("On the R210, run the publisher with sudo.")
    try:
        subprocess.run(["systemctl", "is-active", "--quiet", SERVICE], check=True)
        publish(
            ROOT, source, name, metadata,
            lambda: subprocess.run(["/usr/bin/python3", str(ROOT / "mall.py"), "--verify"], check=True),
            lambda: subprocess.run(["systemctl", "restart", SERVICE], check=True),
            http_check,
        )
    except (OSError, ValueError, KeyError, BadZipFile, subprocess.CalledProcessError) as error:
        raise SystemExit("Publish failed: " + str(error))
    print("Verified in the live catalog and downloaded by HTTP: " + URL + "/downloads/" + name)


if __name__ == "__main__":
    main()
