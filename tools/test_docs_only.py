"""Tests of tools/docs_only.py: python -I -B tools/test_docs_only.py"""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import docs_only  # noqa: E402


class OnlyDocsTest(unittest.TestCase):
    def test_docs_alone_are_docs_only(self):
        self.assertTrue(docs_only.only_docs(["README.md", "docs/design/lists.md", ".claude/skills/add-test/SKILL.md"]))

    def test_any_other_file_needs_the_suite(self):
        for path in ["src/main.cpp", "tools/docs_check.py", "examples/fib.car", "CMakeLists.txt", "docs/notes.txt"]:
            self.assertFalse(docs_only.only_docs(["README.md", path]), path)

    # The C++ tests run the lessons' examples, and the compiler holds the lessons.
    def test_a_lesson_needs_the_suite(self):
        self.assertFalse(docs_only.only_docs(["README.md", "docs/learn/01-hello.md"]))

    def test_no_change_needs_the_suite(self):
        self.assertFalse(docs_only.only_docs([]))


# Each test gets a repo of its own: one commit on main, then a branch.
class ChangedFilesTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.git("init", "-q", "-b", "main")
        self.write("README.md", "one")
        self.write("code.cpp", "a file long enough for git to see that it was renamed")
        self.commit()
        self.git("checkout", "-q", "-b", "feature")

    def git(self, *arguments):
        subprocess.run(["git", "-c", "user.name=test", "-c", "user.email=",
                        "-c", "core.hooksPath=none", *arguments],
                       cwd=self.root, check=True, capture_output=True, timeout=30)

    def write(self, path, text):
        (self.root / path).write_text(text, encoding="utf-8", newline="")

    def commit(self):
        self.git("add", "-A")
        self.git("commit", "-q", "-m", "change")

    def test_every_commit_of_the_branch_counts(self):
        self.write("code.cpp", "two")
        self.commit()
        self.write("README.md", "two")
        self.commit()
        self.assertEqual(docs_only.changed_files(self.root), ["README.md", "code.cpp"])

    def test_uncommitted_and_new_files_count(self):
        self.write("README.md", "two")
        self.write("new.cpp", "new")
        self.assertEqual(docs_only.changed_files(self.root), ["README.md", "new.cpp"])

    # Code renamed to a doc is code removed.
    def test_a_renamed_file_counts_under_both_names(self):
        self.git("mv", "code.cpp", "code.md")
        self.commit()
        self.assertEqual(docs_only.changed_files(self.root), ["code.cpp", "code.md"])

    def test_what_main_gained_since_is_not_the_branchs(self):
        self.write("README.md", "two")
        self.commit()
        self.git("checkout", "-q", "main")
        self.write("code.cpp", "two")
        self.commit()
        self.git("checkout", "-q", "feature")
        self.assertEqual(docs_only.changed_files(self.root), ["README.md"])

    # On main there is no branch to compare with, so a doc being edited must not hide untested code below it.
    def test_on_main_nothing_is_known(self):
        self.git("checkout", "-q", "main")
        self.write("README.md", "two")
        self.assertEqual(docs_only.changed_files(self.root), [])

    def test_outside_a_repo_nothing_is_known(self):
        with tempfile.TemporaryDirectory() as folder:
            self.assertEqual(docs_only.changed_files(Path(folder)), [])


if __name__ == "__main__":
    unittest.main()
