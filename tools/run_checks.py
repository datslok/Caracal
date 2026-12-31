"""Runs the docs and format checks and every Python test under tools/, several at once (docs/architecture/testing.md,
"Everything at once, in a window").

Run from the repo root: python -I tools/run.py --name Checks -- python -I -X utf8 tools/run_checks.py. Exit code 1 when any fails.
Scripts named after it run alone: ... tools/run_checks.py tools/docs_check.py
"""

import os
import queue
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

# python -I leaves the script's folder off the path.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import progress_lines  # noqa: E402

CHECKS = ["tools/docs_check.py", "tools/format_check.py"]

# As many as tests.exe runs beside each other (defaultAtOnce, tests/run_plan.h), and for its reason.
AT_ONCE = 8

# Rule 11: every run has a timeout. The slowest script takes about 3 s.
SCRIPT_SECONDS = 120


# Those named, if any. Else the checks, then every test found, not listed, so a new file runs without being added
# anywhere; sorted by path, the same order every run (rule 9).
def scripts_in(root, named=()):
    if named:
        return list(named)
    tests = sorted(path.relative_to(root).as_posix() for path in (root / "tools").rglob("test_*.py"))
    return CHECKS + tests


# Whether it passed, and what it wrote with a line saying how it failed. A file takes the output, not a pipe: a program
# the script left running would hold a pipe open, and the wait past the timeout would never end.
def run_script(root, script, seconds):
    with tempfile.TemporaryFile() as output:
        try:
            code = subprocess.run([sys.executable, "-I", "-X", "utf8", script], cwd=root, stdin=subprocess.DEVNULL,
                                  stdout=output, stderr=subprocess.STDOUT, timeout=seconds,
                                  env=progress_lines.without_starter(os.environ)).returncode
            problem = f"FAILED {script}, exit code {code}\n" if code != 0 else ""
        except subprocess.TimeoutExpired:
            problem = f"TIMED OUT {script} after {seconds} s\n"
        output.seek(0)
        written = output.read().decode("utf-8", errors="replace").replace("\r\n", "\n")
    # What is printed next, a line telling the window among it, starts on a line of its own.
    written += "\n" if written and not written.endswith("\n") else ""
    return not problem, written + problem


# Prints each script's output in the scripts' order, whichever ended first; 1 when any failed, else 0.
def run_scripts(root, scripts, seconds=SCRIPT_SECONDS):
    failed = 0
    lanes = queue.SimpleQueue()
    for lane in range(AT_ONCE):
        lanes.put(lane)

    # Each script in a free lane, so the window can weigh each by the time it took last.
    def told(script):
        lane = lanes.get()
        progress_lines.tell(start=script, lane=lane)
        try:
            return run_script(root, script, seconds)
        finally:
            progress_lines.tell(end=lane)
            lanes.put(lane)

    progress_lines.tell(steps=scripts)
    with ThreadPoolExecutor(AT_ONCE) as pool:
        for script, (passed, written) in zip(scripts, pool.map(told, scripts)):
            print(f"== {script}\n{written}", end="", flush=True)
            if not passed:
                failed += 1
                progress_lines.tell(note=f"{failed} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    root = Path(__file__).resolve().parent.parent
    sys.exit(run_scripts(root, scripts_in(root, sys.argv[1:])))
