"""Tests of tools/plant.py: python -I -B tools/test_plant.py"""

import contextlib
import io
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))

import plant  # noqa: E402
import progress_lines  # noqa: E402
import run  # noqa: E402

PLANTS = """# a comment
file: a.cpp
tests: adds

== wrong sign
expect: adds sees a difference, not a sum
--- old
    return a + b;
--- new
    return a - b;

== another file
file: b.cpp
tests: subtracts twice
expect: nothing builds
--- old
x
--- new
"""

ORIGINAL = b"int add(int a, int b) {\n    return a + b;\n}\n"


class ParseTest(unittest.TestCase):
    def test_a_plant_takes_the_files_defaults_or_its_own(self):
        first, second = plant.parse_plants(PLANTS)
        self.assertEqual((first.name, first.file, first.tests), ("wrong sign", "a.cpp", ("adds",)))
        self.assertEqual((first.expect, second.expect), ("adds sees a difference, not a sum", "nothing builds"))
        self.assertEqual((first.old, first.new), ("    return a + b;\n", "    return a - b;\n"))
        self.assertEqual((second.file, second.tests), ("b.cpp", ("subtracts", "twice")))
        self.assertEqual((second.old, second.new), ("x\n", ""))

    def test_what_is_missing_or_unknown_is_an_error(self):
        for text in ["", "colour: red\n", "--- old\nx\n", "file: a\n== no tests\n--- old\nx\n--- new\n",
                     "tests: a\n== no file\n--- old\nx\n--- new\n", "file: a\ntests: a\n== no old\n--- new\nx\n",
                     "file: a\ntests: a\n== no new\n--- old\nx\n",
                     "file: a\ntests: a\n== no expect\n--- old\nx\n--- new\n",
                     "file: a\ntests: a\nexpect: one for all\n== it\nexpect: x\n--- old\nx\n--- new\n"]:
            with self.subTest(text=text), self.assertRaises(plant.PlantError):
                plant.parse_plants(text)


# A branch's changes as `git diff` shows them: two tests added, one removed, one kept, and a message file changed.
DIFF = """diff --git a/tests/list_test.cpp b/tests/list_test.cpp
+++ b/tests/list_test.cpp
@@ -1,3 +1,9 @@
 TEST(anOldOne) {
-TEST(aRemovedOne) {
+TEST(aNewOne) {
+TEST(anotherNewOne) {
diff --git a/tests/messages/check/fail_lists.car b/tests/messages/check/fail_lists.car
+++ b/tests/messages/check/fail_lists.car
+xs.clear(1)
"""


class AddedTestsTest(unittest.TestCase):
    def test_tests_the_branch_added_and_the_message_files_test(self):
        self.assertEqual(plant.added_tests(DIFF),
                         ["aNewOne", "anotherNewOne", "everyMessageTestFileMatchesTheCompiler"])

    def test_a_branch_adding_no_test_has_none(self):
        self.assertEqual(plant.added_tests(" TEST(anOldOne) {\n-TEST(aRemovedOne) {\n"), [])


class PlantedTest(unittest.TestCase):
    def test_whole_lines_found_once_are_swapped(self):
        self.assertEqual(plant.planted("a\nb\nc\n", "b\n", "x\n"), "a\nx\nc\n")

    def test_text_found_never_twice_or_inside_a_line_is_refused(self):
        for text in ["a\n", "b\nb\n", "ab\n", "bc\n"]:
            with self.subTest(text=text), self.assertRaises(plant.PlantError):
                plant.planted(text, "b\n", "x\n")


# Runs plants on a small repo, with a made-up build and made-up tests that read the planted file.
class RunTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.file = self.root / "a.cpp"
        self.file.write_bytes(ORIGINAL)
        self.builds = []
        self.built = []

    def build(self, *programs):
        self.builds.append(self.file.read_bytes())
        self.built.append(programs)
        return (b"broken" not in self.builds[-1], "a.cpp:2: error: broken")

    # The word "adds" notices the minus; "blind" notices nothing; any other word matches no test.
    def run_tests(self, words):
        text = self.file.read_bytes()
        if b"crash" in text:
            return 3, "LLVM ERROR"
        if words == ("adds",) and b"a - b" in text:
            return 1, "FAILED adds"
        if words == ("tools/random_programs.py",) and b"a - b" in text:
            return 1, "== exit code 101: a block freed twice\nf(1)\n\n3 of 1000 random programs failed, the first 3 shown"
        known = [("adds",), ("blind",), ("tools/random_programs.py",)]
        return (0, "") if words in known else (1, "no test matches")

    def run_plants(self, new, tests="adds", old="    return a + b;", added=()):
        text = f"file: a.cpp\ntests: {tests}\n== it\nexpect: adds fails\n--- old\n{old}\n--- new\n{new}\n"
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            code = plant.run(self.root, plant.parse_plants(text), self.build, self.run_tests, added)
        return code, output.getvalue()

    def check_restored(self):
        self.assertEqual(self.file.read_bytes(), ORIGINAL)
        self.assertFalse((self.root / plant.BACKUP).exists())

    def test_a_caught_plant_passes_and_is_undone_and_rebuilt(self):
        code, output = self.run_plants("    return a - b;")
        self.assertEqual(code, 0)
        self.assertIn("CAUGHT: it", output)
        self.assertIn("FAILED adds", output)
        self.assertIn(b"a - b", self.builds[1])
        self.assertEqual(self.builds[-1], ORIGINAL)
        self.check_restored()

    # The random programs build caracal.exe themselves, which kept the bug after the run (Dec 24 2026).
    def test_the_build_after_the_plants_makes_each_program_that_may_hold_one(self):
        for tests, built in [("adds", [(), (), ("tests.exe", "caracal.exe")]),
                             ("tools/random_programs.py", [("caracal.exe",)])]:
            with self.subTest(tests=tests):
                self.built = []
                self.run_plants("    return a - b;", tests=tests)
                self.assertEqual(self.built, built)
                self.assertEqual(self.builds[-1], ORIGINAL)

    # The window counts the plants: what comes before the first is no part of the pace, the build after the last is one.
    def test_the_window_is_told_each_plant(self):
        text = "file: a.cpp\ntests: adds\n"
        for name, new in [("seen", "    return a - b;"), ("unseen", "    return b + a;")]:
            text += f"== {name}\nexpect: adds fails\n--- old\n    return a + b;\n--- new\n{new}\n"
        output = io.StringIO()
        with mock.patch.dict("os.environ", {progress_lines.TOLD_VARIABLE: "1"}), contextlib.redirect_stdout(output):
            plant.run(self.root, plant.parse_plants(text), self.build, self.run_tests)
        told = [message for message in map(run.message_in, output.getvalue().splitlines()) if message]
        self.assertEqual([(message["done"], message["total"], message["step"], message["note"]) for message in told],
                         [(0, 3, "the tests with no bug in", ""), (0, 3, "seen", ""), (1, 3, "unseen", ""),
                          (2, 3, "the build after them", "1 not caught")])

    # What the programs failed with is shown, as a compiler that crashed fails them too.
    def test_failing_random_programs_are_a_catch(self):
        code, output = self.run_plants("    return a - b;", tests="tools/random_programs.py")
        self.assertEqual(code, 0)
        self.assertIn("CAUGHT: it", output)
        self.assertIn("== exit code 101: a block freed twice", output)
        self.assertIn("3 of 1000 random programs failed", output)

    def test_a_missed_plant_fails_the_run(self):
        code, output = self.run_plants("    return a - b;", tests="blind")
        self.assertEqual(code, 1)
        self.assertIn("MISSED: it", output)
        self.assertIn("expected: adds fails", output)
        self.check_restored()

    def test_a_plant_that_does_not_build_or_crashes_is_not_caught(self):
        for new, verdict in [("broken", "BUILD FAILED: it"), ("crash", "CRASHED: it")]:
            with self.subTest(new=new):
                code, output = self.run_plants(new)
                self.assertEqual(code, 1)
                self.assertIn(verdict, output)
                self.check_restored()

    def test_a_word_matching_no_test_stops_before_planting(self):
        code, output = self.run_plants("    return a - b;", tests="typo")
        self.assertEqual(code, 1)
        self.assertIn("no test matches", output)
        self.assertEqual(self.builds, [ORIGINAL])

    # A test the branch added that no word runs would make a plant only it catches look missed (docs/MISTAKES_FIXED.md).
    def test_a_test_the_branch_added_that_no_word_runs_stops_before_building(self):
        with self.assertRaises(plant.PlantError) as raised:
            self.run_plants("    return a - b;", added=("subtractsTwice",))
        self.assertIn("subtractsTwice", str(raised.exception))
        self.assertEqual(self.builds, [])

    def test_a_word_inside_an_added_tests_name_runs_it_whatever_its_capitals(self):
        code, _ = self.run_plants("    return a - b;", added=("theNumberAddsUp",))
        self.assertEqual(code, 0)

    def test_text_not_found_stops_before_building(self):
        with self.assertRaises(plant.PlantError):
            self.run_plants("x", old="not there")
        self.assertEqual(self.builds, [])

    def test_a_run_stopped_halfway_still_undoes_its_plant(self):
        self.run_tests = lambda words: (0, "") if self.file.read_bytes() == ORIGINAL else self.stop()
        with self.assertRaises(KeyboardInterrupt):
            self.run_plants("    return a - b;")
        self.check_restored()

    def stop(self):
        raise KeyboardInterrupt

    def test_a_killed_runs_backup_blocks_the_next_run_until_restored(self):
        backup = self.root / plant.BACKUP / "a.cpp"
        backup.parent.mkdir(parents=True)
        backup.write_bytes(ORIGINAL)
        self.file.write_bytes(b"planted\n")
        with self.assertRaisesRegex(plant.PlantError, "--restore"):
            self.run_plants("    return a - b;")
        self.assertEqual(self.file.read_bytes(), b"planted\n")
        with contextlib.redirect_stdout(io.StringIO()):
            plant.restore(self.root)
        self.check_restored()


# The real runner on a Python test: a plant of the same size, in the same second, must not be hidden by a cache.
class PythonTestTest(unittest.TestCase):
    def test_a_plant_in_a_python_tool_is_caught(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / "tool.py").write_bytes(b"def one():\n    return 1\n")
            (root / "test_tool.py").write_text(
                "import sys, unittest\n"
                "from pathlib import Path\n"
                "sys.path.insert(0, str(Path(__file__).resolve().parent))\n"
                "sys.dont_write_bytecode = False\n"
                "import tool\n"
                "class T(unittest.TestCase):\n"
                "    def test_one(self):\n"
                "        self.assertEqual(tool.one(), 1)\n"
                "unittest.main()\n", encoding="utf-8")
            text = ("file: tool.py\ntests: test_tool.py\n== two\nexpect: one() is 2\n"
                    "--- old\n    return 1\n--- new\n    return 2\n")
            output = io.StringIO()
            with contextlib.redirect_stdout(output):
                code = plant.run(root, plant.parse_plants(text), self.fail, plant.test_runner(root, "debug"))
            self.assertEqual(code, 0, output.getvalue())


if __name__ == "__main__":
    unittest.main()
