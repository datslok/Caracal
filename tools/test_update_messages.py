"""Tests of tools/update_messages.py: python -I -B tools/test_update_messages.py"""

import contextlib
import io
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))

import progress_lines  # noqa: E402
import run  # noqa: E402
import update_messages  # noqa: E402
from update_messages import copy_actual_messages  # noqa: E402


class CopyActualMessagesTest(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.actual = Path(self.folder.name) / "actual"
        self.expected = Path(self.folder.name) / "expected"
        (self.expected / "check").mkdir(parents=True)

    def tearDown(self):
        self.folder.cleanup()

    def write(self, path, text):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(text.encode("utf-8"))

    def test_a_differing_file_is_copied_and_named(self):
        self.write(self.expected / "check" / "fail_x.car", "prnt\n")
        self.write(self.actual / "check" / "fail_x.car", "# message at 1: unknown-name: x (4)\nprnt\n")
        self.assertEqual(copy_actual_messages(self.actual, self.expected), ["check/fail_x.car"])
        self.assertEqual((self.expected / "check" / "fail_x.car").read_bytes(),
                         b"# message at 1: unknown-name: x (4)\nprnt\n")

    def test_an_equal_file_is_not_named(self):
        self.write(self.expected / "check" / "fail_x.car", "same\n")
        self.write(self.actual / "check" / "fail_x.car", "same\n")
        self.assertEqual(copy_actual_messages(self.actual, self.expected), [])

    def test_a_file_whose_test_is_gone_is_left_alone(self):
        self.write(self.actual / "check" / "fail_gone.car", "x\n")
        self.assertEqual(copy_actual_messages(self.actual, self.expected), [])
        self.assertFalse((self.expected / "check" / "fail_gone.car").exists())

    def test_nothing_written_means_nothing_to_copy(self):
        self.assertEqual(copy_actual_messages(self.actual, self.expected), [])

    def test_files_are_named_sorted(self):
        for name in ["parse/fail_b.car", "check/fail_a.car", "lex/fail_c.car"]:
            self.write(self.expected / name, "old\n")
            self.write(self.actual / name, "new\n")
        self.assertEqual(copy_actual_messages(self.actual, self.expected),
                         ["check/fail_a.car", "lex/fail_c.car", "parse/fail_b.car"])


class WindowTest(unittest.TestCase):
    # The build's own lines reach the window; then the comparing is told, or the bar would stand at the last file built.
    def test_the_comparing_is_told_after_the_build(self):
        kept = []

        def finished(command, _, keep_output=False):
            kept.append(keep_output)
            return subprocess.CompletedProcess(command, 0, stdout="")

        printed = io.StringIO()
        with (tempfile.TemporaryDirectory() as folder, contextlib.chdir(folder),
              mock.patch.object(sys, "argv", ["update_messages.py"]),
              mock.patch.object(update_messages.tests_program, "run", finished),
              mock.patch.dict("os.environ", {progress_lines.TOLD_VARIABLE: "1"}), contextlib.redirect_stdout(printed)):
            Path("build", "debug").mkdir(parents=True)
            self.assertEqual(update_messages.main(), 0)
        self.assertEqual(kept, [False, True])
        told = [message for message in map(run.message_in, printed.getvalue().splitlines()) if message]
        self.assertEqual(told, [{"done": 0, "total": 1, "step": "comparing the messages"}])


if __name__ == "__main__":
    unittest.main()
