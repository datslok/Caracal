# Tests side by side

Research for running `tests.exe`'s tests several at once, asked for by the user as the whole suite had grown slow. Checked Dec 15 2026 on the linked pages, read by an agent that quoted them, unless marked otherwise.

## Measured here

Release build, 16 threads, below-normal priority, in a copy of the repo:

| Copies of `tests.exe` | 1 | 4 | 8 | 12 |
|---|---|---|---|---|
| The C++ tests | 147 s | 45 s | 28 s | 23 s |

- **How they were split:** fixed shares of about equal time by last run's times, each copy with a temporary folder of its own.
- **Where the time goes:** 1167 tests, 590 of them 0.05 s or more, the longest 4.7 s (`everyExampleRunsCleanly`). Most build a program at `-O0` and `-O2` and run both; a small example took 45 ms to build and 50 ms for its first run.
- **The Python tests:** about 30 s one after another, 15 s of it `tools/test_random_programs.py`.
- **What broke:** `whatAProgramLeavesRunningEndsWithIt`, with 8 and 12. Two Unicode tests failed in every run, one copy too, as the experiment left out the downloaded data.

## What others do

| Who | Processes | Order | Tests that can't share |
|---|---|---|---|
| [gtest-parallel](https://raw.githubusercontent.com/google/gtest-parallel/master/gtest_parallel.py) | One a test | Slowest first by saved times, "so that faster ones can be finished in parallel" | `--serialize_test_cases`: one test of a group at a time |
| [LLVM's lit](https://llvm.org/docs/CommandGuide/lit.html) | Not said on the page | Failed last time first, then "descending execution time", from `.lit_test_times.txt` | Not on the page |
| CTest | One a test *(from memory)* | "Descending order of [cost](https://cmake.org/cmake/help/latest/prop_test/COST.html)", an average of earlier runs | [`RUN_SERIAL`](https://cmake.org/cmake/help/v4.1/prop_test/RUN_SERIAL.html) *(search summary)*: beside no other test |
| [nextest](https://nexte.st/docs/design/why-process-per-test/) (Rust) | One a test, so one test's broken memory or environment can't reach another | Not looked up | [Groups](https://nexte.st/book/test-groups) with a limit *(search summary)* |

- **Starting a process** "is quite slow on Windows", nextest's own page says. Here 1167 starts would each load LLVM too, and each would compile the runtime libraries again.
- **How many at once:** lit takes one per processor by default.

## Why that test broke

It starts a program that leaves `ping` running, then looked at once whether `ping` was gone. Closing a job ends its processes, but Windows' [`TerminateProcess`](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-terminateprocess) "is asynchronous; it initiates termination and returns immediately", so a busy machine can still show one that is ending. Closing a job works the same way: under load the old test failed 59 of 80 runs, and none once it waited for `ping`'s end, which came within the 5 s allowed. The job itself doesn't signal when it is empty; that takes a completion port ([Raymond Chen](https://devblogs.microsoft.com/oldnewthing/20130405-00/?p=4743)).

## What tests share here

- **Temporary folders:** `freshFolder` empties `caracal_tests/<name>`, and every `tests.exe` uses `libraries` there, so two at once delete each other's files. Two more tests write fixed names beside it (`color_test.cpp`, `source_test.cpp`).
- **The times file,** rewritten whole at the end of each run.
- **In one process:** the outcome being recorded is a global, `watchdog_test.cpp` sets an environment variable, and the watchdog ends the whole process. Threads would need each of these changed.
- **The clock:** `watchdog_test.cpp` sleeps 100 to 300 ms and `program_cache_test.cpp` 100 to 200 ms, expecting things to have happened, or not, by then.

## Builds and tests timed again (Dec 19 2026)

Asked by the user: is every part as fast as it can be? Each timed once, release, low priority, 8 cores with 16 threads. **The user kept all of it as it is.**

| Part | Now | Tried |
|---|---|---|
| Build from nothing | 115 s | 90 s with `-g1` for `-g`; 80 s with precompiled headers too |
| Rebuild after one checker file | 11 s | 7 s with `-g1` |
| Rebuild after one test file | 8 s | 5 s with `-g1` |
| The C++ tests, 1281 | 49 s at 8 at once | 41 s at 12, 40 s at 16 |
| Python tests and checks | 13 s | Beside the C++ tests: not tried |
| 1000 random programs | 31 s | Nothing |

- **`-g1` in release:** `tests.exe` 91 MB instead of 497; a debugger there would no longer show local variables.
- **Precompiled headers** gain about 0.2 s on a small rebuild; `<filesystem>` among them brings in `std::quoted`, which breaks `tests/message_files.cpp`.
- **Linking** `tests.exe` takes 2 s, so a faster linker gains little.
