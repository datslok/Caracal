"""Brings the message tests in tests/messages up to date with the compiler (docs/architecture/testing.md).

Run from the repo root: python -I tools/run.py --name "Messages" -- python -I tools/update_messages.py
[--build debug|release]. Builds tests.exe, runs its message-file test, which writes each file whose messages differ to build/<preset>/messages/, then copies those over
the files in tests/messages and names them. Read the change with git diff before committing: the tool trusts the
compiler, the diff is where a person checks it.
"""

import argparse
import shutil
import sys
from pathlib import Path

# python -I leaves the script's folder off the path.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import progress_lines  # noqa: E402
import tests_program  # noqa: E402

MESSAGE_TESTS = Path("tests/messages")

# The one test that compares the files and writes the compiler's version of those that differ.
FILE_TEST = "everyMessageTestFileMatchesTheCompiler"

# Rule 11: every run has a timeout; the test itself takes well under a second.
TEST_SECONDS = 60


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


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--build", choices=["debug", "release"], default="debug")
    preset = parser.parse_args().build
    build_folder = Path("build") / preset
    if not build_folder.is_dir():
        print(f"{build_folder} isn't configured; run cmake --preset {preset} first")
        return 1
    build = tests_program.run(tests_program.build_command(Path.cwd(), preset), tests_program.BUILD_SECONDS)
    if build is None or build.returncode != 0:
        print("the build failed; nothing updated")
        return 1
    progress_lines.tell(done=0, total=1, step="comparing the messages")
    tests = tests_program.tests_command(Path.cwd(), preset, [FILE_TEST, "--timeout", str(TEST_SECONDS)])
    # The output is the list of failures, noise while updating.
    test = tests_program.run(tests, TEST_SECONDS + 10, keep_output=True)
    if test is None:
        return 1
    changed = copy_actual_messages(build_folder / "messages", MESSAGE_TESTS)
    for path in changed:
        print(f"updated {MESSAGE_TESTS.as_posix()}/{path}")
    if changed:
        return 0
    if test.returncode != 0:
        # Failed with nothing to copy: something besides the messages, such as a file misnamed fail_.
        print(test.stdout)
        return 1
    print("every message test already matches the compiler")
    return 0


if __name__ == "__main__":
    sys.exit(main())
