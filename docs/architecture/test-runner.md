# The test runner

Covers: `tests/helpers.h`, `tests/helpers.cpp`, `tests/run_plan.h`, `tests/run_plan.cpp`, `tests/test_result.h`, `tests/test_result.cpp`, `tests/watchdog.h`, `tests/watchdog.cpp`, `tests/step_record.h`, `tests/step_record.cpp`, `tests/test_helpers_test.cpp`, `tests/watchdog_test.cpp`

How `tests.exe` shares the tests out between helpers and ends a hung one; the rest of testing: [testing.md](testing.md).

## Eight at once

`tests.exe` runs no test itself: it starts helpers, copies of itself (`tests.exe --helper …`), and gives each a new test whenever it has finished one ([research](../research/PARALLEL_TESTS.md); the user's choice, Dec 15 2026). When built, it took a run from 147 s to 24.

- **The plan** (`planRun`, `tests/run_plan.h`): slowest first by last run's times, so no long test is left for the end; then the `TEST_ALONE` ones, one at a time. One helper per second of work expected, 8 at most, so a run of a few quick tests starts one.
- **A crash or a hang costs its own test:** the helper ends with it, the run prints `CRASHED name, exit code 0x…` or `TIMED OUT name after 10 s; waiting since 08:21:56.982 for: program.exe to end`, and a new helper takes the next test.
- **Set-ups before the helpers** (`test::SetUp`, `tests/test.h`, registered as tests are): run once by the run, and the helpers inherit what they set in the environment. The one there is: `caracal.exe --version`, run once (`tests/run_command_test.cpp`; the user's choice, Dec 17 2026). A `caracal.exe` Windows has never seen, after each rebuild, waits about 4 s on its first run, most likely Defender checking its hundreds of MB, and 8 runs at once all wait for it (3.84 s first, 0.02 s after, three times); inside a test, under the suite's load, it passed the 10 s and timed out the 8 slowest tests that run caracal. Weighed: a Defender exclusion for `build/`, which might speed builds too, but is a setting on one machine, needing admin, that no clone gets. Cost: one run of caracal per `tests.exe`, 0.03 s when seen.
- **What a hung test waited for** (`tests/step_record.h`; the user's go, Dec 17 2026, after a stall seen three times): the helper writes `step.txt` in its own temporary folder, "the test's own code" as each test starts and after each program it runs, and before each of `runProgram`'s waits what it waits for: Windows starting the program, its end, or its end once stopped at its limit. A killed helper can't say it, so the run reads the file and adds it to the `TIMED OUT` line; a new helper's old file is deleted first. Cost: three small file writes per program a test starts.
- **Two pipes each** (`tests/helpers.cpp`): the test's number goes out, its seconds and failures come back (`tests/test_result.h`). The number means the same test in every copy, as all sort them alike. A helper whose pipe closes ends.
- **A temporary folder each,** `caracal_helpers/<number>` in the user's, set as the helper's `TMP`, so no two write one file. A test still can't rely on another's, or on running before it.
- **Helpers never outlive the run,** killed or not: they share a job object that closes with it.
- **Cost:** the run takes the tests' whole time over the helpers, and never less than its slowest test.

## The timeout

Every run has a timeout (CLAUDE.md rule 11), built into `tests.exe` so it holds however the run is started. In each helper a watchdog thread (`tests/watchdog.h`) watches each test in turn, then the helper's exit; past the limit it ends the helper, and the run prints `TIMED OUT <test> after 10 s`. It ends it by `TerminateProcess`: `_Exit` still lets each library tidy up, and LLVM's waits for ever there for threads Windows has stopped (`aHungRunThatUsedLlvmEndsAtItsLimit` starts a `tests.exe` that hangs). It is never destroyed, so it still watches after `main` returns. The run has one too, 5 s longer, for a helper that never answers.

- **What it can't catch:** a hang inside Windows' own end of a process after `main` returns, which stops every other thread first, the watchdog's too. A program that uses lld must call `llvm_shutdown()` before that point, or LLVM's thread pool hangs it there (`docs/architecture/compiling.md`); `tests/build_helpers.cpp` does.
- **The runtime's shared stand-ins:** `test_heap.h`, a heap on a fake page source that counts every take and give, and a leak report's places table; `fake_stack.h`, a made-up stack walked by stand-ins for Windows' calls and a hand-made stack table.
- **Programs the tests build** run as caracal runs them (`driver/start_program.h`): in a job object, with their own timeout, 4 s (`programTimeoutMilliseconds`), past which they and all they started are ended (`tests/process_helpers.h`): run at `-O0` and `-O2`, both fit in the test's 10 s, so a program looping for ever fails its test and the run goes on.
