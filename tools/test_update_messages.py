"""Tests of tools/update_messages.py: python -I -B tools/test_update_messages.py"""

import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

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


if __name__ == "__main__":
    unittest.main()
