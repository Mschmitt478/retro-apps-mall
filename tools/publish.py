#!/usr/bin/env python3
"""Publish the verified portable Win32 client into an existing Retro Apps Mall."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
import time
from urllib.request import build_opener, ProxyHandler
from urllib.error import URLError

ROOT = Path("/srv/retro-apps-mall")
URL = "http://192.168.77.1:8080"
ASSET = "RetroAppsMall-0.3.exe"
SHA = "b868360efc469e82a2ce13364601857a6ed51865587336f8ff5eecd8b7d4169d"
ENTRY = {
    "name": "Retro Apps Mall for XP", "version": "0.3", "year": "2026",
    "category": "Mall Tools", "filename": ASSET, "sha256": SHA,
    "description": "Native 32-bit XP desktop client. Save to your desktop and open; no installation required.",
}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def atomic_write(path, data):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as stream:
        temp = Path(stream.name)
        try:
            stream.write(data)
            stream.flush()
            os.fchmod(stream.fileno(), 0o644)
            os.fsync(stream.fileno())
            temp.replace(path)
        finally:
            temp.unlink(missing_ok=True)


def publish(root, source, check, reload_service, verify_http):
    site = root / "site"
    listing = site / "catalog.json"
    destination = site / "downloads" / ASSET
    if not listing.is_file() or listing.is_symlink() or not destination.parent.is_dir() or destination.parent.is_symlink():
        raise ValueError("An existing normal Retro Apps Mall install was not found.")
    payload = source.read_bytes()
    if sha(payload) != SHA:
        raise ValueError("The supplied EXE does not match the tested release.")
    original = listing.read_bytes()
    catalog = json.loads(original)
    if not isinstance(catalog, list) or not all(isinstance(item, dict) for item in catalog):
        raise ValueError("The existing catalog is not an app list.")
    matches = [app for app in catalog if str(app.get("filename", "")).casefold() == ASSET.casefold()]
    if matches and matches != [ENTRY]:
        raise ValueError("A different listing already uses that filename; nothing changed.")
    if destination.is_symlink() or (destination.exists() and (
        not destination.is_file() or sha(destination.read_bytes()) != SHA
    )):
        raise ValueError("A different file already uses that filename; nothing changed.")
    new_file = not destination.exists()
    new_entry = not matches
    if not new_file and not new_entry:
        verify_http()
        return
    try:
        if new_file:
            atomic_write(destination, payload)
        if new_entry:
            atomic_write(listing, (json.dumps(catalog + [ENTRY], indent=2, ensure_ascii=False) + "\n").encode("utf-8"))
        check()
        reload_service()
        verify_http()
    except BaseException:
        if new_entry:
            atomic_write(listing, original)
        if new_file:
            destination.unlink(missing_ok=True)
        reload_service()
        raise


def http_check():
    opener = build_opener(ProxyHandler({}))
    for _ in range(12):
        try:
            with opener.open(URL + "/catalog.xml", timeout=2) as response:
                if ASSET.encode() not in response.read():
                    raise ValueError("Application was not in the running catalog.")
            with opener.open(URL + "/downloads/" + ASSET, timeout=2) as response:
                if sha(response.read(250000)) != SHA:
                    raise ValueError("Downloaded EXE does not match the release.")
            return
        except (URLError, OSError, ValueError):
            time.sleep(0.5)
    raise ValueError("The running mall did not serve the verified EXE.")


def main():
    if os.geteuid() != 0:
        raise SystemExit("On the R210, run: sudo python3 publish.py")
    try:
        subprocess.run(["systemctl", "is-active", "--quiet", "retro-apps-mall"], check=True)
        publish(
            ROOT, Path(__file__).resolve().with_name(ASSET),
            lambda: subprocess.run(["/usr/bin/python3", str(ROOT / "mall.py"), "--verify"], check=True),
            lambda: subprocess.run(["systemctl", "restart", "retro-apps-mall"], check=True),
            http_check,
        )
    except (OSError, ValueError, subprocess.CalledProcessError) as e:
        raise SystemExit("Publish failed: " + str(e))
    print("Verified in the live catalog and downloaded by HTTP: " + URL + "/downloads/" + ASSET)


if __name__ == "__main__":
    main()
