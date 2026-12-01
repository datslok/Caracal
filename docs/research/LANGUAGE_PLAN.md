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

- **Views that outlive a call:** decided Dec 1 2026, a slice is a window lasting until its last use (`building.md`); returning one is still open
- **Copying big values:** decided Dec 1 2026, `.copy()` required, else an error (`building.md`)
- **Marking functions that can fail:** decided Dec 1 2026, `raises` on public functions, a warning if missing (`errors.md`)
- **Negative slice ends:** decided Dec 1 2026, none; `end` instead (`syntax.md`)
- **Generic code checked only where used:** decided Dec 1 2026, public functions in projects say what they accept, a warning if not (`syntax.md`); compile time per copy stays for the build plan
- **Fusion without dots:** decided Dec 1 2026, per element only for one-number parameters, right side before the line, only pure maths fused (`arrays.md`)
- **Reflection while running:** decided Dec 1 2026, compile time only, kept (`structs.md`)
- **Integer `/`:** decided Dec 1 2026, kept: always real division (`numbers.md`)
- **Integer overflow:** decided Dec 1 2026, stops the program; wrapping only when asked (`numbers.md`)
- **Cycles in `shared`:** decided Dec 1 2026, `weak` back-links, a compiler warning, a leak report in test builds (`building.md`)
- **Two `mut` borrows in one call:** decided Dec 1 2026, a `mut` argument can't also arrive through another parameter (`syntax.md`)
- **Hot reloading:** decided Dec 1 2026, a goal for a later phase (`building.md`)
- **For the build plan:** the REPL on the compiler's own JIT from the start; libraries shipped compiled; a fast linker and LLVM at `-O0` before our own back end

## Build plan

Written once the comparisons are in: the phases on `ROADMAP.md`, each with what it builds and what it costs.
