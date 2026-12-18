# Testing

Covers: `tests/`, `tools/visible_tests.ps1`, `tools/build_progress.py`, `tools/test_build_progress.py`, `tools/update_messages.py`, `tools/test_update_messages.py`, `tools/plant.py`, `tools/test_plant.py`, `tools/tests_program.py`, `tools/test_tests_program.py`, `tools/run_checks.py`, `tools/test_run_checks.py`, `tools/docs_only.py`, `tools/test_docs_only.py`, `tools/random_programs.py`, `tools/random_lists.py`, `tools/test_random_programs.py`

Our own small test framework, ported from Ocelot's: one program, `tests.exe`, holding every C++ test, with a progress bar on its window. Why our own and not a library: rule 12 allows no outside code but LLVM, and the framework is a few short files (`test.h`, the progress bar, the watchdog).

## Writing a test

A test is a function in a `tests/<topic>_test.cpp` file, listed in `tests/CMakeLists.txt`:

```cpp
TEST(aFailureShowsWhereWhatAndBothValues) {
    CHECK_EQUAL(1 + 1, 2);
}
```

- **`TEST(name)`** registers the test before `main` runs; there is no list to keep in step.
- **`TEST_ALONE(name)`** is for a test that sleeps and expects something to have happened meanwhile, or not: it runs after the others, beside none.
- **`CHECK(condition)`, `CHECK_EQUAL(actual, expected)`** record a failure and let the test go on, so one run shows every broken check.
- **`REQUIRE`, `REQUIRE_EQUAL`** stop the test on failure, for checks later lines depend on (a size before indexing).
- **Failure messages** give the file, line, the check as written and both values. Integers of mixed signs compare by value, C strings as text, characters as `U+00E9`, code-point strings as `[U+0061 U+FFFD]`, text quoted with its escapes shown.
- **An exception** thrown out of a test is a failure, not a crash. A `REQUIRE` that stops a test with no failure recorded is a failure of its own, so a broken recorder can never pass the run.

Each test is written first and seen to fail, then a planted bug in the code it guards must be caught (CLAUDE.md rule 3); the steps are the `add-test` skill's.

## Planting bugs

`nice -n 10 python -I tools/plant.py <plants file> [--build debug|release]`, from the repo root, plants each bug in turn, builds, runs its tests and puts the file back; exit code 0 when all were caught. Ported from ClowderOS's. The plants file goes in the scratchpad:

```
file: src/check/clamp.cpp
tests: clamp

== the ends swapped
expect: clamp(15, 0, 10) gives 0, not 10
--- old
    return low;
--- new
    return high;
```

- **`file:` and `tests:`** above the first plant count for all; a plant may give its own under its `==` line. `tests:` is words for `tests.exe`, or Python test files (`tools/test_plant.py`), for which nothing is built.
- **Each plant says what should change, `expect:`,** under its own `==` line, never above the first; a plant without one is refused, and the line is printed under its verdict. A plant nothing the tests print rests on looks missed, three times by Dec 15 2026 (the user's choice that day, [MISTAKES_FIXED.md](../MISTAKES_FIXED.md)).
- **The old code is whole lines, found exactly once;** checked for every plant before anything is built.
- **Only a failing test is a catch,** a timeout too. `MISSED`, `BUILD FAILED` and `CRASHED` (an exit with no failed test, mostly a plant that changed a type) fail the run; `tests.exe` says `CRASHED`, not `FAILED`, of a test that crashed. With `tests: tools/random_programs.py`, failed random programs are a catch, and what each shown one failed with is printed: read it, as a compiler that crashes fails them too.
- **The tests must pass unplanted first,** each set of words by itself: a word matching no test fails its run, which would look like a catch.
- **Every test the branch added must run:** before anything is built, the tool reads `git diff --merge-base main -- tests` for new `TEST(…)` lines, and the message files' test if one changed; one whose name holds none of the plants' words, capitals aside, stops the run, named (the user's choice, Dec 12 2026, after ten plants looked missed).
- **Nothing is lost:** the originals are in `build/plant-backup/` during a run. After a killed one the next refuses to start until `python -I tools/plant.py --restore`. The end rebuilds without plants.
- **Any Python will do:** `tools/tests_program.py`, shared with `update_messages.py`, starts ninja and `tests.exe` by absolute path, so MSYS2's Python works too.
- **Cost:** a build and its tests per plant, and one of each before and a build after.

## Message tests

Each error message is tested by a small `.car` file in `tests/messages/<layer>/`, its expected messages written as comments on the line above the line they are about (Carbon's way; the user's choice, `docs/design/building.md`):

```
# message at 1: unknown-name: `prnt` isn't defined (4)
prnt(42)
```

- **The comment:** `# message at` the column, the message's stable name, its text and, in brackets, how many bytes it underlines. Other comments are the test's own and stay as written.
- **Help and fixes, right under it:** `# help: did you mean `print`? It's built in`, then its fix if it has one, `# fix maybe: 1 (4) "print"`: sure or maybe, then each edit's column, the bytes it replaces and its new text quoted. An edit on another line gives `line:column`, the line counted without the comments.
- **Notes, between the message and its help:** `# note at 4:7: made by the call (16)`, its place as an edit's (the line only when not the message's) and its length; `# note: …` for one about no place.
- **A `sure` fix keeps its promise** (`everySureFixTakesAwayItsMessageAndBringsNoOther`): each is made in turn and the file run again, giving exactly one message fewer (Clang's rule, `docs/design/errors.md`).
- **`fail_` in the name** means the file must give messages; any other file must give none.
- **One test runs them all** (`everyMessageTestFileMatchesTheCompiler`): each file without its message comments goes through the front end, files under `lex/` and `parse/` only as far as the parser, so a layer's files hold its own messages, the messages are put back as comments, and the result must equal the file. No message may be missing or extra.
- **Every kind of message has a file** (`everyKindOfMessageHasAMessageTest`), except the four about files on disk and linking, which can't come from code, and `invalid-utf8` and `lone-cr`, whose broken bytes and lone CRs an editor would easily mangle; their C++ tests are named in that test.
- **When wording changes,** `python -I tools/update_messages.py [--build debug|release]` builds `tests.exe`, runs the file test, which writes each differing file to `build/<preset>/messages/`, and copies those over the tests. `git diff` then shows each new message beside its code, for a person to check.
- **Where the files are:** found from `tests.exe`'s own place, `build/<preset>/`, two folders down from the repo, so no folder of this machine is built into it (rule 7): `repoFolder()` finds it for the message files, lessons and examples.
- **Cost:** the run grows with the number of files, the update with the files that changed.

## Lesson tests

Every example in `docs/learn/` is a test (`docs/design/lessons.md`): `tests/lessons_test.cpp` reads each lesson's ```` ```car ```` blocks with the ```` ```output ```` and ```` ```error ```` blocks right after them (`tests/lesson_examples.h`), runs each program through the real `caracal.exe` from a folder of its own (`runCaracal`, `tests/process_helpers.h`, with `--set color=never` and a 10 s timeout), and compares standard output, standard error and the exit code exactly.

- **Notes on a car block:** `file=fib.car` names the file its messages show (`program.car` by default); `exit=101` the exit code expected (0, or 1 when an error block follows).
- **A failure points at the lesson,** `docs/learn/03-functions.md:21`, with what ran and what the lesson says.
- **Nothing is skipped quietly:** an output or error block not right after its program, a note unknown, a block never closed, or an empty `docs/learn/` is a failure.
- **Cost:** a build and a run per example; grows with the examples.
- **`examples/` too:** `everyExampleRunsCleanly` runs each `.car` there and wants exit code 0, some output and no message, so an example can't rot unseen.

## Every operation on every type

`tests/every_type_test.cpp` tries some 68,000 combinations ([research](../research/EVERY_TYPE_TEST.md)): every operator, with and without `wrap`, `if c then a else b`, conversion, maths function, `x: T = …`, `if`, `for` and `print`, on every number type, written numbers, bools, intervals, ranges, tuples, and what isn't a value (a function, a type). Each must be refused with a message or print the right answer, at `-O0` and `-O2`; numbers are tried as variables, as typed consts and as written, two written ones being worked out while compiling.

- **The rulebook is the test's own,** written from `docs/design/`, never from the compiler.
- **A new type or operation is added here in its own step:** a type to `valuesWith`, an operation to `addPair` or `addSingle`.
- **A crash names its line:** the accepted lines run as one program through `caracal.exe`, so a crash there can't end the tests, and halving finds the line.
- **What it doesn't cover:** edges (overflow, zero, `nan`), as its numbers are 5, -5 and 3; those have tests of their own.
- **Cost:** operations × types², about 8 s in a debug build.

## Every two uses on one line

`tests/every_use_test.cpp` tries two of 20 places at a time (the user's choice, Dec 15 2026, over random programs with a planted mistake): two places used on one line, each looked at, kept or changed. The places are a struct, its fields, a list, a list of lists, its rows, looks at them, windows (`other[0 .. 1]`, a row's, a named `mut` one; the user's fix at 3, Dec 17 2026), parts of values with no name, `made()[0]` and `madeShip().points` (the user's choice, Dec 16 2026), and elements read by position, `other[1]`, `other[j]`, `grid[i]`, and a window of rows, `grid[0 .. 1]` (the user's fix at 6, Dec 18 2026); numbers are a type of their own, copied where only read or kept, a change adding 1.0; a change appends, but a window's writes in place, `a[0] += 1.0`, as it can't grow (the user's choice A, Dec 18 2026: `write` functions, made only for lists and grids); the lines are calls, an interface's and a struct's methods, calls through a function's type, a call inside another and after another, tuples, lists, structs, assignments, both places changed by one, `a, b = x, y`, `x, y := a, b`, `if c then a else b` and a function giving back either of the two. Each must be refused with a message or print the right sizes, also of what the caller still has, and a number's value.

- **The rulebook is the test's own,** as above. `tests/table_cases.h` checks both tables.
- **A new rule or kind of line is added here in its own step:** a place to `places`, a use to `Use`, or a `TEST` for the line.
- **Checked in rounds:** a use after a move is told only in a file with no other mistake, so the cases refused are taken out and the rest checked again, while one is left that should be refused.
- **What it doesn't cover:** two uses on different lines, loops, recursion, `self` inside its own method, a case that must stop while running, a window written beside another change in `a, b = x, y` (not built yet), and whether the message is the right one.
- **Positions told by the run** (the user's choice B, Dec 18 2026): `grid[i]` and `other[j]` stay in every table, and so does `part`, a named window whose ends the line doesn't show; beside a place only the run finds them meeting, a line that may stop, one changing or keeping, is left out, as one stop ends the file. Stops have tests of their own, as everywhere: big tables check what runs through. Weighed: each stop in a run of its own, in the call table only, about a minute more each run.
- **In parts:** a table too slow for one test is checked in `tableParts` tests, each taking every fourth first place, `everyUseBesideAnotherInACallPart1` to `Part4`, so the runner runs them beside each other.
- **Cost:** lines × uses² × places², 37 tests, none over 9 s run together (Dec 18 2026). Kept whole, in more parts as it grows (the user's choice A, Dec 18 2026, [why](../research/COMBINATION_GROWTH.md)); **a tier of one case per ownership relationship is weighed again when a part passes 10 s or the parts outnumber the cores.**

## Random programs

`nice -n 10 python -I tools/random_programs.py [--build debug|release] [--first SEED] [--count N]` makes 1000 small programs that move, copy, swap, change and leave lists in odd mixes, runs each in Caracal on the checked heap and in Python, and compares what they print ([research](../research/RANDOM_PROGRAMS.md)). It is there for a list freed too early, twice or never.

- **The suite runs it when the branch changed how memory is freed** (the user's choice, Dec 13 2026, over Claude deciding each time, as a bug there often comes from a change that looked harmless): anything in `src/check/`, `src/lower/`, `src/program/` or `src/runtime/`, or the tool (`FREEING_PATHS`). On `main`, or when git fails, it runs too; with `-Arguments` it doesn't.
- **It builds `caracal.exe` first** (the user's choice, Dec 13 2026, after an old one failed 135 of 1000 programs); 0.1 s when nothing changed, and no program runs after a failed build.
- **New programs after each commit, the same ones for the same commit:** the first seed is the number of commits times the programs a run.
- **A failure is cut down** (`smallest`): lines and blocks go while it still fails in the same way, then the rest is shown with both outputs, for the first three. It then becomes an ordinary test.
- **Each line is written in both languages** (`random_lists.py`), so cutting one cuts it in both; a block's first line is written without its ending, and `block` adds each language's (`then`, `do` or Python's `:`). A program Python refuses is the tool's own mistake and stops the run.
- **A new list feature adds its statements** to `random_lists.py` in its own step; a test checks that every kind is made.
- **A first line that may be written two ways is written both** (`first_line`): each program tosses a coin per function, so `-> look` written and worked out each meet every statement; a test checks both are made.
- **A test checks what a function's type is given:** named and unnamed functions where it asks for nothing; changing and looking ones where it says `mut`. A case the programs make rarely needs more seeds in the test, not luck.
- **A statement behind an `if` may never run:** count how often it does, or plant a bug in what it is there for.
- **Correct programs only,** so a missing error is never found here; the message tests are for those.
- **Its programs never reach the user's cache:** they get one of their own, deleted with them.
- **Cost:** grows with the programs a run, not with the compiler.

## Running

| Command | Does |
|---|---|
| `build/debug/tests.exe` | Every test; exit code 1 on any failure |
| `tests.exe progress framework` | Only tests whose names contain one of the words, capitals not minded (`const` finds `aConstLeaves`); no match is a failure (a typo, not a pass) |
| `tests.exe --times` | Afterwards, the 30 slowest tests with their share of the run |
| `tests.exe --timeout 30` | Lets each test take up to 30 s before it is stopped as hung; 10 s by default |
| `tests.exe --at-once 1` | One test at a time; 8 by default (`defaultAtOnce`, `tests/run_plan.h`) |
| `tests.exe --no-bar` | No bar on the window: for a `tests.exe` a test starts (`runNestedTests`, `tests/process_helpers.h`), whose lines would land among the run's own. Any other word starting `--` is refused, a misspelt option otherwise picking no test |
| `build/release/every_f32.exe` | Slow suite, run by hand: every positive f32's shortest digits against `std::to_chars`, on every core (21 s); exit code 1 on any mismatch (`docs/architecture/runtime.md`) |

Results print sorted by file and line, the same order every run (rule 9). Run `tests.exe` by its path: the times file goes beside the path the program was started by.

## Eight at once, and the timeout

How `tests.exe` runs the tests in helpers, eight at once, and ends a hung one: [test-runner.md](test-runner.md).

## Everything at once, in a window

`powershell -File tools/visible_tests.ps1 [-Build release|debug] [-Arguments "--times name ..."]` configures the preset first on a fresh clone, then opens a window of its own that builds and runs `tests.exe`, each with its progress bar, the docs and format checks and every `tools/**/test_*.py`. It prints the log afterwards and exits 1 if anything failed.

- **Why a window:** Claude's shell has no visible console, so a run it starts shows on the user's screen.
- **Nothing new, no run** (the user's choice, Dec 17 2026, a mistake at 6): on `main` level with GitHub and unchanged (`docs_only.py --nothing-new`), it says so and exits 1, as such a run was mostly sent beside a commit a hook refused. `-Anyway` runs it, as to watch a run on purpose.
- **Only docs changed: the docs check alone** (the user's choice, Dec 12 2026), no build, no tests, no window. `tools/docs_only.py` decides it from git: every file the branch changed since it left `main`, committed or not, is an `.md` outside `docs/learn/`, whose lessons the C++ tests run and the compiler holds. On `main`, with nothing changed, when git fails, or with `-Arguments`, everything runs. A test that comes to read another doc adds its folder there.
- **Python tests found, not listed** (`tools/run_checks.py`): a new `test_*.py` runs without being added anywhere. They and the two checks run 8 at once, after the C++ tests, their output in the order of their paths (rule 9); a script is stopped after 120 s. It runs the user's Python, the one git's hooks run, not MSYS2's.
- **On a failure** the window shows the log and stays open 10 s (the user's choice, Dec 8 2026), or until closed; no key closes it, so typing elsewhere cannot.
- **Below-normal priority,** so a call or a game keeps the CPU while every core builds and tests.

## The progress bar

`tests.exe` writes a line per test as it starts, so the window scrolls, the last line being the test started last:

```
[########----------------------]  27%  10/36  ~1 s left  aNestedRunLeavesTheOuterTestRecording
```

- **Weighted by time, not count:** each test is expected to take as long as it did last run, from `test_times.txt` beside `tests.exe` (`0.152 name`, a line per test). A test not in the file is expected to take the mean of the known ones, or 1 s with none known.
- **Time left** scales the expected rest by this run's pace so far, so a busy machine shows a later finish.
- **Saved after each run:** this run's times replace last run's; tests not run this time keep theirs, so a filtered run loses nothing. Bad lines in the file are skipped.
- **Drawn on the window itself** (`CONOUT$`), not on standard output, so the results can go to a log while the bar shows. With no window it is not drawn.
- **Logic and drawing apart:** `tests/progress.cpp` builds the lines as strings (unit tested); `ConsoleProgress` only writes them.
- **The build's bar before it** (the user's choice, Dec 17 2026, over ninja's own lines): `tools/build_progress.py` runs ninja in the window and turns each counted line into one of these, by count, `[#######-----...]  25%  10/40  building check/windows.cpp`, drawn on `CONOUT$` too; a compiler's warnings and errors go to the log, and a failed build runs nothing after it. Its width is the tests' `progressBarWidth`, which a test compares.
- **The runner's own clock:** it times tests with `std::chrono` directly, as timing tests is not the compiler; rule 9's clock interface is for `src/`.

## What Ocelot has that Caracal left out

Reference pictures, `--save-references` and `--set` (Caracal draws nothing yet), and a program per layer (`tests.exe` links in seconds so far).

## Tests of the framework

`tests/framework_test.cpp` runs small bodies through the framework and checks what they recorded, using `CHECK` and `REQUIRE` only, never `CHECK_EQUAL` (a test of it must not rely on it). `tests/progress_test.cpp` tests the times file, the expected times, the lines and the slowest list; `tests/watchdog_test.cpp` the timeout; `tests/test_helpers_test.cpp` the helpers, with runs in which tests crash, hang and fail.
