"""Builds and starts tests.exe, or builds another program, for the tools that need it, whichever Python runs them
(docs/architecture/testing.md).

Every program is started by its absolute path: Windows won't start a relative one written with /, as MSYS2's Python
writes them, and looks for a bare name on this process's PATH, not on the one given to the program.
"""

import os
import shutil
import subprocess
import sys
from pathlib import Path

# python -I leaves the script's folder off the path.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import progress_lines  # noqa: E402

# Only MSYS2's ucrt64 folder goes first on PATH; its usr\bin shadows Windows' cmd (docs/architecture/build.md).
MSYS_BIN = "C:/msys64/ucrt64/bin"

# Rule 11: every run has a timeout. The build may compile much after a pull.
BUILD_SECONDS = 600


def environment():
    return dict(os.environ, PATH=MSYS_BIN + os.pathsep + os.environ.get("PATH", ""))


# Builds the programs named, or tests.exe.
def build_command(root, preset, *programs):
    ninja = shutil.which("ninja", path=environment()["PATH"]) or "ninja"
    return [os.path.abspath(ninja), "-C", os.path.abspath(root / "build" / preset),
            *(programs or ["tests.exe"])]


def tests_command(root, preset, arguments):
    return [os.path.abspath(root / "build" / preset / "tests.exe"), *arguments]


# The finished run, or None when it was stopped at its timeout. Kept output is all in stdout, errors too; output let
# through tells the progress window how far it is, when one is open.
def run(command, seconds, keep_output=False):
    kept = dict(stdout=subprocess.PIPE, stderr=subprocess.STDOUT, encoding="utf-8", errors="replace")
    env = progress_lines.without_starter(environment()) if keep_output else environment()
    try:
        return subprocess.run(command, env=env, timeout=seconds, **(kept if keep_output else {}))
    except subprocess.TimeoutExpired:
        print(f"{command[0]} took longer than {seconds} s and was stopped")
        return None
