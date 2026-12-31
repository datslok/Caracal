"""Tests of tools/suite.py, and of tools/visible_tests.ps1, which calls it: python -I -B tools/test_suite.py"""

import contextlib
import io
import json
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))

import docs_only  # noqa: E402
import recorded_pass  # noqa: E402
import suite  # noqa: E402
import tests_program  # noqa: E402

# Stands in for tools/suite.py: says what it was given, and by which Python.
STAND_IN = """import json, sys
sys.stdout.reconfigure(encoding="utf-8")
print(json.dumps([sys.executable, *sys.argv[1:]]))
print(chr(0xE6), flush=True)
sys.exit(7)
"""


class SuiteTest(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.folder = self.root / "build" / "release"
        self.folder.mkdir(parents=True)
        (self.folder / "build.ninja").touch()
        self.changed = ["src/check/check.cpp"]  # needs every part
        self.nothing_new = False
        self.trees = ["tree", "tree"]  # the files' tree before the run and after; None when not all committed
        self.started = []

    # The exit code and what was printed; `failing` gives the exit code of each job that fails.
    def run_suite(self, arguments="", anyway=False, **failing):
        def run_job(command, name, folder, with_window):
            self.assertTrue(with_window)
            self.started.append(name)
            return failing.get(name.split()[0], 0)

        def docs_check(root):
            self.started.append("docs check alone")
            return failing.get("docs", 0)

        trees = iter(self.trees)
        printed = io.StringIO()
        with (mock.patch.object(recorded_pass, "clean_tree", lambda root: next(trees)),
              mock.patch.object(docs_only, "changed_files", lambda root: self.changed),
              mock.patch.object(docs_only, "nothing_new", lambda root: self.nothing_new),
              mock.patch.object(suite.run, "run_job", run_job), mock.patch.object(suite, "docs_check", docs_check),
              contextlib.redirect_stdout(printed)):
            code = suite.run_suite(self.root, "release", arguments, anyway)
        return code, printed.getvalue()

    def command(self, name, arguments=""):
        [job] = [job for job in suite.jobs_for(self.root, "release", arguments) if job.name == name]
        return job.command

    def test_a_row_for_each_job(self):
        code, printed = self.run_suite()
        self.assertEqual(code, 0)
        self.assertEqual(self.started, ["Build", "Tests", "Checks", "Random programs"])
        self.assertEqual(printed.splitlines()[-1], "Passed: Build, Tests, Checks, Random programs")

    def test_a_fresh_clone_is_configured_first(self):
        (self.folder / "build.ninja").unlink()
        self.run_suite()
        self.assertEqual(self.started[:2], ["Configure", "Build"])

    # Old programs would run otherwise.
    def test_nothing_runs_after_a_failed_build(self):
        code, printed = self.run_suite(Build=3)
        self.assertEqual((code, self.started), (3, ["Build"]))
        self.assertIn("FAILED: Build", printed)

    # One run shows every failure; the first may be far up, so the last line names them.
    def test_the_rest_still_runs_after_a_failed_test(self):
        code, printed = self.run_suite(Tests=5, Random=1)
        self.assertEqual(code, 5)
        self.assertEqual(self.started, ["Build", "Tests", "Checks", "Random programs"])
        self.assertEqual(printed.splitlines()[-1], "FAILED: Tests, Random programs")

    # How to run them names no tests: the laptop's runs always give a --timeout.
    def test_random_programs_run_unless_tests_are_named(self):
        for arguments, run in [("", True), ("--timeout 30", True), ("--times --at-once 4 --no-bar", True),
                               ("list --timeout 30", False)]:
            self.started.clear()
            self.run_suite(arguments)
            self.assertEqual("Random programs" in self.started, run, arguments)

    # A part left out must not read as passed: a merge waits for this line.
    def test_the_last_line_tells_a_run_of_named_tests(self):
        code, printed = self.run_suite("list --timeout 30 window")
        self.assertEqual(code, 0)
        self.assertEqual(printed.splitlines()[-1], 'Passed in part, only tests named "list window": Build, Tests, '
                                                   'Checks. Random programs: left out')

    def test_random_programs_not_needed_are_told(self):
        self.changed = ["src/driver/run.cpp"]
        code, printed = self.run_suite()
        self.assertEqual((code, self.started), (0, ["Build", "Tests", "Checks"]))
        self.assertEqual(printed.splitlines()[-1], "Passed: Build, Tests, Checks. Random programs: not needed, "
                                                   "nothing that frees memory changed")

    # Everything is built, the speed programs too, so none is left broken unseen.
    def test_the_commands(self):
        self.assertEqual(self.command("Build")[-1], "all")
        self.assertEqual(Path(self.command("Build")[2]), self.folder)
        self.assertEqual(Path(self.command("Tests")[0]), self.folder / "tests.exe")
        self.assertEqual(self.command("Tests", "--timeout 30  list")[1:], ["--timeout", "30", "list"])
        self.assertEqual(self.command("Random programs")[-2:], ["--build", "release"])

    def test_docs_alone_need_only_the_docs_check(self):
        self.changed = ["README.md"]
        self.assertEqual(self.run_suite("--timeout 30", docs=1)[0], 1)
        self.assertEqual(self.started, ["docs check alone"])
        self.started.clear()
        self.run_suite("list")
        self.assertIn("Tests", self.started)

    SHORT = ["Build", "Examples' tests", "Examples' checks"]

    def test_examples_alone_need_only_what_reads_them(self):
        self.changed = ["README.md", "examples/planets.car"]
        code, printed = self.run_suite("--timeout 30")
        self.assertEqual((code, self.started), (0, self.SHORT))
        self.assertEqual(printed.splitlines()[-1], "Passed: Build, Examples' tests, Examples' checks. Everything else: "
                                                   "not needed, only examples and docs changed")
        self.started.clear()
        self.assertEqual(self.run_suite(**{"Examples'": 1})[0], 1)
        self.started.clear()
        self.run_suite("list")
        self.assertIn("Tests", self.started)
        self.started.clear()
        self.run_suite(anyway=True)
        self.assertEqual(self.started, ["Build", "Tests", "Checks", "Random programs"])

    def test_the_short_runs_commands(self):
        build, tests, checks = suite.example_jobs(self.root, "release", "--timeout 30")
        self.assertTrue(build.needed)
        self.assertEqual(tests.command[1:], ["--timeout", "30", *docs_only.EXAMPLE_TESTS])
        self.assertEqual([Path(checks.command[-3]).name, *checks.command[-2:]],
                         ["run_checks.py", *docs_only.EXAMPLE_SCRIPTS])

    # What a merge into main asks for (docs/architecture/recorded-pass.md).
    def test_a_whole_pass_is_recorded(self):
        for self.changed in [["src/check/check.cpp"], ["src/driver/run.cpp"], ["README.md"], ["examples/fib.car"]]:
            (self.root / recorded_pass.PASSES).unlink(missing_ok=True)
            code, printed = self.run_suite("--timeout 30")
            self.assertEqual((code, recorded_pass.passed_trees(self.root)), (0, ["tree"]), self.changed)
            self.assertIn("Recorded", printed)

    def test_a_failure_or_named_tests_record_nothing(self):
        self.run_suite(Tests=1)
        self.run_suite("list")
        self.changed = ["README.md"]
        self.run_suite(docs=1)
        self.changed = ["examples/fib.car"]
        self.run_suite(**{"Examples'": 1})
        self.assertEqual(recorded_pass.passed_trees(self.root), [])

    # The run may have tested the old files, the new ones, or some of each.
    def test_files_uncommitted_or_changed_during_the_run_record_nothing(self):
        for self.trees in [[None, None], ["tree", None], [None, "tree"], ["tree", "other"]]:
            code, printed = self.run_suite()
            self.assertEqual((code, recorded_pass.passed_trees(self.root)), (0, []), self.trees)
            self.assertIn("Not recorded", printed)
            self.assertTrue(printed.splitlines()[-1].startswith("Passed: "))

    def test_anyway_runs_every_part_when_only_docs_changed(self):
        self.changed = ["README.md"]
        self.run_suite(anyway=True)
        self.assertEqual(self.started, ["Build", "Tests", "Checks", "Random programs"])

    def test_nothing_new_runs_nothing_unless_anyway(self):
        self.nothing_new = True
        code, printed = self.run_suite()
        self.assertEqual((code, self.started), (1, []))
        self.assertIn("-Anyway", printed)
        self.assertEqual(self.run_suite(anyway=True)[0], 0)
        self.assertIn("Tests", self.started)


# The command to type, with a stand-in for the suite.
class CommandTest(unittest.TestCase):
    def test_it_passes_on_what_it_is_given_and_the_exit_code(self):
        root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        (root / "tools").mkdir()
        shutil.copy(TOOLS / "visible_tests.ps1", root / "tools")
        (root / "tools" / "suite.py").write_text(STAND_IN, encoding="utf-8")
        # MSYS2's Python first on PATH, with / as tests_program writes it, is passed over.
        environment = tests_program.environment()
        for given, passed in [([], ["--build", "release", "--arguments="]),
                              (["-Build", "debug", "-Arguments", "--timeout 30 list", "-Anyway"],
                               ["--build", "debug", "--arguments=--timeout 30 list", "--anyway"])]:
            ran = subprocess.run(["powershell", "-NoProfile", "-File", str(root / "tools" / "visible_tests.ps1"), *given],
                                 capture_output=True, encoding="utf-8", timeout=60, env=environment)
            self.assertEqual(ran.returncode, 7, ran.stderr)
            words, letter = ran.stdout.splitlines()
            python, *words = json.loads(words)
            self.assertEqual(words, passed)
            self.assertEqual(letter, chr(0xE6))
            self.assertNotIn("msys64", python)


if __name__ == "__main__":
    unittest.main()
