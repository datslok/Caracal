# Build log: phase 2, the first program

Part of the [build log](../BUILDLOG.md): when each roadmap item was built, why, what was measured, and what was tried and dropped.

### `foundations` (Dec 2 2026)

- Built `base/` (indices, the text arena, interning, positions), `diagnostics/` (one list of kinds, the collector) and `source/` (files, line and column), as `docs/architecture/foundations.md` describes.
- The user chose characters for a column, after the research in `docs/research/COLUMNS.md`: Clang, Go and Zig count bytes, Python characters, GCC and rustc screen width.
- Seen to fail: 17 planted bugs, all caught. Two crashed instead of failing a check (an arena that never used up space, an index one too high), both writes past the end; one made the file search loop forever and was swapped for a plant that ends.
- A first draft of the arena gave oversized text its own block by insertion tricks; it became a plain "next free byte, bytes left" pair.

### `print-42` (Dec 2 2026)

- `print(42)` runs through every layer at its smallest: lexer, parser, checker, lowering, LLVM at `-O2`, lld inside caracal (`docs/architecture/compiling.md`). The program is 2,560 bytes, imports only kernel32 and is identical build after build.
- A program set aside memory outside a function's first block, so LLVM asked for `__chkstk`, which no library supplies; memory is now set aside in the first block only. Our own `__chkstk` still comes with the helpers (`docs/design/building.md`).
- `tests.exe` hung after its summary once a test had linked: lld's LLVM thread pool waits at exit for threads Windows has already stopped. Confirmed by linking with `/threads:1`; fixed by `llvm_shutdown()` before exit, in caracal's `main` and in `build_test.cpp`.
- The hang showed `tests.exe` had no timeout (rule 11). The user chose a watchdog inside it: each test and the exit watched, `--timeout`, 10 s by default (`docs/architecture/testing.md`). One hung copy couldn't be killed by Claude; the user ended it from Task Manager.
- Seen to fail: 5 watchdog plants, a planted 30 s hang (stopped after 2 s with its name), then 23 compiler plants. 18 caught at once; `/Brepro` and `optimize` were missed, so the identical-builds test now sets `SOURCE_DATE_EPOCH` to two values and a new test compares `optimize=0` with 2, both then caught. Removing `/nodefaultlib` can't be caught until an object asks for a C library. `cannot-write-file` had no test; it has one now, its plant caught.
- `tests.exe` relinks in 2 s with lld inside; `caracal.exe` doesn't hold lld until a command builds programs (`run-command`).
- Inline heredoc scripts turned `\n` in C++ strings into real line breaks twice; scripts go in files written by the editor, as the build notes say.

### `message-tests` (Dec 2 2026)

- Every message test moved from C++ strings into 16 `.car` files under `tests/messages/`, plus one that must give none; the user chose comments above the line. The update tool wrote their comments, which matched the old C++ expectations exactly.
- The comparison is whole files: a file without its message comments, run and given them back, must equal itself. So the rules for placing comments live in one C++ file, and the Python tool only copies.
- Seen to fail: 7 plants, all caught: a message's wording, the column, comments kept in the code, a comment a line too low, the kind misread, a missing kind's file, a file misnamed `fail_`; and the tool copying unchanged files.
- A heredoc wrote a real null byte for `L'\0'`, and another broke a docs script: scripts with backslashes go in files written by the editor, always.

### `unicode-tables` (Dec 2 2026)

- The user chose to download Unicode's data at build time, pinned and checked, as Ocelot does; Ocelot's download, trie and C++ writing were copied, trimmed to the one zip.
- NFC researched first (`docs/research/NFC.md`), the design taken as it stood; the tables matched the research's counts exactly: 72 classes, 2,081 decompositions, 961 pairs.
- The generator's own check caught Unicode 16's new case twice: composites that join the character before (U+113C5), then a chain of them (U+16126), found only after reading the data, as the research warned.
- `\u` escapes Claude wrote in C++ arrived as raw characters, making `e` + accent and `é` look the same in a test; tests use `\U0000XXXX` now, a rule in CLAUDE.md.
- Seen to fail: 18 plants. 16 caught at once; lookups above U+FFFF were never tested until a plant there went unseen, and one plant (reading a three-field line as a property) changes nothing on real data, so no test can see it.
- The first fetch test expected the wrong sort order (capitals sort first); the test was wrong, not the code.

### `decide-lexer-names` and `lexer` (Dec 2 2026)

- Nine decisions taken first, one at a time: one superscript letter is a power, `₊ ₋` end names, a subscript ends a name, at most 30 marks, no `_` start, the keyword list, only brackets join lines, and a bracket's lines indented more than its own (`docs/design/names.md`, `syntax.md`).
- `x₁y`'s message always offers `x₁ * y`: the decision said "when both names exist", which only the checker knows; told to the user, left as is.
- Names, blocks, numbers and symbols, each its own file in `src/lex/`, each tests first: 15, 17, 16 and 14 planted bugs, all caught; UTF-8 by hand, 7 plants. Two plants were caught by a crash (a test reading a value from a token that had become an error), not a clean failure.
- The superscript table is generated from `UnicodeData.txt`; Python's own Unicode is older than 18.0 and refused a new letter, so letters are checked by the UCD's own categories.
- Joining every line inside an open bracket (Python's way) hid every mistake after a missing `)`; the user's indentation rule brings them back, and moved two parser messages into the lexer.
- A backslash on the file's last line would have looped forever (`find`'s not-found plus one is 0): seen before running, fixed, tested.
- Speed: 59 MB/s, 58 ns a token on a release build. Copying a name's parts for one rare message cost 4%, now built only on that path.
- Backslashes in inline shell scripts went wrong twice more; every edit script now goes in a file first.

### `parser` (Dec 2 2026)

- Four cells of the operator table decided first, one at a time, after reading Carbon's cell by cell (`docs/research/PRECEDENCE.md`): `%` apart from `+ - * / //`, `not` before a comparison, towers top-down (the user asked how maths does it, which turned the recommendation round), nothing after `/` without brackets.
- Carbon's state stack was planned; the shunting yard did the same job in one loop, its output already postorder, so expressions use it. Statements use a stack of open blocks.
- Node shapes in one `.def` list let tests print the tree as nested brackets and check it is well formed; the same shapes find the checker's top-level statements.
- The checker reads only what it did before; everything else is `not-built-yet` until the `checker` step, rather than misread.
- Message files under `lex/` and `parse/` now stop at the parser, so a layer's file shows that layer's messages.
- Seen to fail: 14 plants in the table, the blocks and recovery, all caught; one by a crash in a checker test rather than a clean failure.
- Speed: parsing 6.8 ns a token, a ninth of lexing's 60.

### `checker` (Dec 2 2026)

- Four decisions first, one at a time, after research with sources (`docs/research/CHECKER.md`): a name defined once while it lives, conditions take true or false, functions see the script's `const`s only, a block's return type comes from its returns. Asked for simple examples, the user picked each recommendation.
- `syntax.md` passed its 20 KB budget; its function sections moved whole into `functions.md`. The cheat sheet's budget went to 8 KB, the user's choice.
- The checked program became WebAssembly-style: a flat run of instructions per body with block markers, so lowering can read it with a stack, as the parser and checker do.
- `and`'s right side comes before the `and` node in the tree, but its skip must be emitted first: a pass over the node shapes finds where each right side begins.
- A written number returned before the return type is known is emitted as a guess and patched later (`return 0` then `return n / 2` gives f64).
- Message review caught two cascades (a parameter named after a function, a function whose only return was a mistake) and a doubled recursion message; each fixed, each with its test.
- Seen to fail: 13 plants, all caught; one by an assertion stopping `tests.exe`, which the plant script first misread as "not caught" by looking only for `FAILED` lines.
- Speed: checking 40 ns a token, about lexing's time (44 on the new speed file, which the checker accepts; the old one with `x²` measured 60). Not tuned yet.

### `lower-slice` (Dec 2 2026)

- Research first (`docs/research/LOWERING.md`), then five decisions, one at a time: a run-time error looks like the compiler's messages, goes to standard error, exits with 101, its call stack waits for its own step, and the smallest i64 `% -1` is 0. The user asked why 101 helps: it says whose fault a failure was.
- Division by zero: the user reshaped it. `1/0` isn't infinity, they said; a whole zero is exact, so dividing by it stops the program, while a decimal zero may be "too small to store", so IEEE's `inf` stays.
- The user's new rule: an option worse in every case isn't offered (CLAUDE.md, rule 1); `% -1` panicking was only easier to build.
- Printing decimals and `//` and `%` on decimals moved to their own step: with no C library, `floor` and `fmod` must be ours.
- `toDecimal` went: `/` takes two i64s and gives an f64, so lowering knows the divisor is whole and checks it for zero.
- Every run test builds at `-O0` and `-O2` and compares them, so an optimiser-dependent bug shows.
- Seen to fail: 14 plants in lowering and the runtime, all caught on the first full run.
- Two files that already failed the format check on `main` (side-by-side literals clang-format can't settle) were fixed.

### `print-decimals` (Dec 2 2026)

- Research first (`docs/research/PRINT_DECIMALS.md`, two agents: eight languages' printed forms, run where installed; runtimes without libc), then eight decisions, one at a time: `.0` kept, Python's exponent limits with an easy override (the user's addition), the exponent short, `inf` and `nan`, the runtime in C++, Schubfach, x86-64-v2, and `1.0 / 0.0` giving inf with a warning.
- The user asked what "shortest digits" means; "a way of rounding for print" was the key, with the stored value never changed.
- The runtime is built twice from one source: clang's bitcode, merged with `LinkOnlyNeeded` and its processor level removed, and GCC's library, so the checker folds `%` with the program's own code.
- clang's bitcode held this machine's paths in a debug record: made relative, and dropped on merging.
- Schubfach's first try was wrong in two ways, both from following the paper too loosely or Java too closely: the exact 192-bit multiply let exact boundaries in (the proof needs the paper's own `r_o'`), and Java's two-digit minimum gave `49e-324` for `5e-323`. 153 of 300,000 random values differed from `std::to_chars` before; none after, nor in 70 million more run once.
- The logarithm constants came out equal to Java's, worked out independently; one less than the chosen one also holds over every exponent, so the generator's test plants a wrong one by a thousandth.
- `5.0 // 0.0` is inf and `5.0 % 0.0` nan (numpy's), following from the decimal-zero rule rather than CPython's error.
- Program size: 2.5 KB for `print(42)`, 16 KB once a decimal is printed, the table most of it.
- Seen to fail: 29 plants across the runtime, lowering, the checker and two tools, all caught; three missed at first showed weak tests (snapping, a filter naming the wrong test, folding cases where the old formula agreed), each strengthened.
- Heredocs here turn `\n` in a script into a real line break: edit scripts go through the Write tool.

### `diagnostics-forms` (Dec 2 2026)

- Research first (`docs/research/DIAGNOSTICS_FORMS.md`, an agent for rustc, Clang, GCC, SARIF and colour on Windows, a second for screen widths), then four decisions, one at a time: one JSON object a line, fixes `sure` or `maybe`, `NO_COLOR` before `FORCE_COLOR`, every fix showing its fixed line.
- Hints after a `;` became help lines: something to do is a help line, a fact stays in the message. Seven kinds got fixes; three are `sure`, so the lexer now reads `x'` as `x′` and `**` as `^`, as Clang requires of a sure fix.
- A test makes every `sure` fix in the message tests and checks one message fewer, so the promise is checked, not trusted.
- A fix's line number in a message test first counted the code without its comments, which no reader sees; now only the column is written when the edit is on the message's line.
- The printer asks `diagnostics::Places` where a position is, and `SourceFiles` answers (Carbon's converter), so no layer moved.
- Screen widths: GCC's rules, character by character, a 14.2 KB trie from four files already in the pinned zip; Rust's emoji sequences wait for strings.
- clang-format split two long test strings into neighbouring literals it can't settle; named strings joined with `+` instead.
- Seen to fail: 43 plants across the help lines, the message tests, the printer, the widths, the JSON form and colour; two missed at first (marks placed by bytes, byte offsets counted from the line), each answered by a new test.

### `run-command` (Dec 2 2026)

- Research first (`docs/research/RUN_COMMAND.md`, an agent reading Zig's, Go's, Cargo's, Nim's and Odin's sources), then four decisions: the cache per user, not in the project (revisiting the morning's choice), cleaned by age, a timeout's 124, `build` into the current folder.
- Go stopped deleting `go run`'s programs in 1.24; every tool that keeps them keeps them per user. Zig never cleans its cache: one user's reached 146 GB.
- Measured: libstdc++'s `std::filesystem` reads and sets file times in whole seconds on Windows. Zig's guard kept the cache correct, but every quick edit-and-run would have read its source again, and a test couldn't tell the guard's two sides apart; the cache reads Windows' 100 ns times instead.
- A plant showed the hash comparison on a hit was redundant: the fingerprint is worked out from the sources as they are, so without it a source changed back finds its earlier program.
- `build` goes through the cache too, then copies: one code path for work folders, and a second build of an unchanged file is instant.
- The tests' own `runProgram` now calls caracal's, so test programs run in a job object too, and one place starts programs.
- caracal wrote `\r\n` through C's text mode while its programs write `\n`; `main` now writes bytes as they are.
- Seen to fail: 34 plants across starting programs, the cache, the command line and `run` itself; misses were a guard covered twice by design, a key whose shaping the fingerprint already holds, and two cases of the list's rewrite on a hit, each answered by a new test.

### `fib-milestone` (Dec 2 2026)

- Research by two agents (`docs/research/COMPILE_TIME.md`, `LESSONS.md`), then four decisions: a table for one run's compile time, a speed tool rather than a failing threshold, one short page a lesson in PRIMM's order, output in its own block.
- Measured: `fib.car` builds in about 15 ms on a release build; Caracal's own stages are about 1% of it, LLVM and lld share the rest about evenly. Durations come from a new stopwatch reading on the one clock interface, never the wall clock, which can jump.
- A stage timed twice (the cache, looked in and later written) adds to its first line, so the table has one line a stage in the order they first ran; the report goes before the messages, keeping the JSON summary last.
- The lesson test runs each example through the real `caracal.exe`, so a lesson shows exactly what a reader sees; its failures point at the lesson's own line. All five lessons passed on their first run, so a wrong answer was planted to prove the test looks.
- Writing the lessons found that the fast `fib(92)` stops with an overflow although F(92) fits: the loop works out one number ahead. Kept as lesson 3's puzzle.
- `runCaracal` and the sorted file listing moved into `tests/process_helpers`, shared by the run tests, the lesson test and the speed tool; the cache tests' fake clock became `tests/hand_clock.h`, shared by three files.
- clang-format joined adjacent string literals in a test into one long line again; raw strings instead.
- Seen to fail: 6 plants, each caught (stage lines not added up, "from the cache" dropped, linking left untimed, an output block after prose accepted, a wrong lesson answer, a broken example). A restored plant still sat in an unrebuilt `tests.exe` once and failed a later run: rebuild after undoing.

### `docs-review-phase2` (Dec 2 2026)

- Two agents checked the architecture docs against the code, and the lessons and design files against the compiler (short runs of `caracal.exe`), read-only; every fix applied by hand.
- Stale: compiling.md said programs target plain x86-64 (they target `x86-64-v2`); LAYOUT.md listed `check` and `test` as built; hooks.md waited for a `caracal build` that exists; foundations.md said the limit of 20 caps sorting (it caps printing only).
- Lesson 2 said `/=` works like `+=`: on a whole number it is an error, since `/` gives a decimal. Lesson 3 said Caracal "can't" work out a recursive function's type, which is only undecided. Both are prose no test reads.
- Design files quoted messages as first imagined; four now quote what the compiler prints. The recursion message's exact fix, decided, was never built: on the roadmap.
- Six claims listed as unchecked in FACT_CHECK.md had no *(from memory)* mark where used; marked. None of the marked claims has been checked yet.
- Lessons end on a link to the next (the user's ask); the docs check holds it, its test seen to fail by a plant accepting the link anywhere in the page.
- Speed measured at phase 2's end, moved out of the architecture docs, on a release build: lexing about 172 ms (79 MB/s, 44 ns a token), parsing about 28 ms (491 MB/s, 7.1 ns a token), checking about 158 ms (86 MB/s, 40 ns a token), each for `front_speed.exe`'s 13.6 MB, 3.9 million tokens.
- Compile time, `compile_speed.exe`, best of ten (fib.car, fib_fast.car): front end 0.16 and 0.14 ms; LLVM at `-O2` 7.11 and 7.52 ms; linking 7.34 and 7.11 ms; total 14.79 and 15.26 ms. Caracal's own stages are about 1% of a build; LLVM and lld share the rest about evenly. Phase 3's review compares with these.
- Also moved: Schubfach's exact multiply printed a value near 1.85e17 one digit short; its test against `std::to_chars` takes about a quarter of a second, and a run once outside the tests of 50 million random bit patterns and 20 million everyday sizes (10^-5 to 10^18) found no difference; Unicode's NFC test file takes about 1.1 s in a debug build; a lesson example costs about 0.1 s to build and run.
