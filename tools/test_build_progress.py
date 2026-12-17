"""Tests of tools/build_progress.py: python -I tools/test_build_progress.py"""

import re
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_progress  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent


class BuildProgressTest(unittest.TestCase):
    def test_a_line_is_the_tests_bar_with_the_file_being_built(self):
        self.assertEqual(
            build_progress.progress_line(10, 40, "building check/windows.cpp"),
            "[#######-----------------------]  25%  10/40  building check/windows.cpp",
        )
        self.assertEqual(build_progress.progress_line(0, 3, "x"), "[------------------------------]   0%  0/3  x")

    def test_the_bar_is_as_wide_as_the_tests_one(self):
        text = (ROOT / "tests" / "progress.cpp").read_text(encoding="utf-8")
        width = int(re.search(r"constexpr int progressBarWidth = (\d+);", text).group(1))
        self.assertEqual(build_progress.BAR_WIDTH, width)

    def test_what_is_built_is_named_short(self):
        name = build_progress.what_is_built
        self.assertEqual(
            name("Building CXX object src/check/CMakeFiles/check.dir/windows.cpp.obj"), "building check/windows.cpp"
        )
        self.assertEqual(
            name("Building CXX object tests/CMakeFiles/tests.dir/window_test.cpp.obj"), "building tests/window_test.cpp"
        )
        self.assertEqual(name("Linking CXX executable tests.exe"), "linking tests.exe")
        self.assertEqual(name("Re-running CMake..."), "Re-running CMake...")

    def test_ninjas_counted_lines_go_to_the_window_and_the_rest_to_the_log(self):
        lines = [
            "ninja: Entering directory `build/release'",
            "[1/2] Building CXX object src/check/CMakeFiles/check.dir/windows.cpp.obj",
            "E:/Code/Caracal/src/check/windows.cpp:9:1: warning: unused",
            "[2/2] Linking CXX executable tests.exe",
        ]
        window, log = [], []
        build_progress.relay(lines, window.append, log.append)
        self.assertEqual(
            window,
            [
                "[###############---------------]  50%  1/2  building check/windows.cpp",
                "[##############################] 100%  2/2  linking tests.exe",
            ],
        )
        self.assertEqual(log, [lines[0], lines[2]])

    def test_a_run_gives_back_ninjas_exit_code(self):
        command = [sys.executable, "-c", "print('[1/1] Linking CXX executable a.exe'); print('FAILED: a.exe'); exit(3)"]
        window, log = [], []
        self.assertEqual(build_progress.run(command, window.append, log.append), 3)
        self.assertEqual(window, ["[##############################] 100%  1/1  linking a.exe"])
        self.assertEqual(log, ["FAILED: a.exe"])


if __name__ == "__main__":
    unittest.main()
