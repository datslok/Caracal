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
| Swift and C++ want an empty generic struct's type written, `Stack<Int>()`; Rust takes a struct of one's own, `Stack::new()`, from a later use, as it does `Vec::new()` (Dec 14 2026) | STRUCT_BLANKS.md, `Stack()`; struct-lists.md, an empty struct waits |
| In Rust, `fn(&Vec<i64>) -> &Vec<i64>` and `fn(&Vec<i64>) -> Vec<i64>` are two types, and a function of one does not fit the other (Dec 15 2026) | RETURNED_LISTS.md, in a function's type |
