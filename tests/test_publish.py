"""Integration checks for publishing into a disposable storefront."""
from io import StringIO
from pathlib import Path
import json
import shutil
import subprocess
import sys
import tempfile
import unittest

REPO = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO / "tools"))
import publish


class PublisherTest(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.base = Path(work.name)
        self.root = self.base / "install"
        self.site = self.root / "site"
        self.live = self.site / "downloads"
        self.live.mkdir(parents=True)
        self.catalog = self.site / "catalog.json"
        self.catalog.write_text("[]\n")
        shutil.copyfile(REPO / "server/mall.py", self.root / "mall.py")
        self.drop = self.base / "downloads"
        self.drop.mkdir()
        self.server = None
        self.url = None
        self.addCleanup(self.stop)

    def stop(self):
        if self.server is not None:
            self.server.terminate()
            self.server.communicate(timeout=5)
            self.server = None

    def check_catalog(self):
        subprocess.run([sys.executable, str(self.root / "mall.py"), "--verify"],
                       capture_output=True, check=True)

    def restart(self):
        self.stop()
        self.server = subprocess.Popen(
            [sys.executable, str(self.root / "mall.py"), "--bind", "127.0.0.1",
             "--allow", "127.0.0.1/32", "--port", "0"],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
        )
        self.url = self.server.stdout.readline().split(" | ", 1)[0]
        self.assertTrue(self.url.startswith("http://127.0.0.1:"))

    def verify_http(self, name, digest, size):
        publish.http_check(name, digest, size, self.url)

    def run_with(self, selection, verify=None):
        args = publish.request([], StringIO(selection + "\n"), self.drop)
        publish.publish(self.root, *args, self.check_catalog, self.restart,
                        verify or self.verify_http)

    def test_generic_and_idempotent(self):
        source = self.drop / "Example.zip"
        source.write_bytes(b"local archive bytes")
        self.run_with(source.name)
        self.run_with(source.name)
        self.assertEqual([app["filename"] for app in json.loads(self.catalog.read_bytes())],
                         ["Example.zip"])
        self.assertEqual((self.live / source.name).read_bytes(), source.read_bytes())
        source.write_bytes(b"new version")
        with self.assertRaises(ValueError):
            self.run_with(source.name)
        self.assertEqual((self.live / source.name).read_bytes(), b"local archive bytes")

    def test_real_bundle(self):
        shutil.copyfile(REPO / "downloads" / publish.CLIENT_ZIP,
                        self.drop / publish.CLIENT_ZIP)
        self.run_with(publish.CLIENT_ZIP)
        entry, = json.loads(self.catalog.read_bytes())
        self.assertEqual(entry["category"], "Mall Tools")
        self.assertEqual(entry["sha256"], publish.CLIENT_SHA)
        self.assertTrue((self.live / publish.CLIENT_EXE).read_bytes().startswith(b"MZ"))

    def test_failed_http_restores_catalog_and_file(self):
        self.run_fixture()
        original = self.catalog.read_bytes()
        (self.drop / "Other.exe").write_bytes(b"example")
        def fail(*args):
            raise ValueError("simulated HTTP failure")
        with self.assertRaisesRegex(ValueError, "simulated HTTP failure"):
            self.run_with("Other.exe", fail)
        self.assertEqual(self.catalog.read_bytes(), original)
        self.assertFalse((self.live / "Other.exe").exists())

    def run_fixture(self):
        (self.drop / "Existing.exe").write_bytes(b"original")
        self.run_with("Existing.exe")

    def test_reject_path_and_symlink(self):
        with self.assertRaises(SystemExit):
            self.run_with("../outside.exe")
        outside = self.base / "outside.exe"
        outside.write_bytes(b"private")
        (self.drop / "Link.exe").symlink_to(outside)
        with self.assertRaises(OSError):
            self.run_with("Link.exe")
        self.assertEqual(self.catalog.read_text(), "[]\n")


if __name__ == "__main__":
    unittest.main()
