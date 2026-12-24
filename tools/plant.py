"""Plants bugs on purpose and checks that the tests catch each one (docs/architecture/testing.md, "Planting bugs").

Run from the repo root: python -I tools/run.py --name "Planted bugs" -- python -I tools/plant.py <plants file>
[--build debug|release], or tools/plant.py --restore after a run that was killed. Each plant swaps whole lines of
one file, builds, runs its tests and puts the file back.
"""

import argparse
import re
import shutil
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

# python -I leaves the script's folder off the path.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import progress_lines  # noqa: E402
import tests_program  # noqa: E402

# Each planted file's original, kept on disk during the run, so a killed run loses nothing.
BACKUP = Path("build/plant-backup")

# tests.exe stops a hung test itself after 10 s; this stops a run hung outside its tests.
TEST_SECONDS = 300

# The most failure lines shown for a plant.
MOST_LINES = 3

# The test that checks every message file, run when the branch changed one.
MESSAGE_FILES_TEST = "everyMessageTestFileMatchesTheCompiler"


class PlantError(Exception):
    pass


@dataclass(frozen=True)
class Plant:
    name: str
    file: str
    tests: tuple
    old: str
    new: str
    # What the tests should show differently, written before the run: a plant nothing rests on looks missed
    # (docs/MISTAKES_FIXED.md).
    expect: str

    # Tested by a Python test file, so nothing is built.
    def in_python(self):
        return self.tests[0].endswith(".py")


# "file:" and "tests:" lines above the first "== name" are every plant's defaults; a plant may give its own. Each
# plant's own "expect:" says what should change. "--- old" and "--- new" start its code, whole lines kept as written
# but for blank ones at the end.
def parse_plants(text):
    defaults, sections = {}, []
    section, block = defaults, None
    for number, line in enumerate(text.splitlines(), start=1):
        key, colon, value = line.partition(":")
        if line.startswith("== "):
            section, block = {"name": line[3:].strip()}, None
            sections.append(section)
        elif line in ("--- old", "--- new") and sections:
            block = section[line[4:]] = []
        elif block is not None:
            block.append(line)
        elif colon and key in ("file", "tests") or (colon and key == "expect" and sections):
            section[key] = value.strip()
        elif colon and key == "expect":
            raise PlantError(f"line {number}: 'expect:' goes under each plant's '== name', saying what it changes")
        elif line.strip() and not line.startswith("#"):
            raise PlantError(f"line {number} is not 'file:', 'tests:', 'expect:', '== name' or code: {line!r}")
    if not sections:
        raise PlantError("no plants: each starts with '== name'")
    return [finished_plant({**defaults, **section}) for section in sections]


def finished_plant(section):
    missing = [key for key in ("name", "file", "tests", "expect", "old") if not section.get(key)]
    if missing or "new" not in section:
        raise PlantError(f"plant {section.get('name')!r} lacks {', '.join(missing or ['new'])}")
    return Plant(name=section["name"], file=section["file"], tests=tuple(section["tests"].split()),
                 old=whole_lines(section["old"]), new=whole_lines(section["new"]), expect=section["expect"])


def whole_lines(lines):
    text = "\n".join(lines).rstrip()
    return text + "\n" if text else ""


# The text with old's whole lines swapped for new's; found anything but once, they are refused.
def planted(text, old, new):
    lined, wanted = "\n" + text, "\n" + old
    places = [place for place in range(len(lined)) if lined.startswith(wanted, place)]
    if len(places) != 1:
        raise PlantError(f"found {len(places)} times, not once:\n{old}")
    return (lined[:places[0]] + "\n" + new + lined[places[0] + len(wanted):])[1:]


# Writes a source file and drops Python's cache beside it: a plant of the same size written in the same second looks
# unchanged to it.
def write_source(path, data):
    path.write_bytes(data)
    shutil.rmtree(path.parent / "__pycache__", ignore_errors=True)


# Puts every file in the backup back, then removes the backup.
def restore(root):
    backup = root / BACKUP
    files = sorted(file for file in backup.rglob("*") if file.is_file())
    for file in files:
        write_source(root / file.relative_to(backup), file.read_bytes())
    shutil.rmtree(backup, ignore_errors=True)
    print(f"{len(files)} file(s) put back")


# What says that a test failed: tests.exe's word, unittest's, and the random programs' report.
FAILURE_MARKS = ["FAILED", "FAIL:", "ERROR:", "TIMED OUT", "== exit code", "random programs failed"]


def lines_with(output, marks):
    return "".join(f"\n    {line.strip()}" for line in
                   [line for line in output.splitlines() if any(mark in line for mark in marks)][:MOST_LINES])


# What became of one plant, already in its file. Only a failing test is a catch: a crash means the plant broke the
# compiler itself, mostly by changing a type (the add-test skill).
def verdict(plant, build, run_tests):
    if not plant.in_python():
        built, output = build()
        if not built:
            return "BUILD FAILED", lines_with(output, ["error"])
    code, output = run_tests(plant.tests)
    if code == 0:
        return "MISSED", ""
    failures = lines_with(output, FAILURE_MARKS)
    return ("CAUGHT", failures) if failures else ("CRASHED", f" (exit code {code})")


# Why no plant can be judged yet, or None. Each set of tests runs alone: a word matching no test fails its run, which
# would look like a catch.
def failing_unplanted(plants, build, run_tests):
    if not all(plant.in_python() for plant in plants):
        built, output = build()
        if not built:
            return "The build fails without any plant:" + lines_with(output, ["error"])
    for tests in dict.fromkeys(plant.tests for plant in plants):
        code, output = run_tests(tests)
        if code != 0:
            return f"'{' '.join(tests)}' fails without any plant:\n{output[-2000:]}"
    return None


# The C++ tests a branch's `git diff` adds: each new TEST line, and the message files' test if one changed.
def added_tests(diff):
    added = re.findall(r"^\+TEST\((\w+)\)", diff, flags=re.MULTILINE)
    if re.search(r"^\+\+\+ b/tests/messages/", diff, flags=re.MULTILINE):
        added.append(MESSAGE_FILES_TEST)
    return added


# What the branch changed since it left main, uncommitted work too.
def branch_diff(root):
    done = subprocess.run(["git", "diff", "--merge-base", "main", "--", "tests"], cwd=root, capture_output=True,
                          text=True, encoding="utf-8")
    return done.stdout if done.returncode == 0 else ""


# A test the branch added that no plant's word runs would make a plant only it catches look missed, ten times so far
# (docs/MISTAKES_FIXED.md); tests.exe runs a test whose name holds a word, capitals aside.
def check_added_tests_run(plants, added):
    words = [word.lower() for plant in plants if not plant.in_python() for word in plant.tests]
    if not words:
        return
    unrun = [name for name in added if not any(word in name.lower() for word in words)]
    if unrun:
        raise PlantError(f"{', '.join(unrun)} (added on this branch) matches no word; add one")


# What may still hold a plant once the last is undone. The random programs build caracal.exe themselves, with the plant
# in it, though nothing is built here for them.
def programs_to_rebuild(plants):
    programs = [] if all(plant.in_python() for plant in plants) else ["tests.exe"]
    return programs + ([] if all(plant.file.endswith(".py") for plant in plants) else ["caracal.exe"])


# Tries each plant in turn and returns the exit code: 0 when all were caught.
def run(root, plants, build, run_tests, added=()):
    if (root / BACKUP).exists():
        raise PlantError("a run was killed with a bug planted; first: python -I tools/plant.py --restore")
    check_added_tests_run(plants, added)
    originals = {plant.file: (root / plant.file).read_bytes() for plant in plants}
    changed = [planted(originals[plant.file].decode("utf-8"), plant.old, plant.new) for plant in plants]
    left_over = programs_to_rebuild(plants)
    caught = 0

    # Each plant is a build and its tests, much alike, so the count is the share. What comes before the first is quick
    # when built already, so it counts for none: its pace would promise too much.
    def tell(done, step):
        missed = done - caught
        progress_lines.tell(done=done, total=len(plants) + bool(left_over), step=step,
                            note=f"{missed} not caught" if missed else "")

    tell(0, "the tests with no bug in")
    problem = failing_unplanted(plants, build, run_tests)
    if problem:
        print(problem)
        return 1
    for file, data in originals.items():
        (root / BACKUP / file).parent.mkdir(parents=True, exist_ok=True)
        (root / BACKUP / file).write_bytes(data)
    try:
        for done, (plant, text) in enumerate(zip(plants, changed)):
            tell(done, plant.name)
            write_source(root / plant.file, text.encode("utf-8"))
            word, details = verdict(plant, build, run_tests)
            write_source(root / plant.file, originals[plant.file])
            caught += word == "CAUGHT"
            print(f"{word}: {plant.name}\n    expected: {plant.expect}{details}", flush=True)
    finally:
        restore(root)
    # A program still holding the last plant would fail the next run, or look like a bug in the compiler.
    tell(len(plants), "the build after them" if left_over else "")
    rebuilt = not left_over or build(*left_over)[0]
    print(f"{caught} of {len(plants)} caught" + ("" if rebuilt else "; THE BUILD AFTER THEM FAILS"))
    return 0 if caught == len(plants) and rebuilt else 1


def builder(root, preset):
    def build(*programs):
        command = tests_program.build_command(root, preset, *programs)
        done = tests_program.run(command, tests_program.BUILD_SECONDS, True)
        return (False, "error: timed out") if done is None else (done.returncode == 0, done.stdout)
    return build


# Runs tests.exe with the words given, or each Python test file given.
def test_runner(root, preset):
    def run_tests(tests):
        commands = [tests_program.tests_command(root, preset, tests)]
        if tests[0].endswith(".py"):
            commands = [[sys.executable, "-I", "-B", str((root / test).resolve())] for test in tests]
        for command in commands:
            done = tests_program.run(command, TEST_SECONDS, True)
            if done is None:
                return 1, "TIMED OUT"
            if done.returncode != 0:
                return done.returncode, done.stdout
        return 0, ""
    return run_tests


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("plants", nargs="?", help="the plants file")
    parser.add_argument("--build", choices=["debug", "release"], default="debug")
    parser.add_argument("--restore", action="store_true", help="put back what a killed run left planted")
    options = parser.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")
    root = Path.cwd()
    if options.restore:
        restore(root)
        return 0
    if not options.plants:
        parser.error("name a plants file, or --restore")
    try:
        plants = parse_plants(Path(options.plants).read_text(encoding="utf-8"))
        return run(root, plants, builder(root, options.build), test_runner(root, options.build),
                   added_tests(branch_diff(root)))
    except PlantError as error:
        print(f"plants: {error}")
        return 2


if __name__ == "__main__":
    sys.exit(main())
