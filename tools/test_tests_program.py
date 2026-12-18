"""Tests of tools/tests_program.py: python -I -B tools/test_tests_program.py"""

import os
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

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

    def test_a_run_past_its_timeout_is_stopped(self):
        self.assertIsNone(tests_program.run([sys.executable, "-c", "import time; time.sleep(30)"], 0.5))


if __name__ == "__main__":
    unittest.main()
