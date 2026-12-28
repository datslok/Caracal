"""Times the examples in Caracal, C++, Python and numpy, and prints the table of them (docs/architecture/benchmark.md).

Run from the repo root: python -I tools/run.py --name Benchmark -- python -I tools/benchmark.py
[--build release|debug] [--rounds N]. Builds caracal.exe first.
"""

import argparse
import importlib.util
import math
import os
import subprocess
import sys
import tempfile
import time
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

# python -I leaves the script's folder off the path.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import progress_lines  # noqa: E402
import tests_program  # noqa: E402

# Rounding alone, from adding in another order, stays far below this.
ANSWER_TOLERANCE = 1e-9

ROUNDS = 7

# Rule 11: every run has a timeout.
RUN_SECONDS = 120

# Both compilers as Caracal builds: LLVM's -O2, for the same processors (src/codegen/options.h).
CPP_OPTIONS = ["-std=c++23", "-O2", "-march=x86-64-v2"]

# The table's columns.
CARACAL = "Caracal"
CPP_COMPILERS = {"C++, Clang": "clang++", "C++, GCC": "g++"}
NUMPY = "Python with numpy"
PYTHON = "Python"
COLUMNS = [CARACAL, *CPP_COMPILERS, NUMPY, PYTHON]


class BenchmarkProblem(Exception):
    pass


# One row of the table. A program's size says how much it does: steps, or the finest grid. `file` names its programs in
# benchmarks/, `source` writes Caracal's, and `work` gives how many pieces a size does. The long run is of the size
# `compiled`, `numpy` or `python`, so each takes about a second or less.
@dataclass(frozen=True)
class Example:
    name: str
    piece: str
    file: str
    source: Callable[[Path, int], str]
    work: Callable[[int], float]
    check: int
    short: int
    compiled: int
    python: int
    numpy: int | None = None  # none where whole arrays at once don't suit it


# `command` gives the command running that size; `size` is the long run's.
@dataclass(frozen=True)
class Program:
    name: str
    command: Callable[[int], list]
    size: int


def example_text(root, name):
    return (root / "examples" / f"{name}.car").read_text(encoding="utf-8")


def problem_in(name, count, text):
    return BenchmarkProblem(f"examples/{name}.car has {count} places, not one, with the text to change: {text}")


# Caracal's programs are the examples themselves with a few texts changed, so there is no second copy to keep up to
# date.
def replaced(name, text, changes):
    for old, new in changes.items():
        if text.count(old) != 1:
            raise problem_in(name, text.count(old), old)
        text = text.replace(old, new)
    return text


def cut_before(name, text, mark):
    if text.count(mark) != 1:
        raise problem_in(name, text.count(mark), mark.strip())
    return text[:text.index(mark)]


# One long run in place of the example's four gases. The places are summed, as pressure and temperature hardly show
# where a particle lands when mirrored back.
def box_source(root, steps):
    gas = cut_before("ideal_gas", example_text(root, "ideal_gas"), "\n# A gas, then with half the area")
    return f"""{gas}
gas := fill({BOX_PARTICLES}, Vec2(2, 1), 1.0)
for i in 1 .. {steps} do
    gas.step(0.01)
places := 0.0
for p in gas.particles do
    places += p.position.x + p.position.y
print(gas.pressure(), gas.temperature(), places)
"""


BOX_PARTICLES = 1000


# The size is the steps in a second of flight. Where it lands is printed in full, as the example's two decimals would
# hide a mistake.
def throw_source(root, steps_a_second):
    text = replaced("projectile", example_text(root, "projectile"),
                    {"dt := 0.001": f"dt := {1 / steps_a_second!r}", "step % 250 ": f"step % {steps_a_second // 4} "})
    return cut_before("projectile", text, "# Where it landed") + "print(step, x, y)\n"


# 2 v sin(45°) / g, the example's throw.
FLIGHT_SECONDS = 2 * 20 * math.sin(math.pi / 4) / 9.81


# The size is the finest grid's steps along a side, from the example's 32 on, each twice the last. Every digit is
# printed.
def drum_sizes(largest):
    size = 32
    while size <= largest:
        yield size
        size *= 2


def drum_source(root, largest):
    return replaced("membrane", example_text(root, "membrane"),
                    {"[32, 64, 128, 256, 512]": str(list(drum_sizes(largest))),
                     "previous / now, decimals = 10": "previous / now"})


# Every point inside the edge, for the two seconds' worth of steps a grid takes; 16 is the first, before the loop.
def drum_work(largest):
    return sum((size - 1) ** 2 * 2 * size for size in [16, *drum_sizes(largest)])


EXAMPLES = [
    Example(name="[Particles in a box](examples/ideal_gas.car)", piece="one particle, one step", file="particle_box",
            source=box_source, work=lambda steps: BOX_PARTICLES * steps,
            check=100, short=1, compiled=200_000, numpy=20_000, python=2_000),  # 100 steps are about 700 bounces
    Example(name="[A ball thrown](examples/projectile.car)", piece="one step", file="projectile",
            source=throw_source, work=lambda steps_a_second: FLIGHT_SECONDS * steps_a_second,
            check=1000, short=1000, compiled=100_000_000, python=1_000_000),
    Example(name="[A drum](examples/membrane.car)", piece="one point, one step", file="membrane",
            source=drum_source, work=drum_work, check=32, short=32, compiled=512, numpy=512, python=128),
]


def output_of(command):
    command = [str(word) for word in command]
    try:
        done = subprocess.run(command, capture_output=True, encoding="utf-8", errors="replace", timeout=RUN_SECONDS,
                              env=progress_lines.without_starter(os.environ))
    except subprocess.TimeoutExpired:
        raise BenchmarkProblem(f"stopped after {RUN_SECONDS} s: {' '.join(command)}") from None
    if done.returncode != 0:
        raise BenchmarkProblem(f"exit code {done.returncode}: {' '.join(command)}\n{done.stdout}{done.stderr}")
    return done.stdout


def seconds_of(command):
    start = time.perf_counter()
    output_of(command)
    return time.perf_counter() - start


def has_numpy():
    return importlib.util.find_spec("numpy") is not None


# Caracal's program takes no arguments, so each size is a program of its own.
def caracal_program(root, caracal, folder, example):
    def command(size):
        built = folder / f"{example.file}_caracal_{size}.exe"
        if not built.exists():
            source = built.with_suffix(".car")
            source.write_text(example.source(root, size), encoding="utf-8", newline="\n")
            output_of([caracal, "build", source, "--set", "runName=claude", "-o", built])
        return [built]

    return Program(CARACAL, command, example.compiled)


# C++'s too, so that both compilers know the size as they optimise: dividing by a number known then is much quicker.
def cpp_program(root, folder, example, name):
    compiler = CPP_COMPILERS[name]

    def command(size):
        built = folder / f"{example.file}_{compiler}_{size}.exe"
        if not built.exists():
            output_of([compiler, *CPP_OPTIONS, f"-DSIZE={size}", root / "benchmarks" / f"{example.file}.cpp",
                       "-o", built])
        return [built]

    return Program(name, command, example.compiled)


def python_program(root, name, script, size):
    return Program(name, lambda asked: [sys.executable, "-I", root / "benchmarks" / script, asked], size)


# Every program of one example, each size built when first asked for; Caracal's first, as the others are set against it.
def example_programs(root, caracal, folder, example):
    programs = [caracal_program(root, caracal, folder, example),
                *(cpp_program(root, folder, example, name) for name in CPP_COMPILERS)]
    if example.numpy is not None:
        if has_numpy():
            programs.append(python_program(root, NUMPY, f"{example.file}_numpy.py", example.numpy))
        else:
            print(f"numpy isn't installed for this Python, so it is left out of: {example.name}")
    return [*programs, python_program(root, PYTHON, f"{example.file}.py", example.python)]


def same_answer(one, other):
    return len(one) == len(other) and all(math.isclose(a, b, rel_tol=ANSWER_TOLERANCE) for a, b in zip(one, other))


# Times are only worth comparing for the same work.
def check_answers(example, programs):
    first, wanted = programs[0], output_of(programs[0].command(example.check)).split()
    for program in programs[1:]:
        got = output_of(program.command(example.check)).split()
        if not same_answer([float(number) for number in got], [float(number) for number in wanted]):
            raise BenchmarkProblem(f"{example.name}: {program.name} got {' '.join(got)}, {first.name} "
                                   f"{' '.join(wanted)}, at size {example.check}")


# One piece of work, in nanoseconds: the short run takes away starting the program and what comes before the work, which
# for Python is much of a second.
def nanoseconds(example, long, short, size):
    return (long - short) * 1e9 / (example.work(size) - example.work(example.short))


# Each program's quickest run counts, as whatever else the machine does only ever adds time.
def time_programs(example, programs, rounds, tell_round):
    for program in programs:
        program.command(program.size), program.command(example.short)  # built before the clock starts
    long, short = {}, {}
    for _ in range(rounds):
        tell_round()
        for program in programs:
            for kept, size in [(long, program.size), (short, example.short)]:
                taken = seconds_of(program.command(size))
                kept[program.name] = min(taken, kept.get(program.name, taken))
    return {program.name: nanoseconds(example, long[program.name], short[program.name], program.size)
            for program in programs}


# Two figures, as the runs differ by a few per cent: 1.5, 34, 580.
def two_figures(number):
    digits = max(0, 1 - math.floor(math.log10(number)))
    return f"{round(number, 1 - math.floor(math.log10(number))):.{digits}f}"


def table(rows):
    lines = ["| | What is timed | " + " | ".join(COLUMNS) + " |", "|---" * (len(COLUMNS) + 2) + "|"]
    for example, times in rows:
        caracal = times[CARACAL]
        cells = [f"{two_figures(times[name] / caracal)} times" if name in times else "" for name in COLUMNS[1:]]
        row = [example.name, example.piece, f"{two_figures(caracal)} ns", *cells]
        lines.append("|" + "|".join(f" {cell} " if cell else " " for cell in row) + "|")
    return "\n".join(lines)


def timed_examples(root, caracal, folder, rounds):
    total, begun = rounds * len(EXAMPLES), 0

    def tell_round():
        nonlocal begun
        progress_lines.tell(done=begun, total=total)
        begun += 1

    rows = []
    for example in EXAMPLES:
        programs = example_programs(root, caracal, folder, example)
        check_answers(example, programs)
        rows.append((example, time_programs(example, programs, rounds, tell_round)))
    return rows


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--build", default="release", choices=["debug", "release"])
    parser.add_argument("--rounds", type=int, default=ROUNDS)
    options = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    build = tests_program.run(tests_program.build_command(root, options.build, "caracal.exe"),
                              tests_program.BUILD_SECONDS)
    if build is None or build.returncode != 0:
        print("the build failed, so nothing was timed")
        return 1
    # Windows looks for the DLLs caracal and the C++ programs need on this process's PATH.
    os.environ.update(tests_program.environment())
    try:
        with tempfile.TemporaryDirectory(prefix="caracal-benchmark-") as folder:
            caracal = root / "build" / options.build / "caracal.exe"
            print(table(timed_examples(root, caracal, Path(folder), options.rounds)))
    except BenchmarkProblem as problem:
        print(problem)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
