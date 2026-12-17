---
name: add-test
description: Use when writing a new test (every feature gets its tests first): a C++ test in tests/ or a Python test of a tool in tools/; to create it, run it, and see it fail correctly.
---

# Add a test

How the framework works: `docs/architecture/testing.md`. CLAUDE.md rule 3: tests first, each seen to fail.

1. **Before the code:** write the test and run it against the code as it is: it must fail, for the reason expected (a missing setting, a wrong value), not a typo.
2. **A C++ test:** in `tests/<topic>_test.cpp`, `#include "test.h"`, one `TEST(whatItShows) { ... }` per behaviour, named as a sentence in `camelCase` (`aRunTakesItsName`). A new file is listed in `tests/CMakeLists.txt`; a new test in a listed file needs nothing.
3. **Checks:** `CHECK_EQUAL(actual, expected)` for values (both printed on failure), `CHECK(condition)` otherwise. `REQUIRE` and `REQUIRE_EQUAL` only where going on makes no sense (a size before indexing).
    - **Expected output with a table, spacing or a running sum is worked out by a short Python script,** never by hand (the user's choice, Dec 13 2026, after three slips), nor copied from what Caracal printed.
4. **A Python test of a tool:** `unittest`, in `tools/test_<tool>.py` or beside the tool (`tools/hooks/test_claude_hooks.py`); a file named `test_*.py` under `tools/` is run by the suite without being listed.
5. **Error messages are a feature:** each kind is tested by a `tests/messages/<layer>/fail_*.car` file, the expected messages written above their lines; write the code, run `python -I tools/update_messages.py`, read the comments it adds (`docs/architecture/testing.md`, "Message tests").
6. **Deterministic** (rule 9): no real time, no randomness without a fixed seed, no order between tests (each sets up what it needs).
    - A new way to make, move, change or free a list also goes in `tools/random_lists.py`, whose random programs are compared with Python's.
    - **A new rule is tried beside the old ones** (the user's choice, Dec 14 2026): in an `if`'s branches, a loop, moved, a part moved, looked at, in a function calling itself. Twice on one line: a new place, use or line joins `tests/every_use_test.cpp` (the user's, Dec 15). A refusal added or lifted: try every line reaching it, `=`, `a, b = ...`, unpacked from a call, a swap (the user's, Dec 17).
7. **No adjacent string literals** in C++ (`"a " "b"`): clang-format does not settle on a layout for them. Join with `+`.
8. **Shared helpers** go in one `tests/<topic>_helpers.h`, never copied between test files.
9. **While iterating:** build from Bash, MSYS2's ucrt64 bin first on PATH (`docs/architecture/build.md`), `nice -n 10 ninja -C build/debug tests.exe`, then `nice -n 10 build/debug/tests.exe <part of the name>`.
    - A Python test: `python -I -B tools/<file>.py` after deleting that folder's `__pycache__`.
    - **Before each commit, the related tests only; the whole suite once, before merging** (the user's choice, Dec 12 2026): name the words of what changed and of its neighbours (list printing: `list print tuple`). The whole suite is the `merge-branch` skill's step 2.
10. **See it catch a bug:** once it passes, plant a bug in the code it guards (flip a comparison, drop a term, skip a step), rebuild, and watch the test fail with the expected values. A test no planted bug can fail is rewritten. Say in the reply which bugs it caught.
    - **A plant keeps every type** (the wrong part of the same type, parts in reverse): one changing a type crashes LLVM or the checker instead of failing a test. **A crash is no catch** (the user's rule, Dec 14 2026): replace that plant by one that fails a test before merging, as only that shows the test checks its answer.
11. **Plant with `tools/plant.py`,** never a script of your own: write the plants file with Write in the scratchpad, then `nice -n 10 python -I tools/plant.py <file>` (its format: `docs/architecture/testing.md`, "Planting bugs"). It undoes and rebuilds by itself; after a killed run, `--restore`. Never `git checkout` on a file holding other uncommitted work.
