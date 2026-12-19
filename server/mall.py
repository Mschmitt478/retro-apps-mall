#!/usr/bin/env python3
"""Read-only retro LAN catalog with verified, explicitly listed downloads."""
import argparse
import hashlib
import html
from http.server import BaseHTTPRequestHandler, HTTPServer
import ipaddress
import json
from pathlib import Path
import re
import shutil
from xml.etree.ElementTree import Element, SubElement, tostring
from urllib.parse import urlsplit

SITE = Path(__file__).resolve().with_name("site")
NAME = re.compile(r"[A-Za-z0-9][A-Za-z0-9._-]{0,100}")
HASH = re.compile(r"[a-f0-9]{64}")


def load_catalog(site=SITE):
    catalog = json.loads((site / "catalog.json").read_text(encoding="utf-8"))
    if not isinstance(catalog, list):
        raise ValueError("Catalog must contain a list of apps.")
    seen = set()
    for app in catalog:
        for field in ("name", "version", "year", "category", "description", "filename", "sha256"):
            if not isinstance(app.get(field), str) or not app[field]:
                raise ValueError("Missing or invalid catalog field: " + field)
        name = app["filename"]
        if not NAME.fullmatch(name) or name.lower() in seen or not HASH.fullmatch(app["sha256"]):
            raise ValueError("Invalid filename, duplicate, or SHA-256: " + name)
        seen.add(name.lower())
    return catalog


def file_sha256(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(128 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def ready_files(site, catalog):
    folder = site / "downloads"
    if not folder.is_dir() or folder.is_symlink():
        raise ValueError("The downloads directory must be a normal directory.")
    files = {}
    for app in catalog:
        path = folder / app["filename"]
        if not path.exists() and not path.is_symlink():
            continue
        if path.is_symlink() or not path.is_file() or file_sha256(path) != app["sha256"]:
            raise ValueError("Bad or unsafe download: " + path.name)
        files[path.name] = path
    return files


def index(catalog, files):
    esc = html.escape
    sections = {}
    for app in catalog:
        name = app["filename"]
        if name in files:
            size = (files[name].stat().st_size + 1023) // 1024
            link = '<a class="button" href="/downloads/%s">Download &raquo;</a><br><small>%s KB</small>' % (name, size)
        else:
            link = '<small>Awaiting installer</small>'
        row = ('<tr><td><b>%s %s</b> <small>(%s)</small><br>%s</td>'
               '<td class="action">%s</td></tr>') % tuple(
                   [esc(app[key]) for key in ("name", "version", "year", "description")] + [link]
               )
        sections.setdefault(app["category"], []).append(row)
    parts = []
    for category, rows in sections.items():
        parts.append('<h2>%s</h2><table class="shelf" cellspacing="0" cellpadding="9">%s</table>'
                     % (esc(category), "".join(rows)))
    return ("""<!DOCTYPE HTML PUBLIC "-//W3C//DTD HTML 4.01 Transitional//EN"
 "http://www.w3.org/TR/html4/loose.dtd">
<html lang="en"><head><meta http-equiv="Content-Type" content="text/html; charset=utf-8">
<title>Retro Apps Mall | Windows XP</title>
<style type="text/css">
body { margin:0; background:#dfeafa; color:#173557; font:14px Tahoma,Arial,sans-serif; }
a {color:#064494} .frame {width:90%%;max-width:790px;margin:22px auto;border:1px solid #799cc2;background:white;}
.banner {background:#1355a6;color:white;padding:20px;border-bottom:5px solid #88bb43;}
.banner h1{margin:0 0 7px;font-size:29px}.banner p{margin:0}.bar{padding:8px 18px;background:#e9f2ff;border-bottom:1px solid #99b9dc;}
.main{padding:10px 18px 18px} h2{background:#e8f1fd;border-bottom:1px solid #a0bdd8;padding:6px;font-size:17px;}
.shelf{width:100%%}.shelf td{border-bottom:1px solid #c9d8ea}.action{width:125px;text-align:center;}
.button{font-weight:bold;background:#ebf7dd;border:1px solid #779640;padding:4px;color:#173900;}
.foot{font-size:11px;background:#e9f2ff;padding:10px 18px;border-top:1px solid #99b9dc} small{color:#405c76}
</style></head><body><div class="frame">
<div class="banner"><h1>Retro Apps Mall</h1><p>Booty Bay Software Archive &bull; Windows XP Edition</p></div>
<div class="bar"><b>Store directory</b> &nbsp;|&nbsp; Offline Retro LAN</div>
<div class="main"><p>Pick an app and choose <b>Save</b> in your browser. These are legacy releases for offline use.</p>
%s</div><div class="foot">Local network only &bull; No sign-in, no outside links, no automatic installs</div>
</div></body></html>""" % "".join(parts)).encode("utf-8")


def catalog_xml(catalog, files):
    root = Element("catalog", version="1")
    for app in catalog:
        item = SubElement(root, "app", available="1" if app["filename"] in files else "0")
        for key in ("name", "version", "year", "category", "description", "filename"):
            SubElement(item, key).text = app[key]
    return tostring(root, encoding="utf-8", xml_declaration=True)


class CatalogHandler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.0"
    timeout = 15

    def do_GET(self):
        self.serve(head=False)

    def do_HEAD(self):
        self.serve(head=True)

    def serve(self, head):
        if ipaddress.ip_address(self.client_address[0]) not in self.server.allowed:
            self.send_error(403)
            return
        try:
            url = urlsplit(self.path)
        except ValueError:
            self.send_error(400)
            return
        if url.scheme or url.netloc:
            self.send_error(400)
            return
        if url.path in ("/", "/index.html"):
            return self.respond(self.server.page, head, "text/html; charset=utf-8")
        if url.path == "/catalog.xml":
            return self.respond(self.server.xml, head, "text/xml; charset=utf-8")
        if url.path.startswith("/downloads/"):
            name = url.path[len("/downloads/"):]
            path = self.server.files.get(name)
            if path is not None:
                # Only regular, verified files in the root-owned catalog are served.
                try:
                    with path.open("rb") as source:
                        self.send_response(200)
                        self.send_header("Content-Type", "application/octet-stream")
                        self.send_header("Content-Length", str(path.stat().st_size))
                        self.send_header("Content-Disposition", 'attachment; filename="%s"' % name)
                        self.end_headers()
                        if not head:
                            shutil.copyfileobj(source, self.wfile, 128 * 1024)
                except (BrokenPipeError, ConnectionResetError, TimeoutError):
                    pass
                return
        self.send_error(404)

    def respond(self, data, head, content_type):
        self.send_response(200)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-cache")
        self.end_headers()
        if not head:
            self.wfile.write(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bind", default="192.168.77.1")
    parser.add_argument("--allow", default="192.168.77.0/24")
    parser.add_argument("--port", type=int, default=8080)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    try:
        catalog = load_catalog()
        files = ready_files(SITE, catalog)
        if args.verify:
            for app in catalog:
                name = app["filename"]
                print(("Verified: " if name in files else "Not staged: ") + name)
            print(f"{len(files)} of {len(catalog)} downloads ready.")
            return
        allowed = ipaddress.IPv4Network(args.allow)
        bind = ipaddress.IPv4Address(args.bind)
        if bind.is_unspecified or bind not in allowed:
            raise ValueError("Bind to a specific address within the allowed IPv4 subnet.")
        with HTTPServer((str(bind), args.port), CatalogHandler) as server:
            server.allowed, server.files = allowed, files
            server.page = index(catalog, files)
            server.xml = catalog_xml(catalog, files)
            print(f"http://{bind}:{server.server_port}/ | {len(files)} downloads ready", flush=True)
            server.serve_forever()
    except (OSError, ValueError, TypeError, KeyError) as error:
        parser.exit(1, f"Retro Apps Mall: {error}\n")
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
