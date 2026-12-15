"""Runs the docs and format checks and every Python test under tools/, several at once (docs/architecture/testing.md,
"Everything at once, in a window").

Run from the repo root: nice -n 10 python -I -X utf8 tools/run_checks.py. Exit code 1 when any fails.
"""

import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

CHECKS = ["tools/docs_check.py", "tools/format_check.py"]

# As many as tests.exe runs beside each other (defaultAtOnce, tests/run_plan.h), and for its reason.
AT_ONCE = 8

# Rule 11: every run has a timeout. The slowest script takes about 3 s.
SCRIPT_SECONDS = 120


# The checks, then every test found, not listed, so a new file runs without being added anywhere; sorted by path, the
# same order every run (rule 9).
def scripts_in(root):
    tests = sorted(path.relative_to(root).as_posix() for path in (root / "tools").rglob("test_*.py"))
    return CHECKS + tests


# Whether it passed, and what it wrote with a line saying how it failed. A file takes the output, not a pipe: a program
# the script left running would hold a pipe open, and the wait past the timeout would never end.
def run_script(root, script, seconds):
    with tempfile.TemporaryFile() as output:
        try:
            code = subprocess.run([sys.executable, "-I", "-X", "utf8", script], cwd=root, stdin=subprocess.DEVNULL,
                                  stdout=output, stderr=subprocess.STDOUT, timeout=seconds).returncode
            problem = f"FAILED {script}, exit code {code}\n" if code != 0 else ""
        except subprocess.TimeoutExpired:
            problem = f"TIMED OUT {script} after {seconds} s\n"
        output.seek(0)
        written = output.read().decode("utf-8", errors="replace").replace("\r\n", "\n")
    return not problem, written + problem


# Prints each script's output in the scripts' order, whichever ended first; 1 when any failed, else 0.
def run_scripts(root, scripts, seconds=SCRIPT_SECONDS):
    passed = True
    with ThreadPoolExecutor(AT_ONCE) as pool:
        results = pool.map(lambda script: run_script(root, script, seconds), scripts)
        for script, (script_passed, written) in zip(scripts, results):
            print(f"== {script}\n{written}", end="", flush=True)
            passed = passed and script_passed
    return 0 if passed else 1


if __name__ == "__main__":
    root = Path(__file__).resolve().parent.parent
    sys.exit(run_scripts(root, scripts_in(root)))
