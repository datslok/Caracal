# Fact check: claims the design docs made from memory

Checked Dec 1 2026 against primary sources (language docs, specs, PEPs, release notes, papers). Each claim was written into the design docs from memory; this file holds its verdict, what's actually true, and the source. Of 35: 21 hold, 12 hold only in part, 2 were wrong. The two wrong ones never reached a design file, so no decision rested on them.

Verdicts: **holds**; **partly** (the main point stands, a detail was off); **wrong**.

## Memory, back ends and the GPU

| Claim | Verdict | What's true | Source |
|---|---|---|---|
| Swift and Hylo borrow only for a call, with no stored references and no lifetime annotations | partly | Hylo: no stored references and no lifetime annotations, but its borrows also come as *projections* (from subscripts and bindings) that last until their last use. Swift worked this way, but is now adding stored borrowed views: `~Escapable` types (SE-0446, accepted Oct 2024) and `Span` (SE-0456), with `@lifetime` annotations experimental since Swift 6.2 | [Swift forums: lifetime dependencies in 6.2](https://forums.swift.org/t/experimental-support-for-lifetime-dependencies-in-swift-6-2-and-beyond/78638); [Hylo: bindings](https://docs.hylo-lang.org/language-tour/bindings); [hylo-lang.org](https://hylo-lang.org/) |
| LLVM has a SPIR-V back end usable for Vulkan compute | partly | An official LLVM target since LLVM 20 (2025), mature for OpenCL and SYCL; Vulkan output exists (`vulkan1.2`, `vulkan1.3` environments) but is still being built | [LLVM 20 release notes](https://releases.llvm.org/20.1.0/docs/ReleaseNotes.html); [LLVM: SPIR-V usage](https://llvm.org/docs/SPIRVUsage.html) |
| Jai and Zig have their own back ends for fast debug builds | holds | Zig 0.15: its own x86_64 back end is the default for Debug builds (not on Windows, NetBSD or OpenBSD yet), about 5× faster to compile; release builds use LLVM. Jai: its own unoptimised x64 back end next to LLVM (community docs; Jai has no public official docs) | [Zig 0.15.1 release notes](https://ziglang.org/download/0.15.1/release-notes.html); [Jai community wiki](https://github.com/Jai-Community/Jai-Community-Library/wiki/Overview) |
| Go makes Linux system calls directly, without libc | holds | On Linux, Go's runtime issues the `SYSCALL` instruction itself. Linux is the exception: on macOS and iOS Go goes through `libSystem` since Go 1.11 | [Go source: asm_linux_amd64.s](https://go.dev/src/internal/runtime/syscall/linux/asm_linux_amd64.s); [Go 1.11 notes](https://go.dev/doc/go1.11) |
| Unity's GC stutters; engines moved towards ECS (Unity DOTS, Unreal Mass) | partly | The GC part holds: Unity documents stop-the-world GC spikes of up to hundreds of milliseconds (incremental GC spreads them out). But both engines *added* ECS frameworks next to their object models; neither replaced them | [Unity: incremental GC](https://docs.unity.com/en-us/engine/current/manual/analysis/performance-memory/managed-memory/incremental-garbage-collection); [Unity DOTS](https://unity.com/dots); [Unreal: Mass Entity](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-mass-entity-in-unreal-engine) |
| Julia, Mojo and Slang run one source on CPU and GPU | partly | Julia does it through a package (KernelAbstractions.jl), not the core language. Mojo puts host and device code in one file, compiled to one MLIR module (source seen only in summary). Slang is a GPU language whose CPU output is "preliminary" | [KernelAbstractions.jl](https://juliagpu.github.io/KernelAbstractions.jl/stable/); [Slang: CPU target](https://github.com/shader-slang/slang/blob/master/docs/cpu-target.md); [Mojo GPU fundamentals](https://docs.modular.com/mojo/manual/gpu/fundamentals) |
| Zig, Jai and C++26 reflect on struct fields while compiling; Python and Java while running | partly | Zig (`@typeInfo`) and C++26 (P2996, voted in June 2025) reflect while compiling. Jai does both: it also keeps a type-info table in the running program. Python and Java: while running | [Herb Sutter: Sofia trip report](https://herbsutter.com/2025/06/); [Zig metaprogramming](https://www.openmymind.net/Basic-MetaProgramming-in-Zig/) (secondary) |
| Julia's "time to first plot" was slow because it compiled plotting code on first use | holds | Before Julia 1.9, package caches didn't keep machine code, so it was regenerated every session. Julia 1.9 (2023) caches it: GLMakie's first plot went from 64.6 s to 1.7 s | [Julia 1.9 highlights](https://julialang.org/blog/2023/04/julia-1.9-highlights/) |
| LLVM ships a CMake package for projects using it, found with `find_package(LLVM)` (checked Dec 1 2026) | holds | `find_package(LLVM REQUIRED CONFIG)` reads `lib/cmake/llvm/LLVMConfig.cmake`, which sets `LLVM_INCLUDE_DIRS` and `LLVM_DEFINITIONS`; `llvm_map_components_to_libnames` names the libraries. Only present when LLVM itself was built with CMake. `llvm-config` still exists and isn't deprecated | [LLVM: CMake, embedding LLVM](https://llvm.org/docs/CMake.html); [llvm-config](https://llvm.org/docs/CommandGuide/llvm-config.html) |
| Julia fuses dotted array expressions into one loop | holds | Guaranteed by the syntax, not left to the optimiser; fusion stops at any undotted call | [Julia manual: dot syntax](https://docs.julialang.org/en/v1/manual/functions/#man-vectorized) |

## Syntax

| Claim | Verdict | What's true | Source |
|---|---|---|---|
| Mojo first aimed at Python compatibility, then stopped promising it | partly | It launched as a planned Python superset; Modular stopped promising that soon, but keeps it as a long-term aim (Lattner, Nov 2025) | [Modular forum: Mojo as a superset](https://forum.modular.com/t/mojo-as-a-python-superset/2490); [Mojo vision](https://mojolang.org/docs/vision) |
| Mojo had both `let` and `var`, then dropped `let` | holds | `let` became an error in v24.2 and was removed in v24.4 (June 2024) | [Mojo v24.4 notes](https://mojolang.org/releases/v0.24.4/) |
| Odin and Jai read `:=` as `name : type = value` with the type left out | holds | Odin's overview says so outright; Jai from community docs | [Odin overview](https://odin-lang.org/docs/overview/); [Jai primer](https://github.com/BSVino/JaiPrimer/blob/master/JaiPrimer.md) |
| ALGOL and Pascal took `:=` from maths' ≔ | **wrong** | ALGOL 58 brought in `:=` as a typeable stand-in for a left arrow ←, assignment; Pascal made it popular. No source links it to ≔ | [ALGOL 58](https://en.wikipedia.org/wiki/ALGOL_58); [Assignment (computer science)](https://en.wikipedia.org/wiki/Assignment_(computer_science)) |
| Nim makes tabs a compile error | holds | "Indentation consists only of spaces; tabulators are not allowed." | [Nim manual](https://nim-lang.org/docs/manual.html) |
| Lean writes "x of type ℝ" as `(x : ℝ)` | holds | `(x : T)` is Lean's binder; ℝ comes from Mathlib | [Theorem Proving in Lean 4](https://lean-lang.org/theorem_proving_in_lean4/dependent_type_theory.html) |
| Swift checks a variable is set on every path before use | holds | Definite initialisation, checked when compiling | [Swift book: The Basics](https://raw.githubusercontent.com/swiftlang/swift-book/main/TSPL.docc/LanguageGuide/TheBasics.md) |
| Go and Odin make a folder one module, its files seeing each other without imports | partly | Both call it a *package* (Go's "module" is a bigger unit). Odin's package is a folder; Go's spec only says a compiler "may require" one folder (the `go` tool does). Imports of other packages are still per file | [Go spec](https://go.dev/ref/spec); [Odin overview](https://odin-lang.org/docs/overview/) |
| Python's style guide discourages `from x import *` | holds | PEP 8: "Wildcard imports should be avoided", with one exception: republishing an internal module as a public API | [PEP 8](https://peps.python.org/pep-0008/) |
| Zig has `test "name"` blocks that `zig test` finds and normal builds leave out | holds | The name is optional | [Zig documentation](https://ziglang.org/documentation/master/) |

## Types and generics

| Claim | Verdict | What's true | Source |
|---|---|---|---|
| Go's `1 / 120` between untyped integer constants is 0 | holds | Integer division; `1 / 120.0` would be a float | [Go spec: constant expressions](https://go.dev/ref/spec#Constant_expressions) |
| Go's struct embedding lends fields and methods | holds | The spec calls them "promoted" | [Go spec: struct types](https://go.dev/ref/spec#Struct_types) |
| Swift and Kotlin make methods overridable only when marked | partly | Kotlin: only when `open`. Swift: overridable by default inside its module unless `final`; from other modules only when `open` | [Kotlin: inheritance](https://kotlinlang.org/docs/inheritance.html); [Swift book: access control](https://github.com/swiftlang/swift-book) |
| Rust's `as`, Kotlin's and TypeScript's `as` for conversion | partly | Only Rust's `as` converts values. Kotlin's is a checked cast that throws if it fails; TypeScript's is a compile-time assertion, erased with no check | [Rust reference: casts](https://doc.rust-lang.org/reference/expressions/operator-expr.html#type-cast-expressions); [Kotlin: casts](https://kotlinlang.org/docs/typecasts.html); [TypeScript: everyday types](https://www.typescriptlang.org/docs/handbook/2/everyday-types.html) |
| Julia and C++ `auto` parameters make a specialised copy per argument type | partly | C++20: `f(auto)` is a template, one copy per argument type. Julia: one per combination of concrete types, except it avoids specialising on `Type`, `Function` and `Vararg` arguments that are only passed on | [cppreference: function template](https://en.cppreference.com/w/cpp/language/function_template); [Julia performance tips](https://docs.julialang.org/en/v1/manual/performance-tips/) |
| Python 3.12 writes generics as `def max[T](a: T, b: T)` | holds | PEP 695 | [PEP 695](https://peps.python.org/pep-0695/) |
| Python 3.12, Rust and Swift write a condition on a blank as `T: Bound`; Rust and Swift also have `where` | holds | Python has no `where` | [PEP 695](https://peps.python.org/pep-0695/); [Rust reference: trait bounds](https://doc.rust-lang.org/reference/trait-bounds.html) |
| C++, Java and Swift hide fields with a `private` keyword | partly | All three have `private`, but its reach differs: the class in C++ and Java; the declaration and its extensions in the same file in Swift | [cppreference: access](https://en.cppreference.com/w/cpp/language/access); [Java tutorial](https://docs.oracle.com/javase/tutorial/java/javaOO/accesscontrol.html) |
| Swift's tuples may name their parts | holds | `(x: Int, y: Int)`; the names are part of the type | [Swift book](https://github.com/swiftlang/swift-book) |

## Names, numbers and units

| Claim | Verdict | What's true | Source |
|---|---|---|---|
| F# has units of measure built in, written `2.0<m>`, gone after checking | holds | Erased when compiled, so they cost nothing while running | [Microsoft: units of measure](https://learn.microsoft.com/en-us/dotnet/fsharp/language-reference/units-of-measure) |
| A Mars probe was lost to a feet and metres mix-up | partly | Mars Climate Orbiter, lost Sep 23 1999: one team's software gave thruster impulse in pound-force seconds, the other read it as newton-seconds (a factor 4.45) | [NASA mishap report](https://llis.nasa.gov/llis_lib/pdf/1009464main1_0641-mr.pdf); [JPL press release](https://www.jpl.nasa.gov/news/mars-climate-orbiter-team-finds-likely-cause-of-loss/) |
| Julia and Python 3 allow Greek letters in names; Julia types them with `\theta` and Tab | holds | Python since 3.0 (PEP 3131) | [PEP 3131](https://peps.python.org/pep-3131/); [Julia: variables](https://docs.julialang.org/en/v1/manual/variables/) |
| Julia accepts `≤`, `≠`, `∈`, `√` as operators | holds | `√` is a prefix operator for `sqrt` | [Julia: maths](https://docs.julialang.org/en/v1/base/math/) |
| Python 3's `round` and `math.floor` return whole numbers; C, C++ and Rust cut decimals in a cast | holds | Python's `round` rounds halves to even (`round(0.5) == 0`). Out of range, the cast is undefined behaviour in C and C++; Rust clamps to the largest or smallest value and turns NaN into 0 (since Rust 1.45) | [Python: round](https://docs.python.org/3/library/functions.html#round); [cppreference: conversions](https://en.cppreference.com/w/cpp/language/implicit_conversion); [Rust 1.45](https://blog.rust-lang.org/2020/07/16/Rust-1.45.0/) |
| Swift and Go name constants like variables | holds | Swift: "everything else is lowerCamelCase". Go: `maxLength`, not `MAX_LENGTH` | [Swift API guidelines](https://www.swift.org/documentation/api-design-guidelines/); [Go code review comments](https://go.dev/wiki/CodeReviewComments) |
| Eye-tracking: underscores read faster (Sharif & Maletic 2010); camelCase more accurate for trained programmers (Binkley et al. 2009) | **wrong** | Binkley et al. 2009 was a timed online test, not eye-tracking: camelCase was more accurate for *everyone* (51.5% higher odds of a right answer) but 13.5% slower. Sharif & Maletic 2010 tracked eyes: no difference in accuracy, underscores read faster (4.5 s against 5.4 s). Together: experienced readers barely care; beginners do better with camelCase | [Binkley et al., Empirical Software Engineering 2013](https://www.cs.kent.edu/~jmaletic/cs69995-PC/papers/EMSE12.pdf) (both studies) |

## Still to check

Written from memory on Dec 1 2026, marked *(from memory)* where they're used.

### In the design docs

| Claim | Where it's used |
|---|---|
| Swift uses `weak` for back-links in reference-counted loops | building.md, cycles in `shared` |
| Handmade Hero made hot reloading famous in C | building.md, hot reloading |
| Rust checks overflow only in debug builds and wraps in release; Swift always stops | numbers.md, overflow |
| Overflow checks cost Rust and Swift about 0–5%, more in tight integer loops | numbers.md, overflow |
| C# writes "from the end" as `^1`; Swift and Kotlin have both `..` / `...` and `..<` | syntax.md, ranges and `end` |
| Fortran optimises well because arguments that change never overlap; numpy checks overlap and copies | functions.md, `mut` overlap |
| Swift enforces exclusive access to a changed value; Swift marks a changed argument with `&` at the call | functions.md, DESIGN.md "Still open" |
| Raku writes ranges open at either end as `^..`, `..^` and `^..^` | DESIGN.md "Still open", ranges that leave out their start |
| Windows leaves a process's parent number pointing at a parent that has exited, and reuses process numbers | building.md, Claude's runs carry a name tag |
| Clang's fix-its and Rust's machine-applicable suggestions give exact edits; both have a JSON message form (Dec 2 2026) | errors.md, the compiler's messages |
| Python's style guide (PEP 8) prefers brackets to a backslash for joining lines (Dec 2 2026) | syntax.md, only brackets join lines |
| Julia allows a name to go on after a subscript (`x₁y`) (Dec 2 2026) | names.md, a subscript ends a name |
| Python, Julia and Fortran read `2^3^2` top-down; MATLAB and Excel left to right (Dec 2 2026) | syntax.md, power towers; PRECEDENCE.md |
| ISO's guide for formulas asks for brackets after a solidus (`a/bc`) (Dec 2 2026) | syntax.md, after `/` |
| Python reads `a + b % c`, `not a == b` and `a ** b` as PRECEDENCE.md's Python column says (Dec 2 2026) | PRECEDENCE.md, Python's column |
| Python treats 0, empty and `None` as false in a condition (Dec 2 2026) | CHECKER.md, conditions; syntax.md, a condition is true or false |
| Zig refuses a whole number as a condition (Dec 2 2026) | CHECKER.md, conditions |
| Julia works out a function's return type from its body (Dec 2 2026) | CHECKER.md, return types; functions.md |
| IEEE 754 gives `inf` or `-inf` for a decimal divided by zero, and `nan` for `0.0 / 0.0` (Dec 2 2026) | numbers.md, dividing by zero; LOWERING.md |
| Programs and shells often use exit code 2 for wrong arguments (Dec 2 2026) | errors.md, exit code 101; LOWERING.md |
| C++ lets a function with a deduced return type call itself once a `return` above has settled the type (Dec 2 2026) | DESIGN.md "Still open", a recursive function with no types |
| Go keeps its own address-to-line table in every program; Rust reads the PDB through DbgHelp on Windows (Dec 2 2026) | errors.md, the call stack's own step; LOWERING.md |
| Linux exit codes are 0 to 255; a Windows process ended by an unhandled exception exits with its code (Dec 2 2026) | errors.md, exit code 101; LOWERING.md |
| x86-64-v2's extras (SSE4.1, SSE4.2, POPCNT) are in PCs from about 2008 on (Dec 2 2026) | building.md, x86-64-v2 by default; PRINT_DECIMALS.md, decision D |

### In the other research files

Background only: no decision rests on these.

| Claim | Where it's used |
|---|---|
| Julia's GC is generational and non-moving | COMPARE_JULIA_NIM.md, Julia's memory |
| Nobody in the Julia project claims its GC for frame-timed games | COMPARE_JULIA_NIM.md, Julia's lessons |
| Nim has no official REPL; INim (third party) and the experimental `nim secret` | COMPARE_JULIA_NIM.md, Nim's REPL |
| Every Mojo number type is a `SIMD` vector of width 1 | COMPARE_MOJO_CODON.md, arrays |
| Mojo's GPU code runs on NVIDIA and AMD | COMPARE_MOJO_CODON.md, GPU (twice) |
| Mojo's `owned` argument convention became `var` | COMPARE_MOJO_CODON.md, argument names |
| Odin is used for JangaFX's EmberGen | COMPARE_ODIN_JAI_ZIG.md, Odin |
| Zig's arena is `std.heap.ArenaAllocator`, an ordinary allocator | COMPARE_ODIN_JAI_ZIG.md, Zig's memory |
| Zig loops over a struct's fields while compiling with `@typeInfo` and `inline for` | COMPARE_ODIN_JAI_ZIG.md, Zig's generics |
| Zig's self-hosting work began around 2020 | COMPARE_ODIN_JAI_ZIG.md, Zig's back end and "what it means" |
| Swift has a REPL (`swift repl`, Xcode Playgrounds) and SIMD vector types | COMPARE_SWIFT_RUST.md, Swift |
| Rust has no official REPL; the community's evcxr runs in Jupyter | COMPARE_SWIFT_RUST.md, Rust's REPL |
| Rust's iterators and slices compile down to plain loops | COMPARE_SWIFT_RUST.md, Rust's speed |
| Rust's const generics (`[f32; N]`) came in Rust 1.51, 2021 | COMPARE_SWIFT_RUST.md, Rust's generics |
| Rust's multi-dimensional arrays live in libraries (`ndarray`, `nalgebra`) | COMPARE_SWIFT_RUST.md, Rust's arrays |
| Rust's run-time message is `attempt to divide by zero`; Zig's is `division by zero`, on stderr | LOWERING.md, panics |
| Swift traps on overflow in every build but `-Ounchecked` | LOWERING.md, panics |
| Zig's `for (a..b)` has only the exclusive form | LOWERING.md, a `for` loop's last round |
| Clang at -O0 keeps locals on the stack | LOWERING.md, locals |
| Julia prints 1e6 as `1.0e6` | PRINT_DECIMALS.md, where exponent form starts |
| Go's runtime and Odin's are written in their own language | PRINT_DECIMALS.md, shipping runtime code |
| Swift's `SwiftDtoa.cpp` is linked as an ordinary library, not as bitcode | PRINT_DECIMALS.md, shipping runtime code |
| Dragonbox's code is larger and heavily templated | PRINT_DECIMALS.md, which method |
| musl's `fmod` works bit by bit on the significands | PRINT_DECIMALS.md, `floor` and `fmod` |
| rustc paints errors bold red, warnings bold yellow, its gutter bold blue, `help` bold cyan and suggestions green | architecture/foundations.md, colour (Dec 2 2026) |
| Newer rustc marks added text `+++` and replaced text `~~~` under a suggestion's fixed line | DIAGNOSTICS_FORMS.md, rustc's human form |
| Clang's `-ferror-limit` counts only errors, warnings made errors by `-Werror` included | DIAGNOSTICS_FORMS.md, Clang |
| Zig's build runner receives compile errors over a binary protocol, not JSON | DIAGNOSTICS_FORMS.md, others |
| VS Code's and Windows Terminal's terminals run programs on ConPTY, so standard error looks like a console | DIAGNOSTICS_FORMS.md, colour on Windows |
| Go's build cache is `%LocalAppData%\go-build` on Windows | RUN_COMMAND.md, where the `.exe` goes |
| Go's build cache names entries by SHA-256 | RUN_COMMAND.md, the fingerprint |
| libstdc++'s `file_clock` does not count Windows' FILETIME ticks (its own epoch) | architecture/command-line.md, the cache (the whole seconds were measured) |
| rustc, Go and Zig write `\n` alone on Windows, not `\r\n` | architecture/command-line.md; main's binary mode |
| Cargo replays a cached build's warnings | Open question: warnings on a cache hit |
