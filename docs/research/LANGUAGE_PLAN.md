# Language plan: research

Started Dec 1 2026. How other languages solved the problems Caracal faces, with sources and numbers, and what each finding means for Caracal. Nothing here is checked yet: this file is the list of what to check.

## Facts in the design docs written from memory

Each gets a source, then "holds" or "wrong, and here's what's true".

| Claim | Where it's used | Checked |
|---|---|---|
| Mojo first aimed at Python compatibility, then stopped promising it | Not Python | no |
| Mojo had both `let` and `var`, then dropped `let` | Locals can change | no |
| Swift and Hylo borrow only for a call (no stored references, no lifetime annotations) | Ownership | no |
| LLVM has a SPIR-V back end usable for Vulkan compute | LLVM | no |
| Jai and Zig have their own back ends for fast debug builds | LLVM | no |
| Go makes Linux system calls directly, without libc | Apps on ClowderOS | no |
| Go's `1 / 120` between untyped integer constants is 0 | Numbers | no |
| Odin and Jai read `:=` as `name : type = value` with the type left out | `:=` | no |
| ALGOL and Pascal took `:=` from maths' ≔ | `:=` | no |
| Nim makes tabs a compile error | Indentation | no |
| Julia fuses dotted array expressions into one loop | Arrays | no |
| Julia's "time to first plot" was slow because it compiled plotting code on first use | Prototyping | no |
| Unity's GC stutters; engines moved towards ECS (Unity DOTS, Unreal Mass) | Ownership, structs | no |
| Go's struct embedding lends fields and methods | Structs | no |
| Swift and Kotlin make methods overridable only when marked | (dropped with inheritance) | no |
| Rust's `as`, Kotlin's and TypeScript's `as` for conversion | Numbers | no |
| Julia and C++ `auto` parameters make a specialised copy per argument type | Functions, types optional | no |
| Python 3.12 writes generics as `def max[T](a: T, b: T)` | Generics | no |
| Lean writes "x of type ℝ" as `(x : ℝ)` | Three symbols | no |
| Swift checks a variable is set on every path before use | `:=` in branches | no |
| F# has units of measure built in, written `2.0<m>`, gone after checking | Units of measure | no |
| A Mars probe was lost to a feet and metres mix-up | Units of measure | no |
| Python 3.12, Rust and Swift write a condition on a blank as `T: Bound`; Rust and Swift also have `where` | Generics | no |
| C++, Java and Swift hide fields with a `private` keyword | Private | no |
| Swift's tuples may name their parts | Several return values | no |
| Go and Odin make a folder one module, its files seeing each other without imports | Modules | no |
| Python's style guide discourages `from x import *` | Imports | no |
| Zig has `test "name"` blocks that `zig test` finds and normal builds leave out | Tests | no |
| Julia, Mojo and Slang run one source on CPU and GPU | CPU and GPU | no |
| Zig, Jai and C++26 reflect on struct fields while compiling; Python and Java while running | Reflection | no |
| Julia and Python 3 allow Greek letters in names; Julia types them with `\theta` and Tab | Names | no |
| Julia accepts `≤`, `≠`, `∈`, `√` as operators | Maths symbols | no |
| Python 3's `round` and `math.floor` return whole numbers; C, C++ and Rust cut decimals in a cast | Numbers | no |
| Swift and Go name constants like variables | Names | no |
| Eye-tracking: underscores read faster (Sharif & Maletic 2010); camelCase more accurate for trained programmers (Binkley et al. 2009) | Names | no |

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
