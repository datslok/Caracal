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

## Build plan

Written once the comparisons are in: the phases on `ROADMAP.md`, each with what it builds and what it costs.
