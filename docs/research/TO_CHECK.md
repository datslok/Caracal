# Still to check: claims made from memory

Claims the docs make from memory, each marked *(from memory)* where it's used, waiting for a source. Once checked, a claim moves to [FACT_CHECK.md](FACT_CHECK.md) with its verdict and source, and its mark goes.

A claim without a date was written on Dec 1 2026.

### In the design docs

| Claim | Where it's used |
|---|---|
| Swift uses `weak` for back-links in reference-counted loops | memory.md, cycles in `shared` |
| Handmade Hero made hot reloading famous in C | building.md, hot reloading |
| 3Blue1Brown makes his videos with Manim, his own Python library (Dec 8 2026) | plotting.md, explaining animations |
| C# writes "from the end" as `^1` | syntax.md, ranges and `end` |
| Fortran optimises well because arguments that change never overlap; numpy checks overlap and copies | parameters.md, `mut` overlap |
| Swift enforces exclusive access to a changed value; Swift marks a changed argument with `&` at the call | parameters.md, `mut` overlap and the call |
| Windows leaves a process's parent number pointing at a parent that has exited, and reuses process numbers | building.md, Claude's runs carry a name tag |
| Clang's fix-its and Rust's machine-applicable suggestions give exact edits; both have a JSON message form (Dec 2 2026) | errors.md, the compiler's messages |
| Julia allows a name to go on after a subscript (`x₁y`) (Dec 2 2026) | names.md, a subscript ends a name |
| Python, Julia and Fortran read `2^3^2` top-down; MATLAB and Excel left to right (Dec 2 2026) | syntax.md, power towers; PRECEDENCE.md |
| ISO's guide for formulas asks for brackets after a solidus (`a/bc`) (Dec 2 2026) | syntax.md, after `/` |
| Python reads `a + b % c`, `not a == b` and `a ** b` as PRECEDENCE.md's Python column says (Dec 2 2026) | PRECEDENCE.md, Python's column |
| Python treats 0, empty and `None` as false in a condition (Dec 2 2026) | CHECKER.md, conditions; syntax.md, a condition is true or false |
| Zig refuses a whole number as a condition (Dec 2 2026) | CHECKER.md, conditions |
| IEEE 754 gives `inf` or `-inf` for a decimal divided by zero, and `nan` for `0.0 / 0.0` (Dec 2 2026) | numbers.md, dividing by zero; LOWERING.md |
| Clang and GCC warn that a comparison is always true or false because of a type's range (`-Wtautological-constant-out-of-range-compare`, `-Wtype-limits`); Swift refuses a literal that doesn't fit the other side (Dec 3 2026) | comparisons.md; COMPARISONS.md (GCC's `-Wtype-limits` for in-range ends since checked, Dec 4) |
| Rust's Clippy warns on a conversion to the same type, `unnecessary_cast`; rustc doesn't (Dec 4 2026) | numbers.md, `->` to the same type |
| C and Python allow true or false to convert to a number and back; Rust only `bool as i64` (Dec 4 2026) | DESIGN.md "Still open", `->` with true or false |
| Programs and shells often use exit code 2 for wrong arguments (Dec 2 2026) | errors.md, exit code 101; LOWERING.md |
| C++ lets a function with a deduced return type call itself once a `return` above has settled the type (Dec 2 2026) | DESIGN.md "Still open", a recursive function with no types |
| Linux exit codes are 0 to 255; a Windows process ended by an unhandled exception exits with its code (Dec 2 2026) | errors.md, exit code 101; LOWERING.md |
| x86-64-v2's extras (SSE4.1, SSE4.2, POPCNT) are in PCs from about 2008 on (Dec 2 2026) | building.md, x86-64-v2 by default; PRINT_DECIMALS.md, decision D |
| LLVM drops a comparison it can prove, so `c.radius = abs(x)` needs no `check` test (Dec 11 2026) | checks.md, a change checked again |
| Windows and Linux back a page with memory only when it's first written, so a doubled list's unused room costs little real memory (Dec 11 2026) | lists.md, growth ×2 |
| Modern CPUs absorb most vector loads that cross a cache line, at a small cost (Dec 11 2026) | lists.md, 64-byte alignment |
| A small block from a good allocator costs about 10–50 ns made and freed; `std::string` keeps short text inside, about 15–22 characters; LLVM, Boost, Abseil and folly have short-list types (Dec 12 2026) | lists.md, every list a block |
| Rust settles `vec![]` at once: pushing `0` then `0.5` is an error (Dec 12 2026) | lists.md, a written number waits |
| A memory system call costs about 1–2 µs; a fresh page's first write faults and is zeroed, about 0.5–1 µs a page; copying 1 MB takes about 50 µs (Dec 12 2026) | memory.md, three kinds of block |

### In the other research files

Background only: no decision rests on these.

| Claim | Where it's used |
|---|---|
| Julia's GC is generational and non-moving | COMPARE_JULIA_NIM.md, Julia's memory |
| `llvm.experimental.stackmap` acts as a barrier to optimisation at each call site (Dec 3 2026) | CALL_STACK.md, call-site labels |
| C and C++ turn a `float` into a `double` to compare with one; Rust and Swift refuse the mix (Dec 4 2026) | COMPARISONS.md, an f32 against an f64 |
| C#'s `as` sits at the comparisons' level of precedence (Dec 4 2026) | PRECEDENCE.md, where a conversion binds |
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
| rustc paints errors bold red, warnings bold yellow, its gutter bold blue, `help` bold cyan, suggestions green and `note` bold green (Dec 5 2026) | architecture/foundations.md, colour (Dec 2 2026) |
| Newer rustc marks added text `+++` and replaced text `~~~` under a suggestion's fixed line | DIAGNOSTICS_FORMS.md, rustc's human form |
| Clang's `-ferror-limit` counts only errors, warnings made errors by `-Werror` included | DIAGNOSTICS_FORMS.md, Clang |
| Zig's build runner receives compile errors over a binary protocol, not JSON | DIAGNOSTICS_FORMS.md, others |
| VS Code's and Windows Terminal's terminals run programs on ConPTY, so standard error looks like a console | DIAGNOSTICS_FORMS.md, colour on Windows |
| Go's build cache is `%LocalAppData%\go-build` on Windows | RUN_COMMAND.md, where the `.exe` goes |
| Go's build cache names entries by SHA-256 | RUN_COMMAND.md, the fingerprint |
| libstdc++'s `file_clock` does not count Windows' FILETIME ticks (its own epoch) | architecture/command-line.md, the cache (the whole seconds were measured) |
| rustc, Go and Zig write `\n` alone on Windows, not `\r\n` | architecture/command-line.md; main's binary mode |
| Cargo replays a cached build's warnings | Open question: warnings on a cache hit |
| Go's `-trimpath` and Rust's path remapping name sources relative to the project | design/errors.md, a source file's name |
| Python's traceback names the top level `in <module>` | design/errors.md, the script's lines in a stack |
| Go's build cache is `%LocalAppData%\go-build` on Windows (Dec 3 2026) | RUNTIME_OBJECTS.md, how others ship it |
| Zig's global cache is `%LocalAppData%\zig` (Dec 3 2026) | RUNTIME_OBJECTS.md, how others ship it |
| Julia caches compiled packages per user, in `~/.julia/compiled` (Dec 3 2026) | RUNTIME_OBJECTS.md, how others ship it |
| Odin keeps no cache of the runtime between builds (Dec 3 2026, unconfirmed) | RUNTIME_OBJECTS.md, how others ship it |
| Linux's main stack is usually 8 MiB, `ulimit -s` (Dec 3 2026) | STACK_OVERFLOW.md, mechanics |
| .NET ends with `0xC00000FD`; Swift and Odin print nothing of their own on overflow; Python 3.14 checks C recursion by the stack pointer (Dec 3 2026, unconfirmed) | STACK_OVERFLOW.md, how others do it |
| Zig: whether plain `-x` on a `u8` is a compile error (Dec 3 2026, unconfirmed) | NUMBER_TYPES.md, negating an unsigned number |
| C and Go wrap `-x` on an unsigned value silently (Dec 3 2026) | NUMBER_TYPES.md, negating an unsigned number |
| Schubfach's float case needs only 64-bit products, as Java's `FloatToDecimal` multiplies (Dec 3 2026) | NUMBER_TYPES.md, printing an f32; runtime.md, an f32 takes the same steps |
| Rust, Swift, Julia (`0.1f0`) and Java print an f32 0.1 as shortest digits; C's `%g` shows `0.100000001` (Dec 3 2026) | NUMBER_TYPES.md, printing an f32 |
| Go's gc compiler limits integer constants to 512 bits (Dec 3 2026) | NUMBER_TYPES.md, how large a written whole number gets; numbers.md, `wholeNumberBits` |
| Swift, Rust, C++, Python and Julia work out `0.1 + 0.2` step by step in the type, giving `0.30000000000000004` (Dec 3 2026) | NUMBER_TYPES.md, decimals worked out while compiling |
| Figueroa: rounding a `+ - * /` result to 53 bits, then to 24, equals rounding it to 24 once, since 53 ≥ 2·24 + 2 (Dec 3 2026) | src/runtime/remainder.cpp, the f32 forms; BUILDLOG, `decimals-in-their-type` |
| Go and Rust allow a `const` inside a function (Dec 4 2026) | syntax.md, a function's own consts |
| Rust's `const` must write its type; Swift infers a constant's type once (Dec 4 2026) | CONSTANTS.md, untyped constants |
| Zig rounds a `comptime_float` once from its f128 value when it meets an f32, and its error for `300` meeting a `u8`; Odin's constants' precision (Dec 4 2026, unconfirmed) | CONSTANTS.md, untyped constants |
| Rust: a range slices with the same type, decimals have no `Step`; Kotlin: some decimal `contains` deprecated; Julia: the full `Int` range's length, `end` as `lastindex`; Swift: the full `Int` range's `count`; ranges passed in registers; Zig's counter proposal (Dec 4 2026, unconfirmed) | RANGES.md |
| Swift: `UInt8.Stride` is `Int`; Julia: `0x0a:-1:0x00` becomes a range of `Int`, not run (Dec 4 2026, unconfirmed) | RANGES.md, a step's type over unsigned ends |
| Julia lets any empty range through as a slice, ends unchecked (Dec 4 2026) | DESIGN.md, still open: an empty slice's ends |
| Clippy's `reversed_empty_ranges` warns through a named const (`5..N`, `const N: usize = 0`): inferred from its call to the constant evaluator, not run; its default level, deny as `correctness` (Dec 4 2026, unconfirmed) | RANGES.md, the empty warning |
| Zig: a written `3` passed to `anytype` arrives as `comptime_int`, its value part of the copy's key; Go: generic inference falls back to an untyped constant's default type; Julia checks a body only when called; C++ drops top-level `const` from a deduced by-value parameter; Zig's `-freference-trace` default; LLVM MergeFunctions off in Clang's pipeline, on in Swift's; lld's `--icf` default none; Rust share-generics on for debug builds (Dec 5 2026, unconfirmed) | UNTYPED_PARAMETERS.md |
| Rust `{:?}` prints `(1, 2.5)`; Swift prints `(1, 2.5)` and `(x: 1, y: 2)`; Zig's `std.fmt` prints `{ 1, 2.5 }`; a Python namedtuple compares as a plain tuple; Swift's `(a, b) = (b, a)` swaps; Nim's `(a, b) = (b, a)` and `swap`; C++ `std::tie` and no `operator<<` for tuples; Python's nested unpacking; Rust's `recursion_limit` counting instantiation depth and GCC's depth message; Swift running `f((x, x))` without a limit; Julia falling back to dispatch at run time; LLVM's `insertvalue`/`extractvalue` (Dec 5 2026, unconfirmed or from memory) | TUPLES.md |
| Python unpacks `(a, b) = t` and `a, b = t` alike; Rust's `let (a, b) = t` and Swift's `let (a, b) = t` need the brackets; MSYS2's `nice -n 10` maps to Windows' below-normal class (measured, its mapping table unread) (Dec 6 2026, from memory) | tuples.md, unpacking's names; hooks.md, low priority |
| Swift converts a named tuple to an unnamed type and back, `let t: (Int, Int) = (x: 1, y: 2)` (Dec 6 2026) | design/tuples.md, names part of the type |
| Swift, Rust and C++ want every return of an inferred function alike or its type written, none joining tuple names across returns; Rust shortens long types in messages as `Cons<Cons<…>>` (Dec 6 2026, from memory) | design/tuples.md, returned names join; design/functions.md, types cut past 3 |
| Rust's help for `fn f() -> _` suggests the type the body gives (Dec 6 2026, from memory) | design/functions.md, the recursion help's return type |
| Python's `bool` beside `int` and `float`; Zig, Jai, Nim, Go and C++ spell `bool` with lowercase numbers; Python prints `True`, Rust, Swift and Julia `true` (Dec 6 2026, from memory) | BOOLEANS.md |
| C and C++ `round` ties away from zero; ties to even is IEEE 754's default and unbiased; LLVM's `llvm.round`, `llvm.roundeven`, `fptosi` gives poison when out of range, `llvm.fptosi.sat` saturates; Swift's `Int(x)` traps and Zig's `@intFromFloat` is checked; Python's `round(nan)` and `round(inf)` raise; `sqrt(2)` a float in Python and Julia; IEEE's `sqrt(-1)` raises invalid; x86-64-v3 from about 2013; Swift's `clamped(to:)`; Zig's `std.math.powi`; Julia's maths in `Base` (Dec 6 2026, from memory) | MATHS_FUNCTIONS.md |
| Swift's `x.formatted(.number.precision(.fractionLength(2)))`, Apple's page not loading (Dec 8 2026, from memory) | NUMBER_TABLES.md |
| C++20's left-out field is its default, else zero; Julia's `+=` is always `x = x + y`; Go prints `{1 2}`, `%+v` adding names; private fields printed by Rust's `Debug`, Swift and Go; type arguments inferred when building in Rust, Swift and Mojo, written out in Nim; `Self` in Rust, Swift and Mojo; Go's two words an interface item; Jai's `using`; Rust's wrong-type wording; Mojo's order by hand (Dec 8 2026, from memory or unconfirmed) | STRUCTS.md |
| Rust's structs take over what they're built from; Rust forbids `Copy` with `Drop`; `swap_remove` and `mem::take`; Hylo's `a[i]` against `a[j]` and no run-time check; `-ffreestanding` sets `no-builtins` (Dec 8 2026, from memory or unconfirmed) | OWNERSHIP.md |
| Elixir's `@behaviour` line is checked by its compiler; Java, TypeScript and PHP write `implements`; Swift's protocols ask for properties and its calculated ones look stored; Rust's and Go's interfaces ask for no fields (Dec 8 2026, from memory) | design/structs.md, fitting an interface |
| Rust and Go ask for `==` on a `T`; Rust's `T::from(2)` for a written number (Dec 8 2026, from memory) | GENERICS.md |
| MATLAB writes `end` for the last position, as Julia does; in C++ `end` is one past the last (Dec 8 2026, from memory) | design/intervals.md, why `last` |
| Mojo's `Comparable` asks only for `<`, the other three given and replaceable (Dec 8 2026, from a search's summary) | ORDERED.md |
| Go's and Swift's unnamed functions share the variable, Nim's too; Python changes it only with `nonlocal`, its `lambda` one expression; Rust refuses `k = 10.0` while a closure using `k` is still used; captures behind one type need `Box<dyn Fn>` or `std::function` (Dec 8 2026, from memory or unconfirmed) | FUNCTION_VALUES.md |
| Hylo's `let row = grid[1]` looks and its `inout` changes the element in place; Julia's `f(p::Pair)` takes a `Pair` of any types, and its `+(a::P{T}, b::P{T}) where T` names `T` only at the end (Dec 9 2026, from memory) | DESIGN.md, "Still open"; design/structs.md |
| Rust lets a method of a generic type have a `where` of its own (Dec 9 2026, from memory) | design/structs.md |
| C++ writes no promise for a template; each kind is checked where it is used (Dec 9 2026, from memory) | STRUCT_BLANKS.md, `implements` |
| Jai's `using` takes `only`/`except` filters (Dec 9 2026, unverified: no official docs found) | EMBEDDING.md |
| ForwardDiff's dual numbers flow through Julia code that never heard of them; numpy's `__array_ufunc__` signature; Python turns a Fraction into a float through `__float__` in `math.sqrt`; Rust's maths libraries each pick their own trait (num-traits, nalgebra's `RealField`); Swift's `import Foundation` brings C's `sqrt`; an Odin procedure group can't be extended from another package; Odin has no overloaded free functions as Nim's (Dec 11 2026, from memory) | OWN_MATHS_FUNCTIONS.md |
| D's UFCS inside a template looks in the template's module, not the caller's; D's typo wording "no property `fliter`"; Go has no fallback to free functions; Julia's pipe into a many-input function needs an unnamed one; F#'s `|>` puts the value last with curried functions; C++'s P3021 not adopted after R0; Rust calls `Trait::f(x)` fully qualified syntax (Dec 11 2026, from memory) | METHOD_CALL_SYNTAX.md |
| Rust makes a `T` the unit type `()` for a closure giving nothing; Kotlin makes it `Unit`; P0146's Regular Void not adopted; `()` and `Void` fit no numeric trait; LLVM's `{}` has size zero; Kotlin's lambdas are postponed arguments; C#'s lambdas fixed in its second inference phase; Swift solves a call order-free; C++ never deduces a `std::function`'s `T` from a lambda (Dec 11 2026, from memory) | BLANKS_IN_FUNCTION_TYPES.md |
| LISTS.md's claims marked *(from memory)* or *(unconfirmed)*: Mojo's handle size, Odin's 40 B, IRCE at `-O2`, Julia's 64-byte threshold, Windows' 64 KB steps, Python's and Swift's index messages, Rust's `Vec<bool>`, Miri and Valgrind, Julia's `print` (Dec 11 2026) | LISTS.md |
| LEAK_STACKS.md's claims marked *(from memory)* or *(unconfirmed)*: StackDepot, Valgrind, heaptrack and `gflags +ust` keep stacks deduplicated; why a frame-pointer walk fails on Windows x64 (the frame pointer set inside the frame); what Zig's master `SafeAllocator` does (Dec 12 2026) | LEAK_STACKS.md |
| LIST_LOOPS.md's claims marked *(from memory)*: Swift's loop keeping its own copy of the array, Python and Julia visiting appended elements, Nim allowing it and its `items` asserting the length, C++'s `push_back` in a range-for undefined, Rust refusing `v[0] = 1` inside `for x in &v` (Dec 12 2026) | LIST_LOOPS.md |
| LOOKS.md's claims marked *(from memory)*: Rust refusing a plain loop's variable changed without `mut`, and `for p in &mut ps`; Python's loop changing an object's field in the list but not a number (Dec 12 2026) | LOOKS.md |
| LIST_PRINTING.md's claims marked *(from memory)* or read in a summary: Python's `print` keeping a list on one line whatever its length; Node's `breakLength` of 80 (Dec 12 2026) | LIST_PRINTING.md |
| RANDOM_PROGRAMS.md's claim marked *(from memory)*: C-Reduce shrinks a failing program while it still fails (Dec 13 2026) | RANDOM_PROGRAMS.md |
