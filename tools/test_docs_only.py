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


class AsksForTestsTest(unittest.TestCase):
    def test_no_arguments_ask_for_none(self):
        self.assertFalse(docs_only.asks_for_tests(""))

    # How long a test may take says nothing about which: the laptop's runs always give it.
    def test_a_timeout_asks_for_none(self):
        self.assertFalse(docs_only.asks_for_tests("--timeout 30"))

    def test_anything_else_does(self):
        for arguments in ["window", "--timeout 30 window", "window --timeout 30", "--times", "--timeout",
                          "--timeout window"]:
            self.assertTrue(docs_only.asks_for_tests(arguments), arguments)


# Each test gets a repo of its own: one commit on main, then a branch.
class RepoTest(unittest.TestCase):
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


class ChangedFilesTest(RepoTest):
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

    # As tools/visible_tests.ps1 asks it.
    def test_the_program_answers_by_its_exit_code(self):
        def answer(*arguments):
            return subprocess.run([sys.executable, "-I", "-B", docs_only.__file__, *arguments], cwd=self.root,
                                  timeout=30).returncode

        self.write("README.md", "two")
        self.assertEqual([answer(), answer("--asked="), answer("--asked=--timeout 30")], [0, 0, 0])
        self.assertEqual(answer("--asked=--timeout 30 window"), 1)
        self.write("code.cpp", "two")
        self.assertEqual(answer("--asked=--timeout 30"), 1)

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


# A repo whose main is pushed to a bare one standing for GitHub (the user's choice, Dec 17 2026).
class NothingNewTest(RepoTest):
    def setUp(self):
        super().setUp()
        hub = tempfile.TemporaryDirectory()
        self.addCleanup(hub.cleanup)
        subprocess.run(["git", "init", "-q", "--bare", hub.name], check=True, capture_output=True, timeout=30)
        self.git("checkout", "-q", "main")
        self.git("remote", "add", "origin", hub.name)
        self.git("push", "-q", "origin", "main")

    def test_main_level_with_github_and_unchanged_has_nothing_new(self):
        self.assertTrue(docs_only.nothing_new(self.root))

    def test_a_change_not_committed_is_new(self):
        self.write("README.md", "two")
        self.assertFalse(docs_only.nothing_new(self.root))
        self.git("checkout", "-q", "README.md")
        self.write("added.cpp", "new")
        self.assertFalse(docs_only.nothing_new(self.root))

    def test_a_commit_not_pushed_is_new(self):
        self.write("README.md", "two")
        self.commit()
        self.assertFalse(docs_only.nothing_new(self.root))

    def test_another_branch_is_new_even_when_level(self):
        self.git("checkout", "-q", "feature")
        self.assertFalse(docs_only.nothing_new(self.root))

    def test_without_github_nothing_is_known(self):
        self.git("remote", "remove", "origin")
        self.assertFalse(docs_only.nothing_new(self.root))


if __name__ == "__main__":
    unittest.main()
