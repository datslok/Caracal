# Build log

When each roadmap item was built, why, what was measured, and what was tried and dropped, grouped by phase. At most 10 bullets a branch; when this file passes 30 KB, a finished phase, or a phase's oldest entries, move to a part of their own, listed here.

| Part | Phase |
|---|---|
| [buildlog/phase-1.md](buildlog/phase-1.md) | 1, tooling |
| [buildlog/phase-2.md](buildlog/phase-2.md) | 2, the first program |
| [buildlog/phase-3-part-1.md](buildlog/phase-3-part-1.md) | 3, numbers and functions: its Dec 3 entries |

---

## Phase 3: Numbers and functions

### `function-copies` (Dec 5 2026)

- Groundwork for untyped parameters, whose bodies can only be checked once a call says what each parameter is: bodies are now checked when a call needs them, not in an order fixed up front (`checkingOrder` and its walk over the calls are gone).
- Each function holds its own instructions and locals, numbered from 0: with one shared list, a paused body's instructions would mix with the one checked meanwhile. Lowering and the tests' printout read them per function.
- A body pauses at the call itself, before popping anything: `run` stops with its place kept (range, node, next short circuit) and resumes there. A call never starts a short circuit's right side, so stopping before the short-circuit step is safe.
- A paused body's names are hidden and shown again (`Scopes::hide`, `show`), each once per pause, so the cost grows with the pauses, not with the program. Without hiding, the called body saw the caller's locals and indexed past its own: a crash, not a wrong message.
- `recursion-needs-return-type` now comes from the call that finds its callee still open, once for each caller and callee, its "through" the next function on the stack: the same messages as the old walk gave.
- Measured: 100,000 functions in a chain, each waiting for the next, check in the test's 0.5 s (with the rest of its 13 tests).
- Plants caught: names not hidden (the message files crash); resuming from the range's start (three tests); never pausing (both new tests).

### `interval-values` (Dec 4 2026)

- An interval is a value of type `Interval[T]`, a struct of its ends and two flags: its open ends live in the value, not the type, so `box: Interval[f64]` takes all four forms. Written in place, LLVM folds the flags.
- Its ends take the type a sum of them would (`arithmeticType`, `meets`, `widened` reused), so `0 ..< n` with `n: u8` is an interval of u8 and `2 .. 2.5` of f64, with no rule of its own.
- A loop works out its first and last whole numbers before it starts; a left-out end at the type's edge leaves nothing, so `top <.. top` on a u64 can't wrap. Each round then ends by testing `i == last`, the shape Rust's slow inclusive loops had: measured, 400 million rounds of `total += i % 7` take 316 to 356 ms as `for` and 314 to 353 ms as the same `while`.
- `x in r` compares with each end by true value through the comparisons' own code, so `-1 in 0 ..< big` with `big: u64` and `nan in 0.0 .. 1.0` are false. A written `x` is worked out in the ends' type only when it fits it by size: `fits` checks a written number's kind alone, and the first try made `-1` a u64.
- `[ ]` after an operand parses for every later use (lists, indexing); the checker reads it only as a box's label so far.
- `describe` became a checker member for `an Interval[f64]`, hiding the free one, which names only the named types.
- Plants caught: a `]` closing as a plain bracket; the number-type check on a label dropped; the open start dropped when made (`top - 1 <.. top` gave both); a left-out end inside for `in` (`2.0 ..< 2.0` held 2).

### `parse-interval-forms` (Dec 4 2026)

- `<..` and `<..<` are tokens; `<..<` is the first four-character operator, so the lexer looks three characters past the first, not two.
- `by` is its own row of the table, below `..` and above the comparisons: `x in 0 .. 10 by 2` is `x in ((0 .. 10) by 2)`. Two `by`s, or an interval after a `by`, ask for brackets; the first gets its own message, "a range takes one `by`".
- `in` joins the comparisons' row and never chains (the user's rule): its message offers both readings, `(a < b) in c` or `a < b and b in c`. `not x in r` already needed brackets.
- The checker answers `not-built-yet` for `<..`, `<..<`, `by` and `in` until the next substeps build them, so no program reaches lowering with them.
- `r by 2`, a step after an interval kept in a variable, parses; whether its left side is an interval is the checker's to say, by type.
- Plants caught: `by` dropped from the table (five tests); `in` allowed to chain as `<` (two).

### `type-table` (Dec 4 2026)

- A type built from others (`Interval[u8]`, `Range[i64]`; tuples next) is a row of the program's `TypeTable`, its number past the named types', so `Type` stays one small number and comparing two types stays one compare. A shape asked for again gets its first number, found by a hash of the shape, never by an address (rule 9).
- `Type` widened from 8 to 16 bits for the rows; the named types' tests (`isWhole`, `isNumber`) answer no for every built type with no change.
- The types moved from `program.h` to their own `types.h`, which `program.h` includes, so the table can live in `Program`.
- The spelling `Interval[u8]` follows the rule that `[ ]` labels a box (`List[Particle]`); it shows only in tests until parameters need it, when the user confirms it.
- Fixed in passing: an old narrowing warning in `constants.cpp`, shown when the header change rebuilt it.
- Plants caught: a new type handed out each time a shape is asked for (two checks failed).

### `roadmap-hook-and-test-filter` (Dec 4 2026)

- Two MISTAKES.md lines past their count, fixed as the user approved: the roadmap hook lets a commit pass after `sed -i … ROADMAP.md` earlier in its `&&` chain (it runs before the line, so the edit isn't on disk yet); `tests.exe <word>` matches without minding ASCII capitals (`test::nameContains`).
- Only `sed -i` with `ROADMAP.md` as a word counts: a quoted mention, `grep`, a plain `sed` or a `;` before the commit don't.
- Plants caught: the `&&` reset dropped, `-i` not required (one test each); letters compared with their capitals (three checks). A plant script first read unittest's report from the wrong stream and called both hook plants uncaught.

### `const-errors` (Dec 4 2026)

- `not-constant` names what needs the program running: "but `n` is a parameter, known only as the program runs", a variable, the script's variable, or "this calls `half`"; else the general wording. The culprit is the first such name in the formula's nodes.
- The script's variable in a script's const was `unknown-name`, as the consts are worked out before the script's lines define anything; now `not-constant`.
- `const-cant-change`: "`g` is a const, which can't change", for `=` and `+=` alike, found by the target's name, as a typed const's use is already a value.
- Found on the way: clang-format splits one long string literal differently on each run, so the format check never passes; the message is built by `knownOnlyRunning` instead (MISTAKES.md).
- Plants caught: each of the four messages turned off or swapped.

### `const-local` (Dec 4 2026)

- A function's own const, or one in any block, is worked out where it stands and bound like a variable, from its line to its block's end; its formula's names are looked up first, so it can't name itself.
- One in an `if` branch ends with the branch, even when every branch defines it: each could give it another value, which a number worked out while compiling can't hold.
- From a parameter, `not-constant`; a name taken (a script's const, a parameter), `already-defined`.
- Plants caught: the binding left out (three tests); the name-taken check off; consts carried past an `if` like variables.

### `const-top-level` (Dec 4 2026)

- A script's `const` is its number: its formula is checked as any expression, its instructions and their numbers taken back out (`constants.cpp`), leaving a written number's operand without a type, or one with a type after `->` or `: T`. Each use is that operand again, so a const gives the very program its number written in place would; the tests compare the two.
- Worked out before any body, each after the consts its formula names; functions and the script then see them all. The walk that orders functions became `orderByNeeds`, shared, so the consts' order costs no second copy.
- A loop is `const-loop` ("`a` is worked out from itself, through `b`"), once; a formula that needs the program running (a call, a variable) is `not-constant`, for now one wording for every case.
- Dividing by a const's zero doesn't warn (`Operand::fromConst`), as numbers.md says; a whole zero is still `division-by-zero`.
- `Context` moved below `Operand` in `checker.h`, as a const keeps an operand.
- Plants caught: the const-zero warning back; no take-back (instructions, then each number table); consts worked out in file order; a typed const's type ignored. Two first went uncaught: `tests.exe Const` missed tests named `consts…`, and leftovers outside every function's range showed in no program text, so the test now counts the whole program (MISTAKES.md).

### `const-parse` (Dec 4 2026)

- `const g := 9.81` and `const h: f32 = 9.81` parse as `constDefinition` and `typedConstDefinition`, the plain definitions' shapes; the keyword makes no node.
- The parser's `definesName` flag became `definedName`, the name's token: a broken line after `const` starts at the keyword, yet its `invalidDefinition` must sit at the name, or the checker reads the keyword as the name and calls later uses unknown.
- Until `const-top-level`, the checker says "a const isn't built yet" and keeps the name's uses quiet.
- Plants caught: the broken line placed at its first token again (an unknown-name message came back); a const read as a plain definition (two tree tests).
- A first plant would only have broken the build (a second `case` for one keyword); seen and swapped before it ran (MISTAKES.md).

### `merge-and-session-skills` (Dec 4 2026)

- A `merge-branch` skill copied from ClowderOS's: merge messages say what the branch brings, the suite reruns on `main` only if `main` moved, a branch is deleted on GitHub only if it was pushed, and the reply is a full report.
- A finished roadmap item merges without asking (the user's rule, Dec 4 2026, as in ClowderOS since Dec 3); other work still waits for a yes.
- `new-session` made stricter, as ClowderOS's: commits never on `main`, each finished branch's BUILDLOG entry, the docs check, a named list of programs to check for, and the START HERE note rewritten rather than appended to.
- `git checkout main` runs as its own call: the commands hook reads the branch before a line runs, so it would judge a merge in the same line as on the feature branch.

### `decide-written-negative-power` (Dec 4 2026)

- A whole number to a negative power written in the code is a decimal (the user's choice, reopening Dec 3's refusal): `10^-3` will be `0.001`. Until `power-decimal` it says "decimal powers aren't built yet", as `2.0^3` does.
- The kind `negative-whole-power` and its help went with it, never released; a negative variable exponent still stops at run time.
- Weighed and left: a decimal for every signed exponent type, which would turn `2^i` over an `i64` into decimals.
- Found on the way: the old check refused `t * 10^-3` before `10^-3` met the decimal `t`, against powers.md; the new rule removes the case.
- Plant caught: the written-negative check dropped, `10^-3` then folded as a whole power and refused as too large.

### `power-whole` (Dec 4 2026)

- A whole number to a whole power: two written ones folded exactly in `check/powers.cpp`; otherwise the runtime's `caracalWholePower` and `caracalUnsignedPower` (`runtime/power.cpp`), Rust's squaring with each multiply checked, Zig's early exit past an exponent of 63.
- In the runtime's C++ rather than a loop written in LLVM's terms: tested directly against exact answers (every 8-bit base, many wider ones, exponents 0 to 70 and three far past), and LLVM may inline it, the bitcode being merged before optimising. Whether `n^2` turns into one checked multiply is unmeasured: no option shows a program's LLVM code yet.
- The overflow error became `caracal.binaryError`, each number read with its own sign, so `2 ^ 18446744073709551615 doesn't fit in i8` prints a u64 exponent as it is; the negative power reuses it with another ending.
- `frameSlot` moved out of `WindowsCalls` into `lower/frame_slot.h`: the power's answer comes back through a slot in the frame, which isn't a Windows matter.
- Messages: `negative-whole-power` while compiling, with `1e-3` or `10.0^-3` as help; at run time "2 ^ -3 isn't a whole number; make the base a decimal". Both wordings await the user's review.
- Plants caught: the type's smallest refused (`<=` for `<`), three mismatches; the −1 shortcut's parity flipped; the run-time check for a negative exponent removed (it then said "doesn't fit"). A first plant broke clang's `-Werror` build, so the old test binary ran and passed (MISTAKES.md).

### `whole-meets-decimal` (Dec 4 2026)

- A whole number meeting a decimal becomes that decimal's type (the user's rule): `arithmeticType` picks the typed decimal's type, or f64 for a written decimal; `widened` emits the same `convert` as `->`. `f32` with `f64` and two whole types still refuse.
- `n += 0.5` stays an error without new code: the assignment finds an f64 for an i64 variable. The message test's `count += g` now reads "`count` is an i64, but this gives an f64".
- Plant caught: a written decimal taken as f32, which rounded `16_777_217 + 0.0` and the largest u64.

### `compare-f32-f64` (Dec 4 2026)

- An `f32` and an `f64` compare by true value (the user's choice A): the `f32` widened by one `fpext`, exact. Sums of the two stay an error.
- Checked first: Julia and numpy widen the same way, so `0.1 == 0.1f0` is false there too ([COMPARISONS.md](research/COMPARISONS.md)).
- The "can't mix" message test used `f32 < f64` as its example; it now uses `f32 + f64` and a true-or-false value `==` an f64.
- Plant caught: comparing in `f32` instead (the f64 rounded down), which made the two 0.1s equal.

### `warn-always-true-in-range` (Dec 4 2026)

- A written number inside the range warns too when every value gives the same answer (the user's choice A): `lives >= 0`, `lives <= 255` on a `u8`; after research showing Rust warns by default, GCC in `-Wextra`, Clang off for noise in macros ([COMPARISONS.md](research/COMPARISONS.md)).
- One rule in place of "out of range": `v op bound` is always true if the type's hardest end passes, always false if its easiest end fails; that end is the reason the message gives. Equality still warns only out of range.
- No example or lesson warned; nothing in them compared at a type's end.
- Decimals never warn so: `x <= inf` is false for `nan`.
- Plants caught: `<` taken as `<=` (two tests); the hardest and easiest ends swapped (twenty tests; loops never ended, so the run hit its timeout).

### `arrow-convert` (Dec 4 2026)

- `->` is its own node, `conversion`, with the value and the type; the parser takes only a name after it, so `x -> 2` says "expected a type". A new message kind, `cant-convert`, for a decimal to a whole number (its help names `floor`, `round`, `trunc`) and for true or false.
- A whole number to a narrower or other-signed type is checked by converting back: a changed value, or bits that turn negative with the other sign, stop the program. A type holding every value of the other (`u8 -> i16`) gets no check at all.
- The run-time message names the value as it was, by its own type's sign: "18446744073709551615 doesn't fit in i64", not -1. One runtime function for every pair of types.
- `f64 -> f32` past an f32's largest gives `inf`, LLVM's nearest rounding, as "decimals take the nearest" says.
- Plants caught: no brackets after the type (five parse checks); the sign test dropped (three run-time cases); unsigned to decimal read as signed (`-1.0` for a u64's largest); every whole conversion left unchecked (five cases); a decimal to a whole number let through (the message files).

### `fetch-llvm-libc` (Dec 4 2026)

- LLVM publishes no archive of its C library, only the whole source (179 MB); a shallow, partial, sparse git fetch of the three folders the maths headers use downloads 12.6 MB in about 4 s, half of it the whole repository's folder listings, and leaves 21 MB (the user's choice, [building.md](design/building.md)).
- The headers' own way in for other projects, `shared/math.h`, forces the system's `<errno.h>`, which doesn't exist freestanding; `src/__support/math/` with `LIBC_FULL_BUILD` and errno off compiles for both builds and calls nothing outside.
- Git for Windows turns LF into CRLF by default (`core.autocrlf true` system-wide here); each command sets it off, and a test checks the bytes.
- A function named `fetch` would have hidden the module `fetch` it uses, caught before the first run: `fetch_folders`.
- The libc's includes written in angle brackets, as outside code: the docs check's layer rule read `"src/__support/..."` as our own `src/`.
- A correctly rounded power must equal x*x, 1/x and the square root, each rounded once by IEEE: 600,000 random cases a type, in the GCC build.
- Plants caught: line-ending settings removed; the skip of a current target removed; a 39-digit commit; the power one step off in its last bit (five mismatches shown).

### `power-decimal` (Dec 4 2026)

- First checked whether Clang's default contracted multiply-adds could make LLVM libc's bits depend on the processor: fused, unfused and `-ffp-contract=off` agreed on 30 million inputs each and ran equally fast, so the runtime is now built with contraction off, the same by construction ([POWERS.md](research/POWERS.md) §1).
- Folding calls the same runtime functions the program calls, built by GCC; correct rounding makes GCC's and clang's builds agree. A written decimal folds in both types, so `t * 10^-3` with an `f32` `t` uses the f32 nearest 0.001.
- The shortcuts live in lowering, on a constant exponent: x*x, 1/x, 1, x and the square root guarded as LLVM guards it (`(-0.0)^0.5` is `0.0`, `(-inf)^0.5` is `inf`).
- A written whole exponent is an i64, or a u64 past it; past a u64 it is refused as any written number too large for its type. The span includes the brackets: `(2^64)`.
- Measured, release build, a loop of 1,000 powers with values unknown while compiling: the program grows from 21.5 KB to 28.2 KB with `pow`, 36.9 KB with `powf` (its larger table); compile time from about 92 ms to 99 and 109 ms, nearly all LLVM optimising the inlined libc code. With constant inputs LLVM works the inlined `pow` out entirely.
- Plants caught: the oddness rule dropped (the runtime test failed; its f32 cases shown); `x^3` multiplied out (`1.728` for the nearest `1.7279999999999998`); the square root unguarded (`-0.0`).

### `range-values` (Dec 4 2026)

- A range holds first, last, the step's size and two flags (down, empty), all worked out when made; the `<` marks are gone after that, so neither `in` nor a loop can lose them, Groovy's bug.
- One u64 holds any two ends' distance and any step's size, the smallest i64's 2^63 too, so no 128-bit division (which would need compiler-rt's `__udivti3`).
- A step larger than the whole type leaves one point; the size kept in the element's type may then be cut short, which only `in` reads, as a divisor guarded against 0.
- A signed loop can't step with `nsw`: an i8 range by 200 keeps its size as -56, whose sum overflows as signed while the true point fits. Interval loops keep their `nsw`/`nuw` add of 1.
- A decimal tested with `in` is converted to the element's type and back: equal only if whole; inside the ends the conversion is exact.
- `runtimeError` and its exit code moved from two test files to `build_helpers`, as `range_test.cpp` needed a third copy.
- clang-format split a long joined string into dozens of pieces; the expected lines are now `textLines`, as process_helpers.h says.
- Plants caught: the open start ignored; `in` without the step test; a signed step read as unsigned (two tests); a written `by 0` allowed; the run-time zero check's message swapped.

### `interval-messages` (Dec 4 2026)

- An interval or range whose ends are typed in place warns when it holds nothing: `empty-interval` and `empty-range`, the help counting down or up when turning the step round gives points. Ends from a const stay quiet (the user's choices).
- The checker reads a line's operators last-first, so it meets `10 .. 0` before the `by -1` that makes it a countdown. Before reading the lines, it marks each interval a `by` makes into a range, through brackets (`noteRangeInterval`, beside the short-circuit starts), so no warning is held back to the end.
- A range needs its interval's written ends: kept in a list of the checker's, an operand holding its index, so an `Operand` grows by four bytes, not by two big integers.
- The decimal interval's loop error was already built with `interval-values`; the four forms were tested everywhere there and in `range-values`; the new message test covers each form's empty case.
- Plants caught: brackets round a range's interval not looked through (`(10 .. 0) by -1` warned); a const's ends warned. Undoing the first through PowerShell's `Get-Content` garbled a `·` (MISTAKES.md).

### `copies-per-argument-types` (Dec 5 2026)

- A parameter's type may be left out: each call's argument types key a copy of the body, a written number an i64 or an f64. Definitions (`FunctionInfo`) and copies (`CopyInfo`) are split; each copy is one function of the program, the call naming the copy.
- A function with every type written gets its copy with its first line, so it keeps its place in file order before the script; copies made for calls follow. A function nothing calls, its types left out, makes no copy yet: its names are checked in the next step.
- A call finds its copy in its definition's own list, so the search grows with the types that function is called with, not with the program.
- `recursion-needs-return-type` is told once per pair of definitions, so two copies of one function calling themselves give one message.
- Plants caught: a copy never reused (copies made without end, the test stopped at its 10 s limit); a written number always keying an i64.

### `uncalled-names-checked` (Dec 5 2026)

- A definition nothing called, a type left out, has its body checked once at the end, in file order: each untyped parameter is a local already reported, so what is built on it stays silent and the rest is reported (the user's choice, A over names only: the C++ way, and no second walk to keep in step).
- That check's body is a scratch one, joining no program; a call in it needing a copy makes none and gives an error operand, while a call of a fully typed function finds the copy made with its first line.
- `finish` keeps the return-type checks (a missing return or two return types still show) but writes nothing back for a body with no copy.
- Plant caught: calls in an uncalled body making copies (3 functions, not 2).

### `format-hooks` (Dec 5 2026)

- Two mistakes at count 3, the user's yes to both: C++ edited by a script skipped the Edit hook's formatting; clang-format split long string literals mid-word, differently on each run.
- A PostToolUse hook on Bash and PowerShell formats the C++ files git sees changed or new (`changed-format`); committed files untouched cost nothing.
- The format check refuses a word split across adjacent literals, naming the line and pointing to a raw string; escapes before the quote pass. No such split was in the repo.
- Plants caught: escapes not skipped (the passing cases refused); new files left out of the hook (a new header stayed unformatted).

### `return-above-self-call` (Dec 5 2026)

- A `return` above a function's call to itself settles its type (the Dec 3 rule), so `fib(n)` with no types runs for `fib(20)` and `fib(10.0)`; through another function too.
- A written number returned above settles it as the type it takes anywhere (the user's choice, A): `fact(5)` works, `fact(5.0)` clashes, "returns an i64 on line 13 but an f64 on line 14".
- The open body publishes on its copy as it goes: the settled type, or the written numbers' guess; a call of itself turns the guess into the type, and the body takes it at its next return or its end, so one pass, no re-checking.
- The message now says why: "calls itself before any `return` says what it gives"; its exact fix (`fib(n: i64) -> i64 :=`) is still its own roadmap step.
- `true` and `false` aren't built in yet: the even/odd test returns 1 and 0.
- Plants caught: the guess not taken by the call (`fact` refused); a settled type not published (`fib` refused).

### `errors-in-copies` (Dec 5 2026)

- A mistake inside a copy points at the failing line, with a note per call that made the copy, out to the script; the user's choice of note shape, B: each call shown as a message shows its line, best for learners and agents alike.
- Messages gained notes: printed with their own ` --> ` and underline, a line each in the short form, a `notes` list in JSON (always there, empty for none).
- Copies failing at one place with the same kind and words give one message; held until every body is checked, then given their notes, so the order stays the file's.
- Past `maxCallNotes` (10, 0 for all) a chain keeps its 5 nearest and 5 furthest calls, as Clang; a new `check::Options` holds it.
- The recursion test now names the `fact(5.0)` call too.
- Plant caught: alike messages never merged (the merge test and a message file failed).

### `always-true-every-copy` (Dec 5 2026)

- "Always true" inside a copy goes out only when every copy of its function warned at that place (the Dec 3 rule): `isAlive(health) := health >= 0` is quiet when called with a u8 and an i64, and warns with its call when only u8s call it.
- Built on the held copy messages: grouped by place, whatever the words, then counted against the function's copies, so the cost grows with the warnings held.
- Printing true or false isn't built yet, so the tests keep the answers in variables.
- Plant caught: warning when one copy warned (the quiet test failed).

### `copy-names-in-stack` (Dec 5 2026)

- Copies were already one machine function each, in the order their calls made them; the step left was the name.
- The call stack names a copy by its parameters as a definition writes them (the user's choice, B): `in grow(x: i64, n: i64)`; a function with every type written keeps `in grow`.
- The name is the function's entry in LLVM's debug data, which the stack table already reads, so nothing in the runtime changed.
- True or false has no spelling yet, so a copy taking one is named with those words until it has one.
- `twoBuildsAreIdentical` now builds a program with several copies, so their order is held byte for byte.
- Seen to fail first: the stack said `in grow`.

### `tuple-values` (Dec 5 2026)

- Tuples are a third kind of built type: a row of the TypeTable holding the part types and names, keyed by all of them in an ordered map, so `(x: f64, y: f64)` and `(y: f64, x: f64)` are two types and the cost grows with the shapes used.
- The parser counts commas on a bracket's stack entry, so `(a)` stays a `paren` and `(a, b)` is a `tuple` with no look-ahead; a named part waits on the same stack as an operator does, till its `,` or `)`.
- Lowered as LLVM's literal struct, `insertvalue` and `extractvalue`, as intervals are; LLVM's tip to keep aggregates in memory one field at a time waits for a measurement that shows it matters.
- Printing writes each piece on its own, `(`, the parts, `, `, `)`: the number printers now take whether to end the line. Each piece is a system call, as every print is until output is buffered.
- The first plant of "read part 0" crashed LLVM rather than failing a test (the types disagree); a plant keeping the types, the wrong part by name, showed a test missed by the filter `Tuple` (MISTAKES.md).
- Found on the way: `==` on intervals and ranges crashed lowering; now `not-built-yet`, with tuples' (MISTAKES.md).
- Mixing named and unnamed parts became an error (`all-or-no-names`), changing one part was built (`change-one-part`); passing and returning tuples wait for their substep, `copyKey` making no copy for one.

### `change-one-part` (Dec 5 2026)

- `r.low = 1.0` and `pair[1][0] = 5`: a part read from a variable remembers the variable and the parts' numbers, so the assignment reads each tuple on the way, rebuilds it with the new part (`withPart`, LLVM's `insertvalue`) innermost first, and writes the variable back. LLVM folds that into one store.
- `+=` and the rest come free: the part is an ordinary value to the arithmetic, then written back the same way.
- Planting "change part 0 instead" crashed the checker (part 0 had another type); planting "write back the old value", which keeps every type, failed the test cleanly.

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
