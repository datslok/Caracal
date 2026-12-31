"""Tests of tools/docs_only.py: python -I -B tools/test_docs_only.py"""

import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import docs_only  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent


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


class OnlyExamplesTest(unittest.TestCase):
    def test_examples_alone_or_beside_docs_are_examples_only(self):
        self.assertTrue(docs_only.only_examples(["examples/planets.car"]))
        self.assertTrue(docs_only.only_examples(["README.md", "docs/BUILDLOG.md", "examples/fib.car"]))

    def test_any_other_file_needs_the_suite(self):
        for path in ["src/main.cpp", "tests/lessons_test.cpp", "tools/benchmark.py", "docs/learn/01-hello.md",
                     "benchmarks/planets.cpp", "src/examples/fib.car"]:
            self.assertFalse(docs_only.only_examples(["examples/fib.car", path]), path)

    def test_without_an_example_it_is_not(self):
        self.assertFalse(docs_only.only_examples([]))
        self.assertFalse(docs_only.only_examples(["README.md"]))


# A test that reads the examples and isn't listed would be left out of the short run, and nobody would notice.
class ExampleReadersTest(unittest.TestCase):
    READS = re.compile(r'/\s*"examples')

    def test_every_cpp_test_reading_the_examples_is_listed(self):
        readers = []
        for path in sorted((ROOT / "tests").iterdir()):
            if path.suffix != ".h" and not path.name.endswith("_test.cpp"):
                continue  # compile_speed.cpp is run by hand
            name = f"{path.name}, outside every test"
            for line in path.read_text(encoding="utf-8").split("\n"):
                if begun := re.match(r"TEST\((\w+)\)", line):
                    name = begun[1]
                if self.READS.search(line):
                    readers.append(name)
                if line == "}":
                    name = f"{path.name}, outside every test"
        self.assertEqual(sorted(set(readers)), sorted(docs_only.EXAMPLE_TESTS))

    # A tool reading them has its own tests, test_<tool>.py.
    def test_every_tool_reading_the_examples_has_its_tests_listed(self):
        readers = [path.name for path in sorted((ROOT / "tools").rglob("*.py"))
                   if self.READS.search(path.read_text(encoding="utf-8"))]
        self.assertTrue(readers)
        for reader in readers:
            self.assertIn(f"tools/test_{reader.removeprefix('test_')}", docs_only.EXAMPLE_SCRIPTS)
        for script in docs_only.EXAMPLE_SCRIPTS:
            self.assertTrue((ROOT / script).is_file(), script)


class NamedTestsTest(unittest.TestCase):
    # How to run says nothing about which tests: the laptop's runs always give a --timeout.
    def test_options_name_none(self):
        for arguments in ["", "--timeout 30", "--at-once 4", "--times", "--no-bar",
                          "--times --timeout 30 --no-bar --at-once 4"]:
            self.assertEqual(docs_only.named_tests(arguments), [], arguments)

    def test_words_name_tests(self):
        for arguments in ["list window", "--timeout 30 list window", "list --times window --at-once 4"]:
            self.assertEqual(docs_only.named_tests(arguments), ["list", "window"], arguments)

    # tests.exe refuses these, so they must reach it.
    def test_what_is_no_option_is_left(self):
        for arguments in ["--tmes", "--timeout", "--timeout window", "--at-once --times"]:
            self.assertNotEqual(docs_only.named_tests(arguments), [], arguments)

    # An option added to tests.exe alone would count as naming tests, and leave the random programs out unseen.
    def test_every_option_of_the_test_program_is_known(self):
        source = (ROOT / "tests" / "test.cpp").read_text(encoding="utf-8")
        every = set(re.findall(r'"(--[a-z][a-z-]*)"', source))
        numbered = set(re.findall(r'takeNumber\(words, "(--[a-z-]+)"', source))
        self.assertTrue(numbered)
        self.assertEqual(numbered, docs_only.NUMBER_OPTIONS)
        self.assertEqual(every - numbered, docs_only.PLAIN_OPTIONS)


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
