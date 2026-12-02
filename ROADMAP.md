# Roadmap

Caracal: a programming language that reads like Python, is written like maths and runs like C++, for games, simulations, ClowderOS's apps and quick prototyping. Fast and easy.

Each phase ends with a **milestone**: something you can run and see. A phase is done when its milestone works and has tests.

Each step is one short line: what it builds, its branch names and the doc holding its plan. The language itself: [docs/DESIGN.md](docs/DESIGN.md).

**Principles**
- Fast and easy: every feature is weighed against games, ClowderOS apps and prototyping.
- No hidden costs: cost grows with what a program uses.
- Build it ourselves to learn: the front end by hand, LLVM for machine code.
- Measure before optimising.

**Status:** phases 0 and 1 done; **phase 2, the first program, is current.**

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

## Phase 2: First program ← current

Milestone: `caracal run fib.car` prints Fibonacci numbers; a typo gives a clear error with line and column.

- [x] Research: [lexer](docs/research/LEXER.md), [parser and errors](docs/research/PARSER_AND_ERRORS.md), [Windows back end](docs/research/BACKEND_WINDOWS.md): `research-first-program`
- [x] Decisions: messages, names, numbers, precedence, chains, the compiler's insides: `decide-first-program`
- [x] A thin slice of the whole compiler: numbers, `:=`, `if`, loops, typed functions, `print`
  - [x] Foundations: `base/` (interning, index vectors), `source/` (files, line and column), `diagnostics/`: `foundations`
  - [x] `print(42)` end to end, each layer at its smallest, linked by lld with no C library: `print-42`
    - [x] A timeout inside `tests.exe`: a watchdog per test and through its exit, `--timeout`: `print-42`
  - [x] Message tests: expected messages above their lines in `.car` tests, the update tool: `message-tests`
  - [x] Unicode tables generated: names, subscripts, primes, NFC, look-alikes: `unicode-tables`
    - [x] Unicode 18.0 downloaded, pinned and checked; the code point trie, both from Ocelot: `unicode-tables`
    - [x] Research: how NFC is built, [NFC.md](docs/research/NFC.md): `unicode-tables`
    - [x] `unicode/`: each character's name class (start, continue, subscript, superscript, prime): `unicode-tables`
    - [x] NFC, tested on Unicode's own test file; the look-alikes list: `unicode-tables`
  - [x] The lexer in full: names, indentation, numbers, maths symbols, superscripts, errors: `lexer`
    - [x] Name decisions: superscript letters, subscript signs, `x₁y`, stacked marks, `_`: `decide-lexer-names`
    - [x] Names in full: Unicode, subscripts, primes, NFC, look-alikes, the name rules, keywords: `lexer`
    - [x] Indentation: block start and end, brackets join lines, tabs, lone CR: `lexer`
    - [x] Numbers in every decided shape, and their errors: `lexer`
    - [x] Symbols, their maths twins, superscript powers: `lexer`
    - [x] Speed measured; `docs/architecture/lexer.md`: `lexer`
    - [x] `%` and `%=`, Python's remainder (the user's choice): `remainder-operator`
  - [x] The parser in full: the slice's grammar, brackets when unclear, chains, recovery: `parser`
    - [x] The operator table: `%`, `not`, towers, after `/` (the user's choices, [PRECEDENCE.md](docs/research/PRECEDENCE.md)): `parser`
    - [x] Expressions by the table: signs, powers, chains, brackets, calls with commas: `parser`
    - [x] Statements: `:=`, `x: T = v`, `=` and `+=`, `return`, `break`, `continue`: `parser`
    - [x] Blocks: `if`, `elif`, `else`, `while`, `for … in`, functions with typed parameters: `parser`
    - [x] Recovery: a broken line skips its block, a forgotten `:`, no ghost messages: `parser`
    - [x] Message tests stop at their layer; the checker says what it can't read yet: `parser`
    - [x] [parser.md](docs/architecture/parser.md); 6.8 ns a token, a ninth of lexing: `parser`
  - [x] The checker: functions in any order, types, `:=`, "did you mean": `checker`
    - [x] Research: a name defined again, conditions, a script's variables, return types ([CHECKER.md](docs/research/CHECKER.md)): `checker`
    - [x] The Python cheat sheet's budget raised to 8 KB (the user's choice): `checker`
    - [x] Decisions: hiding a name in a block, `if count:`, a script's variables in functions, block bodies' `-> T`: `checker`
    - [x] Scopes: `:=`, `=` and `+=`, blocks, "did you mean" by Rust's distance: `checker`
    - [x] Types: i64, f64, true-or-false; numbers take the type they meet; operators, comparisons, conditions: `checker`
    - [x] Functions: signatures first, calls, `return`, a missing return, recursion's `-> T`: `checker`
    - [x] `program/` holds functions, locals and statements; speed measured; [checker.md](docs/architecture/checker.md): `checker`
  - [x] Lowering widened: functions, calls, `if`, loops, comparisons: `lower-slice`
    - [x] Research: run-time errors, overflow checks, floored division, a `for` loop's last round ([LOWERING.md](docs/research/LOWERING.md)): `lower-slice`
    - [x] Decisions: a run-time error's shape, standard error, 101, the stack later, dividing by zero: `lower-slice`
    - [x] Locals, functions and calls; `if`, `while`, `for`, `break`, `continue`; `and` and `or`: `lower-slice`
    - [x] Arithmetic and comparisons on i64 and f64; `//` and `%` round down: `lower-slice`
    - [x] Run-time errors: overflow and division by zero stop the program; `canLower` gone: `lower-slice`
  - [x] Decimals at run time: printing them, `//` and `%` ([PRINT_DECIMALS.md](docs/research/PRINT_DECIMALS.md)): `print-decimals`
    - [x] Decisions: the printed form, the runtime in C++, Schubfach, x86-64-v2, `1.0 / 0.0` warns: `print-decimals`
    - [x] The runtime's C++ compiled to bitcode by clang, merged into programs that use it; the CPU a setting: `print-decimals`
    - [x] `//` and `%` on decimals: our own `fmod`, `floor` inline, Python's signs: `print-decimals`
    - [x] Schubfach: its table from our own script, tested against `std::to_chars` on millions of values: `print-decimals`
    - [x] `print` of a decimal in the decided form; `inf` and `nan` as names: `print-decimals`
    - [x] `1.0 / 0.0` warns and points to `inf`; `0.0 / 0.0` to `nan`: `print-decimals`
  - [x] Messages' JSON form, help lines ("did you mean"), exact fixes, colour, the limit of 20: `diagnostics-forms`
    - [x] Research ([DIAGNOSTICS_FORMS.md](docs/research/DIAGNOSTICS_FORMS.md)); decisions: JSON lines, `sure` and `maybe`, colour: `diagnostics-forms`
    - [x] Messages carry help lines and fixes; the hints after `;` moved out; message tests show both: `diagnostics-forms`
    - [x] The printed form in Rust's shape, each fix's fixed line, the one-line form, the limit, a summary: `diagnostics-forms`
    - [x] Screen width from Unicode's East Asian Width, so `^^^^` lines up under wide characters: `diagnostics-forms`
    - [x] The JSON form: one object a line, byte offsets, fixes with their sureness, the summary last: `diagnostics-forms`
    - [x] Colour: the decided order, Windows' console and MSYS2's terminal, plain when it can't: `diagnostics-forms`
- [ ] A Windows `.exe` through LLVM, with no C library from day one (Zig: cheap early, painful later)
  - [x] `caracal run` and `build`: the cache, the exit code, the timeout, the job object, identical builds: `run-command`
    - [x] Research ([RUN_COMMAND.md](docs/research/RUN_COMMAND.md)); decisions: the cache per user, cleaning, 124, `build`'s place: `run-command`
    - [x] Starting a program: a job object, the timeout, Ctrl-C left to it, its whole exit code, crashes named: `run-command`
    - [x] The cache: a fingerprint by BLAKE3, Zig's file list, a lock, renamed into place, cleaned daily: `run-command`
    - [x] `caracal run`, `build` and `-o`, the messages printed in colour, each ending's exit code tested whole: `run-command`
  - [x] Milestone: `examples/fib.car`, its typo test, compile time measured, the first lesson: `fib-milestone`
    - [x] Research ([COMPILE_TIME.md](docs/research/COMPILE_TIME.md), [LESSONS.md](docs/research/LESSONS.md)); decisions: a table, a speed tool, short pages, output blocks: `fib-milestone`
    - [x] `--set timeReport=true`: each stage timed through the clock interface, a table on standard error: `fib-milestone`
    - [x] Lessons tested: each `car` block run, its `output` or `error` block compared exactly: `fib-milestone`
    - [x] `examples/fib.car` and the lessons for phase 2, the typo shown in the errors lesson: `fib-milestone`
    - [x] `compile_speed.exe`: the examples built ten times, the best run per stage, written in `compiling.md`: `fib-milestone`
    - [ ] Docs review closes the phase (`docs-review` skill): `docs-review-phase2`

## Phase 3: Numbers and functions

Milestone: a projectile simulation printing a table.

- [ ] A run-time error's call stack: researched (Go's table, Rust's debug files), then built: `call-stack`
- [ ] Number rules, `->`, every type's overflow checks, `..` and `..<`, `const`, untyped parameters, tuples, named arguments
- [ ] A missing parameter type's help guesses from the calls (`n: i64` for `fib(i)`), not always `n: f64`

## Phase 4: Ownership and structs

Milestone: a thousand particles bouncing in a box, the leak report empty.

- [ ] Structs, interfaces, `private`; moves, `.copy()`, `mut` and its overlap rule
- [ ] Lists, windows and `end`; `shared` and `weak`; arenas
- [ ] Benchmark: the particle box in Caracal and in C++, both timed, so the speed gap is measured, not guessed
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
- [ ] Files, text, dictionaries; Linux system calls; ClowderOS

## Later and optional

- Units of measure; one source for CPU and GPU; a Python bridge; self-hosting
- A `writing-caracal` skill for deeper detail than the cheat sheet, once the language needs it (the user's idea)
- Our own back end, only if a fast linker and LLVM's quickest mode aren't fast enough (Zig and Odin: years of work)
- A licence, once Caracal is usable; none until then (the user's choice, Dec 1 2026)
