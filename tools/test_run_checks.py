"""Tests of tools/run_checks.py: python -I tools/test_run_checks.py"""

import contextlib
import io
import sys
import tempfile
import textwrap
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_checks  # noqa: E402

# Leaves a file of its own, then waits for another script's: it ends well only if both run at once.
MEETING = """
    import pathlib, sys, time
    pathlib.Path("{mine}").touch()
    end = time.monotonic() + 10
    while not pathlib.Path("{other}").exists():
        if time.monotonic() > end:
            sys.exit("never met")
        time.sleep(0.01)
"""


class RunChecksTest(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        for check in run_checks.CHECKS:
            self.write(check, "print('checked')")

    def write(self, path, text):
        file = self.root / path
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_text(textwrap.dedent(text), encoding="utf-8")

    def run_all(self, **limits):
        printed = io.StringIO()
        with contextlib.redirect_stdout(printed):
            code = run_checks.run_scripts(self.root, run_checks.scripts_in(self.root), **limits)
        return code, printed.getvalue()

    def test_the_checks_come_first_then_every_test_by_its_path(self):
        self.write("tools/test_b.py", "")
        self.write("tools/hooks/test_c.py", "")
        self.write("tools/test_a.py", "")
        self.write("tools/helper.py", "")
        self.assertEqual(run_checks.scripts_in(self.root),
                         [*run_checks.CHECKS, "tools/hooks/test_c.py", "tools/test_a.py", "tools/test_b.py"])

    def test_every_script_passing_passes(self):
        self.write("tools/test_a.py", "print('caf\\u00e9')")
        code, printed = self.run_all()
        self.assertEqual(code, 0)
        self.assertIn("== tools/test_a.py\ncafé\n", printed)

    def test_one_failing_fails_the_run_and_the_rest_still_run(self):
        self.write("tools/test_a.py", "import sys; sys.exit('wrong')")
        self.write("tools/test_b.py", "print('later')")
        code, printed = self.run_all()
        self.assertEqual(code, 1)
        self.assertIn("== tools/test_a.py\nwrong\nFAILED tools/test_a.py, exit code 1\n", printed)
        self.assertIn("later", printed)

    def test_the_output_keeps_the_scripts_order_whichever_ends_first(self):
        self.write("tools/test_a.py", "import time; time.sleep(0.5); print('slow')")
        self.write("tools/test_b.py", "print('quick')")
        printed = self.run_all()[1]
        self.assertLess(printed.index("slow"), printed.index("quick"))

    def test_scripts_run_at_once(self):
        self.write("tools/test_a.py", MEETING.format(mine="a", other="b"))
        self.write("tools/test_b.py", MEETING.format(mine="b", other="a"))
        code, printed = self.run_all()
        self.assertEqual(code, 0, printed)

    def test_a_script_that_hangs_is_stopped_and_fails(self):
        self.write("tools/test_a.py", "import time; print('begun', flush=True); time.sleep(60)")
        code, printed = self.run_all(seconds=1)
        self.assertEqual(code, 1)
        self.assertIn("begun\nTIMED OUT tools/test_a.py after 1 s\n", printed)


if __name__ == "__main__":
    unittest.main()
