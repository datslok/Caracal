"""Brings the message tests in tests/messages up to date with the compiler (docs/architecture/testing.md).

Run from the repo root: python -I tools/update_messages.py [--build debug|release]. Builds tests.exe, runs its
message-file test, which writes each file whose messages differ to build/<preset>/messages/, then copies those over
the files in tests/messages and names them. Read the change with git diff before committing: the tool trusts the
compiler, the diff is where a person checks it.
"""

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

MESSAGE_TESTS = Path("tests/messages")

# The one test that compares the files and writes the compiler's version of those that differ.
FILE_TEST = "everyMessageTestFileMatchesTheCompiler"

# Rule 11: every run has a timeout. The build may compile much after a pull; the test itself takes well under a second.
BUILD_SECONDS = 600
TEST_SECONDS = 60

# Only MSYS2's ucrt64 folder goes first on PATH; its usr\bin shadows Windows' cmd (docs/architecture/build.md).
MSYS_BIN = "C:/msys64/ucrt64/bin"


# Copies each file the test wrote over its message test, when they differ; returns their paths, relative and sorted.
# A written file whose message test is gone is left alone.
def copy_actual_messages(actual_folder, expected_folder):
    actual_folder, expected_folder = Path(actual_folder), Path(expected_folder)
    if not actual_folder.is_dir():
        return []
    changed = []
    for actual in sorted(actual_folder.rglob("*.car")):
        relative = actual.relative_to(actual_folder)
        expected = expected_folder / relative
        if not expected.is_file() or expected.read_bytes() == actual.read_bytes():
            continue
        shutil.copyfile(actual, expected)
        changed.append(relative.as_posix())
    return changed


# The finished run, or None when it was stopped at its timeout. Output is kept only when asked, for the test's
# failure list, which is noise while updating.
def run(command, seconds, environment, keep_output=False):
    try:
        return subprocess.run(command, env=environment, timeout=seconds, capture_output=keep_output, text=keep_output,
                              encoding="utf-8" if keep_output else None, errors="replace" if keep_output else None)
    except subprocess.TimeoutExpired:
        print(f"{command[0]} took longer than {seconds} s and was stopped")
        return None


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--build", choices=["debug", "release"], default="debug")
    build_folder = Path("build") / parser.parse_args().build
    if not build_folder.is_dir():
        print(f"{build_folder} isn't configured; run cmake --preset {build_folder.name} first")
        return 1
    environment = dict(os.environ, PATH=MSYS_BIN + os.pathsep + os.environ.get("PATH", ""))
    build = run(["ninja", "-C", str(build_folder), "tests.exe"], BUILD_SECONDS, environment)
    if build is None or build.returncode != 0:
        print("the build failed; nothing updated")
        return 1
    tests = [str(build_folder / "tests.exe"), FILE_TEST, "--timeout", str(TEST_SECONDS)]
    test = run(tests, TEST_SECONDS + 10, environment, keep_output=True)
    if test is None:
        return 1
    changed = copy_actual_messages(build_folder / "messages", MESSAGE_TESTS)
    for path in changed:
        print(f"updated {MESSAGE_TESTS.as_posix()}/{path}")
    if changed:
        return 0
    if test.returncode != 0:
        # Failed with nothing to copy: something besides the messages, such as a file misnamed fail_.
        print(test.stdout + test.stderr)
        return 1
    print("every message test already matches the compiler")
    return 0


if __name__ == "__main__":
    sys.exit(main())
