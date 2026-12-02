# The runtime

Covers: `src/runtime/`, `tests/runtime_test.cpp`, `tests/print_decimal_test.cpp`, `tools/embed_bytes.py`, `tools/test_embed_bytes.py`, `tools/generate_powers_of_ten.py`, `tools/test_generate_powers_of_ten.py`

The code Caracal's programs carry beyond their own lines. Its small pieces (printing a whole number, run-time errors) are LLVM code written through `IRBuilder` in `src/lower/runtime.cpp`; its larger pieces are plain C++ in `src/runtime/` (the user's choice, Dec 2 2026, [building.md](../design/building.md)).

## Freestanding C++

- **No C library, no includes:** the files use only the language and GCC's and clang's builtins (`__builtin_bit_cast`, `__builtin_floor`, `unsigned __int128`), so the same text compiles for programs and for the compiler.
- **Each function a program calls is `extern "C"`,** named `caracal…` in camelCase, so lowering finds it by its plain name.

## Two builds of one source

- **By GCC, into the compiler:** the `runtime` library, used by the tests and by the checker when it folds written numbers, so `7.5 % 2.0` worked out while compiling is the bit the program would compute.
- **By clang, into programs:** `src/runtime/CMakeLists.txt` compiles each file to bitcode with MSYS2's clang, which must be the version of the LLVM Caracal links (checked when configuring), joins them with `llvm-link`, and `tools/embed_bytes.py` turns the result into a byte array in the `runtime_bitcode` library. Paths in it are made relative, so no folder of this machine is in the compiler.

## Merging into a program

- **Declared on first use:** lowering calls `Runtime::libraryFunction`, which declares the function by name in the program's module.
- **Merged once, after every body:** `Runtime::mergeLibrary` reads the bitcode back and links it with `LinkOnlyNeeded`, so only the functions called, and those they call, come in; a program that uses none reads nothing. Debug information is dropped.
- **Made the program's own:** each merged function becomes internal, so LLVM may inline it and drops it when unused, and loses clang's `target-cpu` and `target-features`, so the `processor` setting decides its instructions as for the rest of the program.
- **The processor level:** x86-64-v2 by default (`--set processor=x86-64-v3` for newer), so `__builtin_floor` is one `roundsd`; lower levels would need a `floor` of our own, since LLVM would otherwise call the C library's ([building.md](../design/building.md)).

## What it holds

| File | Holds |
|---|---|
| `runtime.h` | The functions programs and the checker call |
| `decimal_bits.h` | An f64's bits: the exponent field, the digits, the sign |
| `remainder.cpp` | `fmod`, exact, on whole numbers; Python's `//` and `%` on decimals (CPython's `float_divmod`) |
| `print_decimal.cpp` | Schubfach's shortest digits, then the printed form; `caracalFormatDecimal` |
| `bitcode.h` | The compiler's side: the embedded bitcode, read by `src/lower/runtime.cpp` |

## Printing a decimal

- **Schubfach's method,** written from Giulietti's paper (figures 7 to 9): the rounding interval of `c 2^q` scaled by `10^-k` with one table entry, the candidates `s` and `s + 1` and, one digit shorter, the multiples of 10 around `s`, then the trailing zeros taken off. Whole numbers below 2^53 skip it (section 8.3).
- **The table:** `tools/generate_powers_of_ten.py` writes its header into the build folder (generated/runtime/powers_of_ten.h) at build time: 617 entries `g = floor(10^e / 2^r) + 1` in 63-bit halves, worked out with Python's exact rationals, and the three multiply-and-shift logarithms, checked for every exponent a double has.
- **Two places it differs from Java's code, and why:**
  - **The multiply is the paper's `r_o'`,** not the exact product: `g` is `10^-k` rounded up, and the proof counts on the lowest bits of `cp low` being dropped. Worked out exactly, an exact boundary looked inexact and was let in (a value near 1.85e17 printed one digit short).
  - **One digit shorter is tried from two digits on,** not three: Java prints at least two digits, Python and C++ the fewest. Only the smallest subnormals are affected: `5e-323`, not `49e-324`.
- **Tested against C++'s `std::to_chars`:** 300,000 random bit patterns, the first 20,000 subnormals, each power of two and its neighbours, the whole numbers to 20,000 and each power of ten's neighbours, a quarter of a second in all. Once, outside the tests: 50 million random bit patterns and 20 million everyday sizes (10^-5 to 10^18), no difference.
- **The form** (`caracalFormatDecimal`): `nan`, `inf`, `-inf`, `0.0`, `-0.0` as words; plain digits while 0.0001 ≤ |x| < 10^16, a whole number keeping `.0`; otherwise `1.5e300`, `1e-5` (Python's limits, Caracal's short exponent, `docs/design/numbers.md`). At most 24 bytes, of `decimalTextBytes` (32). A program printing a decimal grows from 2.5 KB to 16 KB, the table most of it; one that doesn't, not at all.
