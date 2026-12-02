"""Tests of tools/fetch.py, which checks and unpacks what tools/fetch_ucd.py downloads; from Ocelot's.

Run from the repo root: python -I tools/test_fetch.py (docs/architecture/unicode.md)
"""

import hashlib
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import fetch  # noqa: E402
import fetch_ucd  # noqa: E402


def make_zip(path, members):
    """A .zip at path holding {name: bytes}, names written as given, unsafe ones included. The name is set after the
    ZipInfo is made: its constructor turns backslashes into slashes on Windows, which would hide a backslash name."""
    with zipfile.ZipFile(path, "w") as archive:
        for name, data in members.items():
            info = zipfile.ZipInfo("placeholder")
            info.filename = name
            archive.writestr(info, data)


# Each test works two folders deep in a temporary folder of its own, so a name escaping the target lands where the
# test can see it, and is deleted with the rest.
class FetchTest(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.folder = self.root / "build" / "third_party"
        self.folder.mkdir(parents=True)
        self.target = self.folder / "UCD"


class Checksum(FetchTest):
    # The right SHA-256 passes; any other is refused before anything is unpacked.
    def test_checksum(self):
        archive = self.folder / "UCD.zip"
        archive.write_bytes(b"some bytes")
        fetch.check_sha256(archive, hashlib.sha256(b"some bytes").hexdigest())
        with self.assertRaises(fetch.FetchError):
            fetch.check_sha256(archive, "0" * 64)

    # The UCD is pinned: a version, a 64-digit checksum and the URL of that version.
    def test_the_ucd_is_pinned(self):
        self.assertEqual(len(fetch_ucd.SHA256), 64)
        self.assertIn(fetch_ucd.VERSION, fetch_ucd.URL)


class UnpackZip(FetchTest):
    def setUp(self):
        super().setUp()
        self.archive = self.folder / "UCD.zip"

    # The UCD's zip has no top folder: its files land in the target as they are, with the stamp.
    def test_unpacks_into_target(self):
        make_zip(self.archive, {"UnicodeData.txt": b"x", "extracted/DerivedCombiningClass.txt": b"y"})
        fetch.unpack_zip(self.archive, self.target, "18.0.0")
        self.assertEqual((self.target / "extracted/DerivedCombiningClass.txt").read_bytes(), b"y")
        self.assertTrue(fetch.is_current(self.target, "18.0.0"))
        self.assertFalse(fetch.is_current(self.target, "18.0.1"))

    # Up a folder, an absolute path, a drive: each refused before anything is written.
    def test_refuses_escaping_names(self):
        for name in ("../escaped.txt", "a/../../escaped.txt", "/escaped.txt", "C:/escaped.txt", "..\\escaped.txt"):
            make_zip(self.archive, {"UnicodeData.txt": b"x", name: b"y"})
            with self.assertRaises(fetch.FetchError, msg=name):
                fetch.unpack_zip(self.archive, self.target, "18.0.0")
            self.assertFalse(self.target.exists(), name)
        self.assertEqual(list(self.root.rglob("escaped.txt")), [])

    # A target left from an earlier version is replaced, not added to.
    def test_replaces_old_target(self):
        self.target.mkdir()
        (self.target / "Old.txt").write_bytes(b"old")
        make_zip(self.archive, {"UnicodeData.txt": b"x"})
        fetch.unpack_zip(self.archive, self.target, "18.0.0")
        self.assertEqual(sorted(path.name for path in self.target.iterdir()), sorted([fetch.STAMP, "UnicodeData.txt"]))


class Fetch(FetchTest):
    """fetch.fetch with a fake download that serves {url: bytes}, so no test reaches the network."""

    def serve(self, pages):
        def download(url, path):
            Path(path).write_bytes(pages[url])
        return download

    def zipped(self, members):
        archive = self.root / "made.zip"
        make_zip(archive, members)
        return archive.read_bytes()

    # Downloaded, checked, unpacked with its stamp, and the archive deleted.
    def test_fetches_into_target(self):
        data = self.zipped({"UnicodeData.txt": b"x"})
        sha256 = hashlib.sha256(data).hexdigest()
        result = fetch.fetch("UCD", "18.0.0", "https://x/UCD.zip", sha256, self.target, self.serve(
            {"https://x/UCD.zip": data}))
        self.assertEqual(result, 0)
        self.assertEqual((self.target / "UnicodeData.txt").read_bytes(), b"x")
        self.assertTrue(fetch.is_current(self.target, "18.0.0"))
        self.assertFalse((self.folder / "UCD.zip").exists())

    # A wrong checksum fails the run and leaves no stamp, so the next run starts again.
    def test_refuses_wrong_checksum(self):
        data = self.zipped({"UnicodeData.txt": b"x"})
        result = fetch.fetch("UCD", "18.0.0", "https://x/UCD.zip", "0" * 64, self.target, self.serve(
            {"https://x/UCD.zip": data}))
        self.assertEqual(result, 1)
        self.assertFalse(fetch.is_current(self.target, "18.0.0"))

    # A target already at this version is left alone: nothing is downloaded.
    def test_skips_current_target(self):
        self.target.mkdir()
        fetch.write_stamp(self.target, "18.0.0")
        result = fetch.fetch("UCD", "18.0.0", "https://x/UCD.zip", "0" * 64, self.target, self.serve({}))
        self.assertEqual(result, 0)


if __name__ == "__main__":
    unittest.main()
