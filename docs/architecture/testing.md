# Testing

Covers: `tests/`, `tools/visible_tests.ps1`, `tools/suite.py`, `tools/update_messages.py`, `tools/test_update_messages.py`, `tools/plant.py`, `tools/test_plant.py`, `tools/tests_program.py`, `tools/test_tests_program.py`, `tools/run_checks.py`, `tools/test_run_checks.py`, `tools/test_suite.py`, `tools/docs_only.py`, `tools/test_docs_only.py`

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

`python -I tools/run.py --name "Planted bugs" -- python -I tools/plant.py <plants file> [--build debug|release]`, from the repo root and in the [progress window](progress-window.md), plants each bug in turn, builds, runs its tests and puts the file back; exit code 0 when all were caught. Ported from ClowderOS's. The plants file goes in the scratchpad:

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
- **Nothing is lost:** the originals are in `build/plant-backup/` during a run. After a killed one the next refuses to start until `python -I tools/plant.py --restore`. The end rebuilds without plants `tests.exe`, if it was used, and `caracal.exe`, if a compiler file was planted in, also when only the random programs ran (the user's go, Dec 24 2026).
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
- **When wording changes,** `python -I tools/run.py --name "Messages" -- python -I tools/update_messages.py [--build debug|release]` builds `tests.exe`, runs the file test, which writes each differing file to `build/<preset>/messages/`, and copies those over the tests. `git diff` then shows each new message beside its code, for a person to check.
- **Where the files are:** found from `tests.exe`'s own place, `build/<preset>/`, two folders down from the repo, so no folder of this machine is built into it (rule 7): `repoFolder()` finds it for the message files, lessons and examples.
- **Cost:** the run grows with the number of files, the update with the files that changed.

## Broken examples

`aBrokenLineOfAnExampleGivesOneMessage` (`tests/broken_lines_test.cpp`; the user's choice, Dec 20 2026, after a tester found three such cases) puts a ` $`, which no line can hold, at the end of each line of each example in turn, and wants one message: what the rest of the program misses for want of that line is not told too. Front end only, in this process. A new example is tried by itself; the cost grows with the examples' lines, each a check of its whole file.

## Lesson tests

Every example in `docs/learn/` is a test (`docs/design/lessons.md`): `tests/lessons_test.cpp` reads each lesson's ```` ```car ```` blocks with the ```` ```output ```` and ```` ```error ```` blocks right after them (`tests/lesson_examples.h`), runs each program through the real `caracal.exe` from a folder of its own (`runCaracal`, `tests/process_helpers.h`, with `--set color=never` and a 10 s timeout), and compares standard output, standard error and the exit code exactly.

- **Notes on a car block:** `file=fib.car` names the file its messages show (`program.car` by default); `exit=101` the exit code expected (0, or 1 when an error block follows).
- **A failure points at the lesson,** `docs/learn/03-functions.md:21`, with what ran and what the lesson says.
- **Nothing is skipped quietly:** an output or error block not right after its program, a note unknown, a block never closed, or an empty `docs/learn/` is a failure.
- **Cost:** a build and a run per example; grows with the examples.
- **`examples/` too:** `everyExampleRunsCleanly` runs each `.car` there and wants exit code 0, some output and no message, so an example can't rot unseen; one whose animation has an end is closed before it, and may say only that. `theIdealGasStaysInItsBoxAndFollowsTheGasLaw` runs `ideal_gas.car` with checks added at its end: every particle inside, its speed unchanged, each gas within 1% of the law, and the first gas as one stepped by a loop. Its animation runs to its end unseen, `speed` and `framesPerSecond` put into its settings. `thePlanetsKeepTheirBarycenterStillAndFollowKepler` does so for `planets.car`, animated to its end alike: after 12 years the barycenter is within 1e-12 of (0, 0), and each year within two steps of Kepler's. `theDrumComesFourTimesCloserAndMovesAsItIsSolved` gives the animation in `membrane.car` an `until`, as it has no end: grids twice as fine are 3.9 to 4.1 times closer, and the drum watched is at t = 1 as far off as the one solved by a loop, to the last digit. `theTwoSlitsGiveStripesAndLoseNothing` animates `interference.car` for 320 of its 460 steps: no probability lost, time run backwards gives the first wave back, and only both slits give stripes. It is the slowest of them, 1,280 steps that take 4 s or so alone on the laptop.

## Every operation on every type

`tests/every_type_test.cpp` tries some 68,000 combinations ([research](../research/EVERY_TYPE_TEST.md)): every operator, with and without `wrap`, `if c then a else b`, conversion, maths function, `x: T = …`, `if`, `for` and `print`, on every number type, written numbers, bools, intervals, ranges, tuples, and what isn't a value (a function, a type). Each must be refused with a message or print the right answer, at `-O0` and `-O2`; numbers are tried as variables, as typed consts and as written, two written ones being worked out while compiling.

- **The rulebook is the test's own,** written from `docs/design/`, never from the compiler.
- **A new type or operation is added here in its own step:** a type to `valuesWith`, an operation to `addPair` or `addSingle`.
- **A crash names its line:** the accepted lines run as one program through `caracal.exe`, so a crash there can't end the tests, and halving finds the line.
- **What it doesn't cover:** edges (overflow, zero, `nan`), as its numbers are 5, -5 and 3; those have tests of their own.
- **Cost:** operations × types², about 8 s in a debug build.

## Every two uses on one line

How `tests/every_use_test.cpp` tries every two uses of places on one line: [every-use.md](every-use.md). Its siblings: for structs' checks, [every-change.md](every-change.md); for lists waiting for their type, [waiting-table.md](waiting-table.md); for calls, [every-call.md](every-call.md).

## Random programs

How `tools/random_programs.py` runs small made-up programs in Caracal and in Python and compares them: [random-programs.md](random-programs.md).

## Running

| Command | Does |
|---|---|
| `build/debug/tests.exe` | Every test; exit code 1 on any failure. Claude starts it after `python -I tools/run.py --name "Tests" --`, so it shows in the progress window |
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

`powershell -File tools/visible_tests.ps1 [-Build release|debug] [-Arguments "--times name ..."]` configures the preset first on a fresh clone, then builds, runs `tests.exe`, the docs and format checks with every `tools/**/test_*.py`, and the random programs. Each part is a row in the [progress window](progress-window.md). It prints what they print, says on its last line what failed, or passed and was left out, and exits with the first one's code. A whole pass is [recorded](recorded-pass.md) for the merge. The script only finds Python; `tools/suite.py` does the rest.

- **Why a window:** Claude's shell has no visible console, so a run it starts shows on the user's screen.
- **The last line never tells a skip as a pass** (the user's go, Dec 25 2026): "Passed: Build, Tests, Checks, Random programs" when all ran; "Passed: Build, Tests, Checks. Random programs: not needed, nothing that frees memory changed"; "Passed in part, only tests named "list": ... Random programs: left out". Until then the last two looked passed.
- **Only words name tests** (`docs_only.named_tests`; the user's go, Dec 25 2026): the options of `tests.exe` (`--timeout`, `--times`, `--at-once`, `--no-bar`) say how to run, so they leave nothing out; a test compares them with `tests/test.cpp`. A misspelt one counts as a name, so it reaches `tests.exe`, which refuses it.
- **Nothing new, no run** (the user's choice, Dec 17 2026, a mistake at 6): on `main` level with GitHub and unchanged (`docs_only.nothing_new`), it says so and exits 1, as such a run was mostly sent beside a commit a hook refused. `-Anyway` runs it, as to watch a run on purpose.
- **Only docs changed: the docs check alone** (the user's choice, Dec 12 2026), no build, no tests, no window. `tools/docs_only.py` decides it from git: every file the branch changed since it left `main`, committed or not, is an `.md` outside `docs/learn/`, whose lessons the C++ tests run and the compiler holds. On `main`, with nothing changed, when git fails, or with `-Anyway`, everything runs; with `-Arguments` naming tests, those do. A `--timeout` names none, as the laptop's runs always give it (the user's choice, Dec 21 2026). A test that comes to read another doc adds its folder there.
- **Only examples changed, or examples and docs: only what reads them** (the user's choice, Dec 31 2026, after a one-line change to an example ran everything): the build, four C++ tests, the docs check and the benchmark's tests, `EXAMPLE_TESTS` and `EXAMPLE_SCRIPTS` in `tools/docs_only.py`. It counts as a whole pass, and the last line says that everything else wasn't needed. A test or tool that reads `examples/` and isn't listed fails `tools/test_docs_only.py`. Its cost grows with the examples.
- **Python tests found, not listed** (`tools/run_checks.py`): a new `test_*.py` runs without being added anywhere. They and the two checks run 8 at once, after the C++ tests, their output in the order of their paths (rule 9); a script is stopped after 120 s. It runs the user's Python, the one git's hooks run, not MSYS2's.
- **A failed build ends it;** after a failed test the rest still runs, so one run shows every failure. A failed part's row stays 30 s and names its log.
- **Killing it takes its programs along:** it starts its parts as the window's starter does, each ending with it. Closing the window stops nothing.
- **Below-normal priority,** which the starter gives each part, so a call or a game keeps the CPU.

## The progress bar

Run by hand in a terminal, `tests.exe` writes a line per test as it starts, so the window scrolls, the last line being the test started last:

```
[########----------------------]  27%  10/36  ~1 s left  aNestedRunLeavesTheOuterTestRecording
```

- **Weighted by time, not count:** each test is expected to take as long as it did last run, from `test_times.txt` beside `tests.exe` (`0.152 name`, a line per test). A test not in the file is expected to take the mean of the known ones, or 1 s with none known.
- **Time left** scales the expected rest by this run's pace so far, so a busy machine shows a later finish.
- **Saved after each run:** this run's times replace last run's; tests not run this time keep theirs, so a filtered run loses nothing. Bad lines in the file are skipped.
- **Drawn on the window itself** (`CONOUT$`), not on standard output, so the results can go to a log while the bar shows. With no window it is not drawn, nor when the progress window's starter runs it: that [window](progress-window.md) shows it.
- **Logic and drawing apart:** `tests/progress.cpp` builds the lines as strings (unit tested); `ConsoleProgress` only writes them.
- **The runner's own clock:** it times tests with `std::chrono` directly, as timing tests is not the compiler; rule 9's clock interface is for `src/`.

## What Ocelot has that Caracal left out

Reference pictures, `--save-references` and `--set` (what a window draws isn't compared with pictures yet), and a program per layer (`tests.exe` links in seconds so far).

## Tests of the framework

`tests/framework_test.cpp` runs small bodies through the framework and checks what they recorded, using `CHECK` and `REQUIRE` only, never `CHECK_EQUAL` (a test of it must not rely on it). `tests/progress_test.cpp` tests the times file, the expected times, the lines and the slowest list; `tests/watchdog_test.cpp` the timeout; `tests/test_helpers_test.cpp` the helpers, with runs in which tests crash, hang and fail.
