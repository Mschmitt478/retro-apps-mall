"""Run the HTTP catalog and C reader tests without fetching old software."""
import hashlib
import json
import subprocess
import sys
import tempfile
import threading
import unittest
from pathlib import Path
from urllib.request import urlopen
from xml.etree import ElementTree as ET
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "server"))
import mall


class Suite(unittest.TestCase):
    def test_web_and_win32_wire_format(self):
        catalog = mall.load_catalog()
        with tempfile.TemporaryDirectory() as temp:
            site = Path(temp)
            folder = site / "downloads"
            folder.mkdir()
            for item in catalog:
                payload = b"test fixture for " + item["filename"].encode()
                (folder / item["filename"]).write_bytes(payload)
                item["sha256"] = hashlib.sha256(payload).hexdigest()
            (site / "catalog.json").write_text(json.dumps(catalog))
            files = mall.ready_files(site, mall.load_catalog(site))
            with mall.HTTPServer(("127.0.0.1", 0), mall.CatalogHandler) as server:
                server.allowed = mall.ipaddress.IPv4Network("127.0.0.0/8")
                server.page, server.xml, server.files = mall.index(catalog, files), mall.catalog_xml(catalog, files), files
                thread = threading.Thread(target=server.serve_forever, daemon=True)
                thread.start()
                url = "http://127.0.0.1:" + str(server.server_port)
                try:
                    with urlopen(url, timeout=3) as response:
                        self.assertIn(b"Retro Apps Mall", response.read())
                    with urlopen(url + "/catalog.xml", timeout=3) as response:
                        data = response.read()
                        apps = ET.fromstring(data).findall("app")
                        self.assertEqual(len(apps), 2)
                        self.assertTrue(all(a.attrib["available"] == "1" for a in apps))
                    for item in catalog:
                        with urlopen(url + "/downloads/" + item["filename"], timeout=3) as response:
                            self.assertIn("attachment", response.headers["Content-Disposition"])
                            self.assertEqual(hashlib.sha256(response.read()).hexdigest(), item["sha256"])
                finally:
                    server.shutdown()
                    thread.join()
            binary = site / "catalog-test"
            subprocess.run(["cc", "-Wall", "-Wextra", "-Werror", "-o", str(binary),
                            str(ROOT / "client/catalog.c"), str(ROOT / "client/test_catalog.c")], check=True)
            subprocess.run([str(binary)], input=data, check=True)

    def test_public_client_package(self):
        with ZipFile(ROOT / "downloads/RetroAppsMall-0.3.0-XP-x86.zip") as client:
            self.assertIsNone(client.testzip())
            binary = client.read("RetroAppsMall.exe")
            self.assertEqual(binary[:2], b"MZ")
            pe = int.from_bytes(binary[60:64], "little")
            self.assertEqual(binary[pe:pe+6], b"PE\0\0L\1")
            self.assertEqual(binary[pe+24:pe+26], b"\x0b\x01")
            self.assertIn(b"Microsoft.Windows.Common-Controls", binary)
            self.assertEqual(client.read("LICENSE"), (ROOT / "LICENSE").read_bytes())


if __name__ == "__main__":
    unittest.main()
