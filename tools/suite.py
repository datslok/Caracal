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
import random_programs  # noqa: E402
import recorded_pass  # noqa: E402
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


def build_jobs(root, build):
    jobs = []
    if not (root / "build" / build / "build.ninja").exists():  # a fresh clone
        jobs.append(Job("Configure", ["cmake", "--preset", build], needed=True))
    jobs.append(Job("Build", tests_program.build_command(root, build, "all"), needed=True))
    return jobs


# The parts in turn; `arguments` are for tests.exe. The checks come after the C++ tests, so no more than 8 run at once.
def jobs_for(root, build, arguments, with_random_programs=True):
    jobs = build_jobs(root, build)
    jobs.append(Job("Tests", tests_program.tests_command(root, build, arguments.split())))
    jobs.append(Job("Checks", python_tool(root, "run_checks.py")))
    if with_random_programs:
        jobs.append(Job("Random programs", python_tool(root, "random_programs.py", "--build", build)))
    return jobs


# When only examples and docs changed: what reads them. The rows have names of their own, as the window weighs a row by
# the time it took last.
def example_jobs(root, build, arguments):
    tests = [*arguments.split(), *docs_only.EXAMPLE_TESTS]
    return [*build_jobs(root, build),
            Job("Examples' tests", tests_program.tests_command(root, build, tests)),
            Job("Examples' checks", python_tool(root, "run_checks.py", *docs_only.EXAMPLE_SCRIPTS))]


# The last line of a run that passed. It tells what was left out, so a skip never reads as a pass.
def passed_line(jobs, names, with_random_programs, only_examples):
    parts = ", ".join(job.name for job in jobs)
    if only_examples:
        return f"Passed: {parts}. Everything else: not needed, only examples and docs changed"
    if names:
        return f'Passed in part, only tests named "{" ".join(names)}": {parts}. Random programs: left out'
    if not with_random_programs:
        return f"Passed: {parts}. Random programs: not needed, nothing that frees memory changed"
    return f"Passed: {parts}"


# Runs each part and gives back the names of those that failed and the first one's exit code, or 0. The rest still run
# after a failed test, so one run shows every failure.
def run_jobs(jobs):
    failed, code = [], 0
    for job in jobs:
        result = run.run_job(job.command, job.name, run.RUNS_FOLDER, True)
        if result != 0:
            failed.append(job.name)
            code = code or result
            if job.needed:
                break
    return failed, code


# After a whole pass, for the merge into main; `before` is the files' tree as the run began. Changed since, the run may
# have tested some old and some new.
def record_pass(root, before):
    if before is None or recorded_pass.clean_tree(root) != before:
        print("Not recorded, so a merge into main is refused: files weren't committed, or changed during the run.")
        return
    recorded_pass.record(root, before)
    print("Recorded: these files may be merged into main.")


# About a second, so it gets no row.
def docs_check(root):
    return subprocess.run(python_tool(root, "docs_check.py"), cwd=root, timeout=DOCS_SECONDS).returncode


def run_suite(root, build, arguments, anyway):
    if not anyway and docs_only.nothing_new(root):
        print("main is as on GitHub and unchanged: nothing new to test. To run anyway, add -Anyway.")
        return 1
    before = recorded_pass.clean_tree(root)
    names = docs_only.named_tests(arguments)
    changed = docs_only.changed_files(root)
    if not anyway and not names and docs_only.only_docs(changed):
        print("Only docs changed: the docs check alone, no build and no tests.", flush=True)
        code = docs_check(root)
        if code == 0:
            record_pass(root, before)
            print("The docs check passed.")
        return code
    with_random_programs = not names and (anyway or random_programs.is_needed(changed))
    only_examples = not anyway and not names and docs_only.only_examples(changed)
    jobs = (example_jobs(root, build, arguments) if only_examples else
            jobs_for(root, build, arguments, with_random_programs))
    failed, code = run_jobs(jobs)
    if not failed and not names:
        record_pass(root, before)
    # Last, as the first failure may be far up.
    print(f"FAILED: {', '.join(failed)}" if failed else
          passed_line(jobs, names, with_random_programs, only_examples), flush=True)
    return code


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--build", choices=["release", "debug"], default="release")
    parser.add_argument("--arguments", default="", help="for tests.exe, in one word")
    parser.add_argument("--anyway", action="store_true", help="every part, whatever changed")
    options = parser.parse_args()
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    os.chdir(ROOT)
    # What the parts start finds the compiler and its DLLs.
    os.environ.update(tests_program.environment())
    return run_suite(ROOT, options.build, options.arguments, options.anyway)


if __name__ == "__main__":
    sys.exit(main())
