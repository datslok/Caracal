# The runtime

Covers: `src/runtime/`, `tests/runtime_test.cpp`, `tests/print_decimal_test.cpp`, `tests/every_f32.cpp`, `tests/stack_table_test.cpp`, `tests/stack_print_test.cpp`, `tests/stack_overflow_test.cpp`, `tools/embed_bytes.py`, `tools/test_embed_bytes.py`, `tools/generate_powers_of_ten.py`, `tools/test_generate_powers_of_ten.py`, `tools/fetch_git.py`, `tools/fetch_llvm_libc.py`, `tools/test_fetch_git.py`

The code Caracal's programs carry beyond their own lines. Its small pieces (printing a whole number, run-time errors) are LLVM code written through `IRBuilder` in `src/lower/runtime.cpp`; its larger pieces are plain C++ in `src/runtime/` (the user's choice, Dec 2 2026, [building.md](../design/building.md)).

## Freestanding C++

- **No C library, no includes:** the files use only the language and GCC's and clang's builtins (`__builtin_bit_cast`, `__builtin_floor`, `unsigned __int128`), so the same text compiles for programs and for the compiler.
- **Each function a program calls is `extern "C"`,** named `caracal…` in camelCase, so lowering finds it by its plain name.
- **One outside piece, LLVM libc's maths** (the user's go, [building.md](../design/building.md)): its correctly rounded `pow` and `powf` as headers, included only through `src/runtime/llvm_libc.h`, which holds their settings: our namespace `caracal_llvm_libc`, `LIBC_FULL_BUILD` (LLVM's own error numbers and macros, none of a system's), no errno, no exception flags. Of the system's headers they need only the three the compiler itself brings, stddef.h, stdint.h and stdbool.h ([research](../research/POWERS.md) §1).

## LLVM libc's download

`tools/fetch_llvm_libc.py <folder>` puts three folders of LLVM 23.1.3's libc, src/\_\_support, hdr and include (21 MB, 1,660 files), into `<folder>/llvm-libc`. It runs when CMake configures, beside Unicode's download in `build/third_party/` ([unicode.md](unicode.md)); both builds take its libc folder as a system include folder, so its warnings never stop ours.

- **Pinned by commit:** the version, the tag and the commit it points to live in `fetch_llvm_libc.py` only. `tools/fetch_git.py` fetches that commit itself, not the tag, so a tag moved later changes nothing, and checks the commit it got.
- **Checked by git:** every object fetched is checked against its id, and the ids chain up to the commit, so the commit fixes every byte.
- **Small:** a shallow fetch leaving other files' contents out (`--depth 1 --filter=blob:none`), then a sparse checkout of the three folders: about 4 s. `.git` is deleted afterwards; the stamp, `caracal-version.txt` as for Unicode's ([unicode.md](unicode.md)), names the commit, so a later configure fetches nothing.
- **Bytes as committed:** `core.autocrlf` and `core.eol` set for each git command, since Git for Windows turns LF into CRLF by default. Each command has a 300 s timeout (rule 11).
- **Needs git and the internet** the first time; a new pin in the script configures again, and its stamp rebuilds what includes the headers.
- **Tested** against a small repository served from a temporary folder (`tools/test_fetch_git.py`), never the network.

## Three builds of one source

- **By GCC, into the compiler:** the `runtime` library, used by the tests and by the checker when it folds written numbers, so `7.5 % 2.0` worked out while compiling is the bit the program would compute.
- **By clang, into programs as bitcode** (`compare.cpp`, `power.cpp`, `print_decimal.cpp`, `remainder.cpp`, worth inlining): `src/runtime/CMakeLists.txt` compiles each file to bitcode with MSYS2's clang, which must be the version of the LLVM Caracal links (checked when configuring), with `-ffp-contract=off`, so no multiply-add is left for a program on an FMA processor to fuse (GCC's build too; [research](../research/POWERS.md) §1), joins them with `llvm-link`, and `tools/embed_bytes.py` turns the result into a byte array in the `runtime_bitcode` library. Paths in it are made relative, so no folder of this machine is in the compiler.
- **By clang, into programs as machine code** (`stack_print.cpp`, `stack_table.cpp`, large and run only after an error; the user's choice, Dec 3 2026, [building.md](../design/building.md)): one object a file, with `-fasynchronous-unwind-tables`, which clang leaves out here unless asked, so Windows can walk through the printer; `llvm-lib` packs them into `runtime.lib` (deterministic by itself, objects named without a folder), embedded by `embed_bytes.py` in the `runtime_machine_code` library. LLVM never optimises them again: as bitcode, the printer cost every build that may stop with an error about 25 ms ([research](../research/RUNTIME_OBJECTS.md)).

## Into a program

- **Declared on first use:** lowering calls `Runtime::libraryFunction`, which declares the function by name in the program's module.
- **Merged once, after every body:** `Runtime::mergeLibrary` reads the bitcode back and links it with `LinkOnlyNeeded`, so only the functions called, and those they call, come in; a program that uses none reads nothing. Debug information is dropped.
- **Made the program's own:** each merged function becomes internal, so LLVM may inline it and drops it when unused, and loses clang's `target-cpu` and `target-features`, so the `processor` setting decides its instructions as for the rest of the program.
- **Machine code, linked:** `Runtime::printStack` only declares `caracalPrintStack`; `driver::compiledLibraries` writes `runtime.lib` into the cache the first time this compiler needs it (`command-line.md`), and `codegen/` hands it to lld, which takes in only the objects a program calls. A program that can't fail carries none of it. Compiled for x86-64-v2 whatever `processor` says, which costs nothing in code that runs once.
- **Running out of stack** (`Runtime::setUpStackOverflow`, `docs/design/errors.md`): the program's start calls `SetThreadStackGuarantee` with `stackOverflowRoomKilobytes` (32 KB) and `AddVectoredExceptionHandler` with `caracal.stackOverflow`, LLVM code of ours. For any other exception it returns 0, passing it on; for `0xC00000FD` it writes the message, the stack's size from `GetCurrentThreadStackLimits`, the stack by `caracalPrintStackFrom` from the exception's saved context, the help line, and exits with 101. So every program now carries the printer: `print(42)` 7,168 bytes.
- **The processor level:** x86-64-v2 by default (`--set processor=x86-64-v3` for newer), so `__builtin_floor` is one `roundsd`; lower levels would need a `floor` of our own, since LLVM would otherwise call the C library's ([building.md](../design/building.md)).

## What it holds

| File | Holds |
|---|---|
| `runtime.h` | The functions programs and the checker call |
| `decimal_bits.h` | An f64's bits: the exponent field, the digits, the sign |
| `compare.cpp` | A 64-bit whole number against a decimal by true value, CPython's `float_richcompare` without big numbers: exact as f64s up to 2^53, past it by the sign or by whole parts then the fraction; `caracalCompareWholeDecimal`, `caracalCompareUnsignedDecimal` answer less, equal, greater or unordered (`nan`) |
| `power.cpp` | A whole number to a whole power, Rust's `checked_pow`: squaring and multiplying, each step checked against 64 bits and the type's ends handed in, at most six rounds; an exponent past 63 overflows at once (Zig's early exit); 0, 1 and -1 are answered from the exponent alone; `caracalWholePower`, `caracalUnsignedPower`. A decimal power is LLVM libc's correctly rounded `pow` or `powf` (`caracalPower`, `caracalPowerF32`); a whole exponent goes through `caracalPowerWhole` and `caracalPowerUnsigned` (and `F32`), which convert it and give a negative base its sign back when an odd exponent past 2^53 (2^24) rounded to an even decimal |
| `remainder.cpp` | `fmod`, exact, on whole numbers; Python's `//` and `%` on decimals (CPython's `float_divmod`); the f32 forms through the f64 ones |
| `print_decimal.cpp` | Schubfach's shortest digits, then the printed form; `caracalFormatDecimal`, `caracalFormatF32` |
| `stack_table.h`, `stack_table.cpp` | The call-stack table's layout, shared with the compiler that writes it (`compiling.md`): a header of counts, then functions (image-relative start, size, their rows), rows (offset, frame), frames (name, file, line, column, the frame of the call that inlined it), texts; all 32-bit fields. `caracalStackFrame` finds an address's innermost frame: functions one by one, as the linker places them, then the rows by halving. Used only when a program stops with an error |
| `stack_print.cpp` | `caracalPrintStack`: a run-time error's place and call stack. It walks the stack itself, Windows' calls passed in (`RtlCaptureContext` once per walk, in the function that stays running, then `RtlLookupFunctionEntry` and `RtlVirtualUnwind` per frame; a leaf pops its return address), since `RtlCaptureStackBackTrace` can't skip past a few hundred frames (`docs/research/CALL_STACK.md`). Two walks: one counts the lines, one prints them, so the outermost `stackLinesEachEnd` are known; repeats fold, and so do cycles: `Lookahead` keeps the next 128 frames in a ring, `Groups` takes the shortest cycle of up to `maxCycleCalls` (32) lines seen three times ahead, a length of 1 counting, so a run inside a cycle (fib, fib, update) doesn't hide it; one copy prints, then the copies after it are counted as they're walked; frames outside the table are left out. `caracalPrintStackFrom` starts from a context Windows saved at a fault instead, its first address the faulting instruction, looked up as it is, not less one; each walk copies the context, word by word through a volatile pointer, as clang turns a plain 1,232-byte copy into a call to `memcpy`. No frame over a page: that would call `__chkstk`, which a program has only when its own code needs it (a link error, seen) |
| `bitcode.h` | The compiler's side: the embedded bitcode, read by `src/lower/runtime.cpp` |
| `machine_code.h` | The compiler's side: the embedded `runtime.lib`, written into the cache by `src/driver/libraries.cpp` |

## Printing a decimal

- **Schubfach's method,** written from Giulietti's paper (figures 7 to 9): the rounding interval of `c 2^q` scaled by `10^-k` with one table entry, the candidates `s` and `s + 1` and, one digit shorter, the multiples of 10 around `s`, then the trailing zeros taken off. Whole numbers below 2^53 skip it (section 8.3).
- **An `f32` takes the same steps** (`caracalFormatF32`), each type's sizes in a `BinaryFormat` (digit bits, exponent bits, bias, plain-digit limit), on the f64's table and 128-bit multiply: an f32's exponents lie inside an f64's. Java's `FloatToDecimal` uses a 64-bit multiply instead *(from memory)*; ours is a little slower and keeps one copy of the steps, proved right for every f32 by the slow suite `every_f32` (`docs/architecture/testing.md`).
- **The table:** `tools/generate_powers_of_ten.py` writes its header into the build folder (generated/runtime/powers_of_ten.h) at build time: 617 entries `g = floor(10^e / 2^r) + 1` in 63-bit halves, worked out with Python's exact rationals, and the three multiply-and-shift logarithms, checked for every exponent a double has.
- **Two places it differs from Java's code, and why:**
  - **The multiply is the paper's `r_o'`,** not the exact product: `g` is `10^-k` rounded up, and the proof counts on the lowest bits of `cp low` being dropped. Worked out exactly, an exact boundary looks inexact and is let in, printing a digit short (`docs/BUILDLOG.md`, `docs-review-phase2`).
  - **One digit shorter is tried from two digits on,** not three: Java prints at least two digits, Python and C++ the fewest. Only the smallest subnormals are affected: `5e-323`, not `49e-324`.
- **Tested against C++'s `std::to_chars`:** 300,000 random bit patterns, the first 20,000 subnormals, each power of two and its neighbours, the whole numbers to 20,000 and each power of ten's neighbours, for both types; a longer run outside the tests is in `docs/BUILDLOG.md` (`print-decimals`).
- **The form** (`caracalFormatDecimal`): `nan`, `inf`, `-inf`, `0.0`, `-0.0` as words; plain digits while 0.0001 ≤ |x| < 10^16 (10^8 for an `f32`), a whole number keeping `.0`; otherwise `1.5e300`, `1e-5` (Python's limits, Caracal's short exponent, `docs/design/numbers.md`). At most 24 bytes, of `decimalTextBytes` (32). A program printing a decimal carries the table, most of what it adds; one that doesn't, nothing.
