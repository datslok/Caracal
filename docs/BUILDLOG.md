# Build log

When each roadmap item was built, why, what was measured, and what was tried and dropped, grouped by phase. At most 10 bullets a branch; when this file passes 30 KB, a finished phase, or a phase's oldest entries, move to a part of their own, listed here.

| Part | Phase |
|---|---|
| [buildlog/phase-1.md](buildlog/phase-1.md) | 1, tooling |
| [buildlog/phase-2.md](buildlog/phase-2.md) | 2, the first program |
| [buildlog/phase-3-part-1.md](buildlog/phase-3-part-1.md) | 3, numbers and functions: its Dec 3 entries |
| [buildlog/phase-3-part-2.md](buildlog/phase-3-part-2.md) | 3, numbers and functions: its Dec 4 entries |
| [buildlog/phase-3-part-3.md](buildlog/phase-3-part-3.md) | 3, numbers and functions: its Dec 5 entries |

---

## Phase 3: Numbers and functions

### `unpacking` (Dec 6 2026)

- `a, (b, _) := t`: the parser knows an unpacking from its first two tokens (a name or `_`, then `,`); only a line starting `(` looks along the line for a comma before `:=`, so parsing still grows with the tokens.
- The checker reads the names from the tree rather than the operand stack, because a group needs its count before its names are defined; each name is a `tuplePart` written to a new variable, so lowering needed nothing new.
- A failed line used to leave one `invalidDefinition`; it now leaves one per name read, so after `a, b := 1 +` both `a` and `b` stay quiet.
- New messages: `wrong-part-count`, naming a nested part as `pair[1]`; `underscore-holds-nothing` for reading `_`, names.md's rule.
- Plants caught: the count check removed; a broken line naming only its first name; names taking their parts in reverse. "Every name takes part 0" crashed LLVM instead, its types disagreeing, as MISTAKES.md warns.

### `bare-unpacking-names` (Dec 6 2026)

- The user chose B: names go bare, `(x, _) := pair` an error whose sure fix takes the brackets out; the line is then read as if they weren't there, so its names work and no second message follows.
- A line starting `(` is looked along once to its matching `)`; a `:=` right after it means brackets round all the names.
- The tuple rules moved from functions.md (19.6 of its 20 KB) to their own topic file, `docs/design/tuples.md`, with the new rule; the code's comments citing them point there.
- The `add-test` skill now says a plant keeps every type (MISTAKES.md reached 3).
- Plant caught: the bracket check skipped, so the line failed as names it couldn't read.

### `low-priority-runs` (Dec 6 2026)

- A build from Bash at normal priority on every core sent the user's voice call's ping to 9 seconds; the user asked for every build and test at low priority.
- MSYS2's `nice -n 10` gives Windows' below normal (measured: `-n 19` gives idle), and the compilers ninja starts inherit it, as with `tools/visible_tests.ps1`.
- The `commands` hook now reads past `timeout` and `nice` to the program they run; before, `timeout 30 caracal.exe` hid caracal from the tag check (rule 11), which is how an untagged run got through this session.
- Blocked unless niced: builders, the compiler and its test and speed programs, and Python scripts that build. Plant caught: `nice` not marking a command low priority.

### `several-changed-at-once` (Dec 6 2026)

- The user chose A: a right side without brackets goes only with several names, `x, v := 0.0, 1.0`, `a, b = b, a`; `r := 1, 2` is `tuple-needs-brackets`, its sure fix adding them, and the line is read as that tuple.
- Values without brackets make no tuple: a `valuesStart` node and one expression each, so `h, n = 1 / 3, 200` gives each written number its variable's type (f32, u8), as `h = 1 / 3` would.
- Reading a variable is emitted only when its value is needed, so writing each variable at once broke the swap (`2, 2`); every value is materialized first, then every `writeLocal`.
- The names before `=` are read as definitions, then turned to `targetName`s when the `=` comes: one pass, no look ahead.
- `assign`'s checks (const, parameter, loop variable) moved to `changeableLocal`, shared by both kinds of `=`.
- `a, a = 1, 2` is `changed-twice`, built strict; the user then chose to keep it (A), Python letting the last win.
- Plants caught: writing at once (the swap; `x, v = x + v, v - x` alone couldn't catch it, both values being worked out first anyway); no `tuple-needs-brackets`; the changed-twice check skipped; names left as definitions.

### `tuple-types` (Dec 6 2026)

- The user chose A (a named tuple fits an unnamed type, names dropped) and C (`==` with other names an error; a function comparing values whatever the names, to come).
- `(1, 2)` was made at once as `(i64, i64)`, so it couldn't fit `(f64, f64)` as `x: f64 = 1` fits; a tuple holding a written number now waits for the type it meets (`writtenTuple`), as a written number does.
- A type's part name, `low: f64`, parses like a value's, `low := 2.0`, ending in a `typedPart`; the checker tells a wrong sign, Swift's `(low: 2.0)`, as `part-name-sign`.
- Names are dropped or given for free: LLVM's literal struct has no names, so no instruction changes the type.
- `==` materializes both sides and compares parts by `comparison`, so numbers keep their true-value rule; written parts lose their always-true warnings there, a fair price for one path.
- Passing and returning tuples still say "not built yet": a tuple type in a function's first line is read, the call or return stops.
- Plants caught: `and` and `or` swapped in `==`; a written part fitting any type; names ignored in `fits`; a written tuple made in its own type.

### `tuples-in-calls` (Dec 6 2026)

- The user chose A: a function's returned tuples join their names; `(nan, nan)` above `(low := -d, high := d)` gives the names.
- Lowering needed nothing: a tuple is LLVM's literal struct, passed and returned as one value, LLVM splitting it into registers.
- A returned written number waited by being made again and copied into its placeholder, one instruction; a written tuple is several, so `redoPending` walks its `makeTuple`'s parts and redoes each number in its own place.
- The guess of written returns alone (`pendingGuess`) replaced "any decimal makes an f64" with a join part by part, so `(0, 1)` and `(0.5, 1)` give `(f64, i64)`.
- The return functions moved from body.cpp to returns.cpp, one idea per file.
- Messages for a written tuple describe it with its numbers as i64 and f64, as assigning already did; to review with the user.
- Plants caught: names not joined; a pending tuple not redone (LLVM's verifier caught the return type).

### `nested-copy-limit` (Dec 6 2026)

- The depth counts copies of one function in the chain that made a copy, not every copy: counting all would stop 128 different untyped functions calling each other with "asks for a bigger copy of itself", untrue there; per function it stays bounded, 128 times the functions.
- A depth on each copy, from the nearest copy of the same function up the `madeIn` chain; the walk is that chain's length, made only when a new copy is.
- `copyFor` gives none past the limit; `bodyNeededAt` then doesn't pause, and the call reports it, once.
- `grow(x) := grow((x, x))` stops in 0.06 s; its notes' types cut at depth 3 keep the message at a few lines, where whole they couldn't be written (2¹²⁷ parts).
- `maxTypeDepth` stops at 16: past it a doubling type would again take too long to write; the stack's copy names stay whole, as a cut could make two copies look alike.
- Plants caught: every copy counted, not one function's; the type cut a level off.

### `written-tuple-wording` (Dec 6 2026)

- The user chose B: a written tuple's numbers in a message are "whole number" and "decimal", as a lone one; `(i64, i64)` for `(0, 0)` had pointed at a wrong fix, `0.0`.
- `describeOperand` writes a `writtenTuple` part by part (`writtenTupleName`), typed parts by their type, cut at `maxTypeDepth` as other types.
- Test first: three expected messages changed by hand, the message test seen failing, then passing; five more lines changed alike.

### `named-arguments-parse` (Dec 6 2026)

- `f(1, b = 2)`: a name and `=` at a call argument's start, only in a call's brackets, so `(a = 1)` and `a[b = 1]` stay errors.
- An unnamed argument after a named one parses: only the checker knows the parameter's name its fix gives.
- `f() := g(x = 1)` was read as an instruction body (giving nothing), since any `=` on the line counted; `=` inside brackets no longer does.
- Parameters take `= default`, typed or not; one without after one with is `defaults-last`, the line still read.
- Until the next steps the checker says "default values" and "named arguments aren't built yet", so nothing crashes.
- `update_messages.py`'s `FileNotFoundError` explained: MSYS2's python, first on `PATH`, writes `/`, and Windows won't start a relative path with `/`.
- Plants caught: an `=` named only inside `[ ]`; `=` in brackets counted again; the first default forgotten.

### `named-arguments-match` (Dec 6 2026)

- The checker matches a call's arguments by place, then by name (`arguments.cpp`); the values still run as written, which the run test sees (`tell` prints 3 before 2).
- Four new kinds: `unnamed-after-named`, `unknown-parameter`, `given-twice`, `missing-argument`; too many keeps `wrong-argument-count`.
- `f()` now says which parameters are missing (`fib` needs an argument for `n`) rather than counting: with defaults coming, a count would read "takes 1 to 3".
- A parameter a message's fix would fill counts as given: a misspelt `dampnig` doesn't also report `damping` missing.
- `listed` moved from tuples.cpp to context.cpp, shared by both.
- Plants caught: arguments left in written order; a suggested name not counting as given (an extra `missing-argument`).

### `named-arguments-copy-key` (Dec 6 2026)

- Found while planning defaults: a call pausing for the copy it needs (`bodyNeededAt`) keyed it by the arguments in written order. `h(b = 2.5, a = 1)` on untyped parameters made a wrong copy and a false error; `print(f(b = 2.0, a = 1))` printed nothing and exited 0, its own copy never checked.
- `argumentsInOrder`, silent, now matches for both the pause and the call; `matchArguments` runs its reporting only when that fails, and a failure with no message is a compiler bug (thrown).
- Test: a run test with named arguments out of order on untyped parameters, failing before the fix.

### `defaults-at-definition` (Dec 6 2026)

- Each default is checked once, where it is written, by a scratch body defining the parameters left to right, so a default sees only those to its left; a later one or itself gets its own kind, `default-uses-later-parameter`, rather than "isn't defined".
- Untyped parameters are silent there, as in an uncalled body; their type-dependent mistakes wait for the wrapper per call shape (next step), with call notes.
- A default whose check told an error is marked; a call leaving it out is silent, so one mistake gives one message.
- The stopgap moved from the definition to the call: "filling in a left-out default isn't built yet".
- Plants caught: the mark never set; the later-parameter check off; "itself" and "after it" swapped; the typed fit tested on untyped ones.

### `defaults-filled-in` (Dec 6 2026)

- A call leaving defaults out calls a filler, one per call shape (which parameters were given, and their types): its parameters the given ones, its body the left-out defaults, then the call of the definition's copy. Not a whole copy per shape, as Julia's methods would be; not the caller's own body, where a default's names would be looked up in the wrong place.
- The filler is a `CopyInfo` too, so it pauses and is paused like any body, and its mistakes are held with a note naming the call ("x is an f64 where the call leaves out `y`"). It is never seen: a copy it calls counts as made by its own call, and depth counts copies only.
- Lowering: `alwaysinline` and no debug place. LLVM's inliner gives a place-less callee's code the call's place, so the stack shows the caller at its call line, and a run-time error in a default still names the default's own column. Checked at `-O0`, where only always-inline inlines: the object holds as many functions as with every argument given.
- Surprise: a recursive call through a still-open filler had no guess for its return type; the filler now settles the copy it fills (`CopyInfo::fills`), as a call of itself would.
- Surprise: the pause check made a filler for a broken default before the call could stay silent, repeating its message.
- Plants caught: given parameters never brought in reach; a typed default given its value's type; the filler seen as the copy's caller (two notes); the open filler settling itself; `noinline`; a broken default's filler made; every default queued as the last.
- The functions lesson gained "Defaults and names".

### `recursion-exact-fix` (Dec 6 2026)

- The recursion message waits for the called copy's body to end, so its help writes the return type the `return`s below the call gave (the user's choice): `fib(n: i64) -> i64 :=`, a `maybe` fix of insertions only. None gave one: the line with `-> ...`, as text, no fix.
- Untyped parameters take the failing copy's types; a filler's call is told at the copy it fills, which has them all.
- The line is rebuilt from its tokens, so a first line over several lines (and a comment at a line's end) comes out on one.
- Types with no spelling yet (nothing; true or false, alone or in a tuple): such a return type is written `...`; such a parameter type leaves the help out, rather than write a wrong line.
- A planted bug caught: a multi-line first line keeping its line break.
- checker.md was at its budget: the checked program's section split out into program.md, its own commit.

### `booleans-research`, `true-false` (Dec 6 2026)

- Researched first (BOOLEANS.md), then three choices of the user's: the type `bool`, the values `true` and `false` written and printed so, messages saying "a bool".
- Most of a bool was already there: comparisons, `and`, `or`, `not`, variables, tuples and parameters. The step added the words: two keywords, a `boolean` leaf node, `bool` as a built-in type name, printing.
- A written `true` is a bool known while compiling, one `integer` instruction, so `const debug := false` and `verbose = false` work as numbers' do. The always-true warning comes only from comparisons, so `while true:` stays quiet.
- Surprise: a bool const crashed the compiler. `constant()` took any type not whole for a decimal, so the const became a decimal typed bool; a bool now has its own case.
- Printing is one write of either text, picked by a select: no branch, no runtime function.
- `True` and `False` are told as unknown names, then taken as meant, so their fix is `sure` and the next line sees a bool.
- The message kind keeps its name, `not-true-or-false`; only the words changed.
- Planted bugs caught: the two printed texts swapped; the `True` fix marked `maybe`; a lesson's expected `True`.

### `rename-not-a-bool` (Dec 6 2026)

- The user's choice: the kind `not-true-or-false` renamed `not-a-bool`, to match its words; its test file renamed alike. Nothing outside the repo used it.
- Seen to fail first: the message files changed before the compiler.

### `recursion-move-return-help` (Dec 6 2026)

- The user's choice: the recursion message gets a second help, "or move the base case, with its `return` on line 14, above the call".
- First tried with the `return` that said the type; `scaled`'s only `return`, at the body's level, then got the hint, which would kill its recursion. Now only a `return` inside an `if` or a loop counts.
- The checker notes the first such `return` with a typed value (or none, `return` alone); the copy keeps its line for the help.
- Planted bug caught: every `return` counted as a base case.

### `maths-functions-research` (Dec 6 2026)

- Researched in three parts at once (LLVM libc; rounding and `sqrt`; `clamp`, powers, imports); LangRef, Swift's and Zig's pages wouldn't load, so those facts stay from memory, listed in TO_CHECK.md.
- Measured `sin` and `cos` against Windows' as for `pow`: 15 ns against 9 plain, 6 with FMA; Windows' miss the nearest in 3%.
- Surprise: a bare `-DLIBC_MATH_SKIP_ACCURATE_PASS` does nothing, the headers reading a bit of `LIBC_MATH`; measured properly, skipping gains 10%.
- Eight decisions of the user's, in the new maths.md; the user asked for an imaginary `sqrt`, then two `sqrt`s: one `sqrt`, the type deciding.
- `clamp`'s example in numbers.md rewritten to the interval form.

### `maths-sqrt` (Dec 6 2026)

- One list of the maths functions' names (`check/maths.cpp`), bound as built-ins; one `maths` instruction whose second field names the function, so each new function adds a row and a case, not an instruction.
- `print`'s argument checks (one, unnamed, a value) shared as `oneUnnamedArgument`, not copied.
- A written argument is worked out by `std::sqrt` in both decimal types: exact by IEEE, so the same bits as the program's `llvm.sqrt`.
- A written negative warns `negative-square-root` with the sure fix `nan`, as a written `0.0` divisor does; a const's doesn't.
- Planted bugs caught: lowering skipping the root (4 tests); a const's negative warned (the message file).

### `maths-rounding` (Dec 6 2026)

- `floor`, `round`, `trunc`: three rows and one lowering, `llvm.floor`, `llvm.roundeven`, `llvm.trunc`, then a range check before `fptosi`, since LLVM's answer for a value outside is poison.
- The check is [-2⁶³, 2⁶³), both ends exact in f32 and f64; ordered compares are false for nan, so nan stops too, at no extra cost.
- A new run-time error writes the decimal as `print` does, one function per decimal type: 2⁶³ reads "9.223372036854776e18 doesn't fit in i64".
- A written decimal rounds while compiling (`std::nearbyint`, ties to even in the default mode) to an exact written whole number, through its digits past 2⁶³.
- Surprise: `q: f32 = nan` and `f32 = inf` stored 0.0, the built-in names carrying no f32 value: fixed on its own branch.
- Planted bugs caught: ties away from zero (`llvm.round`); the top limit at 2⁶⁴, where the poisoned conversion even printed differently at -O0 and -O2.

### `f32-inf-nan` (Dec 6 2026)

- Found building rounding: `a: f32 = inf` printed 0.0, `-inf` -0.0, `nan` 0.0. The built-in names made a decimal operand with `.decimal` only, so `.decimalF32` stayed 0.
- Fixed by giving both; every other decimal operand already set both (checked by search). The test, seen failing first, covers `inf`, `-∞`, `nan` and a const.

### `maths-sin-cos` (Dec 6 2026)

- `trigonometry.cpp` wraps LLVM libc's `sin`, `cos`, `sinf`, `cosf` as bitcode, like `pow`; the checker folds written ones with the same functions (GCC's build), and `sqrt`'s checker became the shared decimal-in, decimal-out path.
- Expected digits from Python's `decimal` at 120 digits (a Taylor series, π by the module's recipe); `float()` of a Decimal rounds correctly. `sin(1e22)` matched the known -0.8522008497671888.
- Surprise: the accurate pass zeroes a block, and clang made that a `memset` call: "undefined symbol: memset". Added `memory.cpp` to the machine-code library only, never GCC's compiler build, whose C library has one.
- Surprise: the runtime's bitcode was read whole for every program using any of it; sine's 44 KB cost 1.7 ms of lowering (4.3 to 6.0 ms). Reading it lazily (`getLazyBitcodeModule`, debug info stripped per merged function) brought lowering to 3.4 ms, below where it started.
- Planted bug caught: `sin` and `cos` swapped (3 tests). The unwind test counts the library's members, now 3.

### `hook-discarding-commands` (Dec 6 2026)

- The stray-command mistake reached 3; the user chose a hook over a rule. `git checkout --`, `restore`, `stash`, `reset --hard` and `clean` are blocked in a chain of two or more commands; alone they pass, as does a branch switch.
- Built on the hook's existing `commands_run`, so quoted words (a commit message naming `git checkout --`) don't count.
- Planted bug caught: `stash` left off the list.

### `written-intervals` (Dec 6 2026)

- Found planning `clamp`: `r: Interval[u8] = 0 .. 10` and an `Interval[f32]` argument `0.0 .. 2.0` were errors, a written interval made at once as an `Interval[i64]` or `[f64]`, against the rule that written numbers take the type they meet.
- Two written ends now make a `writtenInterval` operand, made by `materialize` in the type it meets, the path written tuples take; mixed ends (`0 ..< n`) are made at once as before. Returns before the type is settled are redone end by end.
- Planted bugs: skipping a returned interval's type was caught by LLVM's verifier; skipping only its end's retyping went uncaught, the run's values being the same.

### `maths-clamp` (Dec 6 2026)

- `clamp(x, interval)` in `check/clamp.cpp`: the number and the ends take one type as a sum's sides do; written ends are made in it (the `writtenInterval` of `written-intervals`), typed whole ends meeting a decimal are converted while running. All written, it is worked out while compiling, whole numbers exactly.
- A left-out end gives the nearest number inside: a whole end plus or minus one, a decimal end IEEE's nextUp by its bits (no LLVM intrinsic does it), the same `std::nextafter` folding written ones. At the type's edge, `255 <.. 255` in a u8, moving would wrap, so it counts as empty.
- An empty interval stops the program, the ends in their own type and the form picked while running (`caracal.emptyClamp`, one per end type); all written, `empty-clamp` while compiling. `clamp(x, 0, 255)` gets the sure fix "write `0 .. 255`".
- Planted bugs caught: nextUp stepping the wrong way (2 tests), the edge check dropped, a written open start ignored. The one-argument check became `unnamedArguments(…, count)`.

### `maths-fast-power` (Dec 8 2026)

- Measured before building: repeated squaring is less close than multiplying one by one, not closer as powers.md said (x¹⁰⁰: 14 steps off on average against 2.5), so the notes now say "a few last digits" (MATHS_FUNCTIONS.md §6). The user kept squaring and chose: the type `^` gives, and a negative power as 1 over the positive one.
- A whole number's `fastPower` is the `power` instruction itself; a decimal's is a runtime loop, folded by the same functions.
- Left to LLVM, `fastPower(x, 3)` became two multiplications behind a call, so a written power's multiplications are put in place by lowering: 200 million cubes and sums take 0.22 s, the same as `x * (x * x)` by hand; `x^3` took 2.5 s (one run, guides only).
- Planted bugs caught: multiplying by the number instead of squaring; the division dropped; starting from `1/x`; the exponent's sign kept; folding by the exact power.

### `maths-lesson` (Dec 8 2026)

- Lesson 7 is a page of its own, one topic a page. `examples/projectile.car` replaces `ball_throw.car`, which the user found cryptic: it showed every feature instead of one story. Its steps of 1 ms land at 40.77 m, as the formula v² sin(2θ) / g says.
- Found writing it: `π` isn't built in, though functions.md and structs.md write `pi` with no import; each program defines its own until that is decided.

### `built-in-pi` (Dec 8 2026)

- The user chose both `π` and `pi`. Two rows in `builtIns()`, not a maths symbol in the lexer, so `π₀` stays an ordinary name.
- "Did you mean" counted every one-letter name as one edit from any other, so an unknown `x` would have been told `π` (`π` itself had been told `g`): one letter now gets no guess but its capital.
- Planted bug caught: the f32 value π rounded down to 3.0.

### `print-decimals-option` (Dec 8 2026)

- `print(t, x, y, decimals = 2, width = 6)`: the user chose named options over Python's codes, and `print` over a `row` function. `projectile.car` prints its table with it, phase 3's milestone.
- The digits come from the exact value as a big whole number, not from Schubfach's shortest digits, which would round twice. They match `std::to_chars` on 40,000 random numbers and at the edges (the smallest, the largest, 1074 digits).
- Found by a test: `print(1, 2)` in a program with no decimals failed to link at `-O0`, `_fltused` missing.
- Size at `-O2`: `print(1, 2)` the same 8,192 bytes as `print(1)`; `print(x, decimals = 2)` 10,240 against `print(x)`'s 8,192.
- Planted bugs caught: a tie rounded up, the bits below the half ignored, zeros for the padding, a negative option let through, a space for the line's end.

### `docs-review-phase3` (Dec 8 2026)

- Two agents, read-only as in phase 2, checked the architecture docs against the code and the design files and lessons against the compiler; every fix applied by hand, the worst bugs run again first.
- Compile time, `compile_speed.exe`, best of ten, the same on two runs: `fib.car` 14.8 ms at phase 2's end, now 19.5 (LLVM 7.1 → 9.3, linking 7.3 → 8.4, the stack table new at 0.8); `fib_fast.car` 15.3 → 19.6. Caracal's own stages stay near 0.2 ms.
- `projectile.car`, new, takes 136 ms, 120 in LLVM: the runtime's C++ merged as bitcode is optimised again on every build, as the stack printer once was (`stack-measure`).
- Which piece, LLVM's time at `-O2`, one run each: `print(1)` 11 ms; a decimal printed 63; with `decimals = 2` 79; `floor(sqrt(a))` 39 (its error writes a decimal); `a^2.5` 75; `sin` 105; `sin` and `cos` 112. At `-O0` all stay under 14.
- Bugs found: `x -> bool` crashes the compiler, `1e400` is 0.0, a call stack says `0:0`, a setting missing from the cache's key, no JSON summary after a clean build. All on the roadmap, not fixed here.
- Decided but never built, and on no roadmap line: `wrap`, `for _ in`, two help lines and links to lessons. The steps under "Number rules" had ticked the deciding, and nothing listed the building.
- The README's pendulum and arrays.md's heat equation broke the rule on brackets after `/`; no test reads either until arrays are built.
- Lesson 7 printed tuples to get several values on a line, from before `print` took several.
- Moved to phase 4: tuple parts changed together, waiting on `i, x[i] = 1, 2`; length, equality, printing, indexing and decimal steps of intervals.

## Phase 4: Ownership and structs

### `readme-rewrite` (Dec 8 2026)

- The user asked whether the README was up to date and as well written as it could be. Its only program needed arrays and plots, so nothing in it ran; its status was a history by phase; the lessons were one link inside a paragraph.
- Phase 3's review had missed `caracal.exe run fib.car`, which fails from the repo root: it read the README's words but ran none of its commands.
- It opens with a short projectile program, run before committing; the pendulum stays, marked as not running yet. New: the lessons, an error message, what works today, how memory will work, and that there is no licence yet.
- The docs check now fails when the README misses a lesson. Planted bug caught: the last lesson skipped.

### `review-bugs` (Dec 8 2026)

- The user chose A: a written decimal too large for its type is an error, as `300` for a `u8`. `1e400` had been 0.0 because `from_chars` leaves its value unread when out of range; `10^400` meeting an f32 was 0.0 the same way.
- An f64 is settled when the number is read; an f32 only once the number meets one, so an operand remembers the number too large for an f32 (`tooLargeForF32`) through sums, powers, `sqrt` and `clamp`.
- A comparison never refuses (comparisons.md), so `x < 1e39` on an f32 becomes `x < inf`, and `x > 1e39` becomes `x >= inf`. `x < 10^39` had been refused, against that rule.
- `0:0` in a call stack: LLVM joined two calls of the same error function. Ordinary calls, one in each branch of an `if`, lost their line too. Both are `nomerge` now; compile time didn't move (19.7, 20.4 and 137 ms for the three examples).
- The cache's key now lists the settings of all four layers that decide what is built or refused, so a lower `wholeNumberBits` also refuses what a higher one built.
- Planted bugs caught: either `nomerge` dropped; a formula forgetting its large number; `<` and `<=` swapped past every decimal; too small read as too large; `lower/`'s settings out of the key. The branches test needed three tries before LLVM kept both branches for its plant to show.

### `mistakes-split` (Dec 8 2026)

- The user's idea: fixed mistakes in a file of their own, so the one in use stays short; fixed means a hook, check or test stops it, and such a stop is no longer counted (heredocs stood at 70, all but 3 blocked by the hook).
- Lines that were one mistake under several names were merged, which showed three past 3 with nothing proposed: a new type not tried in every operation (3), `tests.exe` not started from a script (6), a find-and-replace matching nothing (5).

### `for-underscore` (Dec 8 2026)

- `for _ in 0 ..< 3:`, decided Dec 2 and never built. The `_` is the node an unpacking's `_` already was; the loop counts in a local never put in scope, so nothing can read it and loops inside each other don't clash.
- Lowering needed no change, so such a loop costs what any other does.
- Planted bug caught: the loop counting in the function's first local. It made the test's program loop forever, and `tests.exe` then hung past Bash's `timeout` (MISTAKES.md).

### `watchdog-exit` (Dec 8 2026)

- The user asked why the tests' timeout hadn't stopped `for-underscore`'s 10-minute hang. The watchdog had fired, but its `_Exit` runs every DLL's tidying, where LLVM's thread pool waits for threads Windows has stopped: phase 2's hang, by another way out.
- Confirmed by the new test on the old code, 3 runs of 3: `TIMED OUT` printed, the program never gone. `TerminateProcess` skips the tidying.
- A test's program gets 4 s, not 10: two looping runs had outlasted the test's own 10 s, so the whole run was stopped instead of one test failing.

### `every-type-test` (Dec 8 2026)

- The user's go for the test proposed at the third crash from a type not tried in an operation. Its rulebook agreed with the compiler on everything but one pair of types: a number `in` a tuple crashed it, the fourth such bug.
- Found by accident: the test's program, thousands of lines in one script, didn't link at all. A function with over 4 KB of variables calls `__chkstk`, decided as ours on Dec 1 and never built; phase 4's structs and lists would have met it.
- The first two tests of `__chkstk` passed with it doing nothing: variables written in order touch every page themselves. Now all but the last are skipped.
- Planted bugs caught: `-> bool` accepted, the old crash; a whole number meeting a written decimal made an f32; f32 `//` giving the remainder; `__chkstk` touching nothing.
