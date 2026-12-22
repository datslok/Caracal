"""Builds, and runs every test and check, each part a row in the progress window (docs/architecture/testing.md,
"Everything at once, in a window").

Called by tools/visible_tests.ps1, the command to type:
    python -I tools/suite.py [--build release|debug] [--arguments="--times name ..."] [--anyway]
"""

import argparse
import os
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

# python -I leaves the script's folder off the path.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import docs_only  # noqa: E402
import run  # noqa: E402
import tests_program  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent

# Rule 11: every run has a timeout. The docs check takes about a second.
DOCS_SECONDS = 120


# One part: its row's name, its command, and whether what comes after needs it.
@dataclass(frozen=True)
class Job:
    name: str
    command: list
    needed: bool = False


def python_tool(root, tool, *arguments):
    return [sys.executable, "-I", "-X", "utf8", str(root / "tools" / tool), *arguments]


# The parts in turn; `arguments` are for tests.exe. The checks come after the C++ tests, so no more than 8 run at once.
def jobs_for(root, build, arguments):
    jobs = []
    if not (root / "build" / build / "build.ninja").exists():  # a fresh clone
        jobs.append(Job("Configure", ["cmake", "--preset", build], needed=True))
    jobs.append(Job("Build", tests_program.build_command(root, build, "all"), needed=True))
    jobs.append(Job("Tests", tests_program.tests_command(root, build, arguments.split())))
    jobs.append(Job("Checks", python_tool(root, "run_checks.py")))
    if not docs_only.asks_for_tests(arguments):
        # The script itself says when the branch changed nothing that frees memory.
        random_programs = python_tool(root, "random_programs.py", "--build", build, "--when-needed")
        jobs.append(Job("Random programs", random_programs))
    return jobs


# Runs each part and gives back the first failure's exit code, or 0. The rest still run after a failed test, so one run
# shows every failure; the last line names them, as the first may be far up.
def run_jobs(jobs):
    failed, code = [], 0
    for job in jobs:
        result = run.run_job(job.command, job.name, run.RUNS_FOLDER, True)
        if result != 0:
            failed.append(job.name)
            code = code or result
            if job.needed:
                break
    print(f"FAILED: {', '.join(failed)}" if failed else f"Passed: {', '.join(job.name for job in jobs)}", flush=True)
    return code


# About a second, so it gets no row.
def docs_check(root):
    return subprocess.run(python_tool(root, "docs_check.py"), cwd=root, timeout=DOCS_SECONDS).returncode


def run_suite(root, build, arguments, anyway):
    if not anyway and docs_only.nothing_new(root):
        print("main is as on GitHub and unchanged: nothing new to test. To run anyway, add -Anyway.")
        return 1
    if not docs_only.asks_for_tests(arguments) and docs_only.only_docs(docs_only.changed_files(root)):
        print("Only docs changed: the docs check alone, no build and no tests.", flush=True)
        code = docs_check(root)
        if code == 0:
            print("The docs check passed.")
        return code
    return run_jobs(jobs_for(root, build, arguments))


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--build", choices=["release", "debug"], default="release")
    parser.add_argument("--arguments", default="", help="for tests.exe, in one word")
    parser.add_argument("--anyway", action="store_true", help="also when there is nothing new to test")
    options = parser.parse_args()
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    os.chdir(ROOT)
    # What the parts start finds the compiler and its DLLs.
    os.environ.update(tests_program.environment())
    return run_suite(ROOT, options.build, options.arguments, options.anyway)


if __name__ == "__main__":
    sys.exit(main())
