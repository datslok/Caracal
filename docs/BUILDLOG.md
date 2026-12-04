# Build log

When each roadmap item was built, why, what was measured, and what was tried and dropped, grouped by phase. At most 10 bullets a branch; when this file passes 30 KB, a finished phase moves to a part of its own, listed here.

| Part | Phase |
|---|---|
| [buildlog/phase-1.md](buildlog/phase-1.md) | 1, tooling |
| [buildlog/phase-2.md](buildlog/phase-2.md) | 2, the first program |

---

## Phase 3: Numbers and functions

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

### `whole-compare-decimal` (Dec 3 2026)

- A whole number against a decimal compares by true value, as Python: `2^53 + 1 > 2^53` holds, where converting first (C's way) makes them equal, and a `u64`'s largest is below `2^64`. An f32 and an f64 still don't mix in a comparison.
- At run time: up to 32 bits both sides are exact f64s, one `fcmp`; 64 bits call `caracalCompareWholeDecimal` (CPython's `float_richcompare` without big numbers, in the runtime's bitcode, so it inlines), which answers less, equal, greater or unordered.
- Written numbers cost nothing at run time (the user's choice A): the checker remakes `steps < 999.5` as `steps < 1000` and `x < 2^53 + 1` as `x <= 2^53`; `steps == 2.5`, `x == 2^53 + 1` and `nan` warn as always true or false. It replaces `alwaysSameAnswer`, which handled only whole numbers out of range.
- A written number now always goes on the right, so `0 < x` is checked as `x > 0`; one test's listing changed with it.
- A written decimal's true value is its nearest f64, not its full text: `steps == 2.00000000000000000001` reads as `steps == 2.0`, kept so (the user's choice, Dec 4 2026, comparisons.md).
- Plants caught: lowering not mirroring the operator with the decimal on the left; `>` rounding the bound up instead of down; the bound above `2^53 + 1` taken as the one below.

### `whole-compare-any-types` (Dec 3 2026)

- Lowering widens both sides exactly to one type holding every value of both; mixed signs with the unsigned side at least as wide go to a signed type twice its size (`i128` for a `u64`), one rule for every pair instead of Swift's three cases, as LLVM compares an `i128` in two instructions.
- A written number outside the typed side's range becomes a known true or false with the `always-true-or-false` warning; the written side is never made, so one beyond 64 bits works too.
- A written number in the middle of a chain stays written, so `lives < 300 < 400` compares 300 with 400 as written numbers, not as a `u8`.
- `buildAndRun` takes the messages a build should give, so a program that warns on purpose can run in a test.
- Plants caught: mixed signs widened to the wider size only (`-1` equalled the largest `u64`); a written number on the left of `<` read the wrong way, only once `-1 < lives` was added to the tests.

### `one-line-bodies` (Dec 3 2026)

- Python's rule, checked against its grammar (`suite: stmt_list NEWLINE | NEWLINE INDENT statement+ DEDENT`), now in FACT_CHECK.md; no `;` joins two instructions (the user's choice).
- A body on its header's line is parsed as a block of that one line, so the checker and lowering needed no change; a one-line function holding `=` or `+=` takes the same path and gives nothing.
- Its `if` chain closes before a block wrongly below a one-line body; the first try left that block's lines inside the `if`, which `aBodyOnTheHeaderLineMayNotHaveABlockBelowToo` caught.
- Plants caught: no header check for `if` (two tests), none for a function's line (only once `if a: k() := 1` was added to the tests), no `+=` look on a function's line (two), the header's own definition flag lost after a broken body (one), the closing node skipped (a crash).

### `stack-capture` (Dec 3 2026)

- Without `uwtable`, three of the runtime's functions had no unwind entry, so a walk through them would have stopped; Caracal's own functions had entries only because LLVM hadn't proved them unable to throw.
- With it, one function still had none at `-O2`: `caracalFormatDecimal` optimised to a lone `ret`, a leaf, which Windows' rule allows. The test tells leaves apart with LLVM's x86 disassembler, already in the LLVM library linked.
- Plants caught: no `uwtable` at all, the module flag alone (three functions each), and three weakenings of the leaf check, by a test of hand-written machine code; the build test alone couldn't catch those, as nothing reaches the check once the fix is in.

### `debug-locations`, `relative-names`, `stack-table` (Dec 3 2026)

- Checked on a throwaway C program first: lld without `/debug` drops an object's DWARF sections; an object's DWARF holds the inlined calls' lines and columns; a second object can point at a function with `ADDR32NB`, as `.pdata` does.
- LLVM's `LineTablesOnly` level wrote no entry for a function nothing was inlined into, so its name was missing (the first test run); the full level with no variables or types costs next to nothing more.
- The source's name is relative to the folder `caracal` runs in (the user's choice); `twoBuildsAreIdentical` then failed, as it built in two folders: the name is part of the program now, so it builds one file twice.
- The table goes into a section of its own, `.cstack`: easy to find for tests and size reports. For the test program at `-O2`: 740 bytes, 31 rows, 13 frames.
- The lookup is in the runtime's C++, so the test reads the table from the built `.exe`, disassembles it, and names every call by its return address as the program will. The disassembler moved out of `unwind_test.cpp` into `tests/machine_code.h`.
- Plants caught: columns off by one (both debug-location tests), the lookup's `<=` as `<` (the hand-made table's test), inlined frames losing their caller (the `-O2` test).

### `stack-print` (Dec 3 2026)

- `RtlCaptureStackBackTrace`, the plan's capture, returns nothing once 500 frames are skipped (tested on a 10,000-deep C program), so a deep stack's outer end was out of reach; walking with `RtlVirtualUnwind` reached all 10,006 frames, and the runtime does that.
- The context must be captured in the function that walks: captured in a helper that returns first, the walk would read a frame later calls overwrite. `caracalPrintStack` captures it itself, once per walk.
- The folding, the limit and the text are the runtime's C++ with Windows' calls passed in, so a test walks a made-up stack through stand-ins and reads the exact text; every call into Windows stays in `windows_calls.cpp`.
- The first line keeps the place worked out while compiling (exact even where LLVM merges code); the table names its function and every line after.
- Only one existing test changed: errors in the script's own lines print as before, since the script has no name and nothing in the table calls it.
- clang-format split side-by-side string literals mid-word (`"game." "car"`) and didn't settle; expected texts are now `textLines({...})`, one line an argument.
- Plants caught: no folding (two tests), the limit's `>=` as `>` (the 152-line test), the return address looked up without the minus one (the 1,000-deep recursion, run for real).

### `stack-measure` (Dec 3 2026)

- Compile time, `compile_speed.exe` best of ten, release build, before (bb764ec) and after the call stack, each run twice in turn: `fib.car` 17.0 → 46.0 ms, `fib_fast.car` 16.7 → 45.4 ms. Lowering 0.05 → 2.0 ms, LLVM 7.9 → 33.1 ms, the stack table 0.8 ms; reading, the front end and linking unchanged.
- Why: a program that may stop with an error now pulls in the runtime's stack printer, and LLVM optimises that bitcode again on every build, though clang already did. At `-O0` LLVM's share grows only 3.5 → 5.4 ms. Lowering's 2 ms is reading and linking the bitcode, as a program printing a decimal already paid before (2.5 ms).
- `print(42)` can't fail, uses no runtime and costs the same as before.
- Program size: `fib.exe` 3,072 → 7,680 bytes, `fib_fast.exe` the same; machine code 754 → 4,260 bytes (mostly the walker, folding and printing), the `.cstack` table 436 and 312 bytes, `.pdata` 60 → 84.
- Measured first while another build used every core: 133 ms, thrown away; timings want a quiet machine.

### `runtime-library` (Dec 3 2026)

- The stack printer and its table lookup are machine code made by clang when Caracal is built, packed by `llvm-lib` into `runtime.lib`, embedded in `caracal.exe` and written once into the cache's `l/` folder (the user's choices; research in RUNTIME_OBJECTS.md). Printing decimals and `%` stay bitcode.
- Compile time, `compile_speed.exe` best of ten: `fib.car` 46.0 → 17.4 ms, `fib_fast.car` 45.4 → 17.6 ms; LLVM 33 → 8 ms, lowering 2 → 0.06 ms; back to before the call stack (17.0 and 16.7 ms), plus the stack table's 0.8 ms.
- Program size: `fib.exe` 7,680 → 6,656 bytes, machine code 4,260 → 3,489: the objects are clang's `-O2` code, not re-optimised with the program.
- Clang writes no unwind entries for these objects unless `-fasynchronous-unwind-tables` is given; a new test reads each object in `runtime.lib` and checks every function that isn't a leaf has one.
- The library is found when it is there at its full size, else written into the cache's tmp folder and renamed over it, so a cut-short file is written again and runs at once never read half a file.
- The compiler's identity (`compilerShaping`) moved out of `run.cpp` into `driver/libraries.cpp`, shared by the programs' and the libraries' keys.
- Seen at `-O2`: a tail call (`return f(n - 1)`) becomes a loop, so its repeats leave no lines in the stack; at `-O0` they show. Not new with this step.
- Plants caught: no unwind tables (three functions named), a cut-short library counted (one test), a library never found, libraries never cleaned, a found one not marked used, the shaping left out of its path, the libraries not handed to lld (three debug-location tests, `undefined symbol: caracalPrintStack`).

### `stack-size` and `overflow-handler` (Dec 3 2026)

- Every program's stack is 8 MB, `/stack:` in lld from `stackMegabytes`; a 60,000-deep recursion that overflowed Windows' 1 MB now runs.
- Running out of stack prints the run-time error and its stack and exits with 101 (the user's choices, errors.md); `caracal run` no longer meets `0xC00000FD` from its programs.
- A throwaway C program first (STACK_OVERFLOW.md): without a stack guarantee the handler walked all 21,000 frames, then crashed; with 16 KB it ended as asked.
- Patch size: about 21 KB planted in the printer (seven 3 KB frames) failed the half-patch test while the full 32 KB still printed; a single 12 KB frame failed to link instead (`__chkstk`), and an unused array was optimised away.
- Plants caught: no handler (three tests), the size printed fixed at 8, the crash line's wording, the printer grown past half the patch.
- Program size: `print(42)` now 7,168 bytes, as every program carries the printer; `fib.exe` 6,656 → 7,680.
- Compile time, best of ten: `fib_fast.car` 17.6 → 18.7 ms.
- Seen once in four full debug runs, then not again: `runsAtOnceAllGetTheWholeLibrary` failed; it passed three times alone.

### `fold-cycles` (Dec 3 2026)

- A cycle of up to 32 calls seen three times in a row prints once, then `… the 2 calls above repeat 130,397 more times …` (an endless `isEven`/`isOdd`, 8 MB).
- Bounded memory: a ring of the next 128 frames; the copies after the first are counted against a saved copy as the walk goes, so a cycle of any count needs no more.
- A walk that ended isn't asked for more: a broken one, stopped because it didn't move outward, would carry on from where it stopped.
- The fifty-lines-at-each-end test alternated two functions, now a cycle; it uses a table of 152 distinct functions instead.
- Plants caught: folding off (four tests), folding at two copies (two tests).
- `runsAtOnceAllGetTheWholeLibrary` failed again, in a release run: twice in about seven full runs.

### `library-race` (Dec 3 2026)

- `runsAtOnceAllGetTheWholeLibrary` failed twice in about seven full runs, then 2 in 25 alone: a run read the library as empty.
- Why: a run that found the library whole read it while another, which had found it missing a moment before, renamed its own copy over it with `MOVEFILE_REPLACE_EXISTING`; during the replace the file can't be opened. Two `caracal` runs on a fresh cache could fail a link the same way.
- Fix: the rename replaces only a file that was there cut short; otherwise it fails when another run got there first, and that file is used. 0 failures in 50 runs.

### `number-types` (Dec 3 2026)

- `i8` to `u64` and `f32` in locals, parameters and returns; `program::Type` holds them, with `bitsOf`, `nameOf`, `smallestOf` and `largestOf` beside it, so each type's facts live in one place.
- A written number's range is checked in `constant()`, the one place every written number passes on its way to a type, so `b: u8 = 300` and `byte + 256` give one message each. `-1` for a `u8` says "too small"; the kind, once `number-too-large`, became `number-doesnt-fit` to cover both (the user's OK).
- One overflow function in the runtime for every type, its type's words handed in, rather than one function per type: a program's error code doesn't grow with the types it uses.
- Unsigned types: LLVM's `uadd`/`usub`/`umul` checks, `udiv`/`urem` for `//` and `%`, unsigned comparisons, `uitofp` for `/`; the integer printer takes a signed flag, so a `u64` past the largest i64 prints right.
- `f32` printing and ranges over other whole types say `not-built-yet`, each on the roadmap, rather than give a wrong answer.
- Plants caught: signed comparisons for unsigned types, a signed add for `u8`, printing a `u64` as signed: four tests between them.

### `exact-written-numbers` (Dec 3 2026)

- Written whole numbers are exact at any size while compiling (the user's choice over Rust's 128 bits): `base::BigInteger`, an int64 while it fits, 32-bit pieces past it. Our own, as the checker has no LLVM to borrow `APInt` from.
- The lexer keeps each whole number exact and no longer judges its fit; `constant()` compares it exactly with the type's range, so `u64`'s largest and `-9223372036854775808` can be written, and `9223372036854775807 + 1 - 1` works.
- The ceiling, `wholeNumberBits` (`lex::Options`, the user's choice: 4096 by default, 64 to 65536), bounds both a written number and each step of working one out; the message's help doubles it.
- A whole number written for a decimal is the nearest one, ties to even; past `f32`'s or `f64`'s largest it is `number-doesnt-fit`.
- `-9223372036854775807 - 2` now says "too small for an i64"; before, it said "too large".
- Plants caught, 14 in all: the int64 edge both ways, Python's floor step, the sticky bit in rounding, a dropped borrow, a negative's order, the digit limit, `lowBits`' sign, the step limit, u64's largest read signed, the decimal checks, the lexer's limit, the help's number.

### `mistake-hooks` (Dec 3 2026)

- Two lines of MISTAKES.md reached 3; the commands hook now prevents both, as the user approved.
- A heredoc whose body holds a backslash is blocked, with "write the script with Write, or use Edit": the Bash tool had turned an escaped line break into a real one three times. Any backslash, not just that one, as a rule that's easy to follow beats a list of escapes. Its first catch was Claude's own command, in this branch.
- A branch made earlier in the same command (`git switch -c x && git commit`) is the commit's branch for the main-branch and roadmap checks, but only through a chain of `&&`: after `;` the commit runs even when making the branch failed, on `main`. Each command now remembers whether `&&` joined it.
- Found on the way: the Stop hook's process listing decoded output with the Windows code page; one unreadable byte left its output `None` and crashed the hook, which lets Claude stop. It now decodes as UTF-8, replacing what it can't read. Seen once in four runs of the tests.
- Plants caught: the heredoc check turned off (three tests), `;` read as `&&` (two tests).

### `f32-printing` (Dec 3 2026)

- An `f32` prints its own shortest digits, no type mark, an exponent from 10^8 up (the user's choices A and D). `print(x)` of an `f32` was refused before.
- One copy of Schubfach's steps for both types: each type's sizes in a `BinaryFormat`, the f64's table and 128-bit multiply for both. Planned as a second, smaller copy with a 64-bit multiply, as Java's; one copy is less code, and every f32 proves it right.
- `every_f32`, a slow suite run by hand: all 2,139,095,039 positive finite f32s against `std::to_chars`, 0 mismatches, 21 s on every core. Its planted bug (the f64's hidden bit in the power-of-two step) gave 25 mismatches and exit code 1.
- Lowering: `caracal.writeF32` beside `caracal.writeDecimal`, each made once, the first time a program prints its type.
- Plants caught: the f64's 16-digit limit for an f32 (two tests, one end to end); the f64's hidden bit at powers of two (25 mismatches in the edges test).
- A first edges test looked below 1e-45, at zero, and hung; see MISTAKES.md.

### `f32-reading` (Dec 3 2026)

- A number meeting an `f32` is rounded once, as numbers.md's "exact until it meets a type" asks: a written decimal from its text (`std::from_chars` into a float, read beside its f64), a whole number from its exact digits. Before, both went through the nearest f64 first.
- Rounding twice was really wrong, not only in theory: `1.00000005960464477539062501` and `2^60 + 2^36 + 1` lie just past an f32 halfway point, land on it as f64s, then round to the even f32 below: `1.0` for `1.0000001`. The test saw all four of its cases fail before the fix.
- Decimals worked out from others while compiling (`1 / 120`) are still f64 sums rounded to f32: exact fractions are their own step on the roadmap.
- Plant caught: negating a written decimal without negating its f32.

### `decimals-in-their-type` (Dec 3 2026)

- Decimals of written numbers worked out in the type they meet, as the program would, not exactly (the user's choice after the research, [NUMBER_TYPES.md](research/NUMBER_TYPES.md)): a constant carries its f64 and its f32, each step done in both, the type met picks one. Two values, as there are two decimal types: the cost grows with the types, not the formula.
- `x: f32 = 0.1 * 0.1` was `0.01` (an f64 product rounded) and is now `0.010000001`, the same as through a variable; 68 of 192 small sums tried differed so.
- A single `/`, as `1 / 120`, gave the same either way: an f64 step rounded to f32 is the f32 step (53 bits hold 2 * 24 + 2); only formulas of several steps changed.
- Found while planning: `//` and `%` on two f32s at run time crashed the compiler (the f64 library functions called with floats). The f32 forms now go through the f64 ones.
- Plants caught: the f32 fold taken from the f64 result; the f32 library call named without `F32`.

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
