# The runtime

Covers: `src/runtime/`, `tests/runtime_test.cpp`, `tools/embed_bytes.py`, `tools/test_embed_bytes.py`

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
| `bitcode.h` | The compiler's side: the embedded bitcode, read by `src/lower/runtime.cpp` |
