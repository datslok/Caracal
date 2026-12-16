# Roadmap

Caracal: a programming language that reads like Python, is written like maths and runs like C++, for games, simulations, ClowderOS's apps and quick prototyping. Fast and easy.

Each phase ends with a **milestone**: something you can run and see. A phase is done when its milestone works and has tests.

Each step is one short line: what it builds, its branch names and the doc holding its plan. The language itself: [docs/DESIGN.md](docs/DESIGN.md).

**Principles**
- Fast and easy: every feature is weighed against games, ClowderOS apps and prototyping.
- No hidden costs: cost grows with what a program uses.
- Build it ourselves to learn: the front end by hand, LLVM for machine code.
- Measure before optimising.

**Status:** phases 0 to 3 done; **phase 4, ownership and structs, is current.**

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

## Phase 3: Numbers and functions (done, Dec 2–8 2026)

Milestone ✔: a projectile simulation printing a table (`examples/projectile.car`).

- [x] Lesson 4 split into choices and loops, three programs at most a page (the user's choice): `split-loops-lesson`
- [x] A body on its header's line: `if n < 2: return n`, `f() := x -= 1`, no `;` ([syntax.md](docs/design/syntax.md)): `one-line-bodies`
- [x] A `;` gets a help line, "one instruction goes on a line": `semicolon-help`
- [x] A run-time error's call stack, a table of our own ([CALL_STACK.md](docs/research/CALL_STACK.md)): `research-call-stack`, `decide-call-stack`, `stack-capture`, `debug-locations`, `relative-names`, `stack-table`, `stack-print`, `stack-measure`
- [x] The runtime's rarely run pieces as machine code made when Caracal is built ([RUNTIME_OBJECTS.md](docs/research/RUNTIME_OBJECTS.md)): `runtime-library`, `library-race`
- [x] Running out of stack (endless recursion) stops with a message, not Windows' bare `0xC00000FD` ([STACK_OVERFLOW.md](docs/research/STACK_OVERFLOW.md)): `research-stack-overflow`, `stack-size`, `overflow-handler`, `fold-cycles`
- [x] Hooks against two mistakes at 3 (MISTAKES.md): backslashes in heredocs; a branch made and committed in one command: `mistake-hooks`
- [x] Two more at count: a roadmap tick by `sed -i` before the commit counts; `tests.exe` ignores capitals: `roadmap-hook-and-test-filter`
- [x] One more at count: a backup copied into `/tmp` or above the repo is blocked: `backup-hook`
- [x] Two more at count: C++ files a command changed are formatted; a word split across string literals refused: `format-hooks`
- [x] Builds and tests at low priority, checked by a hook; `timeout` no longer hides a program: `low-priority-runs`
- [x] `merge-branch` skill and a stricter `new-session`, from ClowderOS; roadmap items merge unasked: `merge-and-session-skills`
- [x] The number rules researched and decided ([NUMBER_RULES.md](docs/research/NUMBER_RULES.md)): `research-number-rules`, `decide-*`
- [x] Every number type, `i8` to `u64` and `f32`, each with its overflow checks ([NUMBER_TYPES.md](docs/research/NUMBER_TYPES.md)): `decide-unsigned-negation`, `number-types`, `exact-written-numbers`, `rename-number-doesnt-fit`, `f32-printing`, `f32-reading`
- [x] Decimals of written numbers worked out in the type they meet, as at run time; f32 `//` and `%` fixed: `decimals-in-their-type`
- [x] Numbers of any two types compare by their true values ([COMPARISONS.md](docs/research/COMPARISONS.md)): `research-true-value-compare`, `decide-out-of-range-compare`, `whole-compare-any-types`, `whole-compare-decimal`, `warn-always-true-in-range`, `compare-f32-f64`
- [x] `->` converts between number types: `decide-*`, `arrow-convert`
- [x] A whole number meeting a decimal becomes that decimal's type, `n + 0.5` (numbers.md): `whole-meets-decimal`
- [x] Powers, `^`, decimal ones correctly rounded ([POWERS.md](docs/research/POWERS.md)): `research-powers`, `decide-power-routine`, `decide-whole-exponent-powers`, `decide-exponent-types`, `power-whole`, `decide-libc-fetch`, `fetch-llvm-libc`, `decide-written-negative-power`, `decide-huge-exponent`, `power-decimal`
- [x] `const`, worked out while compiling ([CONSTANTS.md](docs/research/CONSTANTS.md)): `decide-const-type`, `decide-local-const`, `const-parse`, `const-top-level`, `const-local`, `const-errors`
- [x] Intervals and ranges as values, `<..`, `<..<`, `by`, `in` ([RANGES.md](docs/research/RANGES.md)): `research-ranges`, `decide-range-meaning`, `decide-interval-names`, `decide-interval-end-types`, `type-table`, `decide-in-never-chains`, `parse-interval-forms`, `interval-values`, `decide-range-points`, `decide-zero-step`, `research-step-type`, `range-values`, `interval-messages`
- [x] Untyped parameters, made once per type called with ([UNTYPED_PARAMETERS.md](docs/research/UNTYPED_PARAMETERS.md)): `research-untyped-parameters`, `function-copies`, `copies-per-argument-types`, `uncalled-names-checked`, `return-above-self-call`, `errors-in-copies`, `always-true-every-copy`, `copy-names-in-stack`
- [x] Tuples, unpacking and `_` ([TUPLES.md](docs/research/TUPLES.md)): `research-tuples`, `tuple-values`, `all-or-no-names`, `change-one-part`, `unpacking`, `bare-unpacking-names`, `several-changed-at-once`, `tuple-types`, `decide-tuple-return-names`, `tuples-in-calls`, `nested-copy-limit`, `written-tuple-wording`
- [x] Named arguments and default values ([NAMED_ARGUMENTS.md](docs/research/NAMED_ARGUMENTS.md)): `research-named-arguments`, `named-arguments-parse`, `named-arguments-match`, `named-arguments-copy-key`, `defaults-at-definition`, `defaults-filled-in`
- [x] The recursion message's exact fix, `fib(n: i64) -> i64 :=`, typed from the returns below: `recursion-exact-fix`
- [x] A missing parameter type's help guesses from the calls (`n: i64` for `fib(i)`): came with `recursion-exact-fix`
- [x] `true` and `false` built in, printed, their type `bool` ([BOOLEANS.md](docs/research/BOOLEANS.md)): `booleans-research`, `true-false`
- [x] The message kind `not-true-or-false` renamed `not-a-bool`, as its words say: `rename-not-a-bool`
- [x] The recursion help also suggests moving the base case, a `return` in an `if` below the call, above it: `recursion-move-return-help`
- [x] `inf`, `∞` and `nan` meeting an `f32` were 0.0: given their f32 values: `f32-inf-nan`
- [x] A mistake at count: a command throwing work away must run alone, never chained (a hook): `hook-discarding-commands`
- [x] `sqrt`, `sin`, `cos`, `floor`, `round`, `trunc`, `clamp`, `fastPower`; lesson 7 ([MATHS_FUNCTIONS.md](docs/research/MATHS_FUNCTIONS.md)): `maths-functions-research`, `maths-sqrt`, `maths-rounding`, `maths-sin-cos`, `written-intervals`, `maths-clamp`, `maths-fast-power`, `maths-lesson`
- [x] `π` and `pi` built in (decided, [names.md](docs/design/names.md)); one-letter names get no "did you mean": `built-in-pi`
- [x] Tables: `print(t, x, y, decimals = 2, width = 6)`; lesson 8 ([NUMBER_TABLES.md](docs/research/NUMBER_TABLES.md)): `research-number-tables`, `print-decimals-option`
- [x] Docs review closes the phase (`docs-review` skill): `docs-review-phase3`

## Phase 4: Ownership and structs ← current

Milestone: a thousand particles bouncing in a box, the leak report empty.

### Done

- [x] The README rewritten: a program that runs, the lessons listed (checked), what works today: `readme-rewrite`
- [x] Mistakes split: those that can still happen, and those something automatic stops, uncounted: `mistakes-split`
- [x] A hung test ends at its limit: the watchdog ends `tests.exe` at once, skipping LLVM's exit (testing.md): `watchdog-exit`
- [x] The test window closes 10 s after a failure, not 60 (the user's choice): `failure-window`
- [x] A test trying every two uses of a list on one line (testing.md): right or refused: `every-use-test`
    - [x] Found by it: `take(grid, grid[0])` and `a, b := grid, grid[0]` read a list already given away; refused
- [x] A test trying every operation on every type ([EVERY_TYPE_TEST.md](docs/research/EVERY_TYPE_TEST.md)): right or refused, no crash: `every-type-test`
    - [x] Found by it: `5 in pair`, a tuple, crashed the compiler; refused
    - [x] Found by it: a function with over 4 KB of variables didn't link; our own `__chkstk`, as decided (building.md)
- [x] Found by phase 3's review, each with its test
    - [x] `x -> bool` and `x -> Interval[f64]` crash the compiler or print nonsense: refused, `cant-convert`: `review-bugs`
    - [x] `x := 1e400` was 0.0; decided and built: an error, `y: f32 = 1e39` too (numbers.md): `review-bugs`
    - [x] A call stack's `file.car:0:0` at `-O2`, where LLVM merged two calls: the real line: `review-bugs`
    - [x] `stackOverflowRoomKilobytes` was ignored on a cache hit: every layer's settings join the key: `review-bugs`
    - [x] The JSON form's summary also after a build without messages, as foundations.md says: `review-bugs`
    - [x] Stale comments on powers (`program.h`, `front_speed.cpp`); `lex_speed` out of the hook's list: `review-bugs`
    - [x] Decided, never built: `for _ in 0 ..< 3:` (names.md): `for-underscore`
    - [x] Decided, never built: `wrap(a * b + c)`; written numbers inside go round too (wrapping.md): `wrap`
    - [x] Decided, never built: help naming `r.low` for a lone `low`, and `const g := 9.81` for a script's variable: `help-lines`
    - [x] Decided, never built: a message names its lesson, `caracal learn loops` (errors.md): `learn-command`
    - [x] `caracal`'s own text to a console as characters, so Greek letters show (building.md): `learn-command`
- [x] `docs/design/` read rule by rule: what was decided but had no line here now has one: `design-audit`
- [x] Decimals, `sin` and powers as machine code made once: `projectile.car` builds in 22 ms, not 137 ([RUNTIME_OBJECTS.md](docs/research/RUNTIME_OBJECTS.md)): `runtime-build-time`
- [x] Structs, interfaces, `mut` and its overlap rule
    - [x] Researched ([STRUCTS.md](docs/research/STRUCTS.md), [OWNERSHIP.md](docs/research/OWNERSHIP.md)) and the first questions decided: `research-structs`
        - [x] A function that stores a big value says `keep` on the parameter (parameters.md); the word reserved: `research-structs`
        - [x] An operator may have several versions, picked by type; a function has one (structs.md): `research-structs`
        - [x] An operator is defined as it is used, `(v: Vec2) * (k: f64) := ...` (structs.md): `research-structs`
        - [x] Building a struct follows a call's rules: by name or position, defaults, none left out (structs.md): `research-structs`
        - [x] `==` and printing work on every struct by themselves (structs.md): `research-structs`
        - [x] A small value read and changed by one call is copied first, `ball.moveBy(ball.velocity)` (parameters.md): `research-structs`
        - [x] A call writes nothing for `mut`, as for `keep` (parameters.md): `research-structs`
        - [x] A struct fits an interface by its methods; it may say so, and is then checked (structs.md): `decide-interfaces`
        - [x] It says so on a line of its own inside, `implements HasArea`; the word reserved (structs.md): `decide-interfaces`
        - [x] `ThisType` in an interface is the type that fits it; the word reserved (structs.md): `this-type`
    - [x] Our own `memcpy` and `memmove`, which LLVM calls to copy a large struct (building.md): `memory-copies`
    - [x] Small structs: fields, building, reading, changing, copying, printing, `==` (structs.md): `small-structs`
    - [x] A field and a method never share a name (structs.md): `methods-and-mut`
    - [x] Methods and `mut` parameters, with the overlap rule (parameters.md): `methods-and-mut`
    - [x] A large struct passed by address and copied with `memcpy` ([how](docs/architecture/large-structs.md)): `large-structs`
    - [x] `a += b` is always `a = a + b`, for your own types too (structs.md): `own-operators`
    - [x] Operators on your own types (structs.md): `own-operators`
    - [x] A typed whole number meets a decimal in them, `v * n` (structs.md): `whole-meets-own-operator`
    - [x] Interfaces as a parameter's type, `implements`, `ThisType` ([how](docs/architecture/interfaces.md)): `interfaces`
    - [x] Found by it: a const calling a function with no types written was left out in silence; refused: `interfaces`
    - [x] Their message says "doesn't implement", the user's choice (structs.md): `implement-wording`
    - [x] An interface may ask for a field, `position: Vec2` (structs.md): `interface-fields`
    - [x] Generics researched ([GENERICS.md](docs/research/GENERICS.md)): `research-generics`
    - [x] `print` takes anything, also where an interface doesn't ask for it (structs.md): `decide-print-anything`
    - [x] An interface may ask that a written number can be its type, for `2 * x` (structs.md): `decide-written-number-interface`
    - [x] An untyped helper may be called there, and is checked too (structs.md): `decide-untyped-helper`
    - [x] A whole number becomes a decimal wherever one is expected, `biggest(n, 2.5)` (numbers.md): `decide-whole-to-decimal`
    - [x] That built: calls, variables, returns, fields, defaults, tuples: `whole-to-decimal`
    - [x] `300 * x` with a u8 is an error at the call that brings the u8 (functions.md): `decide-number-too-big`
    - [x] It is written `writtenWhole -> ThisType`, or `writtenDecimal` (structs.md): `decide-written-whole`
    - [x] That line of an interface, built with the check below: `interface-check`
    - [x] A function taking an interface, or with a `T`, uses only what is asked for ([how](docs/architecture/interface-check.md)): `interface-check`
    - [x] Ordering researched ([ORDERED.md](docs/research/ORDERED.md)): `research-ordered`
    - [x] `<` gives `>`, and `<=` as "`<` or `==`", with a warning for missed ties (comparisons.md): `decide-less-or-equal`
    - [x] Defining `<` on your own types, with `Ordered` built in (comparisons.md, interfaces.md): `own-order`
- [x] `a if c else b` (syntax.md), researched ([CONDITIONAL_VALUES.md](docs/research/CONDITIONAL_VALUES.md)): `conditional-values`
- [x] A formula goes on to an indented line, the operator last or first (lines.md): `unfinished-lines`
    - [x] A line that only works out a value, `- p`, is an error (lines.md)
    - [x] Long `if`, `while` and `for` lines, indented one level more than their block (lines.md)
    - [x] The piecewise form: `else` on the next line, one value below `:=` without `return` (lines.md)
- [x] Functions as values, `x => x^2` (function-values.md), [how](docs/architecture/function-values.md): `function-values`
    - [x] Researched ([FUNCTION_VALUES.md](docs/research/FUNCTION_VALUES.md)): `research-function-values`
    - [x] A variable inside one keeps the value of then, with a warning (function-values.md): `research-function-values`
    - [x] Its body is one value, never a block (function-values.md): `research-function-values`
    - [x] A function's type is written `f: f64 -> f64` (function-values.md): `research-function-values`
    - [x] Passed by name, unnamed, kept in a variable, the types written; the warning; lesson 9: `function-values`
- [x] Generics: `sum[T: Adds](a: T, b: T)` and `where` (functions.md), [how](docs/architecture/generics.md): `generic-blanks`
- [x] The last position is `last`, not `end`, which is free as a name (intervals.md): `last-for-end`
- [x] A mistake at count: plants and random programs refused in the background; a plant left in told: `plant-background-hooks`
    - [x] Tests: blocked in the background only, the hook reading the flag; the session start naming the file
- [x] A mistake at 3: each plant says what should change, `expect:`, or the plant tool refuses it: `plant-expect`
    - [x] Tests: read per plant, never as a default; missing refused; shown beside the verdict
- [x] A mistake at 3: each option's example is run before the user is asked (`plan-change` skill): `run-option-examples`

### Next, in this order

The top open step is the next one; a change of order is made here first (the user's ask, Dec 8 2026).

- [x] Two possible bugs looked into: `two-possible-bugs`
    - [x] GCC's dangling pointer warning in `BodyChecker::call`: no bug found, the line rewritten, the warning gone
    - [x] A generic function giving back `x => k * x`, called from another generic one: was refused, fixed
    - [x] Found by it: `grow(x) := (() => grow((x, 1)))()` kept the compiler running forever; stopped at the limit
- [x] A hook blocks the test suite piped on, which hides its exit code (hooks.md): `suite-output-hook`
- [x] Found by it: `adder[T: Times](k: T) := x => k + x` was accepted with no `+` asked for; refused: `asked-in-unnamed`
    - [x] Found by it: a mistake in an uncalled `x => ...` was told once per body that made it, up to three times
- [x] One shared tool plants bugs; it and the message updater start `tests.exe` from any Python (testing.md): `plant-tool`
- [x] Mistakes at 3 left undecided are shown each session (docs-check.md): `mistake-proposals-check`
- [x] A hook refuses a branch's code before its tests are committed (hooks.md): `tests-first-hook`
- [x] Only docs changed: the suite's script runs the docs check alone (testing.md): `docs-only-suite`
- [x] A commit runs its related tests, the whole suite only before merging (`add-test` skill): `suite-before-merge`
- [x] The backup hook blocks any write into /tmp or above the repo, not only copies (hooks.md): `backup-hook-writes`
- [x] A hook refuses tests run after a build not joined by && (hooks.md): `tests-after-failed-build`
    - [x] Found by it: a pipe after a test, not the build, no longer breaks the build's `&&`
- [x] Every error value carries a receipt only telling an error gives ([research](docs/research/ERROR_RECEIPTS.md)): `error-receipts`
    - [x] Telling an error gives a receipt; a message held for later is a promise, kept or dropped by another receipt
    - [x] Error operands, and each broken flag, role and binding they come of, hold a receipt: `error-operands`
        - [x] `Operand::broken`, the one maker; `Context::reportError`; the docs check's refusal, written and tested
        - [x] The lexer's error tokens and the parser's failed lines keep their receipts, handed to the checker
        - [x] Broken names: `Binding::broken`, the one maker; the docs check refuses others
        - [x] The checker's broken flags, roles and types hold receipts; one unreachable throw left (research)
            - [x] A filler binds each `T` once worked out; a default needing one nothing gives is told at the call
            - [x] A field's default reading a name both a field and the script's is told, not silent
            - [x] A fit needing a copy too deep is a misfit; found by it: a scratch copy's mistake covered by itself
            - [x] Found: a default calling a function with no `->` stopped the compiler; a default's no-value told twice
        - [x] The 78 makers converted, helpers giving back receipts; the refusal joins the docs check
    - [x] Types left unknown after a message hold their cause, as `Type::error` and `Type::unknown`: `unknown-types`
        - [x] Which way: an error type made only from a cause, Rust's (the user's choice, research)
        - [x] `BrokenTypes` (broken_types.h) makes them and gives the cause back; the docs check refuses others
        - [x] Parameters, fields, a struct holding itself and return types hold broken types; the neighbour fields gone
        - [x] Found: a field holding its struct was asked for at a call; a broken base case told recursion too
- [x] A blank in a function's type, `f: () -> T`, `f: T -> U` ([how](docs/architecture/function-values.md)): `function-type-blanks`
    - [x] How others do it ([research](docs/research/BLANKS_IN_FUNCTION_TYPES.md)); a `T` may be nothing (function-values.md)
    - [x] An unnamed function may come before what settles its `T`, `apply(x => x * 2, 3)` (function-values.md)
    - [x] Nothing held as a value, size zero: what a `T` is for a function giving nothing; an interface refuses it
    - [x] A `T` read in a function's type, `f: T -> T`, `() -> T`, `T -> U`; the body checked where written
    - [x] At a call, functions given last: each called with its known inputs, what it gives settling the rest
    - [x] Lesson 13 shows `apply` and `made`; their messages in a fail file
- [x] The rest of structs, each part's open questions decided first (STRUCTS.md, DESIGN.md "Still open")
    - [x] Structs with a blank, `Pair[T]` (structs.md); lists reuse it for `List[T]`
        - [x] The blank goes after the name, `Pair[T] := struct` (structs.md): `decide-struct-blank`
        - [x] A parameter `p: Pair` takes a `Pair` of anything (structs.md): `decide-any-pair`
        - [x] An operator's blank comes first, `[T: Adds](a: Pair[T]) + (b: Pair[T])`: `decide-operator-blank`
        - [x] A method may ask more of `T`, `total(self) where T: Adds` (structs.md): `decide-method-condition`
        - [x] How to build them ([STRUCT_BLANKS.md](docs/research/STRUCT_BLANKS.md)): `research-struct-blanks`
        - [x] Defined, built, printed, compared; `Pair[f32](1.5, 2.5)`, and `Pair[f64]` as a type ([how](docs/architecture/struct-blanks.md)): `struct-blanks`
        - [x] A pair written in place takes the kind it meets, `p: Pair[f64] = Pair(1, 2)` (structs.md): `written-pairs`
        - [x] A `T` inside a parameter's or a field's type, `p: Pair[T]` and `p: (T, T)`; `p: Pair`: `blanks-inside-types`
        - [x] Found by it: a generic function given as a value that couldn't take its inputs left the line out in silence
        - [x] Methods, with a `where` of their own, checked where they are written: `blank-methods`
        - [x] Operators with a blank, `[T: Adds](a: Pair[T]) + (b: Pair[T])` ([how](docs/architecture/own-operators.md)): `blank-operators`
        - [x] Found by it: two `p: Pair` given to one `T` were "a T in `a` and a T in `b`"; now "may hold two different types"
        - [x] `implements` in one promises every kind, or those meeting its `where` (structs.md): `decide-blank-implements`
        - [x] `implements` in a struct with a blank, and a `Pair[f64]` fitting an interface ([how](docs/architecture/struct-blanks.md)): `blank-implements`
        - [x] Found by it: a method's missed `where` said "can't take what is asked as its blanks"; now names `T` and `Adds`
        - [x] Helps: a broken promise suggests `where T: Adds`; a call outside it hears the `where`: `implements-helps`
        - [x] Lessons on your own types, four pages (the user's choice, lessons.md): `struct-lessons`
            - [x] Structs: fields, building, printing, `==`, methods, `mut`
            - [x] Operators: `(v: Vec2) * (k: f64)`, `+=`, `<` and what it gives
            - [x] Interfaces: fitting one, `implements`, `ThisType`, a field asked for
            - [x] Blanks: `[T: Ordered]`, `Pair[T]`, `where`
            - [x] Their messages name their lesson, `caracal learn structs`
    - [x] A default for a `T`, working for every `T` (functions.md, [research](docs/research/BLANK_DEFAULTS.md)): `blank-defaults`
        - [x] Decided: checked where written, for every `T`; the default gives `T` when nothing else does
        - [x] At the definition: `[T](value: T = 0)` refused, `[T: Numeric]` fine
        - [x] A call leaving it out: `T` from the others, the default as if written there, else from it alone
        - [x] A struct: `Lone()` takes its kind from the default, or from what it meets
    - [x] `use body: Body` lends a struct its fields and methods (embedding.md, [research](docs/research/EMBEDDING.md), [how](docs/architecture/embedding.md)): `embedding`
        - [x] Decided: the part is a field named by its writer, `use motion: Body` (embedding.md): `research-embedding`
        - [x] Decided: the struct's own name wins; a lent method calling a hidden one warns: `research-embedding`
        - [x] Decided: a name two parts lend is an error only where used alone: `research-embedding`
        - [x] Decided: lent methods and fields count for interfaces by themselves: `research-embedding`
        - [x] Decided: a `Ball` never goes where a `Body` is asked; `b.motion` is written: `research-embedding`
        - [x] Decided: building names lent fields directly, or the whole part, never both: `research-embedding`
        - [x] `use motion: Body` parsed and stored as a field; `b.position` and `b.step()` reach through it
        - [x] A name two parts lend: an error where used alone; the struct's own wins
        - [x] Lent methods and fields count for interfaces
        - [x] Building by lent fields; the part and its field together an error
        - [x] The warning: a lent method calling a name the struct hides
        - [x] The lesson on structs shows it
    - [x] The questions left: checked values, methods added elsewhere, calculated fields, `sqrt` of your own type
        - [x] Decided: a `check` line in a struct, run after every build; the word reserved: `decide-checked-values`
        - [x] Decided: a change is checked again once it ends: its line, or a `mut` method's return: `decide-checked-values`
        - [x] Decided: a function taking the struct as `mut` is checked when it returns: `decide-check-mut-functions`
        - [x] `check` built: reserved, parsed, run after each build and change, stopping as `assert` does
            - [x] Reserved and parsed; a message waits for text; outside a struct, an error
            - [x] Checked where written: true or false, from the fields, consts and functions
            - [x] Run after every build, stopping at the check, its stack showing the build: `build-check`
            - [x] Run after a line changing a field, and when a `mut` method or function returns: `check-after-changes`
            - [x] In a struct with a blank, `Pair[T]`: each kind its own copy, checked once where written: `check-in-generic-structs`
            - [x] The lesson on structs shows it: `check-after-changes`
        - [x] Decided: methods only inside their struct, never added from another file: `decide-outside-methods`
        - [x] Decided: a calculation always has brackets, `c.area()`; no field-like `c.area`: `decide-calculated-fields`
        - [x] Decided: `sqrt(d)` on a struct calls its method `d.sqrt()`: `decide-own-maths-functions`
        - [x] Built: each one-input maths built-in calling a struct's method of its name, `√(d)` too: `own-maths-functions`
        - [x] Researched: `x.f()` finding a free `f(x)`: `research-method-call-syntax`
        - [x] Decided: a dot calls only the struct's methods, never a free `f(x)`: `decide-method-call-syntax`
- [x] The format hooks show a word split across string literals, as the format check does (hooks.md): `split-word-hook`
- [x] A mistake at 10: the plant tool refuses a test the branch added that no word runs (testing.md): `plant-words`
- [x] The cheat sheet split by topic, `caracal.md` their index; each sheet budgeted and linked (docs-check.md): `split-cheat-sheet`
- [x] A mistake at 3: a hook refuses a merge or push while files are uncommitted (hooks.md): `clean-merge-hook`
- [x] The whole suite side by side, 3 minutes to under 1 (the user's choice, Dec 15 2026; [PARALLEL_TESTS.md](docs/research/PARALLEL_TESTS.md))
    - [x] A test that looked for an ended program too soon waits for its end: `parallel-tests`
    - [x] `tests.exe` gives its tests to 8 helpers, slowest first; failures in file order; timing tests alone at the end
        - [x] A test that crashes or hangs costs its helper only; the rest of the run goes on
        - [x] Their tests, written first; 147 s to 24: `test-helpers`
    - [x] The Python tests 8 at once too, after the C++ ones, 27 s to 5
        - [x] Their runner's tests, written first: `python-tests-at-once`
- [ ] Lists, windows and `last`
    - [x] Ownership's open questions that lists needed; each other one stands at the step needing it (OWNERSHIP.md)
        - [x] Decided: memory freed after its last use, visible cleanup at the block's end (memory.md): `decide-cleanup-time`
        - [x] Decided: a named element or field is a look, `row := mut grid[1]` to change it (memory.md): `decide-element-names`
        - [x] Decided: `a := mut ps[i]` beside `b := ps[j]` stops if `i == j`: `decide-two-elements`; since replaced, `two-looks`
        - [x] Decided: `ps[i], ps[j] = ps[j], ps[i]` swaps big elements too, `i == j` doing nothing (memory.md): `decide-big-swaps`
        - [x] Decided: while a window or look is used, nothing on its path is replaced or resized (memory.md): `decide-path-rule`
    - [x] How others build lists ([LISTS.md](docs/research/LISTS.md)): `research-lists`
    - [x] The list decisions LISTS.md leaves, one at a time, before building
        - [x] Decided: the list is the maths array, one type `List[f64]` (arrays.md): `decide-one-list-type`
        - [x] Decided: an empty `[]` takes its type from later use (lists.md): `decide-empty-list`
        - [x] Decided: a list variable holds where, how many, room for how many, 24 bytes (lists.md): `decide-list-handle`
        - [x] Decided: a full list doubles its room, ×2 (lists.md): `decide-list-growth`
        - [x] Decided: a new list's first room is 64 bytes' worth, at least one element (lists.md): `decide-first-room`
        - [x] Decided: our own allocator on every system, on pages from the system (heap.md): `decide-own-allocator`
        - [x] Decided: a big list's elements start on 64 bytes, small ones on 16 (lists.md): `decide-list-alignment`
        - [x] Decided: out of memory stops with a message and the stack; `xs.tryReserve(n)` later (heap.md): `decide-out-of-memory`
        - [x] Decided: a list past 1000 elements prints as a summary, `all = true` for all (lists.md): `decide-long-list-print`
        - [x] Decided: the leak report names where each leftover block was made, a short stack (heap.md): `decide-leak-report`
        - [x] Decided: a list never gives back room on its own; `shrinkToFit()` (lists.md): `decide-no-shrinking`
        - [x] Decided: every non-empty list gets a block; a `SmallList` only if measured (lists.md): `decide-small-lists`
        - [x] Decided: `List[bool]` a byte a value; a packed `Bits` only if a program needs it (lists.md): `decide-bool-lists`
    - [x] Our own allocator on pages from the system (heap.md, [how](docs/architecture/allocator.md))
        - [x] Researched: Zig, mimalloc, Odin, the system calls ([ALLOCATOR.md](docs/research/ALLOCATOR.md)): `research-allocator`
        - [x] Its questions decided one at a time; threads wait for concurrency (DESIGN.md, "Still open")
            - [x] Decided: block sizes in quarter steps, four a doubling, so `Vec3` lists fit (heap.md): `research-allocator`
            - [x] Decided: a block's size is handed in when freed, nothing stored beside it (heap.md): `research-allocator`
            - [x] Decided: each 64 KB chunk keeps its own free list and count (heap.md): `research-allocator`
            - [x] Decided: three kinds, small and middle blocks from chunks, big ones from the system (heap.md): `research-allocator`
            - [x] Decided: an empty chunk goes back once a few of its kind are spare, counted (heap.md): `research-allocator`
            - [x] Decided: a test build poisons freed blocks, checked when reused (heap.md): `research-allocator`
        - [x] Built: quarter-step sizes, 64 KB and 4 MB chunks with their own free lists, big blocks, spares: `allocator`
        - [x] Its test build: each block recorded, wrong sizes, double frees and writes after free found: `allocator`
        - [x] Windows' pages, a 4 MB chunk aligned by hand: `allocator`
    - [x] Decided: `run` and `test` use the checked heap, `build` doesn't; `checkedHeap` flips it (heap.md): `decide-checked-runs`
    - [x] Researched: where a block was made, a stack's cost measured ([LEAK_STACKS.md](docs/research/LEAK_STACKS.md)): `research-leak-stacks`
    - [x] Decided: the line that made a block, nearly free; the stack only with `leakStacks` (heap.md): `research-leak-stacks`
    - [x] Decided: a program that leaked ends with exit code 102 (heap.md): `decide-leak-exit-code`
    - [x] Decided: the report a line per leaking place, its count and total (heap.md): `decide-leak-by-line`
    - [x] The first lists and a program's heap, as one branch: only a list can test the heap: `list-literals`
        - [x] `[1, 2.5]` typed `List[f64]`, in variables only; `len`, `xs[i]`, `xs[last]`, an index out of range stopping
        - [x] The heap made at start when a program has lists, ntdll's two calls, checked as the `checkedHeap` setting says
        - [x] The rest of a list's uses "isn't built yet": passing, returning, copying, printing, `==`, fields
    - [x] Decided: the allocator's threads wait for concurrency; till then nothing beyond lists' needs (heap.md): `decide-allocator-threads-later`
    - [x] Its leak report in checked runs (heap.md)
        - [x] A line per leaking place, its count, bytes and type, in source order; exit code 102: `leak-report`
            - [x] The runtime: blocks counted by the place that made them, the report's lines
            - [x] The compiler: each making place numbered, their table, the report at the end, exit code 102
        - [x] `leakStacks`: a short call stack per block, a line per place and stack: `leak-stacks`
            - [x] Decided: several stacks of one place in source order (heap.md): `leak-stacks`
            - [x] Tests, the test heap and the fake stack walker shared between the runtime's tests
            - [x] The runtime: up to 6 return addresses per block, each stack kept once, the report's stack lines
            - [x] The compiler: the `leakStacks` setting; without it, the report says how to see the stacks
    - [x] Lists: `[]` settled by later use, `append`, `xs[i] = v`; ×2 growth, 64-byte start (lists.md)
        - [x] Decided: a written number waits, `append(0)` then `append(h)` a `List[f64]` (lists.md): `growing-lists`
        - [x] Decided: a grown list's leak line is the line that made the list (heap.md): `growing-lists`
        - [x] `xs[i] = v` and `xs[i] += v` change an element, the position checked as when read
        - [x] `xs.append(v)`: a full list's room doubled, the elements copied, the old block freed
            - [x] The runtime's growing (`lists.cpp`); a checked run's new block keeps the list's leak line and stack
            - [x] The checker's `xs.append(v)` and its lowering, the growing out of the loop's fast path
        - [x] `[]` settled by later use, a written number waiting; `xs: List[f64] = []` written; the errors
            - [x] `List[f64]` written as a variable's type; a written list, `[0, 1]`, waits and takes the type it meets: `list-type-written`
            - [x] `xs: List[f64] = []`, a written list with no elements; an empty list has no block, a checked run's keeps its line in the pointer: `empty-list`
            - [x] `results := []` waits: settled by `append`, `xs[i] = v` or a read, earlier written numbers then retyped; the errors: `waiting-list`
        - [x] `v := [0, 0]` waits as `[]` does, settled by a decimal or typed value (lists.md): `waiting-written-list`
    - [x] `reserve`, `clear`, `shrinkToFit`; out of memory stops with a message and the stack (lists.md, heap.md)
        - [x] Researched: eight languages' `reserve`, `clear`, shrinking ([LIST_ROOM.md](docs/research/LIST_ROOM.md)): `research-reserve`
        - [x] Decided: `reserve(n)` a total, the room asked for, not doubled (lists.md): `research-reserve`
        - [x] The runtime: reserve and shrink a list's block; out of memory told with the list's type, size and stack: `list-room`
            - [x] Tests; the calls declared; each list call's note of its type and place, `append`'s passed
            - [x] Reserving and shrinking a block; a size's text; the note handed to out of memory
        - [x] The checker and lowering: `reserve`, `clear`, `shrinkToFit`, a waiting list kept waiting; a bad count: `list-room`
            - [x] Tests: the three in programs; out of memory and a negative count stopping them; the errors
            - [x] The methods checked and lowered; the out-of-memory message with the list's type, size and stack
    - [x] Printing a list; a summary past 1000 elements, `print(xs, all = true)` (lists.md): `print-list`
        - [x] Tests: lists printed short, long, with `all` and `decimals`; `width`, a stray `all` and a bad `all` refused
        - [x] The runtime: one printer per kind of element, the text in a buffer written in chunks; the summary's 1000 and 3 named
        - [x] The checker and lowering: `all` an option; a list's print lowered to its printer
    - [x] `for x in xs` reads each element in order; `for p in mut ps` waits for looks (memory.md, parameters.md)
        - [x] Researched and decided: a list can't change size inside a loop over it (lists.md): `for-in-list`
        - [x] Tests: each element read in order, a waiting list settled; growing it inside its loop refused
        - [x] The checker and lowering: the loop's list read once, its elements by a counter; the refusal
    - [x] A list example in `examples/`: heights appended in a loop, printed, looped over: `list-example`
    - [x] A list's memory freed after its last use ([how](docs/architecture/last-uses.md)): `free-after-last-use`
        - [x] Tests: where each free goes, every path freeing once, the leak report tried with `freeLists` off
        - [x] Each list's last use found in one walk back through a body, for lowering now and moves later
        - [x] The frees lowered, on the skipped paths too; the `freeLists` setting
        - [x] `examples/bounce.car`'s freeing by hand taken out (the user's choice, Dec 12 2026)
    - [x] A keyword as a name, `const keep := 0.8`, gets the help "`keep` is a keyword" (names.md): `keyword-as-name`
        - [x] Tests: each place a name goes, lines starting with the keyword, and where no help belongs
        - [x] The parser: the help in one place; "expected a name before `:=`" for a line that starts so
    - [x] Looks planned, what they need first moved before them; a loop's variable can't change (lists.md): `plan-looks`
    - [x] A bool in memory as a byte (`i8`), as Clang does, so copying never copies undefined bits (BOOLEANS.md): `bool-byte`
        - [x] Tests: no bit stored anywhere, bools keeping their values in variables, structs, intervals and lists
        - [x] Stored and loaded in one place, an interval's and a range's flags too
    - [x] Lists of small structs and tuples: `ps := [Particle(...)]`, `ps[i].x += 1`, `append`, loops (lists.md): `struct-lists`
        - [x] Tests: each read, changed, grown, freed and looped over, large and small; the messages
        - [x] An element changed through a local lying in the list, which named looks reuse
        - [x] The list lives as long as an element read from it is used; every instruction's operands named once
    - [x] Printing a list of structs or tuples, gathered and written in chunks (lists.md): `print-struct-lists`
        - [x] Decided: one line if it fits in 80 characters, else one element a line (lists.md): `decide-struct-list-print`
        - [x] Decided: past 50 elements a summary, its first and last 3 (lists.md): `decide-struct-list-print`
        - [x] Tests: one line, a line an element, at 80 and past it; 50 and 51; `all`, `decimals`; large structs, tuples
        - [x] The compiler makes one printer per element type; the runtime lays the list out and writes it in chunks
    - [x] Looks that change: `p := mut ps[3]`, `for p in mut ps`, fields alike (memory.md): `looks-that-change`
        - [x] Decided: a struct's `check` runs after each line changing it through a look (checks.md)
        - [x] Tests: elements, fields and loops changed through a look, its checks; each message
        - [x] `p := mut ps[3]` and `v := mut ball.velocity` name a place; `b := mut a`, a whole variable, refused
        - [x] `for p in mut ps` changes each element where it lies
        - [x] The path rule for one look: its list can't change size or be replaced while it is used
        - [x] A plain loop's variable refused when changed, with the help `for p in mut ps` (lists.md)
        - [x] A changed copy never read again warns, "did you mean `p := mut ps[i]`?"
        - [x] Two looks into one list, either one `mut`, say "not built yet" until their own step
    - [x] Moves and `.copy()` of list variables, before lists of lists (the user's choice, Dec 12 2026): `list-moves`
        - [x] Tests: moved in branches and loops, freed once; a copy on its own; each message
        - [x] `b := a` hands the list over, the old variable left empty, so its free does nothing
        - [x] A list used after its move is an error, found as a look's later use is; the fix `a.copy()`
        - [x] `xs.copy()`: a block of its own, with its own line in the leak report
    - [x] A list variable given another list, `a = b`, the one it held freed (memory.md): `list-replace`
        - [x] Tests: in branches, loops and swaps, filled again after a move, freed at the last use; each message
        - [x] The last-use walk: `=` starts a new list, so the old one goes after its last use, in loops too
        - [x] `=` with a list in the checker: a move, a new list, `a, b = b, a`; a waiting list takes its type
        - [x] Refused while a loop runs over the list, or while a look into it is used later
        - [x] Found by it: `a, b = b, a` on lists wasn't refused, and freed a block twice
    - [x] Lists of lists: `grid.append(row)`, `row := grid[1]` reads, the rows freed with the grid (memory.md)
        - [x] Decided: it prints as a list of structs does, a row a line past 80 characters (lists.md): `lists-of-lists`
        - [x] Tests first; made, read by `grid[i][j]`, looped over, printed, its rows freed with it
        - [x] Rows moved in: `grid.append(row)`, `[a, b]`, `grid[1] = row` freeing the old one; `clear` frees the rows
        - [x] `row := grid[1]` is a look that only reads, `row := mut grid[1]` changes it; the path rule for both
        - [x] `grid[0].append(5)`; `grid.copy()` and `grid[1].copy()`, every row copied too
    - [x] Random list programs, compared with Python's, run before a merge (testing.md): `random-programs`
        - [x] Decided: the suite runs them when a branch changed how memory is freed
        - [x] Tests first; lists and lists of lists made up, a failing program cut down to the lines that matter
    - [x] `--set cache.use=false`: always builds again, for timing and debugging (building.md): `cache-use`
    - [x] Fix: cleaning the cache stopped `caracal` when another run took a file away: `cache-cleaning-race`
    - [x] The README checked before every merge (`merge-branch` skill), and brought up to date: `readme-before-merge`
    - [ ] Questions on lists of lists, the user's to decide (lists.md)
        - [x] Decided: rows print plain, lining up columns is an option asked for (lists.md): `decide-grid-columns`
        - [x] Decided: `print(grid, aligned = true)` lines up the columns, each width found (lists.md): `aligned-grids`
        - [x] `aligned` built, tests first: its messages, long rows, rows of different lengths, `decimals` beside it
        - [x] Fix: `g: List[List[i64]] = [[]]` refused as of unknown type, though its type is written
        - [x] Decided: a grid's row past 50 numbers is cut to its ends (lists.md): `grid-corners`
        - [x] Built, tests first: a huge grid shows its corners, aligned or not
        - [x] Decided: written rows and tuples wait, as written numbers do (lists.md): `decide-waiting-grids`
        - [x] Written rows and tuples leave a list waiting, each number in them by itself (lists.md): `waiting-rows`
            - [x] Tests: rows, tuples, empty rows and replaced ones settled later, also `[[]]` of a written type; the errors
            - [x] The checker: what is known of a waiting list's elements kept part by part
        - [x] Decided: changing a number inside a row leaves the grid waiting (lists.md): `waiting-row-changes`
        - [x] `grid[0][1] = 2.5`, `points[0].x = 1.5`, `rows[last].append(x)` on a waiting list, at any depth
            - [x] Tests: each change settling the list, or leaving it waiting; the errors; the random programs
            - [x] The checker: where a changed element lies in a waiting list, and that place's type settled
        - [x] Fix: `[(0, 1.5), (1.5, 0)]` refused, though the same two tuples appended are fine
        - [x] The random programs build the compiler before they run (testing.md): `random-programs-build`
    - [x] Structs and tuples holding a list, then big themselves: moved, copied with `.copy()` (memory.md)
        - [x] Decided: a list can be taken out of a field not used afterwards (memory.md): `struct-list-fields`
        - [x] Tests: built, changed, moved, copied, looked at, a list taken out, at every limit for large structs
        - [x] A struct with a list field: built, read, changed, printed, freed after its last use; `[]` a default
        - [x] Moved by `b := a` and `a = b`, copied by `.copy()`, every list inside too; used after its move an error
        - [x] A list taken out of a field, the other fields still usable, the struct whole again once it is refilled
        - [x] Tuples holding lists, unpacked too
        - [x] Lists of such structs and tuples, with looks at their elements; the random programs make them
        - [x] Fix: `print(xs, [xs])` printed `[]`, the list moved before it was read; now an error
        - [x] Planted bugs, each caught by the tests
    - [x] A look named in every branch of an `if` and used after it (memory.md): `if-looks`
        - [x] Decided: where one branch has a list of its own, the name only reads after the `if`
        - [x] Tests: places picked, read and changed; nested `if`s, loops, fields, own lists freed; the messages
        - [x] Fix: a list named in every branch of nested `if`s, the inner one not in the first, was freed twice
        - [x] Looks in every branch: read after it, changed if every branch says `mut`, every place protected
        - [x] A list of its own in one branch, freed after the name's last use
        - [x] Fix: a choice of an element of a list only one side makes, `[p][0] if c else q`, crashed the compiler
        - [x] Fix: a name whose line is wrong in one branch was told again after the `if`, as of two types (checker.md)
        - [x] Changed after the `if` where a struct with a `check` may hold the place: the checks of the one picked run
        - [x] The random programs make them; planted bugs, each caught by the tests
    - [x] Lists named in every branch of an `if` share one waiting type (lists.md): `lists-in-branches`
        - [x] Decided: any branch, or a line after the `if`, settles it
        - [x] Tests: numbers, rows, tuples, nested `if`s, beside a look; the messages
        - [x] Fix: `[0]` and `[1, 2]` in two branches, then `append(2.5)`: the second list's bytes read as decimals
        - [x] The checker: the branches' waiting lists made one, settled together
        - [x] The random programs make them; planted bugs, each caught by the tests
    - [x] The question first on one line too, `if c then a else b`, not Python's order (choices.md): `question-first`
        - [x] Decided, and the tests in the new order
        - [x] The lexer, parser and checker; Python's order an error that shows the new one
        - [x] Lessons, cheat sheets and docs; planted bugs, each caught by the tests
    - [x] No brackets needed round a sum after `then`, `if c then a + 1 else b` (choices.md): `bare-first-value`
    - [x] Lists and looks chosen on one line, `row := if c then grid[0] else grid[1]`, as the long `if` does (memory.md)
        - [x] Decided: `mut` on each side, `if c then mut xs[0] else mut xs[1]`: `decide-mut-on-each-side`
        - [x] Tests: rows, whole lists, waiting ones, `mut`; `print`, `len`, loops; what keeps one; the messages
        - [x] The parser and checker: a choice given to a name is an `if`, one with none a look: `looks-on-one-line`
        - [x] Fix: a value of its own on one side kept the last round's look, so a fine second look was refused
        - [x] The random programs make them; planted bugs, each caught by the tests
    - [x] Two names for elements of one list, the same one too; calls checked (memory.md, parameters.md)
        - [x] Decided: two names may be one element or field, only calls are checked: `two-looks`
        - [x] Tests: elements, fields, rows, loops inside loops, large structs, what still can't be done
        - [x] The checker lets two looks meet; the random programs make them: `two-looks`
        - [x] Tests: calls changing two elements, by position, look, loop and `if`; those that stop; the messages
        - [x] `collide(ships[i], ships[j])` stops if `i == j`, an error for `ships[0]` twice: `calls-changing-two`
        - [x] The random programs make them; planted bugs, each caught by the tests
    - [x] The swap line, `ps[i], ps[j] = ps[j], ps[i]` (tuples.md, memory.md)
        - [x] Decided: in `i, xs[i] = 1, 99` the old `i` picks the element (tuples.md): `change-places`
        - [x] Tests: elements, fields and tuple parts changed on one line; the messages
        - [x] The parser and checker take them on the left, small values so far: `change-places`
        - [x] Swapped when big: two elements or fields, or a variable and one; what only looks like a swap refused
            - [x] Tests: rows, structs and fields traded, by position, look and variable; the messages
            - [x] The checker finds the pairs, `rows[j + 1]` too; one exchange, nothing copied or freed: `swap-big-elements`
            - [x] Several rows given new lists on one line, `grid[0], n = row, 5`
            - [x] Fix: `rows[i], rows[0][0] = [3], 4` wrote the 4 in a freed row where `i` is 0
        - [x] A test of list fields swapped between variables, `a.points, b.points = b.points, a.points`
        - [x] The random programs make both; planted bugs, each caught by the tests
    - [x] The names already taken, keywords and built-in ones, on the syntax sheet and checked: `taken-names`
        - [x] The docs check reads them from the compiler's source, and tells one left out or no longer taken
    - [x] A list passed to a function to look at or change, `step(ps: mut List[Particle], dt)` (parameters.md)
        - [x] Looked at, `mean(xs: List[f64])` and `mean(xs)`, also handed on: `list-parameters`
            - [x] Tests: the runs, on the checked heap; the messages
            - [x] The checker reads the type in a first line and hands the list over without moving it
            - [x] A list beside an element the call changes, `f(ps, ps[0])` and `f(ps, grow(ps[0]))`, is an error
        - [x] Changed, `step(ps: mut List[Particle], dt)`
            - [x] Its elements and its size, `append` and `clear`; a row and a field too: `mut-lists`
                - [x] Tests: the runs, on the checked heap; the messages; the random programs
                - [x] A loop over it, a look into it, or a read earlier on the line, beside such a call: an error
            - [x] Put in something then changed, `(xs, grow(xs))`: an error, as `show(xs, grow(xs))` is: `changed-before-kept`
            - [x] Given a new list, `ps = next`; two traded, `a, b = b, a`: `mut-new-list`
                - [x] Tests: the runs, on the checked heap; the messages; the random programs
            - [x] Moved out and refilled, `log.append(batch)` then `batch = []`: `mut-move-out`
                - [x] Tests: the runs, on the checked heap; the messages; the random programs
            - [x] The overlap check where only the run tells, `f(grid[i], grid[j][0])`: `rows-apart-while-running`
                - [x] Tests: the runs, by position, look, loop and `if`; the messages; the random programs
        - [x] Structs and tuples holding lists, passed and with methods: `structs-with-lists-passed`
            - [x] Tests: the runs, on the checked heap; the messages; the random programs
            - [x] Looked at and changed, by functions and methods; beside a part of itself; its fields still there after
        - [x] A list of a blank's type, `mean[T](xs: List[T])`
            - [x] In a function's, a method's and an operator's parameter, alone or inside another type: `blank-lists`
                - [x] Tests: the runs, on the checked heap; the messages; the random programs
                - [x] Fix: `print([(n, 0.5), (0.5, 1)])` with `n` whole crashed the compiler
            - [x] In a struct's field, `Stack[T]` holding `items: List[T]`
                - [x] Decided: `Stack()` waits for its type, as `[]` does (struct-lists.md)
                - [x] Where its type is said, `Stack([1, 2])` or `Stack[f64]()`: `list-in-blank-struct`
                    - [x] Tests: the runs, on the checked heap; the messages; the random programs
                    - [x] Holding its own kind through a blank, `Stack[Node]` in `Node`: told as not built yet
                - [x] `Stack()` and `Stack([])` alone, waiting for the first use that says it: `waiting-structs`
                    - [x] Decided: a use needing no type, `s.size()`, works before it is known (lists.md)
                    - [x] Tests: the runs, on the checked heap; the mistakes to tell
                    - [x] Settled by a method, a call, a field's list, `=`; made with its defaults and checks
                    - [x] A method called before the type is known; `Stack(xs)` with `xs` waiting; in branches
                    - [x] The random programs make them
        - [x] Decided: `f(a, grow(a))` is an error for a big `a`, as `f` reads it first (parameters.md): `list-parameters`
        - [x] Decided: a list may be moved out of a `mut` parameter that gets a new one (parameters.md): `list-parameters`
    - [ ] A list returned from a function, `makeRow(n)`; `keep` on a parameter (memory.md, parameters.md)
        - [x] Decided: a function may give back a big input, as a look (returned-lists.md): `returned-lists`
        - [x] Decided: a written return type says when it is a look, `-> look List[f64]` (returned-lists.md)
        - [x] A new list given back, `makeRow(n)`, by functions, methods and operators; freed by the caller
            - [x] Tests: the runs, on the checked heap; the mistakes to tell
            - [x] Handed over without a copy; a `return []` waiting for what another `return` says
            - [x] The random programs make them
        - [x] A struct or tuple holding lists given back, `makeShip()`: `returned-holders`
            - [x] Tests: the runs, on the checked heap, types as narrow as `u8`; the mistakes to tell
            - [x] Handed over whole; written numbers and `Stack()` waiting for what another `return` says
            - [x] The random programs make them
        - [x] An input given back as a look, worked out; its inputs held until the look's last use
            - [x] Decided: an input on one path, a new list on another, is a look too (returned-lists.md)
            - [x] Whole lists, by functions, methods and unnamed functions: `returned-looks`
            - [x] Structs and tuples holding lists, looked at where they lie: `returned-holder-looks`
                - [x] Tests: every kind of function, loops, recursion, beside other looks; the messages
                - [x] Fix: a list from a call made before any `return` gave an input back was freed while used
                - [x] Fix: a list taken out of a struct a look still showed is an error, unless given a new one first
                - [x] The checker, and the code: where the struct lies is given back, or a new one the caller keeps
            - [x] A part of an input, `ship.points` or `grid[0]`: `returned-parts`
                - [x] Tests: fields, elements, loops, recursion, beside a part of the function's own; the messages
                - [x] The checker, and the code: only that part is held by the caller
            - [x] The random programs make them, and parts of them: `random-returned-looks`
        - [x] `-> look List[f64]` written; `look` a keyword (names.md, the syntax sheet)
            - [x] Decided: what is held is what the first line allows, not what the body gives (returned-lists.md)
            - [x] On functions, methods and operators: `written-looks`
                - [x] Tests: the runs, on the checked heap, and the messages
                - [x] The keyword, the first line read, and every input it allows held by the caller
            - [x] In an interface; `-> List[f64]` there refuses a method giving a look: `interface-looks`
                - [x] Tests: the runs, on the checked heap, and the messages
                - [x] The checker: what fits, and what is held in a function taking the interface
            - [x] In a function's type, `f: List[f64] -> look List[f64]`; without, a function giving a look is refused: `function-type-looks`
                - [x] Tests: the runs, on the checked heap, and the messages
                - [x] The checker: the type keeps its `look`; inside, what is held; at the call, what fits
            - [x] The random programs write it: `random-written-looks`
                - [x] Test: some first lines say `look`, others not; an interface and function types ask for it
                - [x] Functions, the ship's method, an interface and function types written so; the bugs planted
        - [ ] `keep` on a parameter, stored or given back (parameters.md)
            - [x] Decided: a kept parameter may change inside, with no `mut` (parameters.md)
            - [x] Stored: the word read, a variable moved in, a new value handed over: `keep-stored`
                - [x] Tests: the runs, on the checked heap; the mistakes to tell
                - [x] The parser and checker: the kept parameter the function's own; the call hands it over
            - [x] Given back: `f(xs: keep List[f64]) -> List[f64] := xs`, the caller's own: `keep-given-back`
                - [x] Tests: typed, worked out, in a loop, recursion, a part, beside a look; `-> look` on kept inputs
                - [x] The checker: a kept parameter is nothing to look at
            - [x] In interfaces and function types, as `look` is
                - [x] Decided: a function that only looks fits where `keep` is asked (parameters.md)
                - [x] Decided: `mut` and `keep` before the name, `keep mesh: Mesh`; after the colon only the type
                - [x] Decided: `if c then`, `for p in ps do`, `while c do`, bare `else`; no colon (syntax.md)
                - [x] Decided: `except FileNotFound` and `test "name"` end bare, their body below (syntax.md)
                - [x] Decided: `attempt` opens the block `except` handles; `try` only marks a call (errors.md)
                - [x] Moved everywhere with the colons, ~1450 header lines and ~920 `x: mut` in ~245 files
                    - [x] The script, tested, run on nothing yet: `syntax-move-script`
                    - [x] The compiler takes `then`, `do`; `do`, `attempt` keywords; `if x:` told with its fix; script run
                    - [x] Decided and built: two calls giving nothing give nothing, `if c then f() else g()` (choices.md)
                    - [x] The compiler takes `mut x: T`, `keep x: T`, `mut self`; old place told; script run: `words-before-names`
                    - [x] By hand: prose naming the old forms; the script's check in the docs check: `old-forms-in-prose`
                - [x] In a function's type, `f: keep List[f64] -> i64`: `keep-function-types`
                    - [x] Decided: an unnamed function never says `keep`, the type taking it does (function-values.md)
                    - [x] Repaired: the syntax script and two decided examples it had turned round
                    - [x] Tests: the runs, on the checked heap; what fits, and the mistakes to tell
                    - [x] The parser and checker: the type keeps its `keep`; the call hands its input over
                - [x] In an interface, `add(mut self, keep xs: List[f64])`: `keep-in-interfaces`
                    - [x] Tests: the runs, on the checked heap; what fits, and the mistakes to tell
                    - [x] The parser and checker: the line keeps its `keep`; whether a method fits compares it
                    - [x] Repaired: `join(row, row)`, one input kept, read an emptied list; now an error
            - [x] A function type giving nothing, as a keeping `addMesh(world, mesh)` does: `nothing-in-function-types`
                - [x] Decided: `f: f64 -> nothing`, and `f: () -> nothing` for no inputs (function-values.md)
                - [x] Tests: the runs, on the checked heap; what fits, and the mistakes to tell
                - [x] The lexer, parser and checker: the keyword, the type, a call through it giving no value
            - [x] The rest of `nothing` in types
                - [x] Decided: an answer may be dropped, `each(xs, launch)`; `x => x * 2` is an error (function-values.md)
                - [x] Built: `drop-unasked-answers`
                    - [x] Tests: the runs, a dropped list freed once; what is still refused
                    - [x] The checker: any answer fits `nothing`; an unnamed function's body must be a call
                - [x] Decided: a method giving an answer doesn't fit an interface's line giving nothing (interfaces.md)
                - [x] Decided: `-> nothing` on a function's own first line, or left out (functions.md)
                - [x] Built: `nothing-on-first-lines`
                    - [x] Found: `countdown`, giving nothing, couldn't call itself; a block's text says it gives nothing
                    - [x] Tests: written and left out, recursion, interfaces; the mistakes to tell
                    - [x] The parser and checker
                - [x] Decided: `start(fuel) -> nothing := launch(fuel)` drops the answer, a call's only (functions.md)
                - [x] Built: `drop-answers-on-one-line`
                    - [x] Tests: the runs, a dropped list freed once; what is still refused
                    - [x] The checker: such a body is read as a line of its own
            - [x] The random programs write it, with functions that `keep`: `random-nothing-types`
                - [x] Tests: each function type given named and unnamed functions; first lines with and without it
                - [x] Fixed: `longer(made()[0], [1])`, a row of a list with no name given back, was freed twice
                - [x] Fixed: `ship => pointsOf(ship)` refused where nothing is asked, as if its answer were given back
                - [x] The programs: lists, rows and ships handed over, answers dropped; the bugs planted
                - [x] The plant tool takes failed random programs as a catch, and shows what they failed with
            - [x] The every-use test tries values with no name, `made()[0]` (the user's choice): `every-use-nameless`
                - [x] The two places, beside all the others; a function giving back either of two, a new line
                - [x] Last session's bug planted, and caught
            - [ ] Decide: `keep` on a small type, `keep x: f64`; `keep self` on a method
            - [ ] Decide: `mut` in a function's type, `f: mut List[f64] -> i64`; refused until then
    - [ ] Slices, `part := u[1 .. 3]`, a window into a list (intervals.md, memory.md); decided, had no step
        - [ ] Decide first: whether an empty slice checks its ends, `u[7 .. 6]` on five elements
        - [ ] Decide first: the overlap rule for a window beside its list
        - [ ] Decide: a function giving back a window into its input, `row(grid, i)`
    - [ ] Lists compared, `xs == ys`, searched, `x in xs`, and sorted; had no step
        - [ ] Decide first: `xs == ys` one true or false, or one per element as numpy's; `xs > 0` too (arrays.md)
        - [ ] Decide first: `<` on tuples and lists, dictionary order or every part smaller (tuples.md)
        - [ ] Decide: the function comparing two tuples whatever their names, its name, nested ones (tuples.md)
    - [ ] Two lists joined, and a list of n equal values: Python's `xs + ys` and `[0] * n`, as `+` and `*` are maths
        - [ ] Decide first: how each is written, such as numpy's `concatenate` and `zeros` (arrays.md)
    - [ ] Trees, a `Node` holding a `List[Node]`; freeing a very deep one researched first
        - [ ] A function walking down a tree gives back a part at any depth: what its calls hold must not grow without end
    - [ ] Intervals and ranges, each decided when first needed: length, equality, printing, indexing, decimal steps
    - [ ] Functions as values, the rest of the open questions (FUNCTION_VALUES.md); another function in a variable
        - [ ] A maths built-in as a value taking a struct by its method, `apply(sqrt, d)` (maths.md)
        - [ ] Decide: may a function change a variable it captured, and how the overlap rule sees it
        - [ ] Decide: what holds a function that owns a list it captured: moved or copied (memory.md)
    - [ ] Every "isn't built yet" the compiler says read one by one: each on a step here, or asked about
- [x] An example of the phase's features, `examples/planets.car`: structs, lists, `mut`, `keep`, looks, blanks: `planets-example`
- [x] Two physics programs of the user's, `membrane.car` and `interference.car`, in `examples/`: `physics-examples`
- [ ] `abs`, `min` and `max`, built in, moved here from phase 6 (the user's choice, Dec 15 2026; maths.md)
    - [ ] Decide first: `min` and `max` with a `nan`: `nan`, or the other number
    - [ ] Decide first: `min` and `max` of more than two numbers, `min(a, b, c)`, and of a list, `min(xs)`
- [ ] Random numbers: the generator, its seed, fixing it in a test; researched, then decided (the user's choice, Dec 12 2026)
    - [ ] Decide first: the bit operators, `& | ~ << >>`, and exclusive or, which generators are made of
- [ ] The milestone: the particle box in `examples/`, the leak report empty (heap.md)
- [ ] Benchmark: the particle box in Caracal and in C++, both timed, so the speed gap is measured, not guessed
    - [ ] What overflow and index checks cost, whether they block vectorising, and which ones LLVM removes
    - [ ] Decide, with sizes and times: a struct's fields in memory as written, or sorted to be smaller
    - [ ] Borrows marked `noalias` for LLVM, as Rust does, wherever the overlap rule promises no overlap
    - [ ] Our own `memcpy`, `memset` and maths functions timed against the C library's, tuned where they lag
    - [ ] Our allocator timed against mimalloc, in the benchmark only (building.md), and against Windows' `malloc`
    - [x] Decided: mimalloc, fetched and pinned, may go into the benchmark, never into Caracal: `decide-mimalloc-benchmark`
    - [ ] Whether tiny lists' blocks show in the time; a `SmallList[T, 8]` only if they do (lists.md)
- [ ] Threads and parallel loops, before `shared`, whose count they shape; researched first (the user's choice, Dec 12 2026)
    - [ ] Decide: the allocator with threads, three ways known ([ALLOCATOR.md](docs/research/ALLOCATOR.md))
- [ ] `shared` and `weak`; arenas (memory.md)
    - [ ] Decide first: what `shared` may change while two names hold one object
    - [ ] Decide first: a struct with a `shared` field, copied in silence or big (memory.md)
    - [ ] Decide first: a "nothing" value, which a `weak` name gives once its object is gone (names.md)
    - [ ] Decide: a list of mixed types, `List[HasArea]` (STRUCTS.md)
- [ ] Text, all of it together (the user's choice, Dec 4 2026): written and built, printed beside numbers; researched first
    - [ ] Decide: a printed number's format: an exponent asked for, numbers inside text (numbers.md)
    - [ ] Decide: a struct's own way of printing, and whether `use` lends it (embedding.md)
- [ ] Complex numbers and quaternions, small vectors and matrices for games; researched, then decided (DESIGN.md "Still open")
    - [ ] Defining `@`, with matrices
- [ ] Small questions no other step needs, one at a time (DESIGN.md "Still open")
    - [ ] Decide: the first value of `if c then a else b` settling a function's type, as a `return` does
    - [ ] Decide: `->` between true or false and numbers, `n -> bool`
    - [ ] Decide: a function ending by calling itself endlessly, which hangs at `-O2`
    - [ ] Decide: a field's type taken from its default, `mass := 1.0` (STRUCTS.md)
    - [ ] Decide: unpacking a tuple by name; parameters given only by name or only by position
- [ ] `caracal check`: the messages without building or running (building.md)
    - [ ] Decide: whether a program found in the cache gives its warnings again (command-line.md)
- [ ] The docs' Caracal examples pass `caracal check`, their code blocks marked ```` ```car ````
- [ ] GitHub colours `.car` files as Python, one `.gitattributes` line (Linguist; *from memory*, check first)

## Phase 5: Errors, modules and tests

Milestone: a project of several files whose tests pass with `caracal test`.

- [ ] A type's own cleanup at its block's end (memory.md), with the first type needing it (the user's choice, Dec 12 2026)
    - [ ] Decide first: files and GPU handles, never copied; how cleanup is written; a `close()` that can fail
- [ ] `try` and `raises`, `import`, `test` blocks, scripts against projects
    - [ ] An error travelling up is a way out too: a `mut` list moved out must be back by then (parameters.md)
    - [ ] Decide first: a project's settings file, its name and format (modules.md)
    - [ ] Decide: how a project, and a script of one file, says which Caracal version it is written for
    - [ ] Decide: a warning for a public function without `-> T` in a project
- [ ] `private`, with its open questions (STRUCTS.md); a private field implements nothing (interfaces.md)
- [ ] `assert`, stopping with the call stack (errors.md, tests.md)
- [ ] A project's layers, checked by the compiler (modules.md)
- [ ] Looping over a struct's fields while compiling, `fieldsOf` (structs.md)
- [ ] The formatter (syntax.md, names.md)
    - [ ] Decide first: a comma after the last argument or element, `f(a, b,)`, `[1, 2,]`
    - [ ] Decide first: whether `:=`, `=` or a comma may end a line that goes on (lines.md)
    - [ ] Decide first: `√x` without brackets (names.md)
    - [ ] Decide first: whether "needs brackets" shows the user's own code or letters (syntax.md)
- [ ] `caracal fix`: applies the messages' `sure` fixes to the files, lists the rest ([LANGUAGE_VERSIONS.md](docs/research/LANGUAGE_VERSIONS.md))
- [ ] Debug files, DWARF or PDB, to step through Caracal lines in a debugger (building.md, errors.md)
- [ ] Basic editor support: highlighting, `\theta` + Tab
- [ ] Compile time as a timeline file for the browser, LLVM's own profiler ([COMPILE_TIME.md](docs/research/COMPILE_TIME.md))

## Phase 6: Arrays

Milestone: the README's pendulum and the heat equation run, their speed measured against numpy and C++.

- [ ] The order `sum` adds in: strict, fixed lanes or free; researched, then decided (the user's choice, Dec 12 2026)
- [ ] Whole-array maths, broadcasting, fusion and its three rules, `@`
    - [ ] Decide first: the grid `d[i, j]`, its type's name and how it prints (lists.md, list-printing.md)
    - [ ] Decide first: a list given to a blank, `double[T: Numeric](x: T)`: per element, or whole as `T` (arrays.md)
    - [ ] Decide first: large arrays of a fixed size, whether there are any, and if so moved or copied (memory.md)
    - [ ] Decide: a decimal range by its number of points, numpy's `linspace` (arrays.md)
    - [ ] Decide: a pipe, `data |> clip(0, 1) |> smooth(3)`, once real chains show the need
- [ ] The rest of the everyday maths functions, built in: `exp`, `log`, `tan` and their like (maths.md)
- [ ] Linear algebra, FFT, ODE solvers: ours, C's or Python's; researched first (the user's choice, Dec 12 2026)

## Phase 7: REPL, notebooks and hot reloading

Milestone: a running simulation picks up an edited function.

- [ ] One JIT, the compiler's own (Mojo nearly lost its REPL to two); libraries cached compiled (Julia's lesson)
- [ ] Decide first: a later cell using `a` after an earlier one's `b := a` moved it (DESIGN.md)

## Phase 8: Plotting

Milestone: the pendulum plotted live while it swings.

- [ ] First, reading CSV and perhaps `.npy` files, so plots show real data; researched first (the user's choice, Dec 12 2026)
- [ ] Calling the system's own functions from Caracal, Windows' first (moved from phase 10, Dec 14 2026)
    - [ ] Decide first, researched: how such a function is declared and called, and what the compiler can check
- [ ] A window of our own, asked of Windows directly: opened, drawn to, its mouse and keys read; researched first
- [ ] Drawing in Caracal: smooth lines, points, filled shapes, colours; saved as images
    - [ ] Decide first, researched: every pixel by the processor, or by the graphics card, for millions of points live
- [ ] Text on the axes
    - [ ] Decide first, researched: letters drawn by us from a font, or by Windows
- [ ] The plots: lines, scatter, histograms, heatmaps, redrawn while a simulation runs (plotting.md)
- [ ] After it: maths animations inspired by 3Blue1Brown's and by Jupyter notebooks; researched, then decided (plotting.md)

## Phase 9: Learn website

Milestone: the lessons as web pages, w3schools-style, with "Try it yourself" running in the browser.

- [ ] A message's second `lesson:` line, the page's address (errors.md)

## Phase 10: Standard library and other systems

Milestone: one program runs on Windows and Linux, and as a ClowderOS app.

- [ ] Calling C libraries, researched and decided first: Vulkan (NVIDIA's driver), for ClowderOS's apps and compositor
- [ ] The rest of files; dictionaries, sets (syntax.md); Linux system calls; ClowderOS
    - [ ] Decide first: hashing a struct by itself, for dictionary keys (STRUCTS.md)
- [ ] The call stack's walker on Linux and ClowderOS: `.eh_frame` read by us, or frame pointers; researched first

## Later and optional

- Units of measure; decide first: new units, units in parameter types, angles (numbers.md)
- One source for CPU and GPU; decide first: how a GPU call is spelled (building.md)
- A Python bridge; self-hosting
- Our own correctly rounded `pow`, `sin`, `cos`, `exp`, `log`, swapped in once equal to LLVM libc's bit for bit, and as fast; `x^k` exact past 2⁵³ too (powers.md)
- A `writing-caracal` skill for deeper detail than the cheat sheet, once the language needs it (the user's idea)
- Our own back end, only if a fast linker and LLVM's quickest mode aren't fast enough (Zig and Odin: years of work)
- Before the first public release, decide: the compiler keeps compiling old versions, or only converts them
- From that release on, `caracal migrate`: old programs rewritten for a new version ([LANGUAGE_VERSIONS.md](docs/research/LANGUAGE_VERSIONS.md))
- A licence, once Caracal is usable; none until then (the user's choice, Dec 1 2026)
