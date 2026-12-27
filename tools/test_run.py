"""Tests of tools/run.py, the starter and the window of background work.

Run from the repo root: python -I -B tools/test_run.py (docs/architecture/progress-window.md)
"""

import contextlib
import ctypes
import io
import json
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from ctypes import wintypes
from pathlib import Path
from unittest import mock

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))

import progress_lines  # noqa: E402
import run  # noqa: E402

# How long a test waits for something that comes at once on a quiet computer.
PATIENCE_SECONDS = 30


# A job's status as the starter writes it, with what a test changes.
def status(**changes):
    base = {"name": "Tests", "started": 100.0, "ended": None, "code": None, "steps_done": 0, "steps_total": 0,
            "running": [], "note": "", "expected_done": 0.0, "expected_total": 0.0, "lanes": 1, "paced_from": 100.0,
            "log": "runs/tests.log", "beat": 100.0}
    return {**base, **changes}


# A step running, as a status holds it.
def running(step="", expected=0.0, started=100.0):
    return {"step": step, "expected": expected, "started": started}


# The starter's side: messages in, expected times out.
class Weights(unittest.TestCase):
    # A step counts by its time last run; one not seen before by the mean of those that were.
    def test_steps_weigh_by_last_times(self):
        progress = run.Progress({"steps": {"a": 1.0, "b": 3.0}}, 100.0)
        progress.message({"steps": ["a", "b", "new"]}, 100.0)
        self.assertEqual(progress.fields["expected_total"], 6.0)
        progress.message({"start": "a"}, 100.0)
        progress.message({"start": "b"}, 102.0)
        self.assertEqual((progress.fields["steps_done"], progress.fields["steps_total"]), (1, 3))
        self.assertEqual(progress.fields["running"], [running("b", 3.0, 102.0)])
        self.assertEqual(progress.fields["expected_done"], 1.0)
        progress.finish(109.0)
        self.assertEqual(progress.times(0, 109.0), {"total": 9.0, "steps": {"a": 2.0, "b": 7.0}})

    # Steps side by side: a start ends only the step before it in its own lane, and "end" a lane's last.
    def test_steps_in_lanes(self):
        progress = run.Progress({"steps": {"a": 1.0, "b": 4.0, "c": 2.0}}, 100.0)
        progress.message({"steps": ["a", "b", "c"]}, 100.0)
        progress.message({"start": "b", "lane": 0}, 100.0)
        progress.message({"start": "a", "lane": 1}, 100.0)
        progress.message({"start": "c", "lane": 1}, 103.0)
        self.assertEqual((progress.fields["steps_done"], progress.fields["expected_done"]), (1, 1.0))
        self.assertEqual(progress.fields["lanes"], 2)
        self.assertEqual(progress.fields["running"], [running("b", 4.0, 100.0), running("c", 2.0, 103.0)])
        progress.message({"end": 1}, 104.0)
        self.assertEqual((progress.fields["steps_done"], progress.fields["running"]), (2, [running("b", 4.0, 100.0)]))
        self.assertEqual(progress.times(1, 105.0)["steps"], {"a": 3.0, "b": 4.0, "c": 1.0})
        progress.finish(106.0)
        self.assertEqual(progress.times(0, 106.0)["steps"], {"a": 3.0, "b": 6.0, "c": 1.0})

    def test_nothing_known_weighs_the_same(self):
        progress = run.Progress({}, 100.0)
        progress.message({"steps": ["a", "b"]}, 100.0)
        self.assertEqual(progress.fields["expected_total"], 2.0)

    # A count alone is its own weight.
    def test_counts(self):
        progress = run.Progress({}, 100.0)
        progress.message({"done": 3, "total": 12, "step": "lexer.cpp"}, 101.0)
        self.assertEqual((progress.fields["expected_done"], progress.fields["expected_total"]), (3, 12))
        self.assertEqual((progress.fields["steps_done"], progress.fields["steps_total"]), (3, 12))
        self.assertEqual([step["step"] for step in progress.fields["running"]], ["lexer.cpp"])

    # Ninja weighs its steps itself: its share fills the bar, its count is only shown. A share it can't tell is the
    # count's.
    def test_ninjas_share(self):
        progress = run.Progress({}, 100.0)
        progress.message({"done": 1, "total": 4, "percent": " 75%", "step": "x"}, 103.0)
        self.assertEqual((progress.fields["expected_done"], progress.fields["expected_total"]), (75, 100))
        self.assertEqual((progress.fields["steps_done"], progress.fields["steps_total"]), (1, 4))
        progress.message({"done": 2, "total": 4, "percent": "  ?%", "step": "x"}, 104.0)
        self.assertEqual((progress.fields["expected_done"], progress.fields["expected_total"]), (2, 4))

    # A command in parts (CMake run again, then the build) starts the bar over at each: the pace is the new part's own,
    # not slowed by the time before it.
    def test_each_part_has_its_own_pace(self):
        progress = run.Progress({}, 100.0)
        self.assertEqual(progress.fields["paced_from"], 100.0)
        progress.message({"done": 1, "total": 2}, 110.0)
        progress.message({"done": 2, "total": 2}, 120.0)
        self.assertEqual(progress.fields["paced_from"], 100.0)
        progress.message({"done": 1, "total": 50}, 121.0)
        self.assertEqual(progress.fields["paced_from"], 120.0)
        progress.message({"steps": ["a", "b"]}, 150.0)
        self.assertEqual(progress.fields["paced_from"], 150.0)

    # With no steps the whole run is one, as long as last time.
    def test_no_steps_uses_the_last_total(self):
        self.assertEqual(run.Progress({"total": 40.0}, 100.0).fields["running"], [running("", 40.0, 100.0)])

    # A failed run ended early: its total says nothing, its finished steps do, and the others keep their times.
    def test_a_failed_run_keeps_the_total(self):
        progress = run.Progress({"total": 9.0, "steps": {"a": 1.0, "b": 8.0}}, 100.0)
        progress.message({"steps": ["a", "b"]}, 100.0)
        progress.message({"start": "a"}, 100.0)
        progress.finish(102.0)
        self.assertEqual(progress.times(1, 102.0), {"total": 9.0, "steps": {"a": 2.0, "b": 8.0}})

    # Text after the object names the step, its folders left out: Ninja puts what it builds there.
    def test_text_after_the_object_is_the_step(self):
        built = '##progress {"done": 1} Building CXX object src/lex/CMakeFiles/lex.dir/lexer.cpp.obj\n'
        self.assertEqual(run.message_in(built), {"done": 1, "step": "Building CXX object lexer.cpp.obj"})
        linked = '##progress {"done": 1} Linking CXX executable C:\\Code\\build\\tests.exe\n'
        self.assertEqual(run.message_in(linked)["step"], "Linking CXX executable tests.exe")

    # A line that looks like a message but is not one is ordinary output.
    def test_messages_are_told_from_output(self):
        self.assertEqual(run.message_in('##progress {"start": "a"}\n'), {"start": "a"})
        for line in ["##progress nonsense", "##progress 3", "a ##progress {}", "plain"]:
            self.assertIsNone(run.message_in(line), line)


# The window's side: a status to a row of text.
class Rows(unittest.TestCase):
    # The running step fills its part of the bar as it goes, never more than its part.
    def test_share(self):
        job = status(expected_done=2.0, expected_total=10.0, running=[running("a", 3.0, 110.0)])
        self.assertAlmostEqual(run.share(job, 111.5), 0.35)
        self.assertAlmostEqual(run.share(job, 999.0), 0.5)
        both = {**job, "running": [running("a", 3.0, 110.0), running("b", 2.0, 111.0)]}
        self.assertAlmostEqual(run.share(both, 112.0), 0.5)
        self.assertIsNone(run.share(status(), 110.0))

    # A run not over never shows as full.
    def test_share_stays_below_one(self):
        self.assertEqual(run.share(status(expected_total=10.0, running=[running("a", 10.0)]), 500.0), 0.99)

    # elapsed (1 - p) / p: at half after 20 s, 20 s more.
    def test_time_left(self):
        half = status(expected_done=5.0, expected_total=10.0)
        self.assertEqual(run.time_left(half, 120.0), "0:20 left")
        self.assertEqual(run.time_left({**half, "paced_from": 110.0}, 120.0), "0:10 left")
        self.assertEqual(run.time_left(status(expected_done=0.1, expected_total=10.0), 120.0), "")
        past = status(expected_total=10.0, running=[running("a", 10.0)])
        self.assertEqual(run.time_left(past, 130.0), "longer than last time")

    # Side by side, the end waits for the longest step: at 90 of 100 s of work after 10 s the pace alone says 1 s, but a
    # step that takes 12 s more is running. Nearly all done, it is still no "longer than last time".
    def test_time_left_waits_for_the_longest(self):
        steps = [running("a", 22.0), running("b", 0.5)]
        job = status(expected_done=80.0, expected_total=102.0, lanes=4, running=steps)
        self.assertEqual(run.time_left(job, 110.0), "0:12 left")
        self.assertEqual(run.time_left({**job, "expected_done": 2000.0, "expected_total": 2022.0}, 110.0), "0:12 left")
        self.assertEqual(run.time_left(job, 130.0), "longer than last time")

    def test_running_rows(self):
        steps = [running("commas"), running("dashes")]
        job = status(expected_done=5.0, expected_total=10.0, steps_done=29, steps_total=40, running=steps,
                     note="2 missed", beat=120.0)
        row = run.row(job, 120.0, 200)
        bar = "[" + "#" * 15 + "-" * 15 + "]"
        for part in ["Tests", bar, "50%", "29/40", "0:20 left", "2 missed", "commas, dashes"]:
            self.assertIn(part, row)
        self.assertIn("running 0:20", run.row(status(beat=120.0), 120.0, 200))

    def test_ended_rows(self):
        self.assertIn("done in 1:05", run.row(status(ended=165.0, code=0), 170.0, 200))
        failed = run.row(status(ended=148.0, code=3, note="1 failed"), 170.0, 200)
        for part in ["FAILED", "0:48", "exit code 3", "1 failed", "runs/tests.log"]:
            self.assertIn(part, failed)

    # A job whose starter was killed stops beating, and says so instead of standing at its last share.
    def test_a_killed_job_says_so(self):
        self.assertIn("STOPPED", run.row(status(beat=120.0), 130.0, 200))
        self.assertNotIn("STOPPED", run.row(status(beat=120.0), 123.0, 200))

    def test_rows_fit_the_window(self):
        self.assertEqual(len(run.row(status(ended=148.0, code=3, note="x" * 300), 170.0, 80)), 79)

    # Jobs running or ended while the window is open show, oldest first; those from before do not.
    def test_which_show(self):
        old = status(name="old", ended=90.0, code=0, beat=90.0)
        killed_before = status(name="killed", beat=50.0)
        late = status(name="late", started=130.0, beat=140.0)
        early = status(name="early", started=99.0, ended=139.0, code=0, beat=139.0)
        shown = run.showing([late, old, killed_before, early], opened=120.0)
        self.assertEqual([job["name"] for job in shown], ["early", "late"])

    # The window stays while a job runs, 5 s after the last one ended, 30 s when one failed or was killed.
    def test_closing(self):
        self.assertFalse(run.is_over([status(beat=500.0)], 500.0, opened=100.0))
        good = status(ended=200.0, code=0, beat=200.0)
        self.assertFalse(run.is_over([good], 204.0, opened=100.0))
        self.assertTrue(run.is_over([good], 206.0, opened=100.0))
        bad = status(ended=200.0, code=1, beat=200.0)
        self.assertFalse(run.is_over([bad], 229.0, opened=100.0))
        self.assertTrue(run.is_over([bad], 231.0, opened=100.0))
        self.assertTrue(run.is_over([], 106.0, opened=100.0))


# The starter run whole, in a folder of its own, with no window.
class Starter(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)

    def command(self, *words):
        return [sys.executable, "-I", str(TOOLS / "run.py"), "--folder", str(self.folder), "--no-window", *words]

    # Runs Python code as a job.
    def start(self, code, name="Some job"):
        command = self.command("--name", name, "--", sys.executable, "-I", "-X", "utf8", "-c", code)
        return subprocess.run(command, capture_output=True, encoding="utf-8", timeout=60)

    def job(self):
        [file] = self.folder.glob("*.status.json")
        return json.loads(file.read_text(encoding="utf-8"))

    # Output passes through and into the log, messages into the status, the exit code out.
    def test_a_job(self):
        hello = chr(0xE6) + " hello"
        ran = self.start("import sys\n"
                         "print('##progress {\"steps\": [\"a\", \"b\"]}')\n"
                         "print('##progress {\"start\": \"a\"}')\n"
                         "print(chr(0xE6) + ' hello', flush=True)\n"
                         "print('to err', file=sys.stderr)\n"
                         "print('##progress {\"start\": \"b\"}')\n"
                         "print('##progress {\"note\": \"1 missed\"}')\n"
                         "sys.exit(3)")
        self.assertEqual(ran.returncode, 3)
        self.assertIn(hello, ran.stdout)
        self.assertIn("to err", ran.stdout)
        self.assertNotIn("##progress", ran.stdout)
        job = self.job()
        self.assertEqual((job["name"], job["code"], job["steps_total"], job["note"]), ("Some job", 3, 2, "1 missed"))
        self.assertIsNotNone(job["ended"])
        self.assertEqual(Path(job["log"]).read_text(encoding="utf-8").splitlines()[0], hello)

    # The command's processes, and theirs, run below normal priority (0x4000), so a call or a game keeps the CPU.
    def test_low_priority(self):
        child = "import ctypes; print(hex(ctypes.windll.kernel32.GetPriorityClass(ctypes.c_void_p(-1))))"
        code = f"import subprocess, sys; subprocess.run([sys.executable, '-I', '-c', {child!r}])"
        self.assertIn("0x4000", self.start(code).stdout)

    # Ninja started by the command, however deep, tells its steps.
    def test_ninja_is_told_how_to_count(self):
        self.start("import os\n"
                   "said = os.environ['NINJA_STATUS'].replace('%f', '3').replace('%t', '4').replace('%P', ' 60%')\n"
                   "print(said + 'Building a/b.o')")
        job = self.job()
        self.assertEqual((job["steps_done"], job["steps_total"]), (3, 4))
        self.assertEqual((job["expected_done"], job["expected_total"]), (60, 100))

    # What the command starts knows, however deep, that a window reads its lines.
    def test_a_command_is_told_to_tell(self):
        ran = self.start(f"import os; print(os.environ[{progress_lines.TOLD_VARIABLE!r}])")
        self.assertEqual(ran.stdout.strip(), "1")

    # A thousand quick tests tell two thousand lines: the status is written no more often than the window reads it.
    def test_many_messages_write_the_status_seldom(self):
        code = "for i in range(2000): print('##progress {\"done\": %d, \"total\": 2000}' % i)"
        with (mock.patch.object(run, "write_whole", wraps=run.write_whole) as written,
              mock.patch.object(run, "REDRAW_SECONDS", 1000.0), contextlib.redirect_stdout(io.StringIO())):
            run.run_job([sys.executable, "-I", "-c", code], "many", self.folder, False)
        self.assertLess(written.call_count, 100)
        self.assertEqual(self.job()["steps_done"], 1999)

    # A job over within a few seconds opens no window; a longer one does, once.
    def test_the_window_waits(self):
        opened = []
        with mock.patch.object(run, "open_window", opened.append), contextlib.redirect_stdout(io.StringIO()):
            with mock.patch.object(run, "OPENS_AFTER_SECONDS", 1000.0):
                run.run_job([sys.executable, "-I", "-c", "pass"], "short", self.folder, True)
            waiting = [thread for thread in threading.enumerate()
                       if isinstance(thread, threading.Timer) and not thread.finished.is_set()]
            self.assertEqual((opened, waiting), ([], []))
            with mock.patch.object(run, "OPENS_AFTER_SECONDS", 0.0):
                run.run_job([sys.executable, "-I", "-c", "import time; time.sleep(1)"], "long", self.folder, True)
            self.assertEqual(opened, [self.folder])

    # The second run knows how long the first took.
    def test_times_are_kept(self):
        self.start("print(1)")
        self.assertGreater(json.loads((self.folder / "some-job.times.json").read_text())["total"], 0)
        for file in self.folder.glob("*.status.json"):
            file.unlink()
        self.start("print(1)")
        self.assertGreater(self.job()["expected_total"], 0)

    # build/tests.exe: Windows itself finds no program by a relative path with forward slashes.
    def test_a_program_by_its_relative_path(self):
        (self.folder / "sub").mkdir()
        whoami = Path(os.environ["SystemRoot"]) / "System32" / "whoami.exe"
        shutil.copy(whoami, self.folder / "sub" / "program.exe")
        relative = "/".join(["sub", "program.exe"])
        ran = subprocess.run(self.command("--", relative), cwd=self.folder, capture_output=True, text=True, timeout=60)
        self.assertEqual(ran.returncode, 0, ran.stdout)

    def test_a_command_that_does_not_exist(self):
        ran = subprocess.run(self.command("--", "no-such-program"), capture_output=True, text=True, timeout=60)
        self.assertEqual(ran.returncode, 127)
        self.assertIn("no-such-program", ran.stdout)
        self.assertEqual(self.job()["code"], 127)

    # The hooks find the command after "--", so without one nothing runs.
    def test_the_command_comes_after_dashes(self):
        for words in [("--name", "x", "whoami"), ("--name", "x", "--")]:
            ran = subprocess.run(self.command(*words), capture_output=True, text=True, timeout=60)
            self.assertEqual(ran.returncode, 2, words)
            self.assertEqual(list(self.folder.glob("*.log")), [], words)

    # With no --name the row is called what the hooks would call it (run_names.py); --name wins.
    def test_a_job_names_itself(self):
        plants = self.folder / "plant.py"
        plants.write_text("pass", encoding="utf-8")
        for words, name in [([], "Planted bugs"), (["--name", "Mine"], "Mine")]:
            command = self.command(*words, "--", sys.executable, "-I", str(plants))
            subprocess.run(command, capture_output=True, timeout=60)
            self.assertEqual(self.job()["name"], name)
            for file in self.folder.glob("*.status.json"):
                file.unlink()

    # Ninja told to be quiet tells no count, so its bar would say nothing: refused before anything starts.
    def test_a_quiet_build_is_refused(self):
        command = self.command("--name", "Build", "--", "ninja", "--quiet", "-C", "no-such-folder")
        ran = subprocess.run(command, capture_output=True, text=True, timeout=60)
        self.assertEqual(ran.returncode, 2)
        self.assertIn("--quiet", ran.stderr)
        self.assertEqual(list(self.folder.glob("*.log")), [])

    # While it runs the status beats, so the window can tell it from a killed one.
    def test_a_quiet_job_beats(self):
        starter = subprocess.Popen(self.command("--", sys.executable, "-c", "import time; time.sleep(60)"),
                                   stdout=subprocess.DEVNULL)
        self.addCleanup(starter.wait)
        self.addCleanup(starter.kill)
        self.wait_for(lambda: self.beaten_for() > 0.9)
        self.assertIsNone(self.job()["ended"])

    # How long after its start the job last beat; 0 before its status is there.
    def beaten_for(self):
        for file in self.folder.glob("*.status.json"):
            job = run.read_json(file)
            if job is not None:
                return job["beat"] - job["started"]
        return 0.0

    def wait_for(self, happened):
        gives_up = time.monotonic() + PATIENCE_SECONDS
        while not happened():
            self.assertLess(time.monotonic(), gives_up, "waited too long")
            time.sleep(0.05)

    # A starter that is killed takes its command with it: a build left running would keep the memory (rule 11).
    def test_a_killed_starter_leaves_nothing_running(self):
        code = "import os, time; print(os.getpid(), flush=True); time.sleep(60)"
        starter = subprocess.Popen(self.command("--", sys.executable, "-I", "-c", code), stdout=subprocess.PIPE,
                                   text=True)
        self.addCleanup(starter.stdout.close)
        child = int(starter.stdout.readline())
        kernel = ctypes.WinDLL("kernel32")
        kernel.OpenProcess.restype = wintypes.HANDLE
        may_wait_and_end = 0x100000 | 0x1
        process = wintypes.HANDLE(kernel.OpenProcess(may_wait_and_end, False, child))
        self.addCleanup(kernel.CloseHandle, process)
        self.addCleanup(kernel.TerminateProcess, process, 1)
        starter.kill()
        starter.wait()
        ended = 0
        self.assertEqual(kernel.WaitForSingleObject(process, 10000), ended)

    # Only one window holds the folder's lock.
    def test_one_window(self):
        first = run.take_window_lock(self.folder)
        self.assertIsNotNone(first)
        self.assertIsNone(run.take_window_lock(self.folder))
        first.close()
        second = run.take_window_lock(self.folder)
        self.assertIsNotNone(second)
        second.close()


if __name__ == "__main__":
    unittest.main(verbosity=1)
