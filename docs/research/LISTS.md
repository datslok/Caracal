# Building lists: `List[T]`

Research for phase 4's "Lists, windows and `last`" (ROADMAP.md): how others build a growable list. What a list means is mostly decided ([memory](../design/memory.md), [parameters](../design/parameters.md), [intervals](../design/intervals.md), [arrays](../design/arrays.md), [errors](../design/errors.md)). Checked Dec 11 2026 against source and docs; anything unchecked is marked *(from memory)* or *(unconfirmed)*.

## 1. Layout

| Language | The handle | Where length and capacity live | Handle size |
|---|---|---|---|
| **Rust `Vec`** | pointer, capacity, length; "the ABI is not stable", field order not promised ([Vec][rs-vec]) | handle | 24 B |
| **Zig `ArrayList`** | `items` (pointer + length), `capacity`; the allocator passed to each call; the `Managed` kind holding one is deprecated ([array_list.zig][zig-al]) | handle | 24 B |
| **Mojo `List`** | `_storage: Allocation[T]`, "its `Layout` carries the capacity", and `_len` ([list.mojo][mojo-list]) | handle | 24 B *(unconfirmed)* |
| **Odin `[dynamic]T`** | `data`, `len`, `cap`, `allocator` (a procedure and a pointer) ([core.odin][odin-core]) | handle | 40 B *(reasoned)* |
| **Nim `seq`** | `len` and a pointer; the block pointed at starts with `cap` ([seqs_v2.nim][nim-seq]) | length in the handle, capacity in the heap | 16 B |
| **Swift `Array`** | one pointer; "Array storage begins with a Body and ends with a sequence of contiguous Elements", the body holding count and capacity ([ArrayBody.swift][sw-body]) | heap header | 8 B |
| **C++ `std::vector`** | three pointers: begin, end, end of capacity *(from memory)* | handle | 24 B |

- **Swift's one pointer was a goal:** "very important and desirable"; empty arrays share one read-only block ([forum][sw-short]). An empty `Vec` allocates nothing either ([Vec][rs-vec]).
- **No small-buffer optimisation in Rust or Swift.** Rust: "an additional branch on every access", and elements would move with the `Vec` ([Vec][rs-vec]). Swift: subscript should be "a bounds check and a memory dereference and nothing else" ([forum][sw-short]). Mojo's inline-size parameter was closed unmerged in 2025: it "may cause type explosion across APIs" ([PR 2825][mojo-sbo]).
- **Where it pays, a separate type:** LLVM's `SmallVector<T, N>` holds N elements inline, "most useful when on the stack", by default about 64 bytes in all ([Programmer's Manual][llvm-pm]).
- **For Caracal:** a window (`u[1 .. 3]`) is pointer + length, a three-word handle's first two words; a move copies the handle.

## 2. Growth

| Language | Factor | First capacity |
|---|---|---|
| Rust | ×2 (`max(cap * 2, required)`) | 8 if the element is 1 byte, 4 if ≤ 1 KiB, else 1 ([raw_vec][rs-raw]) |
| Swift | ×2 on append; `reserveCapacity` exact ([ArrayShared.swift][sw-grow]) | |
| Mojo | ×2; 0 becomes 1 ([list.mojo][mojo-list]) | 1 |
| libstdc++, libc++ | ×2 ([stl_vector.h][gcc-vec], [vector.h][libcxx-vec]) | |
| MSVC | ×1.5 (`_Oldcapacity + _Oldcapacity / 2`) ([vector][msvc-vec]) | |
| Zig | ×1.5 plus a cache line's worth: `minimum + minimum / 2 + init_capacity` ([array_list.zig][zig-al]) | 64 B / element size, at least 1 |
| Odin | ×2; adding n: `2 * cap + max(8, n)` ([core_builtin.odin][odin-bi]) | 8 |
| Nim | ×2 below 65,536, then ×1.5, "for large arrays * 3/2 is better" ([sysstr.nim][nim-str]) | 4 |
| Julia | `n + 3·n^(7/8) + n/8`: fast while small, about +10% once large ([array.jl][jl-array]) | |
| CPython | about ×1.125, rounded to 4: 0, 4, 8, 16, 24, 32, 40, 52 … ([listobject.c][py-list]) | 4 |

- **Why 2 is criticised:** each new block is bigger than all earlier ones together, so it never fits into memory the list freed; 1.5 can after four growths ([folly][folly]). Rust's minimum: "Tiny Vecs are dumb"; an allocator rounds under 8 bytes up anyway ([raw_vec][rs-raw]).
- **Measured (CPython thread):** over a million appends, wasted slots average about 6% at ×1.125, 25% at ×1.5, 36–48% at ×2; reallocations 86, 29 and 17. `realloc` often grows in place, never above about ×1.62; no speed benchmark of a factor was posted ([discuss.python.org][py-growth]), nor found for a compiled language.
- **Growth is never promised:** Rust "does not guarantee any particular growth strategy", only amortised O(1) `push` ([Vec][rs-vec]).
- **`reserve` is exact, growth geometric** (Mojo), so repeated small growth stays O(1) per element ([list.mojo][mojo-list]).
- **Shrinking:** Rust "will never automatically shrink itself, even if completely empty"; `shrink_to_fit` on request ([Vec][rs-vec]). Swift's non-append resize takes the requested capacity, so it can shrink ([ArrayShared.swift][sw-grow]).

## 3. Memory with no C library

- **Windows, the process heap:** Rust's `System` and Odin's default allocator use `GetProcessHeap`, `HeapAlloc`, `HeapReAlloc`, `HeapFree` ([windows.rs][rs-win], [Odin][odin-heap]): 16-byte alignment on 64-bit, `NULL` on failure (an exception with `HEAP_GENERATE_EXCEPTIONS`); never `HEAP_NO_SERIALIZE` there, as system threads share it ([HeapAlloc][ms-heap]).
- **Over-alignment on the heap:** Rust asks for size + alignment and stores the real start just before the address it returns; such blocks skip `HeapReAlloc` ([windows.rs][rs-win]).
- **Zig writes its own:** `page_allocator` makes "a syscall directly for every allocation and free", `NtAllocateVirtualMemory` on Windows, `mmap`/`mremap` on Linux ([heap.zig][zig-heap], [PageAllocator.zig][zig-page]); `SmpAllocator` keeps per-thread free lists by size class, and maps big blocks directly ([SmpAllocator.zig][zig-smp]). Windows reserves in 64 KB steps *(from memory)*.
- **Linux has no heap call:** with no libc, small blocks need our own allocator over `mmap`, as ClowderOS will.
- **Alignment for vector instructions:** Julia aligns arrays to 16 bytes, 64 (`JL_CACHE_BYTE_ALIGNMENT`) above about 2 KB, measured from 245 `Float64`s up; a cache line and an AVX-512 register ([Discourse][jl-align], *unconfirmed in source*). numpy promises nothing beyond its allocator's (Python's raw `malloc`), but asks Linux for huge pages from 4 MiB (`madvise`) ([alloc.c][np-alloc]). AVX loads are 32 bytes, AVX-512's 64; modern CPUs take unaligned loads at little cost unless they cross a cache line *(from memory)*.
- **Out of memory:** Rust prints a message and aborts by default ([handle_alloc_error][rs-oom]), "capacity overflow" for a length too big ([raw_vec][rs-raw]). Odin and Zig return an error from every append; Odin's may append partly ([core_builtin.odin][odin-bi]).

## 4. Index checks

- **Who checks:** Rust, Swift, Julia (off by `@inbounds`, `-Ounchecked` *(from memory)*); Mojo by default on CPU ([list.mojo][mojo-list]); C++'s `[]` never.
- **Cost, measured:** in rav1d, an AV1 decoder ported from C to Rust, bounds checks were "Approximately 2% of the additional 7% instructions"; removing them gave "only a small performance improvement" ([rav1d][rav1d]). Others: noise to a few percent ([Readyset][readyset]).
- **What LLVM removes:** Rust's LLVM keynote, Oct 2024: bounds check elimination "Usually works, but not reliable. Good: Constant bounds, straight-line code. Bad: Checks in loops" ([slides][popov]). The same slides: "`0..n` often optimized much better than `0..=n`", from the extra case `n == u32::MAX`, worth knowing as Caracal's `..` includes its end.
- **The failing index can block hoisting:** Rust's panic takes the index, so each round's check differs and LLVM can't move it before the loop; with a bare `llvm.trap()`, "the optimization works" ([internals][rs-bce]). Rust keeps the failure paths `cold` and `inline(never)` ([index.rs][rs-index]).
- **Loop versioning:** LLVM can check once before a loop, run a vectorised copy if it passes, else the checked loop ([internals][rs-bce]). IRCE splits a loop so "the middle loop provably does not need range checks" ([IRCE][irce]); whether `-O2` runs it *(unconfirmed)*.
- **Iterating needs no checks** per element; with no negative indices (intervals.md) one unsigned comparison covers both ends.
- **Messages:**

| Language | On `xs[5]` of 3 |
|---|---|
| Rust | `index out of bounds: the len is 3 but the index is 5` ([test][rs-overrun]) |
| Mojo | `index 5 is out of bounds, valid range is 0 to 2` ([list.mojo][mojo-list]) |
| Julia | `BoundsError: attempt to access 3-element Vector{Int64} at index [5]` ([array.jl][jl-array]) |
| Python | `IndexError: list index out of range` *(from memory)* |
| Swift | `Fatal error: Index out of range` *(from memory)* |

## 5. Literals and their type

| Language | `[1, 2, 3]` | `[]` | `[1, 2.5]` |
|---|---|---|---|
| Swift | `[Int]` | error: "empty collection literal requires an explicit type" ([DiagnosticsSema.def][sw-diag]) | `[Double]` *(from memory)* |
| Rust `vec![]` | `Vec<i32>` | type taken from later use, else "type annotations needed" *(from memory)* | error *(from memory)* |
| Julia | `Vector{Int64}` | `Vector{Any}`, "this includes the literal `[]`" | promoted: `[1, 2.3, 4//5]` is `Vector{Float64}` ([manual][jl-arrays]) |
| Mojo | a fixed-size `Array` unless declared `List` | | `[1, "hello"]` an error ([list.mojo][mojo-list]) |

- **Typed literals:** Julia's `Float32[1, 2.3]`, Swift's `let xs: [Double] = []`; Swift errs on a mix only `[Any]` holds ([DiagnosticsSema.def][sw-diag]).
- **For Caracal:** `List[Particle]()` is the written empty form (syntax.md); what `[1, 2.5]` holds is open.

## 6. A list and a numpy array

- **Julia: one type.** `Vector` is "often used to represent a mathematical vector" and grows with `push!` ([array.jl][jl-array]), since 1.11 written in Julia over a lower-level `Memory` ([NEWS][jl-news]); `Matrix` is its 2-D form.
- **Python: two.** A list grows; an ndarray doesn't: `np.append` "does not occur in-place" ([numpy.append][np-append]).
- **Mojo: two,** `List` for growing, separate tensor types for maths *(from memory)*.
- **For Caracal:** arrays.md's examples treat a list as the maths array, Julia's way. A 2-D grid is a list of lists (`grid[i][j]`, ragged allowed) or one block with a shape (`grid[i, j]`, `grid[.., 0]` as intervals.md writes); `x.column - x.row` (arrays.md) needs the second.

## 7. Freeing

- **Decided:** freed after its last use (memory.md); how Rust, Swift, Mojo and Hylo place frees and drop flags: [OWNERSHIP.md](OWNERSHIP.md), sections 2, 3, 6.
- **Mojo** finds each value's last use while compiling and calls its deinitializer there; it "generates a `__deinit__()` for every struct with deinitializable fields" ([death][mojo-death]).
- **Swift's OSSA:** an owned value is "consumed exactly once along all program paths", and a verifier reports leaks and uses after free ([Ownership.md][sw-ossa]): a check on the compiler's own frees.
- **A list of lists** frees each element, then its block. Rust's `drop_in_place` on the slice checks once whether the type needs it, so a list of numbers frees one block, no loop ([needs_drop][rs-needs]).
- **Drop flags** are needed only where a branch moves a value; moves out of a list are errors (memory.md), so elements need none.

## 8. A leak report

- **Zig:** `deinit` "reports all leaks": returns the count, logs `leaked … allocated at:` with a 7-frame stack in Debug builds ([SafeAllocator.zig][zig-safe]); `std.testing.allocator` is one, only in tests ([testing.zig][zig-test]). Named `GeneralPurposeAllocator`, then `DebugAllocator`, now `SafeAllocator` on master.
- **Odin:** `mem.Tracking_Allocator` maps live allocations and lists bad frees; it prints nothing, the program loops over `allocation_map` printing `%v leaked %m`, the source location ([tracking_allocator.odin][odin-track]).
- **Rust:** nothing built in; Miri and Valgrind find leaks *(from memory)*. numpy reports to Python's `tracemalloc` ([numpy][np-mem]).
- **For Caracal:** a count costs an addition per allocation and free; naming where each was made needs a position or stack stored per block, which the stack table (errors.md) can name.

## 9. Printing a list

- **Python** `[1, 2, 3]`; **Mojo** the same ([list.mojo][mojo-list]); **Julia** `print` gives `[1, 2, 3]` *(from memory)*, the REPL a header, `3-element Vector{Int64}:`, then one element a line ([manual][jl-arrays]).
- **numpy summarises** past `threshold` = 1000 elements, `edgeitems` = 3 at each end: `array([   0,    1,    2, ..., 9997, 9998, 9999], shape=(10000,))`, the shape added since numpy 2 ([set_printoptions][np-print]).
- **For Caracal:** tuples print to be pasted back (tuples.md); a summary can't be.

## 10. Lists of true or false

- **A byte each** is planned (ROADMAP, [BOOLEANS.md](BOOLEANS.md)), as Rust's `Vec<bool>` *(from memory)*.
- **Packed bits, disliked in C++:** `vector<bool>` stores bits ([LWG 842][lwg842]), so `v[0]` is a proxy, not a `bool&`; it fails the container requirements ([N1185][n1185], 1999); Hinnant asks for a separate `bit_vector` ([Hinnant][hinnant]).
- **Julia keeps both:** `[true, false]` is a `Vector{Bool}`; `trues(n)` gives a `BitVector`, "64 values into every 8 bytes" ([arrays][jl-base]).
- **For Caracal:** a look (`b := mut flags[3]`) needs an address, which one bit lacks: C++'s problem.

## What it leaves Caracal to decide

- **The handle:** three words, pointer, length and capacity (Rust, Zig, Mojo, C++: 24 bytes, a window is its first two, no extra load on indexing) or one pointer to a block headed by them (Swift: 8 bytes, a struct of lists stays small; every length read goes through memory, and the empty list needs a shared empty block).
- **Growth:** ×2 (Rust, Swift, Mojo, GCC, Clang, Odin: fewest copies, simplest) or ×1.5 (MSVC, Zig, folly, Nim when large: less memory wasted, freed blocks reusable). And the first capacity: by element size (Rust's 8/4/1, Zig's cache line) or a fixed count (Odin 8, Nim 4).
- **Where memory comes from:** Windows' process heap, our own allocator only on Linux and ClowderOS (Rust's, Odin's: least code on Windows, two behaviours) or our own everywhere, on pages from `NtAllocateVirtualMemory` and `mmap` (Zig's: one behaviour, leak report and alignment built once; more code to test).
- **Alignment of a list's numbers:** 16 bytes (what the heap gives; numpy) or 64 for big lists (Julia: a cache line, an AVX-512 register, at most 63 bytes lost a list).
- **Running out of memory:** stop with a message and the call stack, as an index out of range does (Rust's abort, with Caracal's stack) or an error each `append` can return (Odin, Zig). Phase 5 decides errors in general (errors.md).
- **Small lists in place:** none, every list on the heap (Rust, Swift: one path for every index) or a separate inline-capacity type later (LLVM's `SmallVector`: no allocation for short lists). Inline storage in `List` itself is left out: a branch on every access of every list, for some.
- **`[1, 2.5]`:** promoted to `[f64]` (Julia, Swift: writes like maths) or an error asking for `2.5`s or a type (Rust, Mojo: no silent conversion).
- **`[]` with no type:** an error unless the type is known from where it goes (Swift: `ps: List[f64] = []`, `f([])`) or worked out from later use, `xs := []` then `xs.append(1.0)` (Rust: shorter, but the type is found far from the line).
- **The list and the maths array** (decided Dec 11 2026: one type, [arrays](../design/arrays.md)): one type, growing and doing whole-array maths (Julia) or two (Python and numpy, Mojo: a fixed-size array can't be resized under a window or look).
- **2-D grids:** a list of lists (one type to learn, ragged rows allowed) or a grid type, one block with a shape (numpy, Julia's `Matrix`: one allocation, `grid[.., 0]` and `x.column - x.row` work, rows of equal length guaranteed). Possibly both.
- **Printing a long list:** everything, as Python does (pastes back), or numpy's summary past 1000 elements (fits a screen).
- **What the leak report names:** a count and size (cheap, no storage per block) or each block's place of allocation (Zig's stack, Odin's source position: says where to look, a few words per block in test builds).
- **Shrinking:** never on its own, `shrinkToFit()` asked for (Rust: no surprise reallocation in a loop that empties and refills) or when far below capacity (frees memory unasked).
- **A packed list of true or false:** none, bytes only (Rust's) or a separate bits type later (Julia's `BitVector`: 8× smaller, no looks into it). Packing `List[bool]` itself is left out: it breaks looks and `mut`, C++'s lesson.

[folly]: https://github.com/facebook/folly/blob/main/folly/docs/FBVector.md
[gcc-vec]: https://github.com/gcc-mirror/gcc/blob/master/libstdc%2B%2B-v3/include/bits/stl_vector.h
[hinnant]: https://howardhinnant.github.io/onvectorbool.html
[irce]: https://github.com/llvm/llvm-project/blob/main/llvm/lib/Transforms/Scalar/InductiveRangeCheckElimination.cpp
[jl-align]: https://discourse.julialang.org/t/aligned-julia-arrays/10993
[jl-array]: https://github.com/JuliaLang/julia/blob/master/base/array.jl
[jl-arrays]: https://docs.julialang.org/en/v1/manual/arrays/
[jl-base]: https://docs.julialang.org/en/v1/base/arrays/
[jl-news]: https://docs.julialang.org/en/v1.11/NEWS/
[libcxx-vec]: https://github.com/llvm/llvm-project/blob/main/libcxx/include/__vector/vector.h
[llvm-pm]: https://llvm.org/docs/ProgrammersManual.html
[lwg842]: https://wg21.link/lwg842
[mojo-death]: https://mojolang.org/docs/manual/lifecycle/death/
[mojo-list]: https://github.com/modular/modular/blob/main/Mojo/stdlib/std/collections/list.mojo
[mojo-sbo]: https://github.com/modularml/mojo/pull/2825
[ms-heap]: https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapalloc
[msvc-vec]: https://github.com/microsoft/STL/blob/main/stl/inc/vector
[n1185]: https://open-std.org/jtc1/sc22/wg21/docs/papers/1999/n1185.pdf
[nim-seq]: https://github.com/nim-lang/Nim/blob/devel/lib/system/seqs_v2.nim
[nim-str]: https://github.com/nim-lang/Nim/blob/devel/lib/system/sysstr.nim
[np-alloc]: https://github.com/numpy/numpy/blob/main/numpy/_core/src/multiarray/alloc.c
[np-append]: https://numpy.org/doc/stable/reference/generated/numpy.append.html
[np-mem]: https://numpy.org/doc/stable/reference/c-api/data_memory.html
[np-print]: https://numpy.org/doc/stable/reference/generated/numpy.set_printoptions.html
[odin-bi]: https://github.com/odin-lang/Odin/blob/master/base/runtime/core_builtin.odin
[odin-core]: https://github.com/odin-lang/Odin/blob/master/base/runtime/core.odin
[odin-heap]: https://github.com/odin-lang/Odin/blob/master/base/runtime/heap_allocator_windows.odin
[odin-track]: https://github.com/odin-lang/Odin/blob/master/core/mem/tracking_allocator.odin
[popov]: https://llvm.org/devmtg/2024-10/slides/keynote/Popov-Rust_Heart_LLVM.pdf
[py-growth]: https://discuss.python.org/t/consider-increasing-the-growth-factor-of-list-objects/106622
[py-list]: https://github.com/python/cpython/blob/main/Objects/listobject.c
[rav1d]: https://www.memorysafety.org/blog/rav1d-performance-optimization/
[readyset]: https://blog.readyset.io/bounds-checks
[rs-bce]: https://internals.rust-lang.org/t/bounds-checking-optimizations/24021
[rs-index]: https://github.com/rust-lang/rust/blob/master/library/core/src/slice/index.rs
[rs-needs]: https://doc.rust-lang.org/std/mem/fn.needs_drop.html
[rs-oom]: https://doc.rust-lang.org/std/alloc/fn.handle_alloc_error.html
[rs-overrun]: https://rust.googlesource.com/rust/+/HEAD/tests/ui/array-slice-vec/vec-overrun.rs
[rs-raw]: https://github.com/rust-lang/rust/blob/master/library/alloc/src/raw_vec/mod.rs
[rs-vec]: https://doc.rust-lang.org/std/vec/struct.Vec.html
[rs-win]: https://github.com/rust-lang/rust/blob/master/library/std/src/sys/alloc/windows.rs
[sw-body]: https://github.com/swiftlang/swift/blob/main/stdlib/public/core/ArrayBody.swift
[sw-diag]: https://github.com/swiftlang/swift/blob/main/include/swift/AST/DiagnosticsSema.def
[sw-grow]: https://github.com/swiftlang/swift/blob/main/stdlib/public/core/ArrayShared.swift
[sw-ossa]: https://github.com/swiftlang/swift/blob/main/docs/SIL/Ownership.md
[sw-short]: https://forums.swift.org/t/short-array-optimisation/68082
[zig-al]: https://codeberg.org/ziglang/zig/src/branch/master/lib/std/array_list.zig
[zig-heap]: https://codeberg.org/ziglang/zig/src/branch/master/lib/std/heap.zig
[zig-page]: https://codeberg.org/ziglang/zig/src/branch/master/lib/std/heap/PageAllocator.zig
[zig-safe]: https://codeberg.org/ziglang/zig/src/branch/master/lib/std/heap/SafeAllocator.zig
[zig-smp]: https://codeberg.org/ziglang/zig/src/branch/master/lib/std/heap/SmpAllocator.zig
[zig-test]: https://codeberg.org/ziglang/zig/src/branch/master/lib/std/testing.zig
