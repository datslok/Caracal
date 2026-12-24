"""Tests of tools/tests_program.py: python -I -B tools/test_tests_program.py"""

import os
import sys
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))

import progress_lines  # noqa: E402
import tests_program  # noqa: E402


class TestsProgramTest(unittest.TestCase):
    # Windows won't start a relative path with /, which MSYS2's Python writes (docs/MISTAKES_FIXED.md).
    def test_the_program_is_named_by_its_absolute_path(self):
        command = tests_program.tests_command(Path("."), "debug", ["word"])
        self.assertTrue(os.path.isabs(command[0]), command[0])
        self.assertEqual(Path(command[0]), Path.cwd() / "build" / "debug" / "tests.exe")
        self.assertEqual(command[1:], ["word"])

    def test_ninja_is_named_by_its_absolute_path(self):
        command = tests_program.build_command(Path("."), "debug")
        self.assertTrue(os.path.isabs(command[0]), command[0])

    def test_ninja_builds_the_programs_named_or_the_tests(self):
        self.assertEqual(tests_program.build_command(Path("."), "debug")[3:], ["tests.exe"])
        self.assertEqual(tests_program.build_command(Path("."), "debug", "tests.exe", "caracal.exe")[3:],
                         ["tests.exe", "caracal.exe"])

    def test_a_run_past_its_timeout_is_stopped(self):
        self.assertIsNone(tests_program.run([sys.executable, "-c", "import time; time.sleep(30)"], 0.5))

    # Kept output is read by the tool, where the window's lines would be noise; output let through reaches the window.
    def test_only_output_let_through_tells_the_window(self):
        variable = progress_lines.TOLD_VARIABLE
        code = f"import os, sys; sys.exit({variable!r} in os.environ)"
        with mock.patch.dict("os.environ", {variable: "1"}):
            for keep, told in [(True, 0), (False, 1)]:
                ran = tests_program.run([sys.executable, "-I", "-c", code], 30, keep)
                self.assertEqual(ran.returncode, told, keep)


if __name__ == "__main__":
    unittest.main()
