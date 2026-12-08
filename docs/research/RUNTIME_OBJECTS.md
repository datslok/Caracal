# The runtime as machine code made once

Research for phase 3's step "the runtime's large, rarely run pieces as machine code" (ROADMAP.md), decided Dec 3 2026 in `docs/design/building.md` after `stack-measure` found LLVM re-optimising the stack printer's bitcode on every build (17 → 46 ms for `fib.car`). How other languages ship their runtime's machine code, and what lld can take. Checked Dec 3 2026 against docs and source; anything unchecked is marked *(from memory)* or *(unconfirmed)*.

## How others ship it

| Language | When the runtime is compiled | Where it lives |
|---|---|---|
| **Rust** | When the toolchain is released: "binary releases of the standard library", one `rust-std` component a target ([rustup](https://rust-lang.github.io/rustup/cross-compilation.html), [components](https://rust-lang.github.io/rustup/concepts/components.html)); `compiler-builtins` too ([README](https://github.com/rust-lang/compiler-builtins/blob/main/compiler-builtins/README.md)) | `.rlib` files in `<sysroot>/lib/rustlib/<target>/lib`, beside the compiler ([build_sysroot.rs](https://rust.googlesource.com/rust/+/refs/heads/main/compiler/rustc_codegen_cranelift/build_system/build_sysroot.rs)); from source only with the unstable `-Z build-std` |
| **Go** | On first use, then cached, since Go 1.20: "the Go distribution no longer ships them … built as needed and cached in the build cache" ([Go 1.20](https://go.dev/doc/go1.20)) | GOCACHE, `%LocalAppData%\go-build` on Windows *(from memory)* |
| **Zig** | On first use, from source in its `lib/`, as a sub-compilation cached by a hash of target and settings; compiled into the same unit only when the output is one object ([Compilation.zig](https://codeberg.org/ziglang/zig/src/branch/master/src/Compilation.zig), `RtStrat`) | The global cache, `%LocalAppData%\zig` *(from memory)* |
| **Swift** | When the toolchain is built; on Apple's systems shipped with the OS, about 5 MB ([ABI stability](https://www.swift.org/blog/abi-stability-and-more/)). Embedded Swift compiles the library into each program instead, keeping only low-level pieces as "a static library in the toolchain" ([vision](https://github.com/swiftlang/swift-evolution/blob/main/visions/embedded-swift.md)) | The toolchain or the OS |
| **Odin** | With every program: `base:runtime` is always included, its own LLVM module each build ([measured](https://jakubtomsu.github.io/posts/odin_comp_speed)); no cache found *(unconfirmed)* | `.odin` source beside the compiler ([docs](https://pkg.odin-lang.org/base/runtime/)) |
| **Julia** | When built: Base precompiled into `sys.dll`, regenerated from source where none ships ([sysimg](https://docs.julialang.org/en/v1/devdocs/sysimg/)) | Beside the compiler; packages cached per user *(from memory)* |
| **Roc** (its earlier Rust compiler) | When the compiler is built: `builtins-windows-x86_64.obj` and the others embedded with `include_bytes!`, written to a temporary file for the linker ([lib.rs](https://raw.githubusercontent.com/roc-lang/roc/0.0.0-alpha2-rolling/crates/compiler/builtins/bitcode/src/lib.rs)); why: "distributed as a single binary" ([README](https://raw.githubusercontent.com/roc-lang/roc/0.0.0-alpha2-rolling/crates/compiler/builtins/bitcode/README.md)) | Inside the compiler |

- **Go's reasons for dropping shipped archives** ([issue 47257](https://github.com/golang/go/issues/47257)): they were 47% of a 435 MB install, fast to rebuild, and rarely used, since the C compiler's version is in the cache key and shipped files lacked those keys. First build of the standard library "10–20 s" on an old laptop, a comment, not a measurement.
- **What fits Caracal:** none of these runtimes is a few KB of cold code. Ours is, so a size or first-build argument (Go's) doesn't apply; Roc's single file does.

## What lld takes

- **Only files on disk.** `lld::lldMain` and `lld::coff::link` take arguments and output streams ([Driver.h](https://github.com/llvm/llvm-project/blob/main/lld/include/lld/Common/Driver.h)); every input goes through `MemoryBuffer::getFile(path)`; `LinkerDriver::addBuffer` exists but is private ([COFF/Driver.h](https://github.com/llvm/llvm-project/blob/main/lld/COFF/Driver.h)). Embedded bytes must be written out first, as Roc did.
- **A static library brings in only the members used.** Its symbols start lazy; a member loads when a lazy symbol meets an undefined one ([SymbolTable.cpp](https://github.com/llvm/llvm-project/blob/main/lld/COFF/SymbolTable.cpp), [NewLLD](https://lld.llvm.org/NewLLD.html)). One source file a member gives file-sized pieces; lld also drops unreferenced sections unless `/DEBUG`, so `-ffunction-sections` could go finer. `/start-lib … /end-lib` makes plain objects lazy the same way ([Options.td](https://github.com/llvm/llvm-project/blob/main/lld/COFF/Options.td)).
- **Deterministic:** llvm-ar writes zero timestamps and owners by default ([llvm-ar](https://llvm.org/docs/CommandGuide/llvm-ar.html)), llvm-lib always ([LibDriver.cpp](https://github.com/llvm/llvm-project/blob/main/llvm/lib/ToolDrivers/llvm-lib/LibDriver.cpp)); lld's only clock input is the PE time stamp, which `/Brepro`, already set, makes a hash.

## Measured locally (Dec 3 2026)

- **Clang writes no unwind entries for this code by default** (`--target=x86_64-pc-windows-msvc -ffreestanding -fno-exceptions`, the runtime's flags): `stack_print.obj` had no `.pdata` or `.xdata`, so Windows couldn't walk through the printer. `-fasynchronous-unwind-tables` (or `-funwind-tables`) adds both. As bitcode it never mattered: lowering gives every function `uwtable`.
- **Sizes at `-O2`:** `stack_print.obj` 2,452 bytes of code, `stack_table.obj` 145, `print_decimal.obj` 3,374 plus its 9.9 KB table, `remainder.obj` 716.
- **The printer skips frames not in the table,** so its own frames, in an object the table doesn't cover, never print.

## Decimals, sines and powers too (measured Dec 8 2026)

Decided in `docs/design/building.md` from a prototype that moved printing decimals, `sin`, `cos` and decimal powers from bitcode to machine code. Release build, best of 8 builds, `-O2`, on a busy machine (about ±20%); the programs print the same bytes.

| Program | Build before | Build after | Size before | Size, prototype |
|---|---|---|---|---|
| `fib.car` (no decimals) | 37 to 59 ms | 37 ms | 9.2 KB | 9.2 KB |
| `print(x)` in a loop | 119 ms | 32 ms | 21.5 KB | 21.5 KB |
| `sin(x)` in a loop | 171 ms | 32 ms | 36.9 KB | 37.4 KB |
| `x^1.7` in a loop | 114 ms | 32 ms | 28.7 KB | 29.7 KB |
| `print(i, width = 6)` | 64 to 83 ms | 34 ms | 9.7 KB | 26.6 KB |
| `projectile.car` | 182 to 206 ms | 39 ms | 28.7 KB | 46.6 KB |

- **Run time, the two programs run in turn, 12 times each, medians:** sine 652 and 647 ms, powers 248 and 260, printing 295 and 298, tables 289 and 301.
- **LLVM must be told the maths functions are pure** (`memory(none)`, `nounwind`, `willreturn`): without it, `cos(angle)` in a loop was worked out every round, 611 ms against 39; with it, 39 again.
- **`%` and `//` on decimals stay bitcode:** as machine code `x % 6.28` took 353 ms against 252. Small whole-number powers, `fastPower` and comparisons stay too, untried.
- **A section per function** (`-ffunction-sections -fdata-sections`): the sine program 42.5 to 37.4 KB, powers 46.6 to 29.7.
- **An entry per kind of value for `print`'s options:** one function for all of them carried every kind into each program. As built, `print(i, width = 6)` is 11.3 KB, not 26.6, and `projectile.car` 31.7, not 46.6.
- **A version per processor level isn't worth it:** built for x86-64-v3, no program was reliably faster (sine 742 against 752 ms).
