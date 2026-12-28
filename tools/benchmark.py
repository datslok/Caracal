"""Times the particle box in Caracal, C++, Python and numpy, and prints README.md's table
(docs/architecture/benchmark.md).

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

PARTICLES = 1000

# Steps of the long run, so each takes about a second or less: C++'s and Caracal's 0.3 s, numpy's 0.8, Python's 1.2.
COMPILED_STEPS = 200_000
NUMPY_STEPS = 20_000
PYTHON_STEPS = 2_000

# Before any timing, every program does this many steps and must get Caracal's answer: about 700 bounces.
CHECK_STEPS = 100

# Rounding alone, from adding in another order, stays far below this.
ANSWER_TOLERANCE = 1e-9

ROUNDS = 7

# Rule 11: every run has a timeout.
RUN_SECONDS = 120

# Both compilers as Caracal builds: LLVM's -O2, for the same processors (src/codegen/options.h).
CPP_OPTIONS = ["-std=c++23", "-O2", "-march=x86-64-v2"]

# Where the example's gas ends and its own four runs start.
EXAMPLES_RUNS = "\ngases := "


class BenchmarkProblem(Exception):
    pass


# `command` gives the command doing that many steps; `steps` are the long run's.
@dataclass(frozen=True)
class Program:
    name: str
    command: Callable[[int], list]
    steps: int


# The example's own gas, so there is no second copy to keep up to date, with one long run in place of its four. The
# places are summed, as pressure and temperature hardly show where a particle lands when mirrored back.
def caracal_box(example, steps):
    gas, found, _ = example.partition(EXAMPLES_RUNS)
    if not found:
        raise BenchmarkProblem(f"examples/ideal_gas.car has no line starting with {EXAMPLES_RUNS.strip()} to cut it at")
    return f"""{gas}

gas := fill({PARTICLES}, Vec2(2, 1), 1.0)
for i in 1 .. {steps} do
    gas.step(0.01)
places := 0.0
for p in gas.particles do
    places += p.position.x + p.position.y
print(gas.pressure(), gas.temperature(), places)
"""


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


# Caracal's program takes no arguments, so each number of steps is a program of its own.
def caracal_program(root, caracal, folder):
    example = (root / "examples" / "ideal_gas.car").read_text(encoding="utf-8")

    def command(steps):
        built = folder / f"caracal_{steps}.exe"
        if not built.exists():
            source = built.with_suffix(".car")
            source.write_text(caracal_box(example, steps), encoding="utf-8", newline="\n")
            output_of([caracal, "build", source, "--set", "runName=claude", "-o", built])
        return [built]

    return Program("Caracal", command, COMPILED_STEPS)


def cpp_program(root, folder, name, compiler):
    built = folder / f"{compiler}.exe"
    output_of([compiler, *CPP_OPTIONS, root / "benchmarks" / "particle_box.cpp", "-o", built])
    return Program(name, lambda steps: [built, steps], COMPILED_STEPS)


def python_program(root, name, script, steps):
    return Program(name, lambda count: [sys.executable, "-I", root / "benchmarks" / script, count], steps)


# Every program, built into the folder; Caracal's first, as the others are set against it.
def box_programs(root, caracal, folder):
    programs = [caracal_program(root, caracal, folder), cpp_program(root, folder, "C++, Clang", "clang++"),
                cpp_program(root, folder, "C++, GCC", "g++")]
    if has_numpy():
        programs.append(python_program(root, "Python with numpy", "particle_box_numpy.py", NUMPY_STEPS))
    else:
        print("numpy isn't installed for this Python, so its row is left out")
    return [*programs, python_program(root, "Python", "particle_box.py", PYTHON_STEPS)]


def same_answer(one, other):
    return len(one) == len(other) and all(math.isclose(a, b, rel_tol=ANSWER_TOLERANCE) for a, b in zip(one, other))


# Times are only worth comparing for the same work.
def check_answers(programs):
    first, wanted = programs[0], output_of(programs[0].command(CHECK_STEPS)).split()
    for program in programs[1:]:
        got = output_of(program.command(CHECK_STEPS)).split()
        if not same_answer([float(number) for number in got], [float(number) for number in wanted]):
            raise BenchmarkProblem(f"{program.name} got {' '.join(got)}, {first.name} {' '.join(wanted)}, "
                                   f"after {CHECK_STEPS} steps")


# One particle's one step, in nanoseconds: the short run, of one step, takes away starting the program and filling the
# box, which for Python is much of a second.
def nanoseconds(long, short, steps):
    return (long - short) * 1e9 / (PARTICLES * (steps - 1))


# Each program's quickest run counts, as whatever else the machine does only ever adds time.
def time_programs(programs, rounds):
    for program in programs:
        program.command(program.steps), program.command(1)  # built before the clock starts
    long, short = {}, {}
    for done in range(rounds):
        progress_lines.tell(done=done, total=rounds)
        for program in programs:
            for kept, steps in [(long, program.steps), (short, 1)]:
                taken = seconds_of(program.command(steps))
                kept[program.name] = min(taken, kept.get(program.name, taken))
    return {program.name: nanoseconds(long[program.name], short[program.name], program.steps) for program in programs}


# Two figures, as the runs differ by a few per cent: 1.5, 34, 580.
def two_figures(number):
    digits = max(0, 1 - math.floor(math.log10(number)))
    return f"{round(number, 1 - math.floor(math.log10(number))):.{digits}f}"


def table(times):
    caracal = next(iter(times.values()))
    lines = ["| | One particle, one step | Time against Caracal's |", "|---|---|---|"]
    for place, (name, taken) in enumerate(times.items()):
        against = f"{two_figures(taken / caracal)} times " if place > 0 else ""
        lines.append(f"| {name} | {two_figures(taken)} ns | {against}|")
    return "\n".join(lines)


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
            programs = box_programs(root, root / "build" / options.build / "caracal.exe", Path(folder))
            check_answers(programs)
            print(table(time_programs(programs, options.rounds)))
    except BenchmarkProblem as problem:
        print(problem)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
