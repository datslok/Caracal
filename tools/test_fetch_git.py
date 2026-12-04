"""Tests of tools/fetch_git.py, which fetches folders of a git repository at one pinned commit, and of the pin in
tools/fetch_llvm_libc.py.

Run from the repo root: python -I tools/test_fetch_git.py (docs/architecture/runtime.md). Each test serves a small
repository from a temporary folder, so none reaches the network.
"""

import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import fetch  # noqa: E402
import fetch_git  # noqa: E402
import fetch_llvm_libc  # noqa: E402

FOLDERS = ["libc/hdr", "libc/src/__support"]

# A small LLVM: the folders asked for, a folder beside them in libc, one outside it, and a .gitattributes that would
# give Windows line endings to a checkout that let it.
SOURCE_FILES = {
    ".gitattributes": "* text=auto\n",
    "libc/LICENSE.TXT": "licence\n",
    "libc/hdr/errno_macros.h": "#define E 1\n",
    "libc/src/__support/math/pow.h": "double pow();\n",
    "libc/test/pow_test.cpp": "test\n",
    "llvm/big.cpp": "big\n",
}


def git(folder, *arguments):
    """Git in folder with a test identity, so a test never needs the user's."""
    identity = ["-c", "user.name=Test", "-c", "user.email=", "-c", "commit.gpgsign=false"]
    result = subprocess.run(["git", *identity, *arguments], cwd=folder, check=True, timeout=60, capture_output=True,
                            text=True)
    return result.stdout.strip()


class FetchGitTest(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.source = self.root / "source"
        self.source.mkdir()
        for name, text in SOURCE_FILES.items():
            path = self.source / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(text.encode("utf-8"))
        git(self.source, "init", "--quiet")
        # What GitHub allows and a local repository doesn't by default: a fetch that leaves file contents out, and
        # a fetch of a commit by its id.
        git(self.source, "config", "uploadpack.allowFilter", "true")
        git(self.source, "config", "uploadpack.allowAnySHA1InWant", "true")
        git(self.source, "add", ".")
        git(self.source, "commit", "--quiet", "-m", "A small LLVM")
        self.commit = git(self.source, "rev-parse", "HEAD")
        self.url = self.source.as_uri()
        self.target = self.root / "build" / "third_party" / "llvm-libc"

    def fetch(self, commit):
        return fetch_git.fetch_folders("LLVM libc", self.url, commit, FOLDERS, self.target)

    # The folders asked for and the files beside their parents arrive; nothing else does, and no .git is left.
    def test_fetches_only_the_folders(self):
        self.assertEqual(self.fetch(self.commit), 0)
        self.assertTrue((self.target / "libc/hdr/errno_macros.h").is_file())
        self.assertTrue((self.target / "libc/src/__support/math/pow.h").is_file())
        self.assertTrue((self.target / "libc/LICENSE.TXT").is_file())
        self.assertFalse((self.target / "libc/test").exists())
        self.assertFalse((self.target / "llvm").exists())
        self.assertFalse((self.target / ".git").exists())
        self.assertTrue(fetch.is_current(self.target, self.commit))

    # The bytes as committed, whatever the machine's git would do to line endings (Git for Windows: autocrlf).
    def test_keeps_line_endings(self):
        self.assertEqual(self.fetch(self.commit), 0)
        self.assertEqual((self.target / "libc/hdr/errno_macros.h").read_bytes(), b"#define E 1\n")

    # A commit the repository doesn't have fails the run and leaves no stamp, so the next run starts again.
    def test_refuses_unknown_commit(self):
        self.assertEqual(self.fetch("1" * 40), 1)
        self.assertFalse(fetch.is_current(self.target, "1" * 40))

    # A target already at this commit is left alone: nothing is fetched, even from a repository that's gone.
    def test_skips_current_target(self):
        self.target.mkdir(parents=True)
        fetch.write_stamp(self.target, self.commit)
        self.url = (self.root / "gone").as_uri()
        self.assertEqual(self.fetch(self.commit), 0)

    # A target left from another commit is replaced, not added to.
    def test_replaces_old_target(self):
        self.target.mkdir(parents=True)
        (self.target / "old.h").write_bytes(b"old")
        fetch.write_stamp(self.target, "2" * 40)
        self.assertEqual(self.fetch(self.commit), 0)
        self.assertFalse((self.target / "old.h").exists())


class Pin(unittest.TestCase):
    # LLVM libc is pinned: the commit a full 40-digit id, the tag naming the version.
    def test_llvm_libc_is_pinned(self):
        self.assertRegex(fetch_llvm_libc.COMMIT, re.compile("^[0-9a-f]{40}$"))
        self.assertEqual(fetch_llvm_libc.TAG, f"llvmorg-{fetch_llvm_libc.VERSION}")


if __name__ == "__main__":
    unittest.main()
