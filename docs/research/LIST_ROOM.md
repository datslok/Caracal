# A list's room: reserve, clear, shrink

Part of [the research](../INDEX.md), for `reserve`, `clear` and `shrinkToFit` (ROADMAP.md). Growth, out of memory and "never shrink on its own": [LISTS.md](LISTS.md), sections 2 and 3. Checked Dec 12 2026 against each language's docs or standard library.

## How eight languages do it

| Language | `reserve` means | Exact? | Smaller than its room | Too big or negative | `clear` keeps room? | Shrinking |
|---|---|---|---|---|---|---|
| Rust | `reserve(additional)`: room for `len + additional` | `reserve` "may reserve more space to speculatively avoid frequent reallocations"; `reserve_exact` doesn't on purpose | "Does nothing if capacity is already sufficient" | panics past `isize::MAX` bytes; `try_reserve` returns an error, the contents kept | yes, "no effect on the allocated capacity" | `shrink_to_fit` "as much as possible", may keep some; `shrink_to(min)` |
| C++ `vector` | `reserve(new_cap)`: a total | at least: "greater or equal to `new_cap`" | does nothing | `length_error` past `max_size()`; unsigned, so a negative is huge; `bad_alloc` leaves the vector unchanged | yes, "Leaves the capacity() unchanged" | `shrink_to_fit`: "a non-binding request"; an empty vector goes to 0 in cppreference's example |
| Swift `Array` | `reserveCapacity(minimumCapacity)`: a total | "at least the requested number" | does nothing (reallocates only if too small or shared) | not found | `removeAll()` frees by default; `removeAll(keepingCapacity: true)` keeps it | none |
| Mojo `List` (1.2.0) | `reserve(capacity)`: a total | exact | "a no-op" | unchecked; a negative is below the room, so nothing | yes | none; `shrink(n)` cuts the length only |
| Zig `ArrayList` | `ensureTotalCapacity(n)`: a total; `ensureUnusedCapacity(k)`: `len + k` | over-allocates (`n + n/2 + a cache line's worth`); `ensureTotalCapacityPrecise` exact | returns early | `len + k` overflowing is `error.OutOfMemory`; unsigned | `clearRetainingCapacity` keeps; `clearAndFree` frees | `shrinkAndFree(n)`: exact if it can reallocate, else keeps the old block |
| Odin `[dynamic]` | `reserve(cap)`: a total | exact | returns early | a negative is `.Invalid_Argument`; checked multiply | yes | `shrink(arr)`: exact to `len`; false if the allocator fails |
| Julia `Vector` | `sizehint!(s, n)`: a total, a "suggestion" | a hint | clamped to the length; shrinks only if that saves more than 1/8 (`shrink = true`, the default since 1.11) | not found | yes, `empty!` is "nearly costless" | `sizehint!(a, length(a))` "may" shrink, by the 1/8 rule |
| Nim `seq` | `newSeqOfCap(cap)`: a total, only when making one | not stated | — | not found | yes, `setLen(0)` keeps it | none; `shrink` cuts the length only |

## What they share

- **A total, mostly:** C++, Swift, Mojo, Zig's `ensureTotalCapacity`, Odin, Julia and Nim count the room in all; only Rust's `reserve` and Zig's `ensureUnusedCapacity` count more elements.
- **A smaller request never shrinks,** in all eight.
- **Exact room** is promised only by Mojo, Odin and Zig's `Precise` calls; Rust's `reserve` and Zig's plain one round up so a loop asking for one more each time stays cheap.
- **`clear` keeps the room** everywhere but Swift's default.
- **Shrinking is a request** in C++, Rust and Julia (an allocator may hand back more), a promise in Odin and Zig when the allocator succeeds.

## Sources

- Rust: [Vec](https://doc.rust-lang.org/std/vec/struct.Vec.html)
- C++: [reserve](https://en.cppreference.com/w/cpp/container/vector/reserve), [clear](https://en.cppreference.com/w/cpp/container/vector/clear), [shrink_to_fit](https://en.cppreference.com/w/cpp/container/vector/shrink_to_fit)
- Swift: [Array.swift](https://raw.githubusercontent.com/swiftlang/swift/main/stdlib/public/core/Array.swift), its doc comments
- Mojo: [List](https://mojolang.org/docs/std/collections/list/List), [list.mojo 1.2.0](https://raw.githubusercontent.com/modular/modular/mojo/v1.2.0/Mojo/stdlib/std/collections/list.mojo)
- Zig: [array_list.zig](https://raw.githubusercontent.com/ziglang/zig/master/lib/std/array_list.zig)
- Odin: [core_builtin.odin](https://raw.githubusercontent.com/odin-lang/Odin/master/base/runtime/core_builtin.odin)
- Julia: [collections](https://docs.julialang.org/en/v1/base/collections/), [array.jl](https://raw.githubusercontent.com/JuliaLang/julia/master/base/array.jl)
- Nim: [system.nim](https://raw.githubusercontent.com/nim-lang/Nim/devel/lib/system.nim), [seqs_v2.nim](https://raw.githubusercontent.com/nim-lang/Nim/devel/lib/system/seqs_v2.nim)
