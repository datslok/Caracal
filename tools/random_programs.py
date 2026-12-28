"""Runs random programs in Caracal, on the checked heap, and in Python, and compares what they print, to catch a list
freed too early, twice or never (docs/architecture/random-programs.md).

Run from the repo root: python -I tools/run.py --name "Random programs" -- python -I tools/random_programs.py
[--build debug|release] [--first SEED] [--count N]. Builds caracal.exe first. The suite runs it only when the branch
changed how memory is freed (is_needed).
"""

import argparse
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path

# python -I leaves the script's folder off the path.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import docs_only  # noqa: E402
import progress_lines  # noqa: E402
import random_lists  # noqa: E402
import tests_program  # noqa: E402

# A branch changing one of these gets the run (the user's choice, Dec 13 2026): where frees are decided and done, and
# the tool itself.
FREEING_PATHS = ["src/check/", "src/lower/", "src/program/", "src/runtime/", "tools/random_lists.py",
                 "tools/random_programs.py"]

PROGRAMS = 1000

# Each program takes a compiler and a Python, one after the other, so this many at once keep half the cores free.
AT_ONCE = max(1, (os.cpu_count() or 2) // 2)

# Rule 11: every run has a timeout. Caracal stops a program of its own making sooner than it is stopped itself.
PROGRAM_SECONDS = 10
COMPILER_SECONDS = 60

# Failures cut down and shown; the rest are only counted. Cutting one down stops after this many tries.
MOST_SHOWN = 3
MOST_CUTS = 400

# Python prints lists as Caracal does, but for a list of lists or structs too long for one line, a long list inside
# another value, or an aligned grid (docs/design/list-printing.md).
PRELUDE = r"""
import builtins
import operator

def row_text(cells, length):
    if length <= 50:
        return "[" + ", ".join(cells) + "]"
    return "[" + ", ".join([*cells[:3], "...", *cells[-3:]]) + f"] ({length:,} elements)"

def grid_text(rows, between):
    return "[" + between + ("," + (between or " ")).join(rows) + ("\n" if between else "") + "]"

# A list from `start` up to `stop`, still that list's own elements: Caracal's slice, where Python's is a copy. One of a
# Part is one of its list.
class Part:
    def __init__(self, xs, start, stop=None):
        stop = len(xs) if stop is None else stop
        if not 0 <= start <= stop <= len(xs):
            raise IndexError(start, stop)
        before = xs.start if isinstance(xs, Part) else 0
        self.xs = xs.xs if isinstance(xs, Part) else xs
        self.start, self.stop = before + start, before + stop

    def __len__(self):
        return self.stop - self.start

    # Its position in the list; a negative one counts from the slice's end.
    def place(self, i):
        if not -len(self) <= i < len(self):
            raise IndexError(i)
        return self.stop + i if i < 0 else self.start + i

    def __getitem__(self, i):
        return self.xs[self.place(i)]

    # `part[:] = ys` too, which can't change its size.
    def __setitem__(self, i, value):
        if not isinstance(i, slice):
            self.xs[self.place(i)] = value
        elif i == slice(None) and len(value) == len(self):
            self.xs[self.start:self.stop] = list(value)
        else:
            raise ValueError("a slice can't change size")

    def copy(self):
        return self.xs[self.start:self.stop]

# `xs.remove(i, keepOrder = false)`.
def quick(xs, i):
    xs[i], xs[-1] = xs[-1], xs[i]
    return xs.pop()

# `xs.removeWhere(f)`.
def removeWhere(xs, f):
    gone = [x for x in xs if f(x)]
    xs[:] = [x for x in xs if not f(x)]
    return gone

def fill(part, value):
    for i in range(len(part)):
        part[i] = value

# What random_lists.py calls a Ship, a Stack and a tuple.
class Ship:
    def __init__(self, id, points, rows=None):
        self.id, self.points, self.rows = id, points, [] if rows is None else rows

    def copy(self):
        return Ship(self.id, self.points.copy(), [row.copy() for row in self.rows])

    def __eq__(self, other):
        return (self.id, self.points, self.rows) == (other.id, other.points, other.rows)

    def __lt__(self, other):
        return total(self.points) < total(other.points)

    # The methods, which call the program's own functions.
    def weight(self):
        return weigh(self)

    def load(self, n):
        return refit(self, n)

    def track(self):
        return self.points

    def deck(self):
        return self.points

    def hold(self, n):
        return partIn(self.points, n)

    # `keep self`: the caller's ship is made anew after these, so sharing its lists is safe.
    def scrap(self, n):
        self.points.append(n + len(self.rows))
        return self.points

    def dock(self, ships):
        ships.append(self)

    # What a Caracal function's `ship = other` does to its caller's, and `own := ship`.
    def become(self, other):
        self.id, self.points, self.rows = other.id, other.points, other.rows

    def taken(self):
        return Ship(self.id, self.points, self.rows)

class Stack:
    def __init__(self, items=None):
        self.items = [] if items is None else items

    def copy(self):
        return Stack(self.items.copy())

    def __eq__(self, other):
        return self.items == other.items

    def push(self, x):
        self.items.append(x)

    def size(self):
        return len(self.items)

    def become(self, other):
        self.items = other.items

    def taken(self):
        return Stack(self.items)

class Pair(list):
    def copy(self):
        return Pair([self[0].copy(), self[1]])

# Whether two values can be ordered: lists of one length, not empty, and so every list inside them.
def can_order(one, other):
    if isinstance(one, Part) or isinstance(other, Part):
        return can_order(*(x.copy() if isinstance(x, Part) else x for x in [one, other]))
    if not isinstance(one, list):
        return True
    return 0 < len(one) == len(other) and all(can_order(x, y) for x, y in zip(one, other))

def every_part(one, sign, other):
    if isinstance(one, (list, Part)):
        return all(every_part(x, sign, y) for x, y in zip(one, other))
    return {"<": operator.lt, "<=": operator.le, ">": operator.gt, ">=": operator.ge}[sign](one, other)

# `ordered(a, "<", b, "<=", c)`: Caracal's `a < b <= c` on lists and tuples asks every part, and looks at every length
# first, where Python's goes by the first difference.
def ordered(*asked):
    pairs = [asked[i:i + 3] for i in range(0, len(asked) - 2, 2)]
    if not all(can_order(one, other) for one, _, other in pairs):
        raise ValueError(f"can't be ordered: {asked}")
    return all(every_part(*pair) for pair in pairs)

def inside(value):
    if isinstance(value, Ship):
        return f"Ship(id = {value.id}, points = {inside(value.points)}, rows = {inside(value.rows)})"
    if isinstance(value, Stack):
        return f"Stack(items = {inside(value.items)})"
    if isinstance(value, Pair):
        return f"({inside(value[0])}, {value[1]})"
    return row_text([inside(x) for x in value], len(value)) if isinstance(value, list) else str(value)

def shown(value):
    if isinstance(value, bool):
        return str(value).lower()
    if isinstance(value, Part):
        value = value.copy()
    if isinstance(value, (Ship, Stack, Pair)):
        return inside(value)
    if isinstance(value, list) and value and isinstance(value[0], (list, Ship, Stack)):
        rows = [inside(row) for row in value]
        text = grid_text(rows, "")
        return text if len(text) <= 80 else grid_text(rows, "\n    ")
    return str(value)

def print(*values):
    builtins.print(*[shown(value) for value in values])

def print_aligned(grid):
    if not grid:
        return builtins.print("[]")
    # A cut row's last three stand in columns of their own.
    def column(row, at):
        return at - len(row) if len(row) > 50 and at >= len(row) - 3 else at
    widths = {}
    for row in grid:
        for at, x in enumerate(row):
            if len(row) <= 50 or at < 3 or at >= len(row) - 3:
                widths[column(row, at)] = max(widths.get(column(row, at), 0), len(str(x)))
    rows = [row_text([str(x).rjust(widths.get(column(row, at), 0)) for at, x in enumerate(row)], len(row))
            for row in grid]
    builtins.print(grid_text(rows, "\n    "))

"""


class PythonRefused(Exception):
    pass


# `what` says how it failed, the same for one bug however many lines are cut around it.
@dataclass(frozen=True)
class Failure:
    what: str
    expected: str
    got: str


# Every error told, each once, without its numbers, which change as lines are cut; another error is another failure.
# What the checked heap tells ("caracal: never freed: 3 blocks, ...") counts up to its first number, as how many and
# which lists changes too.
def what_failed(code, text):
    lines = text.strip().splitlines()
    errors = [re.sub("[0-9]+", "_", line) for line in lines if line.startswith("error:")]
    told = errors or [re.split("[0-9]", line)[0].strip() for line in lines[:1]]
    return f"exit code {code}: " + "; ".join(dict.fromkeys(told))


# The lines as one language's program: "caracal" or "python".
def program_text(lines, language, depth=0):
    text = ""
    for line in lines:
        text += "    " * depth + getattr(line, language) + "\n" + program_text(line.body, language, depth + 1)
    return text


def python_output(lines):
    try:
        done = subprocess.run([sys.executable, "-I", "-c", PRELUDE + program_text(lines, "python")],
                              capture_output=True, encoding="utf-8", timeout=PROGRAM_SECONDS)
    except subprocess.TimeoutExpired:
        raise PythonRefused("it runs too long") from None
    if done.returncode != 0:
        raise PythonRefused(done.stderr)
    return done.stdout


def every_line(lines):
    for line in lines:
        yield line
        yield from every_line(line.body)


# The lines with one swapped for others, the rest shared with the old ones, which stay as they were.
def with_line_swapped(lines, old, new):
    swapped = []
    for line in lines:
        if line is old:
            swapped += new
        elif line.body:
            swapped.append(random_lists.Line(line.caracal, line.python, with_line_swapped(line.body, old, new),
                                             line.kept))
        else:
            swapped.append(line)
    return swapped


# Cuts lines while still_fails says yes: each with its block, or only itself, its block moving out. Rounds go on until
# one cuts nothing, as a line can often go only once a later one has.
def smallest(lines, still_fails):
    tries = 0
    cut_some = True
    while cut_some:
        cut_some = False
        at = 0
        while at < len(all_lines := list(every_line(lines))):
            line = all_lines[at]
            at += 1
            if line.kept:
                continue
            for left in [[], line.body] if line.body else [[]]:
                if tries == MOST_CUTS:
                    return lines
                tries += 1
                candidate = with_line_swapped(lines, line, left)
                if still_fails(candidate):
                    lines = candidate
                    cut_some = True
                    at -= 1
                    break
    return lines


class Runner:
    # `caracal` is the command before `run`; the folder takes the programs and a cache of their own.
    def __init__(self, caracal, folder):
        self.caracal = caracal
        self.folder = Path(folder)

    # How Caracal's run differs from Python's, or None.
    def failure(self, lines, name):
        expected = python_output(lines)
        path = self.folder / f"{name}.car"
        path.write_text(program_text(lines, "caracal"), encoding="utf-8", newline="\n")
        settings = ["runName=claude", "checkedHeap=true", f"timeout={PROGRAM_SECONDS}",
                    f"cache.folder={self.folder / 'cache'}"]
        command = [*self.caracal, "run", str(path)]
        for setting in settings:
            command += ["--set", setting]
        try:
            done = subprocess.run(command, capture_output=True, encoding="utf-8", errors="replace",
                                  timeout=COMPILER_SECONDS)
        except subprocess.TimeoutExpired:
            return Failure("caracal itself was stopped, too slow", expected, "")
        if done.returncode == 0 and done.stdout == expected and not done.stderr:
            return None
        if done.returncode == 0 and not done.stderr:
            return Failure("another output", expected, done.stdout)
        return Failure(what_failed(done.returncode, done.stderr), expected, done.stdout + done.stderr)

    def cut_down(self, lines, failure, name):
        def still_fails(candidate):
            try:
                again = self.failure(candidate, name)
            except PythonRefused:
                return False
            return again is not None and again.what == failure.what

        return smallest(lines, still_fails)

    def report(self, seed, lines, failure):
        name = f"cut{seed}"
        cut = self.cut_down(lines, failure, name)
        failure = self.failure(cut, name) or failure
        return "\n".join([
            f"== {failure.what}",
            f"   the whole program again: python -I tools/random_programs.py --first {seed} --count 1",
            program_text(cut, "caracal"),
            "-- Python prints",
            failure.expected,
            "-- Caracal prints",
            failure.got,
        ])


# Tells the window how many of the failures shown are cut down.
def tell_cut(done, shown):
    progress_lines.tell(done=done, total=len(shown), step="cutting the failures down")


# Prints the first failures, in the seeds' order whichever ended first (rule 9); 1 on any, else 0.
def run_programs(caracal, first, count):
    with tempfile.TemporaryDirectory(prefix="caracal-random-") as folder, ThreadPoolExecutor(AT_ONCE) as pool:
        runner = Runner(caracal, folder)

        def tried(seed):
            lines = random_lists.make_program(seed)
            return seed, lines, runner.failure(lines, f"program{seed}")

        failed = []
        for done, one in enumerate(pool.map(tried, range(first, first + count)), start=1):
            if one[2]:
                failed.append(one)
            progress_lines.tell(done=done, total=count, note=f"{len(failed)} failed" if failed else "")
        shown = failed[:MOST_SHOWN]
        if shown:
            tell_cut(0, shown)
        for done, report in enumerate(pool.map(lambda one: runner.report(*one), shown), start=1):
            print(report)
            tell_cut(done, shown)
    if failed:
        print(f"{len(failed)} of {count} random programs failed, the first {min(len(failed), MOST_SHOWN)} shown")
        return 1
    print(f"{count} random programs, from {first}, print what Python prints")
    return 0


def is_needed(changed):
    return not changed or any(path.startswith(tuple(FREEING_PATHS)) for path in changed)


# New programs after each commit, the same ones for the same commit; 0 where git can't tell.
def first_seed(root, count):
    commits = docs_only.git_output(root, "rev-list", "--count", "HEAD")
    return int(commits) * count if commits else 0


# An old compiler would fail on what was built since (docs/MISTAKES.md). Nothing to build takes 0.1 s. Its output isn't
# kept, so its steps show in the progress window.
def is_built(root, preset):
    command = tests_program.build_command(root, preset, "caracal.exe")
    build = tests_program.run(command, tests_program.BUILD_SECONDS)
    if build is not None and build.returncode == 0:
        return True
    print("the build failed, so no random program ran")
    return False


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--build", default="release", choices=["debug", "release"])
    parser.add_argument("--first", type=int)
    parser.add_argument("--count", type=int, default=PROGRAMS)
    options = parser.parse_args()
    root = Path.cwd()
    if not is_built(root, options.build):
        return 1
    first = first_seed(root, options.count) if options.first is None else options.first
    caracal = os.path.abspath(root / "build" / options.build / "caracal.exe")
    # Windows looks for the DLLs caracal needs on this process's PATH.
    os.environ.update(tests_program.environment())
    return run_programs([caracal], first, options.count)


if __name__ == "__main__":
    sys.exit(main())
