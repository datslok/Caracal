# Printing decimals, and `//` and `%` on them

Research for the `print-decimals` step (Dec 2 2026): what `print(x)` shows for an `f64`, how other languages print one, how they ship such code without a C library, and how `floor` and `fmod` are built. Earlier notes on the algorithms: [BACKEND_WINDOWS.md](BACKEND_WINDOWS.md), "Printing numbers without libc"; on decimals' `//` and `%`: [LOWERING.md](LOWERING.md), section 3.

## 1. What other languages print

Measured on Python 3.13, Node, Rust 1.99 and Java 17; Go, Julia, Swift and Zig read from their printing source (links below). `x` means the same as Python.

| value | Python | JavaScript | Rust `{:?}` | Rust `{}` | Java | Go | Julia | Swift | Zig `{}` |
|---|---|---|---|---|---|---|---|---|---|
| 1.0 | 1.0 | 1 | 1.0 | 1 | 1.0 | 1 | 1.0 | 1.0 | 1 |
| 0.1 | 0.1 | x | x | x | x | x | x | x | x |
| 1e15 | 1000000000000000.0 | 1000000000000000 | 1000000000000000.0 | 1000000000000000 | 1.0E15 | 1e+15 | 1.0e15 | 1000000000000000.0 | 1000000000000000 |
| 1e16 | 1e+16 | 10000000000000000 | 1e16 | 10000000000000000 | 1.0E16 | 1e+16 | 1.0e16 | 1e+16 | 10000000000000000 |
| 1e21 | 1e+21 | 1e+21 | 1e21 | all digits | 1.0E21 | 1e+21 | 1.0e21 | 1e+21 | all digits |
| 1.5e300 | 1.5e+300 | 1.5e+300 | 1.5e300 | 301 digits | 1.5E300 | 1.5e+300 | 1.5e300 | 1.5e+300 | 301 digits |
| 1e-4 | 0.0001 | 0.0001 | 0.0001 | 0.0001 | 1.0E-4 | 0.0001 | 0.0001 | 0.0001 | 0.0001 |
| 1e-5 | 1e-05 | 0.00001 | 1e-5 | 0.00001 | 1.0E-5 | 1e-05 | 1.0e-5 | 1e-05 | 0.00001 |
| 1e-7 | 1e-07 | 1e-7 | 1e-7 | 0.0000001 | 1.0E-7 | 1e-07 | 1.0e-7 | 1e-07 | 0.0000001 |
| -0.0 | -0.0 | 0 | -0.0 | -0 | -0.0 | -0 | -0.0 | -0.0 | -0 |
| inf | inf | Infinity | inf | inf | Infinity | +Inf | Inf | inf | inf |
| nan | nan | NaN | NaN | NaN | NaN | NaN | NaN | nan | nan |
| 0.1+0.2 | 0.30000000000000004 | x | x | x | x | x | x | x | x |

- **All print the shortest digits that read back to the same number.** Java only from JDK 19.
- **A whole decimal keeps `.0`** in Python, Rust `{:?}`, Java, Julia and Swift; JavaScript, Go, Rust `{}` and Zig drop it.
- **Where exponent form starts:**
  - Python and Rust `{:?}`: below 1e-4, and from 1e16 up. Swift: from 2⁵³ (about 9e15) up. So every whole decimal that is an exact integer still prints in full.
  - Go: from 1e6 up (`1e+06`), and below 1e-4. Julia: from 1e6 up (`1.0e6`, *from memory*), and below 1e-4.
  - JavaScript: from 1e21 up, below 1e-6. Java: outside 1e-3 to 1e7.
  - Rust `{}` and Zig `{}`: never.
- **The exponent's spelling:** C's style `1e+16`, `1e-05` (Python, Go, Swift); a literal you could type back in, `1e16`, `1e-5` (Rust `{:?}`, Zig `{e}`); always a fraction, `1.0e16` (Julia), `1.0E16` (Java).
- **Oddities:** JavaScript prints `-0.0` as `0`; Go prints `+Inf`.

Sources: [Python's floating point tutorial](https://docs.python.org/3/tutorial/floatingpoint.html), [CPython pystrtod.c](https://github.com/python/cpython/blob/main/Python/pystrtod.c) (the 16 cutoff); [ECMAScript Number::toString](https://tc39.es/ecma262/#sec-numeric-types-number-tostring); [Rust float.rs](https://github.com/rust-lang/rust/blob/master/library/core/src/fmt/float.rs); [Java 19 Double.toString](https://docs.oracle.com/en/java/javase/19/docs/api/java.base/java/lang/Double.html#toString(double)); [Go fmt](https://pkg.go.dev/fmt), [Go ftoa.go](https://github.com/golang/go/blob/master/src/internal/strconv/ftoa.go), [Go format.go](https://github.com/golang/go/blob/master/src/fmt/format.go); [Julia shortest.jl](https://github.com/JuliaLang/julia/blob/master/base/ryu/shortest.jl), [Julia Ryu.jl](https://github.com/JuliaLang/julia/blob/master/base/ryu/Ryu.jl); [Swift FloatingPointToString.swift](https://github.com/swiftlang/swift/blob/main/stdlib/public/core/FloatingPointToString.swift); [Zig float.zig](https://github.com/ziglang/zig/blob/master/lib/std/fmt/float.zig), [Zig Writer.zig](https://github.com/ziglang/zig/blob/master/lib/std/Io/Writer.zig).

## 2. How languages ship such code without a C library

- **In the language itself:** Zig's `compiler_rt` holds `floor`, `fmod` and the rest, in Zig ([compiler_rt.zig](https://raw.githubusercontent.com/ziglang/zig/master/lib/compiler_rt.zig)); Rust's `compiler-builtins` is "Rust implementations of compiler-rt and libm" ([repo](https://github.com/rust-lang/compiler-builtins)); Julia has Ryu in Julia ([Ryu.jl](https://sources.debian.org/src/julia/1.5.3%2Bdfsg-3/base/ryu/Ryu.jl)); Nim has Schubfach in its standard library ([docs](https://docs.w3cub.com/nim/schubfach)). Go's runtime and Odin's are in their own language *(from memory)*.
- **In C++, compiled to LLVM bitcode when the compiler is built, then merged into each program:**
  - **Halide:** its runtime is C++ compiled to bitcode, kept in the compiler as byte arrays, read back with `llvm::parseBitcodeFile` and merged with `llvm::Linker::linkModules` ([LLVM_Runtime_Linker.cpp](https://raw.githubusercontent.com/halide/Halide/main/src/LLVM_Runtime_Linker.cpp)).
  - **ISPC:** `builtins-c-cpu.cpp` "is compiled with clang to generate LLVM bitcode", turned into C++ arrays by a script, embedded in the binary ([builtins-c-cpu.cpp](https://sources.debian.org/src/ispc/1.28.2-1/builtins/builtins-c-cpu.cpp), [TargetRedesign.md](https://sources.debian.org/src/ispc/1.26.0-1/docs/design/TargetRedesign.md)).
  - **Pony:** `--runtimebc` links its runtime as bitcode, opt-in, slower to optimise ([build guide](https://www.ponylang.io/contribute/compiler/building-ponyc-from-source/)).
  - **The catch:** the bitcode must come from a clang of the same LLVM version as the compiler ([inline your runtime](https://willmcpherson2.substack.com/p/inline-your-runtime)). MSYS2's clang 23.1.3 is built from the same LLVM Caracal uses.
- **In C, as an ordinary library:** Swift's `SwiftDtoa.cpp`, a modified Grisu2 ([source](https://sources.debian.org/src/swiftlang/6.2.3-1/swift/stdlib/public/runtime/SwiftDtoa.cpp)), linked as a normal library *(from memory)*.
- **Caracal today:** its runtime (printing an i64, run-time errors) is LLVM code written through LLVM's `IRBuilder`, in `src/lower/runtime.cpp`. Fine for 50 lines; a shortest-digits printer with a 617-row table is several hundred.

## 3. Which shortest-digits method

| Method | Table | Code | Proof |
|---|---|---|---|
| **Schubfach** (Giulietti) | 617 entries of 126 bits, about 9.9 KB | about 200 lines in C++ ([vitaut/schubfach](https://github.com/vitaut/schubfach), [post](https://vitaut.net/posts/2025/smallest-dtoa/)) | Paper; Java's `Double.toString` since JDK 19 ([DoubleToDecimal.java](https://raw.githubusercontent.com/openjdk/jdk/master/src/java.base/share/classes/jdk/internal/math/DoubleToDecimal.java)) |
| **Dragonbox** (Jeon) | 9,904 B full; 584 B compact, about 20% slower | Larger, heavily templated *(from memory)* | Paper, verification programs ([repo](https://github.com/jk-jeon/dragonbox)) |
| **Ryu** (Adams) | 10,688 B full; 816 B small | Medium | PLDI 2018 paper ([repo](https://github.com/ulfjack/ryu)) |
| **Żmij** (Zverovich, Dec 2025) | From Schubfach and yy | Small | "Formally verified in Lean" (its own claim); about 2x Schubfach; used by serde_json, Zig, Odin ([repo](https://github.com/vitaut/zmij), [post](https://vitaut.net/posts/2025/faster-dtoa/)) |

- **Each needs a 64×64 → 128-bit multiply,** high half only: `mul i128` in LLVM, `unsigned __int128` in C++.
- **Newer, unproven:** xjb (preprint, [preprints.org](https://www.preprints.org/manuscript/202511.1698/v2)), Tejú Jaguá (paper still to come, [repo](https://github.com/cassioneri/teju_jagua)).
- **A warning:** a 2026 survey found "none of the implementations we surveyed consistently produced the shortest possible strings", some up to 30% longer ([arXiv 2603.06581](https://arxiv.org/abs/2603.06581)). Ours needs testing against a trusted printer.
- **Testing:** f32 can be checked on every value (Swift's test: about an hour for 2³¹, [PrintFloat.swift.gyb](https://sources.debian.org/src/swiftlang/6.1.3-1/swift/test/stdlib/PrintFloat.swift.gyb)); f64 only by the proof plus edge cases and millions of random values against C++'s `std::to_chars`.

## 4. `floor` and `fmod` without a C library

Measured with MSYS2's `llc` 23.1.3, `-mtriple=x86_64-unknown-linux-gnu`:

| LLVM | plain x86-64 (LLVM's default) | x86-64-v2 (has SSE4.1) |
|---|---|---|
| `llvm.floor.f64` | call to `floor` | `roundsd`, inline |
| `llvm.trunc.f64` | call to `trunc` | `roundsd`, inline |
| `frem double` | call to `fmod` | call to `fmod` |

- **`fmod` is ours whatever the CPU.** LLVM libc's version is exact, on integers: shift the dividend's significand, take the remainder by the divisor's, repeat, then restore the sign ([FMod.h](https://github.com/llvm/llvm-project/blob/main/libc/src/__support/FPUtil/generic/FMod.h)). musl's is the same idea, bit by bit *(from memory)*.
- **`floor` is ours only on plain x86-64.** musl's, as Zig ported it: exponent ≥ 52 means already whole; below 1 gives 0 or -1 by the sign; otherwise add and subtract 2⁵² and correct by one. Exact ([floor.zig](https://raw.githubusercontent.com/ziglang/zig/master/lib/compiler_rt/floor.zig)).

## 5. Decisions for the user

**A. The printed form** (one at a time): whole decimals with or without `.0`; where exponent form starts; how the exponent is written; how `inf` and `nan` are spelled.

**B. How the runtime is written.**
- **B1, LLVM code through `IRBuilder`, as now:** nothing new in the build; but a 200-line algorithm becomes several hundred lines of builder calls, hard to read and to check against the paper.
- **B2, C++ compiled to bitcode by MSYS2's clang when Caracal is built, merged into each program** (Halide, ISPC): the runtime reads like the paper and tests as plain C++; LLVM still inlines and optimises it with the program. Needs clang at build time (part of LLVM, but rule 12 asks for the user's go), and the bitcode tied to one LLVM version.
- Later, either moves into Caracal itself once it can express it (Zig's, Rust's and Julia's way).

**C. Which method:** Schubfach (smallest proven, Java's), Dragonbox (proven, more code), Żmij (fastest, newest, its proof unchecked).

**D. `floor`:** our own (works on every x86-64), or require x86-64-v2 (SSE4.1, CPUs since about 2008 *(from memory)*), which also speeds up `round` and `trunc`.
