# Phase 4: finished steps, part 4

Moved here from `ROADMAP.md` by `tools/roadmap.py`, each under the steps it belongs to.

**Lists, slices and `last` > Lists compared, `xs == ys`, searched, `x in xs`, and sorted; had no step > `<`, `<=`, `>` and `>=` built on tuples and lists, every part; different lengths and empty lists stop (comparisons.md)**

- [x] Tuples, chains among them; `tuple-order` (COMPARING_LISTS.md)
- [x] The four on tuples in the table of every operation on every type (`tuple-order`)

**Lists, slices and `last` > Lists compared, `xs == ys`, searched, `x in xs`, and sorted; had no step > `<`, `<=`, `>` and `>=` built on tuples and lists, every part; different lengths and empty lists stop (comparisons.md) > Lists and slices of numbers; `list-order` (COMPARING_LISTS.md)**

- [x] Its tests, seen to fail

**Lists, slices and `last` > Lists compared, `xs == ys`, searched, `x in xs`, and sorted; had no step > `<`, `<=`, `>` and `>=` built on tuples and lists, every part; different lengths and empty lists stop (comparisons.md)**

- [x] Lists and slices of numbers; `list-order` (COMPARING_LISTS.md)
    - [x] The four signs built, with the stops and the errors
- [x] The suite tells a skipped part from a passed one, `suite-tells-skips` (testing.md)
- [x] A merge needs a recorded pass of its files, `merge-needs-pass` (RECORDED_PASS.md)
- [x] A chain of lists, `low < p < high`, looks at every length first (comparisons.md)
- [x] Fix: a chain of four sides, `a < b < c < d`, crashes the compiler, `long-chains`
- [x] Every block, question and reminder of Claude's hooks counted by itself, `hook-counts` (HOOK_COUNTS.md)
- [x] The blocks of before, read once from Claude Code's session logs, `older-blocks` (HOOK_COUNTS.md)
- [x] Git's own hooks counted too, `git-hook-counts` (HOOK_COUNTS.md)
    - [x] Its tests, seen to fail
- [x] Lists of lists, tuples and structs, and lists inside tuples; every row's length looked at; `list-order-inside`
    - [x] Its tests, seen to fail
- [x] Long lists of numbers timed, and compared many at a time where it helps: `list-order-blocks`
- [x] The random programs, with `<` on tuples too: `random-order`

**Lists, slices and `last` > Lists compared, `xs == ys`, searched, `x in xs`, and sorted; had no step**

- [x] `<`, `<=`, `>` and `>=` built on tuples and lists, every part; different lengths and empty lists stop (comparisons.md)
    - [x] The lesson, cheat sheet and README: `lesson-list-order`
- [x] Decide first: functions comparing lists that may be empty: none (comparisons.md): `lists-maybe-empty`
- [x] Decide first: sorting in place, or a new list too: both, `xs.sort()`, `xs.sorted()` (sorting.md): `decide-sorting`
- [x] `xs.len()` instead of `len(xs)`, the old way an error with its fix (calls.md): `len-method`
    - [x] Its tests, seen to fail

**Lists, slices and `last`**

- [x] A row's length asked, or a row printed, leaves its list waiting; a slice changed settles it (lists.md): `row-length-waits`

**A rule built narrower than it says is noticed (BLIND_READER.md)**

- [x] A trial of the blind reader, `blind-reader-trial`: it foresaw one of the two bugs (BLIND_READER.md)
- [x] Its skill, run in each step that builds or changes a language rule: `blind-reader-skill`
    - [x] Its script's tests, seen to fail

**Phase 4**

- [x] A rule built narrower than it says is noticed (BLIND_READER.md)
    - [x] A table for waiting lists, every place by every use, expected from the rules: `waiting-list-table` (waiting-table.md)

**Lists, slices and `last` > Elements taken out of a list and put in, before sorting (the user's choice, Dec 27 2026; taking-out.md)**

- [x] Tests: `xs.remove(1)` and `xs.remove(last)`, of every kind of element, refused where a list can't change
- [x] `xs.remove(i)` built, giving the element, and `last` in its brackets: `taking-out-of-lists`
- [x] Its lines in the random programs and the cheat sheet
- [x] Several `last`s on one line of `remove`s tested, from the blind reader: `taking-out-of-lists`
- [x] `f(last)` as a file's first line crashed the compiler: `taking-out-of-lists`
- [x] Its section in the lists lesson, shown to the user first: `lesson-remove`

**Lists, slices and `last` > Names by name, positions by position, conflicts errors (the user's choice, Dec 27 2026; arguments.md)**

- [x] Tests: every call of the rule, methods, structs built with lent fields, `print`
- [x] Built, with a conflict's message naming both sides
- [x] Its lines in the functions lesson and the cheat sheet

**Lists, slices and `last`**

- [x] Names by name, positions by position, conflicts errors (the user's choice, Dec 27 2026; arguments.md)

**Phase 4**

- [x] The progress window names its runs and shows their real share (the user's choice, Dec 27 2026; progress-window.md)
    - [x] Named with no --name given: ninja and cmake "Build", `tests.exe` "Tests", the Python tools as in `row_name`
    - [x] Those names in one place for the starter and the hook; `--name` still wins
    - [x] `ninja --quiet` refused in the starter, as it hides the count

**Lists, slices and `last` > Elements taken out of a list and put in, before sorting (the user's choice, Dec 27 2026; taking-out.md) > The quick way, `xs.remove(i, keepOrder = false)`, the last one put in the gap (the user's choice, Dec 28 2026)**

- [x] Tests: every kind of element, the last one itself, a bool worked out as the program runs, its messages
- [x] Built, its lines in the random programs and the cheat sheet: `quick-remove`

**Lists, slices and `last` > Elements taken out of a list and put in, before sorting (the user's choice, Dec 27 2026; taking-out.md)**

- [x] The quick way, `xs.remove(i, keepOrder = false)`, the last one put in the gap (the user's choice, Dec 28 2026)
    - [x] The blind reader's cases as tests, a name still looking at the row that moves first: `quick-remove`
- [x] `xs.removeWhere(x => x < 0)` built, giving back the ones that went (taking-out.md)
    - [x] Tests, seen to fail: every kind of element, where a list lies, beside others on its line, its messages
    - [x] Built, its lines in the random programs, the cheat sheet and lesson 9
    - [x] A blind reader, planted bugs

**Phase 4**

- [x] Lists, slices and `last`
    - [x] Elements taken out of a list, before sorting (the user's choice, Dec 27 2026; taking-out.md)
- [x] The milestone: the particle box in `examples/`, the leak report empty (heap.md): `ideal-gas`
    - [x] As an ideal gas, its pressure at the walls against `P A = N k T` (the user's choice, Dec 28 2026)

**Benchmark: the particle box in Caracal and in C++, both timed, so the speed gap is measured, not guessed**

- [x] The box timed, the numbers in `README.md`, Python's and numpy's beside: `particle-box-benchmark` (benchmark.md)
    - [x] Decided: plain Python and numpy both, numpy in the benchmark only
    - [x] Tests: the gas taken from the example, answers compared, the table; every program's answer the same
    - [x] `tools/benchmark.py`, the box in C++, Python and numpy in `benchmarks/`
    - [x] The table in `README.md`
- [x] The drum and Fibonacci, timed next, written with today's features: `examples-newer-features`
- [x] The other examples written again from scratch with today's features: `remade-examples`

**Benchmark: the particle box in Caracal and in C++, both timed, so the speed gap is measured, not guessed > Every example timed against C++ and Python, not the box alone (benchmark.md)**

- [x] The tool times several examples: the box, the throw and the drum: `benchmark-examples`
- [x] The planets, with `fastPower` beside, bounce, Fibonacci, the integrals and the interference: `benchmark-rest`
- [x] The examples' test waits as long as the suite does: `benchmark-rest`

**Benchmark: the particle box in Caracal and in C++, both timed, so the speed gap is measured, not guessed > Every example timed against C++ and Python, not the box alone (benchmark.md) > Decimal powers made the nearest, then quicker, before the table (powers.md)**

- [x] Research: a general power that is right, and one for small whole powers, with a rough trial (POWERS.md)
- [x] Lasting tests against exact arithmetic, `powf`, `sin` and `cos` too: `nearest-powers`
- [x] LLVM's maths headers from its newest source, pinned, as no release has the fix: `nearest-powers`
- [x] Small whole powers of our own, `x³` to `x⁸`, `x⁻²` to `x⁻⁶`, any `f32` one to 128 (powers.md)

**Benchmark: the particle box in Caracal and in C++, both timed, so the speed gap is measured, not guessed > Every example timed against C++ and Python, not the box alone (benchmark.md)**

- [x] Decimal powers made the nearest, then quicker, before the table (powers.md)
    - [x] The planets timed again

**Benchmark: the particle box in Caracal and in C++, both timed, so the speed gap is measured, not guessed**

- [x] Every example timed against C++ and Python, not the box alone (benchmark.md)
    - [x] One table in `README.md`, each loss with its reason

**Benchmark: the particle box in Caracal and in C++, both timed, so the speed gap is measured, not guessed > What overflow and index checks cost, whether they block vectorising, and which ones LLVM removes**

- [x] LLVM told that writing a number never changes a list's address or length: `number-promise`

**Snake, played in a window of our own, before the rest of the phase (the user's ask, Dec 28 2026; window.md)**

- [x] Research the rest: Windows' window and key calls, scaled screens, a test with no window popping up

**Phase 4**

- [x] Snake, played in a window of our own, before the rest of the phase (the user's ask, Dec 28 2026; window.md)
    - [x] A window that opens, shows one square and closes; its file apart, to move out once there is `import`
    - [x] Keys read, squares in colours, a steady number of frames a second
    - [x] `examples/snake.car`; its rules run today, in `build/kept/snake/`
- [x] A session starting on a PC without the delete guard says so (hooks.md): `delete-guard-warning`

**Benchmark: the particle box in Caracal and in C++, both timed, so the speed gap is measured, not guessed > What overflow and index checks cost, whether they block vectorising, and which ones LLVM removes > One test in front of a loop, unchecked if every index fits (CHECKS_COST.md, branch `test-before-loop`)**

- [x] The tests: the same output and errors with the setting on and off
- [x] Lists whose length is known before the loop
- [x] Rows of a grid, their lengths and addresses read ahead once the checks before them pass

**Benchmark: the particle box in Caracal and in C++, both timed, so the speed gap is measured, not guessed**

- [x] What overflow and index checks cost, whether they block vectorising, and which ones LLVM removes
    - [x] One test in front of a loop, unchecked if every index fits (CHECKS_COST.md, branch `test-before-loop`)
        - [x] Every row of the benchmark timed again, and the README's table

**Benchmark: the particle box in Caracal and in C++, both timed, so the speed gap is measured, not guessed > A struct's fields sorted in memory where that makes it smaller (structs.md): `struct-field-order`**

- [x] Decided, with sizes and times (STRUCTS_IN_LLVM.md); its tests

**Benchmark: the particle box in Caracal and in C++, both timed, so the speed gap is measured, not guessed**

- [x] A struct's fields sorted in memory where that makes it smaller (structs.md): `struct-field-order`
    - [x] Built, where fields lie decided in one place, for the GPU to change later
- [x] Borrows marked `noalias` for LLVM, as Rust does, wherever the overlap rule promises no overlap
- [x] Hook: the suite waits for the answer of a commit sent beside it (the user's choice, Dec 29 2026)
- [x] Number types apart: LLVM told that writing an `f64` never changes an `i64` (NO_OVERLAP.md)
    - [x] Its tests: a loop that gains, and numbers of every type written whole

**Benchmark: the particle box in Caracal and in C++, both timed, so the speed gap is measured, not guessed > Our own `memcpy`, `memset` and maths functions timed against the C library's, tuned where they lag**

- [x] `sine-with-fma`: the sine with FMA, chosen while running: the same bits, nearly twice as fast (MATHS_FUNCTIONS.md)

**Phase 4**

- [x] Benchmark: the particle box in Caracal and in C++, both timed, so the speed gap is measured, not guessed
- [x] `numpy-everywhere`: every example timed in numpy too, no gap in the README's table (benchmark.md)
- [x] Close the phase: its milestone run, its lessons checked, the docs reviewed: `docs-review-phase4`
