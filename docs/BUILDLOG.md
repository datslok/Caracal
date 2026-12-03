# Build log

When each roadmap item was built, why, what was measured, and what was tried and dropped, grouped by phase. At most 10 bullets a branch; when this file passes 30 KB, a finished phase moves to a part of its own, listed here.

| Part | Phase |
|---|---|
| [buildlog/phase-1.md](buildlog/phase-1.md) | 1, tooling |
| [buildlog/phase-2.md](buildlog/phase-2.md) | 2, the first program |

---

## Phase 3: Numbers and functions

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
