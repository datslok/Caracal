"""Runs ninja with a progress bar on the test window, the tests' own (the user's choice, Dec 17 2026;
docs/architecture/testing.md): ninja's counted lines become bar lines on the window, everything else, a compiler's
warnings and errors among it, goes to standard output for the log. Gives back ninja's exit code.

    python -I tools/build_progress.py build/release
"""

import re
import subprocess
import sys

# As tests/progress.cpp's progressBarWidth, which a test compares.
BAR_WIDTH = 30

COUNTED = re.compile(r"\[(\d+)/(\d+)\] (.*)")
OBJECT = re.compile(r"Building \w+ object (?:src/)?(.+?)/CMakeFiles/[^/]+\.dir/(.+)\.obj")
LINK = re.compile(r"Linking \w+ (?:executable|static library|shared library) (.+)")


def progress_line(done, total, what):
    share = done / total if total else 0.0
    filled = min(max(int(share * BAR_WIDTH), 0), BAR_WIDTH)
    bar = "[" + "#" * filled + "-" * (BAR_WIDTH - filled) + "]"
    return f"{bar} {int(share * 100):3}%  {done}/{total}  {what}"


# "building check/windows.cpp" for a source file, "linking tests.exe" for a program; anything else as ninja says it.
def what_is_built(description):
    if built := OBJECT.fullmatch(description):
        return f"building {built.group(1)}/{built.group(2)}"
    if linked := LINK.fullmatch(description):
        return f"linking {linked.group(1)}"
    return description


def relay(lines, to_window, to_log):
    for line in lines:
        if counted := COUNTED.fullmatch(line):
            done, total, description = counted.groups()
            to_window(progress_line(int(done), int(total), what_is_built(description)))
        else:
            to_log(line)


def run(command, to_window, to_log):
    with subprocess.Popen(
        command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace"
    ) as ninja:
        relay((line.rstrip("\r\n") for line in ninja.stdout), to_window, to_log)
    return ninja.returncode


# The window's own screen, as tests.exe draws on it, so standard output can go to the log; none without a window.
def window_writer():
    try:
        console = open("CONOUT$", "w", encoding="utf-8")
    except OSError:
        return lambda line: None

    def write(line):
        console.write(line + "\n")
        console.flush()

    return write


def main():
    def to_log(line):
        print(line, flush=True)

    return run(["ninja", "-C", sys.argv[1]], window_writer(), to_log)


if __name__ == "__main__":
    sys.exit(main())
