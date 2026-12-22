"""Tests of tools/progress_lines.py: python -I -B tools/test_progress_lines.py"""

import contextlib
import io
import sys
import unittest
from pathlib import Path
from unittest import mock

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))

import progress_lines  # noqa: E402
import run  # noqa: E402


# What a tool prints when it tells this, started by the window's starter or not.
def told(by_starter, **message):
    printed = io.StringIO()
    variables = {progress_lines.TOLD_VARIABLE: "1"} if by_starter else {}
    with mock.patch.dict("os.environ", variables), contextlib.redirect_stdout(printed):
        if not by_starter:
            progress_lines.os.environ.pop(progress_lines.TOLD_VARIABLE, None)
        progress_lines.tell(**message)
    return printed.getvalue()


class ProgressLinesTest(unittest.TestCase):
    def test_the_starter_reads_what_a_tool_tells(self):
        message = {"done": 1, "total": 3, "step": 'a "quoted" one', "note": "1 failed"}
        self.assertEqual(run.message_in(told(True, **message)), message)

    # Threads tell side by side: written in two parts, two lines could mix.
    def test_a_line_is_written_whole(self):
        written = []
        with (mock.patch.dict("os.environ", {progress_lines.TOLD_VARIABLE: "1"}),
              mock.patch.object(sys, "stdout", mock.Mock(write=written.append))):
            progress_lines.tell(done=1, total=3)
        self.assertEqual(len(written), 1)
        self.assertTrue(written[0].endswith("}\n"))

    # Run by hand, the lines would only be noise.
    def test_nothing_is_told_without_the_starter(self):
        self.assertEqual(told(False, done=1, total=3), "")

    def test_a_run_inside_another_is_not_told_to_tell(self):
        inherited = {"PATH": "x", progress_lines.TOLD_VARIABLE: "1", "NINJA_STATUS": "y"}
        self.assertEqual(progress_lines.without_starter(inherited), {"PATH": "x"})
        self.assertIn("NINJA_STATUS", inherited)

    # tests.exe writes the same lines from C++.
    def test_the_cpp_tests_use_the_same_words(self):
        source = (TOOLS.parent / "tests" / "progress.cpp").read_text(encoding="utf-8")
        for word in [progress_lines.MESSAGE_MARK, progress_lines.TOLD_VARIABLE]:
            self.assertIn(f'"{word}', source)


if __name__ == "__main__":
    unittest.main()
