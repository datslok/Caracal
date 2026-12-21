# Phase 3: finished steps

Moved here from `ROADMAP.md` by `tools/roadmap.py`, each under the steps it belongs to.

**Phase 3**

- [x] Lesson 4 split into choices and loops, three programs at most a page (the user's choice): `split-loops-lesson`
- [x] A body on its header's line: `if n < 2: return n`, `f() := x -= 1`, no `;` ([syntax.md](../design/syntax.md)): `one-line-bodies`
- [x] A `;` gets a help line, "one instruction goes on a line": `semicolon-help`
- [x] A run-time error's call stack, a table of our own ([CALL_STACK.md](../research/CALL_STACK.md)): `research-call-stack`, `decide-call-stack`, `stack-capture`, `debug-locations`, `relative-names`, `stack-table`, `stack-print`, `stack-measure`
- [x] The runtime's rarely run pieces as machine code made when Caracal is built ([RUNTIME_OBJECTS.md](../research/RUNTIME_OBJECTS.md)): `runtime-library`, `library-race`
- [x] Running out of stack (endless recursion) stops with a message, not Windows' bare `0xC00000FD` ([STACK_OVERFLOW.md](../research/STACK_OVERFLOW.md)): `research-stack-overflow`, `stack-size`, `overflow-handler`, `fold-cycles`
- [x] Hooks against two mistakes at 3 (MISTAKES.md): backslashes in heredocs; a branch made and committed in one command: `mistake-hooks`
- [x] Two more at count: a roadmap tick by `sed -i` before the commit counts; `tests.exe` ignores capitals: `roadmap-hook-and-test-filter`
- [x] One more at count: a backup copied into `/tmp` or above the repo is blocked: `backup-hook`
- [x] Two more at count: C++ files a command changed are formatted; a word split across string literals refused: `format-hooks`
- [x] One more at count: a "Decision needed:" reply is stopped until `plan-change` was loaded that session: `decision-hook`
- [x] A timed-out test says what it waited for (starting a program, its end, its kill), to find the rare stall: `stall-record`
- [x] `tests.exe` runs `caracal.exe` once before its helpers: a new one's first run waits ~4 s: `warm-up-caracal`
- [x] Builds and tests at low priority, checked by a hook; `timeout` no longer hides a program: `low-priority-runs`
- [x] `merge-branch` skill and a stricter `new-session`, from ClowderOS; roadmap items merge unasked: `merge-and-session-skills`
- [x] The number rules researched and decided ([NUMBER_RULES.md](../research/NUMBER_RULES.md)): `research-number-rules`, `decide-*`
- [x] Every number type, `i8` to `u64` and `f32`, each with its overflow checks ([NUMBER_TYPES.md](../research/NUMBER_TYPES.md)): `decide-unsigned-negation`, `number-types`, `exact-written-numbers`, `rename-number-doesnt-fit`, `f32-printing`, `f32-reading`
- [x] Decimals of written numbers worked out in the type they meet, as at run time; f32 `//` and `%` fixed: `decimals-in-their-type`
- [x] Numbers of any two types compare by their true values ([COMPARISONS.md](../research/COMPARISONS.md)): `research-true-value-compare`, `decide-out-of-range-compare`, `whole-compare-any-types`, `whole-compare-decimal`, `warn-always-true-in-range`, `compare-f32-f64`
- [x] `->` converts between number types: `decide-*`, `arrow-convert`
- [x] A whole number meeting a decimal becomes that decimal's type, `n + 0.5` (numbers.md): `whole-meets-decimal`
- [x] Powers, `^`, decimal ones correctly rounded ([POWERS.md](../research/POWERS.md)): `research-powers`, `decide-power-routine`, `decide-whole-exponent-powers`, `decide-exponent-types`, `power-whole`, `decide-libc-fetch`, `fetch-llvm-libc`, `decide-written-negative-power`, `decide-huge-exponent`, `power-decimal`
- [x] `const`, worked out while compiling ([CONSTANTS.md](../research/CONSTANTS.md)): `decide-const-type`, `decide-local-const`, `const-parse`, `const-top-level`, `const-local`, `const-errors`
- [x] Intervals and ranges as values, `<..`, `<..<`, `by`, `in` ([RANGES.md](../research/RANGES.md)): `research-ranges`, `decide-range-meaning`, `decide-interval-names`, `decide-interval-end-types`, `type-table`, `decide-in-never-chains`, `parse-interval-forms`, `interval-values`, `decide-range-points`, `decide-zero-step`, `research-step-type`, `range-values`, `interval-messages`
- [x] Untyped parameters, made once per type called with ([UNTYPED_PARAMETERS.md](../research/UNTYPED_PARAMETERS.md)): `research-untyped-parameters`, `function-copies`, `copies-per-argument-types`, `uncalled-names-checked`, `return-above-self-call`, `errors-in-copies`, `always-true-every-copy`, `copy-names-in-stack`
- [x] Tuples, unpacking and `_` ([TUPLES.md](../research/TUPLES.md)): `research-tuples`, `tuple-values`, `all-or-no-names`, `change-one-part`, `unpacking`, `bare-unpacking-names`, `several-changed-at-once`, `tuple-types`, `decide-tuple-return-names`, `tuples-in-calls`, `nested-copy-limit`, `written-tuple-wording`
- [x] Named arguments and default values ([NAMED_ARGUMENTS.md](../research/NAMED_ARGUMENTS.md)): `research-named-arguments`, `named-arguments-parse`, `named-arguments-match`, `named-arguments-copy-key`, `defaults-at-definition`, `defaults-filled-in`
- [x] The recursion message's exact fix, `fib(n: i64) -> i64 :=`, typed from the returns below: `recursion-exact-fix`
- [x] A missing parameter type's help guesses from the calls (`n: i64` for `fib(i)`): came with `recursion-exact-fix`
- [x] `true` and `false` built in, printed, their type `bool` ([BOOLEANS.md](../research/BOOLEANS.md)): `booleans-research`, `true-false`
- [x] The message kind `not-true-or-false` renamed `not-a-bool`, as its words say: `rename-not-a-bool`
- [x] The recursion help also suggests moving the base case, a `return` in an `if` below the call, above it: `recursion-move-return-help`
- [x] `inf`, `∞` and `nan` meeting an `f32` were 0.0: given their f32 values: `f32-inf-nan`
- [x] A mistake at count: a command throwing work away must run alone, never chained (a hook): `hook-discarding-commands`
- [x] `sqrt`, `sin`, `cos`, `floor`, `round`, `trunc`, `clamp`, `fastPower`; lesson 7 ([MATHS_FUNCTIONS.md](../research/MATHS_FUNCTIONS.md)): `maths-functions-research`, `maths-sqrt`, `maths-rounding`, `maths-sin-cos`, `written-intervals`, `maths-clamp`, `maths-fast-power`, `maths-lesson`
- [x] `π` and `pi` built in (decided, [names.md](../design/names.md)); one-letter names get no "did you mean": `built-in-pi`
- [x] Tables: `print(t, x, y, decimals = 2, width = 6)`; lesson 8 ([NUMBER_TABLES.md](../research/NUMBER_TABLES.md)): `research-number-tables`, `print-decimals-option`
- [x] Docs review closes the phase (`docs-review` skill): `docs-review-phase3`
