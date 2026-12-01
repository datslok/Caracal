# Language plan: research

Started Dec 1 2026. How other languages solved the problems Caracal faces, with sources and numbers, and what each finding means for Caracal. This file is the list of what to check.

## Facts in the design docs written from memory

Done Dec 1 2026: all 35 checked, in [FACT_CHECK.md](FACT_CHECK.md).

## Languages to compare

For each: what it does about memory, speed, syntax, errors, generics, arrays and the REPL, and what it got wrong by its own users' account.

- **Mojo:** the nearest goal (Python's feel, systems speed, MLIR/LLVM)
- **Julia:** science and arrays, LLVM JIT, multiple dispatch
- **Nim:** Python-like indentation, compiles through C, ARC/ORC memory
- **Swift:** value types, ownership and borrowing, marked errors
- **Odin and Jai:** games-first, `:=`, data-oriented
- **Zig:** no hidden control flow, comptime, freestanding
- **Rust:** ownership done strictly, what makes it hard to write
- **Codon:** a compiled Python subset

## Questions the comparisons raised

Each goes to the user, one at a time, most important first. Evidence in the `COMPARE_*.md` files.

- **Views that outlive a call:** is `interior := u[1 .. -1]` a copy or a window into `u`? Swift and Mojo both started with call-only borrows and added views that last longer; Hylo's last until their last use (`building.md`)
- **Copying big values:** what `b = a` does on a big list; Mojo made it an explicit `.copy()` (`building.md`)
- **Marking functions that can fail:** Nim and Mojo moved from inferred to written `raises`; Zig and Odin refuse unmarked errors (`errors.md`)
- **Negative slice ends** (`u[.. -2]`): Mojo dropped negative indexing for cheap bounds checks and GPU safety (`syntax.md`)
- **Generic code checked only where used:** Nim's next compiler checks it up front; copies per type are Rust's top complaint, compile time (`syntax.md`)
- **Fusion without dots:** a rule for side effects and for functions on both numbers and arrays (`arrays.md`)
- **Reflection while running:** one run-time table may cost less than compile-time copies (`structs.md`)
- **Integer `/`:** Mojo went the other way; kept unless the user reopens it (`numbers.md`)
- **Not yet decided anywhere:** integer overflow, cycles in `shared`, two `mut` borrows in one call, hot reloading
- **For the build plan:** the REPL on the compiler's own JIT from the start; libraries shipped compiled; a fast linker and LLVM at `-O0` before our own back end

## Build plan

Written once the comparisons are in: the phases on `ROADMAP.md`, each with what it builds and what it costs.
