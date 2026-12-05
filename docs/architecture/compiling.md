# From a .car file to an .exe

Covers: `src/lower/`, `src/codegen/`, `src/pipeline/build.h`, `src/pipeline/build.cpp`, `tests/run_test.cpp`, `tests/decimal_powers_test.cpp`, `tests/build_helpers.h`, `tests/build_helpers.cpp`, `tests/compile_speed.cpp`, `tests/unwind_test.cpp`, `tests/debug_locations_test.cpp`, `tests/stack_table_test.cpp`, `tests/machine_code.h`, `tests/machine_code.cpp`, `examples/`

How a `.car` file becomes a Windows program, through every layer of `docs/LAYOUT.md`. Each layer holds phase 2's slice so far; the later steps of `ROADMAP.md` widen them one by one. The foundations they stand on (names, positions, messages): `foundations.md`.

| Layer | In | Out | So far |
|---|---|---|---|
| `lex/` | A file's text | Tokens, 8 bytes each | Everything the language has decided: names, keywords, blocks, numbers, operators, superscripts |
| `parse/` | Tokens | A flat tree, children first | The slice's grammar: expressions by the operator table, definitions, `if`, loops, functions |
| `check/` | The tree | `program/`'s data | The slice: scopes, every number type, conditions, functions in any order |
| `lower/` | `program/` | LLVM's code, the imports | Everything the checker accepts: locals, functions, blocks, loops, every number type (unsigned ones compared and divided unsigned; whole numbers of two types compared in one holding both; a whole number against a decimal as two f64s up to 32 bits, past that by the runtime's `caracalCompareWholeDecimal`; an f32 against an f64 widened, exactly), run-time errors |
| `codegen/` | LLVM's code | An `.exe` | Optimising, an object file, import libraries, lld |

`pipeline::buildProgram` runs them in order. Lexing, parsing and checking each go on after a mistake, so one run reports every mistake they find; no program is built while there are errors.

## `lex/`

Text into tokens, every mistake a message and lexing going on: `lexer.md`.

## `parse/`

Tokens into a flat tree, with loops instead of recursion, a line's mistake one message and its block skipped: `parser.md`.

## `check/` and `program/`

Names and types, and the checked program as plain data: `checker.md`.

## `lower/`

- **The entry** is `caracalStart` (`lower::entryName`): no C runtime's `mainCRTStartup`. It keeps stack back and sets up the stack overflow handler (`runtime.md`), calls the script, a function of its own, then `ExitProcess(0)` (`lower.cpp`). Lowering's own options (`lower/options.h`, `stackOverflowRoomKilobytes`) come in through `lowerProgram`.
- **Each body front to back** (`body.cpp`): one pass over its instructions with a stack each of open `if`s, loops and `and`s or `or`s, as the block markers allow (`checker.md`). Each local is a slot in the frame, made in the first block; LLVM's optimiser turns the slots into registers, as Clang's code is. Locals sharing storage (a name defined in every branch) share one slot.
- **Blocks** are made detached and put at the function's end when entered, so the code reads in order. After a `return`, `break` or `continue` the rest goes into an unreachable block, which LLVM drops.
- **An interval** is a struct of its two ends and two flags, each end left out or not (`typeOf`, `makeInterval`), so a variable holds any of the four forms; written in place, LLVM folds the flags away.
- **`for i in r`** works out the interval's first and last whole numbers once, before the loop, in its own type; a left-out end at the type's edge (`top <.. top`) leaves none, so nothing wraps. It tests before each round and leaves after the round where `i` is the last, so `i` never steps past the type's largest (Julia's way). Measured: as fast as the same `while` loop.
- **A tuple** is LLVM's literal struct of its parts, one per shape (`typeOf`): `makeTuple` inserts each part, `tuplePart` extracts one, `withPart` replaces one, as intervals do. Printing writes `(`, each part with `, ` and its name's `low := `, then `)`, the number printers asked for no line end (`print`); a write per piece, as every print so far is unbuffered.
- **A range** is a struct of its first and last points, its step's size in the element's type, whether it counts down and whether it is empty, worked out once when made (`makeRange`): a step of 0 stops the program; the step, of any whole type, becomes a u64 size and a direction (`stepOf`); the ends' distance, a u64, divided by the size gives the last point, the open ends applied as one step fewer. A loop over it needs no test before a round and steps by the size, wrapping in the type, which gives each point exactly (`startRangeFor`, `stepOn`); `x in r` tests the points' bounds by true value, then the offset from the first by `urem` (`inRange`).
- **`x in r`** compares `x` with each end by true value, the comparisons' own code (`compareValues`), `<` or `<=` chosen by the flag.
- **`and` and `or`** branch to their right side only when the left doesn't decide, and pick the result with a phi, as Clang does.
- **Whole-number arithmetic is checked** (`docs/design/numbers.md`): `+ - *` and negation by LLVM's `with.overflow` intrinsics; `//` and `%` check for a zero divisor and the smallest i64 by -1 first, then fix LLVM's rounding towards zero into Python's rounding down. `/` on whole numbers checks for zero, then divides as decimals. `->` between whole types converts back and compares, and checks the sign when signedness changes; a type holding every value of the other is not checked. `^` on whole numbers stops for a negative exponent, then calls the runtime's `caracalWholePower` (`caracalUnsignedPower`), widened to 64 bits with the type's ends handed in, and stops if it reports the power doesn't fit. A decimal power never stops: a written exponent of 2, -1, 0, 1 or 0.5 becomes `x*x`, `1 / x`, `1`, `x` or a square root guarded for `-0` and `-inf` (`exactShortcut`), each equal to the correctly rounded power; any other calls the runtime's `caracalPower` (a decimal exponent) or `caracalPowerWhole` (`caracalPowerUnsigned`, a whole one widened to 64 bits), with `F32` forms. A failed check jumps to a block calling the error's function.
- **Decimals** follow IEEE: `/` by zero gives `inf` or `nan`; `==` is LLVM's ordered `oeq`, `!=` the unordered `une`, so `nan != nan`. A program using decimals defines `_fltused`, the symbol LLVM's code names for the C runtime.
- **The runtime** (`runtime.cpp`) is LLVM code of our own, each piece defined when a program first uses it: `caracal.writeInteger` (digits written backwards into a 24-byte buffer by remainders of 10, the magnitude divided unsigned so the most negative i64 prints too, then one write), and one function per kind of run-time error (`caracal.binaryError` for `left op right` and an ending, each number read with its own sign: an overflow, a power too large or negative; negation, conversion, division by zero), cold and never returning: the message on standard error, then the runtime's `caracalPrintStack` (`runtime.md`) with the place worked out while compiling (`file:line:column`), the stack table, `__ImageBase`, Windows' stack-walking calls and `caracal.writeError`, then exit code 101 (`runtimeErrorExitCode`; `docs/design/errors.md`). Texts are kept once each. Its larger pieces are C++ merged in from bitcode (`runtime.md`): decimal `//` and `%`, and printing a decimal, through `caracal.writeDecimal` (`caracal.writeF32` for an f32), which lays the text out with `caracalFormatDecimal` (`caracalFormatF32`) into a buffer set aside at its start, adds the line's end and writes once.
- **Every call into Windows is in `windows_calls.cpp`** (the user's choice, `docs/design/building.md`): `GetStdHandle`, `WriteFile`, `ExitProcess`, `SetThreadStackGuarantee`, `AddVectoredExceptionHandler`, `GetCurrentThreadStackLimits` from kernel32, and `RtlCaptureContext`, `RtlLookupFunctionEntry`, `RtlVirtualUnwind`, passed to the runtime's C++ as its `StackWalking` struct, which calls them, each declared `dllimport` when first used and listed as an import, in that order (rule 9).
- **Places for the call stack** (`debug_locations.cpp`): each function and call gets its source position in LLVM's debug data, which LLVM writes as DWARF into the object (no `"CodeView"` flag) and lld leaves out of the program. Full debug level, not line tables only, which drops a function's own entry, and so its name, when nothing was inlined into it; there are no variables or types to describe. Only calls and arithmetic carry a position; the code between keeps the last one. Files are named as the messages name them, with no folder entry; the script's name is empty, so its lines end at their place. A copy is named by its parameters as a definition writes them, `grow(x: i64, n: i64)` (`stackName`, `docs/design/errors.md`); true or false, with no spelling yet, by those words. Copies are machine functions of their own, in the order their calls made them.
- **Plain bytes** for now; `WriteConsoleW` for a console comes with text.

## `codegen/`

- **The target** is `x86_64-pc-windows-msvc` at the `processor` level, `x86-64-v2` by default, `x86-64-v3` or `x86-64-v4` for newer ones (`--set processor=`, `runtime.md`).
- **`optimize`** (`codegen::Options`, `--set optimize=0` to `3`, default 2): LLVM's new pass manager at that level, then machine code into memory, written out as `<name>.obj` in the work folder. The LLVM code is verified first; broken code is a compiler bug, thrown.
- **Every function gets `uwtable`,** and the module the flag for functions LLVM makes itself, before optimising: Windows walks a stack by each function's unwind entry, and LLVM writes none for a function that can't throw unless asked. Only a leaf, calling nothing and never moving the stack pointer, may go without ([CALL_STACK.md](../research/CALL_STACK.md)).
- **The call-stack table** (`stack_table.cpp`, timed as the stage "stack table"): after optimising, every function with a place in the debug data becomes external, so another object can point at it. The object's DWARF is read back from memory (`DWARFContext`): each function's code from its entry, matched to its symbol; a row wherever a line-table row or an inlined call's range starts, merged when the frame stays the same; each row's chain of inlined frames from `getInliningInfoForAddress`, frames and texts kept once each. The table (layout in `src/runtime/stack_table.h`, `runtime.md`) is a module of its own: one constant, `caracalStackTable`, in the section `.cstack`, each function's start `trunc(@f - @__ImageBase)`, written as `stack_table.obj` and linked with the program. It grows with the program's code.
- **Import libraries** are written by LLVM from the import list (`writeImportLibrary`), one per system library: no Windows SDK.
- **`link.cpp` is the one place lld is called,** as a library: `/entry:caracalStart /subsystem:console /machine:x64 /nodefaultlib /Brepro`, and `/stack:` with the `stackMegabytes` setting in bytes (8 MB by default, reserved, not committed: `docs/design/building.md`). Its inputs: the program's object, the stack table's, the compiled libraries the caller gives (the runtime's machine code, from the cache: `runtime.md`), then the import libraries. A failed link is a `link-failed` message holding lld's own words. lld that crashed can't run again, so a second link after that throws.
- **The result** for `print(42)` imports only kernel32 and is identical build after build (lld's /Brepro hashes the file for its time stamp).

## Cost

Lexing, parsing and checking grow with the source's size, once each. Lowering grows with the instructions, once each; a run-time error's place is worked out only for the operations that can fail. LLVM's optimiser and lld dominate a build of a small program.

## Compile time

`build/release/compile_speed.exe` (`tests/compile_speed.cpp`) builds every program in `examples/` ten times through `pipeline::buildProgram` and prints each stage's best run and the best total (`docs/design/building.md`); run by hand at each phase's end by the `docs-review` skill, its numbers written in `docs/BUILDLOG.md` and compared with the last. `--set timeReport=true` shows the same stages for one run.

Caracal's own stages are a small part of a build; LLVM and lld take nearly all of it, so a faster build of small programs means asking less of them (`--set optimize=0`, a lighter link), not a faster front end. Rust's top complaint is compile time (`docs/research/COMPILE_TIME.md`): the build log's tables, one a phase, show it creeping.

## Tests

`tests/lex_test.cpp`, `parse_test.cpp`, `check_test.cpp` run the front end on text (`tests/compile_helpers.h`) and check each message's line, column, kind, text and underline length. `tests/build_test.cpp` builds programs into a fresh temporary folder (`tests/build_helpers.h`), runs them with a timeout (`tests/process_helpers.h`) and checks what they print, that two builds are identical, and that only kernel32 is imported. `tests/unwind_test.cpp` reads a built program's object at `-O0` and `-O2` and checks every function has an unwind entry or is a leaf, told by LLVM's disassembler; it checks each object in the runtime's `runtime.lib` the same way. Test builds link the libraries from a cache of their own, fresh each run (`testLibraries`). `tests/run_test.cpp` runs each program built at `-O0` and `-O2`, which must agree, and checks its output, its standard error kept apart, and its exit code: arithmetic, blocks, loops, functions, `and` and `or`, decimals, and each run-time error. `tests/stack_size_test.cpp` reads the stack's reserve from a program's header; `tests/stack_overflow_test.cpp` runs an endless recursion and checks the message, the stack's shape, the help line and exit code 101, also with half the patch.
