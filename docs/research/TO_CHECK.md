# Still to check: claims made from memory

Claims the docs make from memory, each marked *(from memory)* where it's used, waiting for a source. Once checked, a claim moves to [FACT_CHECK.md](FACT_CHECK.md) with its verdict and source, and its mark goes.

A claim without a date was written on Dec 1 2026.

Those the other research files make: [TO_CHECK_RESEARCH.md](TO_CHECK_RESEARCH.md).

### In the design docs

| Claim | Where it's used |
|---|---|
| Swift uses `weak` for back-links in reference-counted loops | memory.md, cycles in `shared` |
| Handmade Hero made hot reloading famous in C | building.md, hot reloading |
| 3Blue1Brown makes his videos with Manim, his own Python library (Dec 8 2026) | plotting.md, explaining animations |
| C# writes "from the end" as `^1` | intervals.md, why `last` |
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
| Linux exit codes are 0 to 255; a Windows process ended by an unhandled exception exits with its code (Dec 2 2026) | errors.md, exit code 101; LOWERING.md |
| x86-64-v2's extras (SSE4.1, SSE4.2, POPCNT) are in PCs from about 2008 on (Dec 2 2026) | building.md, x86-64-v2 by default; PRINT_DECIMALS.md, decision D |
| LLVM drops a comparison it can prove, so `c.radius = abs(x)` needs no `check` test (Dec 11 2026) | checks.md, a change checked again |
| Windows and Linux back a page with memory only when it's first written, so a doubled list's unused room costs little real memory (Dec 11 2026) | lists.md, growth ×2 |
| Modern CPUs absorb most vector loads that cross a cache line, at a small cost (Dec 11 2026) | lists.md, 64-byte alignment |
| A small block from a good allocator costs about 10–50 ns made and freed; `std::string` keeps short text inside, about 15–22 characters; LLVM, Boost, Abseil and folly have short-list types (Dec 12 2026) | lists.md, every list a block |
| Rust settles `vec![]` at once: pushing `0` then `0.5` is an error (Dec 12 2026) | lists.md, a written number waits |
| A memory system call costs about 1–2 µs; a fresh page's first write faults and is zeroed, about 0.5–1 µs a page; copying 1 MB takes about 50 µs (Dec 12 2026) | heap.md, freed blocks kept for reuse |
| Swift and C++ want an empty generic struct's type written, `Stack<Int>()`; Rust takes a struct of one's own, `Stack::new()`, from a later use, as it does `Vec::new()` (Dec 14 2026) | STRUCT_BLANKS.md, `Stack()`; struct-lists.md, an empty struct waits |
| In Rust, `fn(&Vec<i64>) -> &Vec<i64>` and `fn(&Vec<i64>) -> Vec<i64>` are two types, and a function of one does not fit the other (Dec 15 2026) | RETURNED_LISTS.md, in a function's type |
| Go's `-trimpath` and Rust's path remapping name sources relative to the project | errors.md, a source file's name |
| Python's traceback names the top level `in <module>` | errors.md, the script's lines in a stack |
| Go and Rust allow a `const` inside a function (Dec 4 2026) | design/consts.md, a function's own consts |
| Python unpacks `(a, b) = t` and `a, b = t` alike; Rust's `let (a, b) = t` and Swift's `let (a, b) = t` need the brackets; MSYS2's `nice -n 10` maps to Windows' below-normal class (measured, its mapping table unread) (Dec 6 2026, from memory) | tuples.md, unpacking's names; hooks.md, low priority |
| Swift converts a named tuple to an unnamed type and back, `let t: (Int, Int) = (x: 1, y: 2)` (Dec 6 2026) | tuples.md, names part of the type |
| Swift, Rust and C++ want every return of an inferred function alike or its type written, none joining tuple names across returns; Rust shortens long types in messages as `Cons<Cons<…>>` (Dec 6 2026, from memory) | tuples.md, returned names join; functions.md, types cut past 3 |
| Rust's help for `fn f() -> _` suggests the type the body gives (Dec 6 2026, from memory) | functions.md, the recursion help's return type |
| Elixir's `@behaviour` line is checked by its compiler; Java, TypeScript and PHP write `implements`; Swift's protocols ask for properties and its calculated ones look stored; Rust's and Go's interfaces ask for no fields (Dec 8 2026, from memory) | interfaces.md, fitting one |
| MATLAB writes `end` for the last position, as Julia does; in C++ `end` is one past the last (Dec 8 2026, from memory) | intervals.md, why `last` |
| Hylo's `let row = grid[1]` looks and its `inout` changes the element in place; Julia's `f(p::Pair)` takes a `Pair` of any types, and its `+(a::P{T}, b::P{T}) where T` names `T` only at the end (Dec 9 2026, from memory) | memory.md, looks; structs.md |
| Rust lets a method of a generic type have a `where` of its own (Dec 9 2026, from memory) | structs.md |
| numpy gives `inf` for `5.0 // 0.0` and `nan` for `5.0 % 0.0` (Dec 15 2026) | numbers.md, dividing by zero |
| Rust writes a function type changing its input `fn(&mut Vec<f64>) -> i64`; how Mojo writes `mut` inside a `def(...)` type was not found (Dec 17 2026, from memory) | FUNCTION_VALUES.md, function-values.md |
| Zig grows a list with `std.ArrayList`, a slice `[]T` never growing; Rust's `&mut [T]` can't `push` while `&mut Vec<T>` can, inferred from the docs, not run (Dec 17 2026, from memory) | RANGES.md, a window given to a function that grows; intervals.md |
| numpy's `part = u[1:4]` and Go's `part := u[1:4]` change `u` through `part` with no word saying so; Rust needs `&mut u[1..4]` (Dec 17 2026, from memory) | intervals.md, a named window changes its list only with `mut` |
| Swift's `a[1...3] = [7]` replaces the range and may change the length, as Python's; Fortran's `u(2:4) = [7, 8, 9]` needs conformable shapes (Dec 17 2026, from memory; Swift's pages did not load) | RANGES.md, writing a whole list into a slice |
| Rust's `if c { &mut u[0..2] } else { &mut v[..] }` is a `&mut [i32]`, `copy_from_slice` panicking at another length; numpy's `part[:] = ...` overwrites either side; Swift's `ArraySlice` copies on write (Dec 17 2026, from memory) | LOOKS.md, a window or a whole list picked by an `if`; intervals.md |
| Rust writes a live name's value `&mut grid[0]` beside its type `&mut`; C++ says it by the type alone, `std::vector<int>& row = grid[0]` (Dec 23 2026) | LOOKS.md, a live name with its type written |
| A name that only reads, its type written: Rust's `let row: &Vec<i64> = &grid[0]`, C++'s `const auto&` or `const std::vector<int>&` (Dec 23 2026, from memory) | LOOKS.md, a live name with its type written |
| numpy's `u[0:2], u[2:4] = u[2:4], u[0:2]` gives `[3, 4, 3, 4, 5, 6]`, its slices being views (Dec 19 2026, from memory) | TUPLES.md, slices trading places |
| Equivalence-class testing tries one case for each group the tester calls alike (Dec 18 2026, from memory) | COMBINATION_GROWTH.md, grouping by what the checker sees |
| Rust, Clang and Go tell an undefined name at every use (Dec 20 2026, from memory) | syntax.md, a misspelled name is told at every use |
| Maths calls a grid's rows and planes slices, one index held still (Dec 22 2026, from memory) | given-back-to-change.md, the word `slice` |
| C#'s `Span<T>`, numpy's and Julia's "view" (`view(u, 2:4)`) name a part of an array that shares its numbers (Dec 22 2026, from memory) | RETURNED_LISTS.md, what a piece of a list is called |
| XPath's types mark none or more with `*` and at least one with `+` (Dec 31 2026, from memory) | ONE_OR_A_LIST.md, the spelling `T*` |
| Manim's background is black when none is said (Dec 31 2026, from memory); Makie's white is from a summary, not its own docs | PLOTS.md, the background when none is said |
