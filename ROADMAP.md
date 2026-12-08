# Roadmap

Caracal: a programming language that reads like Python, is written like maths and runs like C++, for games, simulations, ClowderOS's apps and quick prototyping. Fast and easy.

Each phase ends with a **milestone**: something you can run and see. A phase is done when its milestone works and has tests.

Each step is one short line: what it builds, its branch names and the doc holding its plan. The language itself: [docs/DESIGN.md](docs/DESIGN.md).

**Principles**
- Fast and easy: every feature is weighed against games, ClowderOS apps and prototyping.
- No hidden costs: cost grows with what a program uses.
- Build it ourselves to learn: the front end by hand, LLVM for machine code.
- Measure before optimising.

**Status:** phases 0 to 2 done; **phase 3, numbers and functions, is current.**

---

## Phase 0: Design and research (done, Dec 1 2026)

Milestone ✔: the core language decided and written down, its research checked, the later phases planned.

- [x] Repo, `.gitattributes` (LF), README, ROADMAP, CLAUDE.md, the design doc: `repo-setup`
- [x] Docs rules and skills from Ocelot (`docs.md`, `compact-docs`, `docs-review`), `new-session` skill: `ocelot-conventions`, `new-session-skill`
- [x] Core decisions in `docs/design/`; the rest wait for their phase (`docs/DESIGN.md`, "Still open")
- [x] Research: the claims made from memory checked, other languages compared, [plan](docs/research/LANGUAGE_PLAN.md): `research-pass`
- [x] The phases below re-planned from the research: `replan-phases`
- [x] Docs review closes the phase (`docs-review` skill): `docs-review-phase0`

## Through every phase

- **A tiny program runs end to end first,** then each phase widens it; nothing waits for a whole stage to be finished.
- **Lessons as we build:** each phase ends with its "Learn Caracal" lessons in `docs/learn/`; every example in them is a test.
- **Examples:** `examples/` grows each phase; they teach people and agents alike.
- **Compile time measured** from phase 2 on (Rust's top complaint); **error messages** are a feature, each with a test.
- Each phase gets its detailed steps when it starts.

## Phase 1: Tooling (done, Dec 1 2026)

Milestone ✔: `caracal --version`, and a test seen to fail and pass.

- [x] What to take from Mewton, Ocelot and ClowderOS: [FROM_SIBLINGS.md](docs/research/FROM_SIBLINGS.md), `from-siblings`
- [x] The rules and the build system decided from it: `sibling-rules`, `build-system-choice`
- [x] Personal-info check in git's hooks (`tools/personal_check.py`), from Ocelot: `personal-check`
- [x] Docs check (`tools/docs_check.py`): budgets, roadmap lines, the index, layers: `docs-check`
- [x] Claude hooks: forbidden flags, branch flow, the roadmap line, slow runs ask, docs reminders: `claude-hooks`
- [x] LLVM's developer package in MSYS2, 23.1.3 as the shared Clang, so nothing shared changed: `llvm-dev`
- [x] `docs/LAYOUT.md`: the compiler's layers, researched, the user's OK: `compiler-layers`
- [x] `.clang-format`, the format check and its hook, from Ocelot: `code-style`
- [x] CMake and Ninja, the test framework, settings, `visible_tests.ps1`, the Stop hook, `caracal --version`: `cmake-presets`, `test-framework`, `settings-version`, `visible-tests`, `leftover-hook`, `readme-build`
- [x] `add-test` skill, from ClowderOS: `add-test-skill`
- [x] Docs review closes the phase (`docs-review` skill): `docs-review-phase1`

## Phase 2: First program (done, Dec 1–2 2026)

Milestone ✔: `caracal run fib.car` prints Fibonacci numbers; a typo gives a clear error with line and column.

- [x] Research: [lexer](docs/research/LEXER.md), [parser and errors](docs/research/PARSER_AND_ERRORS.md), [Windows back end](docs/research/BACKEND_WINDOWS.md): `research-first-program`
- [x] Decisions: messages, names, numbers, precedence, chains, the compiler's insides: `decide-first-program`
- [x] Foundations: `base/` (interning, index vectors), `source/` (files, line and column), `diagnostics/`: `foundations`
- [x] `print(42)` end to end, each layer at its smallest, linked by lld with no C library; a timeout per test: `print-42`
- [x] Message tests: expected messages above their lines in `.car` tests, the update tool: `message-tests`
- [x] Unicode tables generated: names, subscripts, primes, [NFC](docs/research/NFC.md), look-alikes: `unicode-tables`
- [x] The lexer in full: names, indentation, numbers, maths symbols, superscripts, `%`: `decide-lexer-names`, `lexer`, `remainder-operator`
- [x] The parser in full: the [operator table](docs/research/PRECEDENCE.md), chains, blocks, recovery: `parser`
- [x] The checker: functions in any order, types, `:=`, "did you mean" ([CHECKER.md](docs/research/CHECKER.md)): `checker`
- [x] Lowering widened: functions, calls, `if`, loops, run-time errors ([LOWERING.md](docs/research/LOWERING.md)): `lower-slice`
- [x] Decimals at run time: printing them, `//` and `%` ([PRINT_DECIMALS.md](docs/research/PRINT_DECIMALS.md)): `print-decimals`
- [x] Messages' JSON form, help lines, exact fixes, colour, the limit of 20 ([DIAGNOSTICS_FORMS.md](docs/research/DIAGNOSTICS_FORMS.md)): `diagnostics-forms`
- [x] `caracal run` and `build`: the cache, the exit code, the timeout, the job object ([RUN_COMMAND.md](docs/research/RUN_COMMAND.md)): `run-command`
- [x] Milestone: `examples/fib.car`, its typo, compile time measured, the first lessons ([COMPILE_TIME.md](docs/research/COMPILE_TIME.md)): `fib-milestone`
- [x] Docs review closes the phase (`docs-review` skill): `docs-review-phase2`

## Phase 3: Numbers and functions ← current

Milestone ✔: a projectile simulation printing a table (`examples/projectile.car`).

- [x] Lesson 4 split into choices and loops, three programs at most a page (the user's choice): `split-loops-lesson`
- [x] A body on its header's line: `if n < 2: return n`, `f() := x -= 1`, no `;` ([syntax.md](docs/design/syntax.md)): `one-line-bodies`
- [x] A `;` gets a help line, "one instruction goes on a line": `semicolon-help`
- [x] A run-time error's call stack, a table of our own ([CALL_STACK.md](docs/research/CALL_STACK.md)): `call-stack`
    - [x] Researched; decided: our own table, one line a call, repeats folded, 50 and 50: `research-call-stack`, `decide-call-stack`
    - [x] Every function gets `uwtable`, so Windows can walk the stack through it; only leaves go without: `stack-capture`
    - [x] Lowering gives LLVM each function's and call's place, as DWARF in the object; lld drops it: `debug-locations`
    - [x] A source file named relative to the folder `caracal` runs in, in messages and the stack: `relative-names`
    - [x] The compiler reads those back after codegen and writes our own table, and its lookup, in: `stack-table`
    - [x] The stack captured at an error and printed from the table: inlined calls, repeats folded, the limit: `stack-print`
    - [x] Compile time and program size measured before and after, in BUILDLOG.md: `stack-measure`
- [x] The runtime's rarely run pieces as machine code made when Caracal is built ([RUNTIME_OBJECTS.md](docs/research/RUNTIME_OBJECTS.md)): `runtime-library`
    - [x] Runs at once: a whole library already in the cache is never replaced: `library-race`
- [x] Running out of stack (endless recursion) stops with a message, not Windows' bare `0xC00000FD` ([STACK_OVERFLOW.md](docs/research/STACK_OVERFLOW.md))
    - [x] Researched; decided: the run-time error and its stack, an 8 MB stack, cycles folded: `research-stack-overflow`
    - [x] An 8 MB stack, the `stackMegabytes` setting, written into the program's header: `stack-size`
    - [x] A handler set up at start prints the error and stack from a reserved patch, exits 101: `overflow-handler`
    - [x] A test overflows with half the patch, so the printer's growth fails a test first: `overflow-handler`
    - [x] Repeating cycles of calls fold into one count, in every run-time error's stack: `fold-cycles`
- [x] Hooks against two mistakes at 3 (MISTAKES.md): backslashes in heredocs; a branch made and committed in one command: `mistake-hooks`
- [x] Two more at count: a roadmap tick by `sed -i` before the commit counts; `tests.exe` ignores capitals: `roadmap-hook-and-test-filter`
- [x] One more at count: a backup copied into `/tmp` or above the repo is blocked: `backup-hook`
- [x] Two more at count: C++ files a command changed are formatted; a word split across string literals refused: `format-hooks`
- [x] Builds and tests at low priority, checked by a hook; `timeout` no longer hides a program: `low-priority-runs`
- [x] `merge-branch` skill and a stricter `new-session`, from ClowderOS; roadmap items merge unasked: `merge-and-session-skills`
- [ ] Number rules, `->`, every type's overflow checks, `..` and `..<`, `const`, untyped parameters, tuples, named arguments
    - [x] Researched ([NUMBER_RULES.md](docs/research/NUMBER_RULES.md)): `research-number-rules`
    - [x] Decided: `wrap`, conversions, comparisons, powers, `by`, `<..`, recursion, tuples, `_`, arguments: `decide-*`
    - [x] Every number type, `i8` to `u64` and `f32`, each with its overflow checks ([NUMBER_TYPES.md](docs/research/NUMBER_TYPES.md))
        - [x] Decided: `-x` on an unsigned number is an error while compiling: `decide-unsigned-negation`
        - [x] The types in locals, parameters and returns; a written number fits the type it meets or is an error: `number-types`
        - [x] Written whole numbers exact at any size while compiling, to `wholeNumberBits`; only the final value fits: `exact-written-numbers`
        - [x] Overflow checks per type, signed and unsigned; the run-time message names the type: `number-types`
        - [x] `//` and `%` on unsigned types; `-x` on them refused; `u64` prints unsigned: `number-types`
        - [x] The message kind `number-too-large` renamed `number-doesnt-fit`, as it covers too small too: `rename-number-doesnt-fit`
        - [x] Printing an `f32` by its own shortest digits (Schubfach at f32's size): `f32-printing`
            - [x] Decided: no type mark (`0.1`, not `0.1f0`); an exponent from 10⁸ up: `f32-printing`
            - [x] The shortest digits and layout for `f32`, one table; `print` of an `f32` lowered: `f32-printing`
            - [x] Every `f32` checked against `std::to_chars`, a slow suite: `f32-printing`
            - [x] A written `f32` read straight to the nearest `f32`, not rounded twice through `f64`: `f32-reading`
    - [x] Decimals of written numbers worked out in the type they meet, as at run time; f32 `//` and `%` fixed: `decimals-in-their-type`
    - [x] Whole numbers of any two types compare by their true values
        - [x] Researched ([COMPARISONS.md](docs/research/COMPARISONS.md)): `research-true-value-compare`
        - [x] Decided: a written number out of the typed side's range, compared, with a warning: `decide-out-of-range-compare`
        - [x] Whole against whole, any two types; a written number out of range warns: `whole-compare-any-types`
        - [x] Whole against decimal, Python's exact way without big numbers, a runtime function: `whole-compare-decimal`
            - [x] Decided: written numbers against the other kind by true value, while compiling: `whole-compare-decimal`
            - [x] The runtime's exact compare, tested; lowering of typed pairs: `whole-compare-decimal`
            - [x] The checker's written numbers made exact, then every test run: `whole-compare-decimal`
        - [x] A written number in range warns too if every value answers alike (`lives >= 0`): `warn-always-true-in-range`
        - [x] An `f32` against an `f64` by true value, the f32 widened: `compare-f32-f64`
    - [x] `->` converts between number types
        - [x] Decided: below arithmetic, above comparisons, brackets after the type; same type quiet: `decide-*`
        - [x] Parsed in formulas; an operator after the type or a range beside it asks for brackets: `arrow-convert`
        - [x] Checked and lowered: whole to whole stops if it doesn't fit; to decimals nearest; decimal to whole refused: `arrow-convert`
    - [x] A whole number meeting a decimal becomes that decimal's type, `n + 0.5` (numbers.md): `whole-meets-decimal`
    - [x] Powers, `^`
        - [x] Researched ([POWERS.md](docs/research/POWERS.md)): `research-powers`
        - [x] Decided: decimal powers correctly rounded, LLVM libc's now, our own later: `decide-power-routine`
        - [x] Decided: `x^3` correctly rounded too; a fast whole-power function by name: `decide-whole-exponent-powers`
        - [x] Decided: any whole exponent type, the answer the base's; a decimal exponent the base's type: `decide-exponent-types`
        - [x] Whole to whole: written ones exact, a run-time loop by squaring, overflow and negative powers stop: `power-whole`
        - [x] Decided: only `libc/`, by a sparse git clone pinned to the release's commit: `decide-libc-fetch`
        - [x] LLVM libc's maths headers fetched at build time, pinned and checked: `fetch-llvm-libc`
        - [x] Decided: a whole number to a written negative power is a decimal, `10^-3`: `decide-written-negative-power`
        - [x] Decided: a huge whole exponent rounds but keeps its oddness, `(-2.0)^(2^53 + 1)` is `-inf`: `decide-huge-exponent`
        - [x] Decimal powers, correctly rounded, folded alike while compiling; exact shortcuts; `10^-3`: `power-decimal`
    - [x] `const`, worked out while compiling ([CONSTANTS.md](docs/research/CONSTANTS.md))
        - [x] Decided: a `const` acts as the number written in its place, untyped as Go's: `decide-const-type`
        - [x] Decided: a function may have its own, seen from their line on: `decide-local-const`
        - [x] Read `const g := 9.81` and `const h: f32 = 9.81`; other lines after `const` refused: `const-parse`
        - [x] The script's consts worked out first, in the order they need, loops reported; each use is its number: `const-top-level`
        - [x] A function's own consts, seen from their line on: `const-local`
        - [x] A const from a variable or a call refused; changing one refused; each message tested: `const-errors`
    - [x] Intervals and ranges as values, outside `for`, over every whole type; `<..` and `<..<`, each form tested everywhere
        - [x] Researched ([RANGES.md](docs/research/RANGES.md)): `research-ranges`
        - [x] Decided: without `by` an interval, with `by` its points: `decide-range-meaning`
        - [x] Decided: the words interval and range; `5 .. 1` empty, warned when written: `decide-interval-names`
        - [x] Decided: an interval's ends have one type, as a sum's sides: `decide-interval-end-types`
        - [x] A table of types built from types, an interval of `u8` its first: `type-table`
        - [x] Decided: `in` never chains, brackets beside another comparison: `decide-in-never-chains`
        - [x] `<..`, `<..<` and `by` read; `in` and `∈` inside formulas: `parse-interval-forms`
        - [x] Intervals as values: kept, passed, returned; `in` by true value; loops over every whole type: `interval-values`
            - [x] `Interval[f64]` and `Range[i64]` read as types, `[ ]` after a name parsed: `interval-values`
            - [x] `a .. b` and its open forms a value of type `Interval[T]`: kept, passed, returned
            - [x] Loops over interval values of every whole type, safe at the type's largest
            - [x] `in` against an interval, by true value
        - [x] Decided: a range's points are `start + k·step` between its ends: `decide-range-points`
        - [x] Decided: a step of 0 is an error, while compiling if written, else when the range is made: `decide-zero-step`
        - [x] Researched and decided: a step of any whole type, by its true value: `research-step-type`
        - [x] Ranges (`by`): last point fixed when made, `in` on the points, loops up or down: `range-values`
        - [x] The empty warning, the decimal interval's loop error; each form tested everywhere: `interval-messages`
        - Later, each decided when first needed: length, equality, printing, indexing, decimal steps
    - [x] Untyped parameters, made once per type called with; recursion typed by a `return` above; always-true warns only if so for all
        - [x] Researched and decided: uncalled names, errors in copies, alike merged: `research-untyped-parameters`
        - [x] Bodies checked on demand: paused at a call needing another's return type, on the checker's own stack: `function-copies`
        - [x] Copies once per argument types: a parameter's type left out, keyed by what each call gives: `copies-per-argument-types`
        - [x] An uncalled function's mistakes checked, but none built on an untyped parameter: `uncalled-names-checked`
        - [x] A `return` above the self-call settles the type, a written number too: `return-above-self-call`
        - [x] Errors in copies: the failing line, the calls in notes (10, a setting), alike merged: `errors-in-copies`
        - [x] Always-true warns only if so in every copy: `always-true-every-copy`
        - [x] One machine function per copy, in a fixed order; the call stack names the copy: `copy-names-in-stack`
    - [ ] Tuples, unpacking and `_`
        - [x] Researched ([TUPLES.md](docs/research/TUPLES.md)) and decided: `r[0]`, `:=` names, `a, b = b, a`, `==`: `research-tuples`
        - [x] Tuple values: `(a, b)`, `(low := a, high := b)` made, kept, printed; `r.low`, `r[0]` read: `tuple-values`
        - [x] Decided: every part named or none, `(1, high := 2)` an error: `all-or-no-names`
        - [x] Decided and built: a part changes as its variable does, `r.low = 1.0`, `pair[1][0] = 5`: `change-one-part`
        - [x] Unpacking `a, b := r`, nested, with `_`; a wrong count an error while compiling: `unpacking`
        - [x] Decided and built: names go bare, `(x, _) := pair` an error with its fix: `bare-unpacking-names`
        - [x] Several changed at once, `a, b = b, a`, the whole right side first; `x, v := 0.0, 1.0`: `several-changed-at-once`
        - [ ] Tuple parts changed together, `r.low, r.high = r.high, r.low`, with `i, x[i] = 1, 2`'s decision
        - [x] Tuple types written, `-> (low: f64, high: f64)`; swapped names an error; `==` and `!=`: `tuple-types`
        - [x] Tuples passed and returned, copies per tuple type, the limit of 128 nested copies
            - [x] Decided: returned tuples join their names; types past 3 deep shortened `…`: `decide-tuple-return-names`
            - [x] Passed and returned, one LLVM value; copies per tuple type; returns join names: `tuples-in-calls`
            - [x] The limit of 128 nested copies, a setting; types in messages cut at depth 3: `nested-copy-limit`
            - [x] Decided and built: a message names a written tuple's numbers "whole number": `written-tuple-wording`
    - [x] Named arguments and default values
        - [x] Researched ([NAMED_ARGUMENTS.md](docs/research/NAMED_ARGUMENTS.md)); decided: any order, defaults last, untyped: `research-named-arguments`
        - [x] Read: `f(1, b = 2)` and `x = 1`, `x: f64 = 1` in parameters; default-less after defaulted refused: `named-arguments-parse`
        - [x] Matched by place then name; unnamed after named, unknown, twice, missing, too many: each a message: `named-arguments-match`
        - [x] A call pausing for its copy matches its arguments first, so names out of order pick the right copy: `named-arguments-copy-key`
        - [x] Defaults checked at definition, once: a later parameter refused, a typed one must fit: `defaults-at-definition`
        - [x] Left out, filled by a small function per call shape, always inlined, hidden from the stack: `defaults-filled-in`
- [x] The recursion message's exact fix, `fib(n: i64) -> i64 :=`, typed from the returns below: `recursion-exact-fix`
- [x] A missing parameter type's help guesses from the calls (`n: i64` for `fib(i)`): came with `recursion-exact-fix`
- [x] `true` and `false` built in, printed, and their type's spelling: researched, then decided
    - [x] Researched and decided: `bool`, `true` and `false`, messages say "a bool": `booleans-research`
    - [x] Keywords, values and `bool` as a type; never warned always true; consts and defaults: `true-false`
    - [x] Printed as written; `True` and `False` get the sure fix "write `true`"; the lesson on conditions: `true-false`
- [x] The message kind `not-true-or-false` renamed `not-a-bool`, as its words say: `rename-not-a-bool`
- [x] The recursion help also suggests moving the base case, a `return` in an `if` below the call, above it: `recursion-move-return-help`
- [x] `inf`, `∞` and `nan` meeting an `f32` were 0.0: given their f32 values: `f32-inf-nan`
- [x] A mistake at count: a command throwing work away must run alone, never chained (a hook): `hook-discarding-commands`
- [x] Maths functions the milestone needs: `sqrt`, `sin`, `cos`, `floor`, `round`, `trunc`, `clamp`, `fastPower`; researched first
    - [x] Researched ([MATHS_FUNCTIONS.md](docs/research/MATHS_FUNCTIONS.md)); `sin` and `cos` measured: `maths-functions-research`
    - [x] Decided ([maths.md](docs/design/maths.md)): ties even, misfits stop, `sqrt(-1.0)` `nan`, `clamp(x, 0 .. 255)`, `fastPower`, built in, `sin` exact: `maths-functions-research`
    - [x] One table of built-in maths functions, called like any function; `sqrt` and `√`, a written negative warned: `maths-sqrt`
    - [x] `floor`, `round`, `trunc` to `i64`, stopping when it doesn't fit; written ones worked out while compiling: `maths-rounding`
    - [x] `sin` and `cos` from LLVM libc in the runtime, correctly rounded, folded alike while compiling: `maths-sin-cos`
    - [x] An interval of two written ends takes the type it meets, as a written tuple does: `written-intervals`
    - [x] `clamp(x, interval)`: empty stops, an open end the nearest inside; `clamp(x, 0, 255)` gets the sure fix
    - [x] `fastPower(x, n)`: `^` by repeated squaring, decimals a few last digits off: `maths-fast-power`
    - [x] Lesson 7, maths functions; `examples/projectile.car` uses them, replacing `ball_throw.car`: `maths-lesson`
- [x] `π` and `pi` built in (decided, [names.md](docs/design/names.md)); one-letter names get no "did you mean": `built-in-pi`
- [x] Numbers lined up in a table's columns: the formatting decision (DESIGN.md "Still open"), then built
    - [x] Researched ([NUMBER_TABLES.md](docs/research/NUMBER_TABLES.md)): `research-number-tables`
    - [x] Decided: digits after the dot by name, `print(y, decimals = 2)`: `print-decimals-option`
    - [x] Decided: `print` takes several values, and `width = 6` lines them up: `print-decimals-option`
    - [x] Both built, the digits exact; lesson 8; `projectile.car` prints its table, the milestone: `print-decimals-option`
- [ ] Docs review closes the phase (`docs-review` skill)

## Phase 4: Ownership and structs

Milestone: a thousand particles bouncing in a box, the leak report empty.

- [ ] Structs, interfaces, `private`; moves, `.copy()`, `mut` and its overlap rule
- [ ] Lists, windows and `end`; `shared` and `weak`; arenas
    - [ ] A bool in memory as a byte (`i8`), as Clang does, so copying memory never copies undefined bits (BOOLEANS.md)
- [ ] Text, all of it together (the user's choice, Dec 4 2026): written and built, printed beside numbers; researched first
- [ ] Complex numbers and quaternions, small vectors and matrices for games; researched, then decided (DESIGN.md "Still open")
- [ ] Benchmark: the particle box in Caracal and in C++, both timed, so the speed gap is measured, not guessed
    - [ ] What overflow and index checks cost, whether they block vectorising, and which ones LLVM removes
    - [ ] Borrows marked `noalias` for LLVM, as Rust does, wherever the overlap rule promises no overlap
    - [ ] Our own `memcpy`, `memset` and maths functions timed against the C library's, tuned where they lag
- [ ] The docs' Caracal examples pass `caracal check`, their code blocks marked ```` ```car ````
- [ ] GitHub colours `.car` files as Python, one `.gitattributes` line (Linguist; *from memory*, check first)

## Phase 5: Errors, modules and tests

Milestone: a project of several files whose tests pass with `caracal test`.

- [ ] `try` and `raises`, `import`, `test` blocks, scripts against projects
- [ ] Basic editor support: highlighting, `\theta` + Tab
- [ ] Compile time as a timeline file for the browser, LLVM's own profiler ([COMPILE_TIME.md](docs/research/COMPILE_TIME.md))

## Phase 6: Arrays

Milestone: the README's pendulum and the heat equation run, their speed measured against numpy and C++.

- [ ] Whole-array maths, broadcasting, fusion and its three rules, `@`

## Phase 7: REPL, notebooks and hot reloading

Milestone: a running simulation picks up an edited function.

- [ ] One JIT, the compiler's own (Mojo nearly lost its REPL to two); libraries cached compiled (Julia's lesson)

## Phase 8: Plotting

Milestone: the pendulum plotted live while it swings.

## Phase 9: Learn website

Milestone: the lessons as web pages, w3schools-style, with "Try it yourself" running in the browser.

## Phase 10: Standard library and other systems

Milestone: one program runs on Windows and Linux, and as a ClowderOS app.

- [ ] Calling C researched and decided first: Vulkan through NVIDIA's driver, for ClowderOS's apps and compositor
- [ ] Files, dictionaries; Linux system calls; ClowderOS
- [ ] The call stack's walker on Linux and ClowderOS: `.eh_frame` read by us, or frame pointers; researched first

## Later and optional

- Units of measure; one source for CPU and GPU; a Python bridge; self-hosting
- Our own correctly rounded `pow`, `sin`, `cos`, `exp`, `log`, swapped in once equal to LLVM libc's bit for bit, and as fast; `x^k` exact past 2⁵³ too (powers.md)
- A `writing-caracal` skill for deeper detail than the cheat sheet, once the language needs it (the user's idea)
- Our own back end, only if a fast linker and LLVM's quickest mode aren't fast enough (Zig and Odin: years of work)
- A licence, once Caracal is usable; none until then (the user's choice, Dec 1 2026)
