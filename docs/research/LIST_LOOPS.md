# Looping over a list: `for x in xs`

Part of [the research](../INDEX.md), for `for x in xs` (ROADMAP.md). The one open question: what happens when the loop's body changes the list's size, `for x in xs: xs.append(…)`. Checked Dec 12 2026 where a source is linked; the rest is *(from memory)*.

## How seven languages do it

| Language | Growing the list inside its loop | Cost to every loop |
|---|---|---|
| Rust | refused while compiling: the loop borrows `v` for its whole length, so `v.push` is E0502 ([forum][rs-push], [E0502][rs-e0502]); the fixes offered are a loop by index, or collecting the new elements and adding them after | none |
| Go | allowed; the slice's header is read once before the loop, so appended elements are never visited ([spec change][go-spec], [Calhoun][go-calhoun]) | none |
| Swift | allowed; the loop keeps its own copy of the array (its storage shared until written, then copied), so appended elements are never visited ([forum][sw-forum]; the copy *(from memory)*) | a copy of the whole array the first time the body writes to it |
| Python | allowed; the loop reads the length each round, so appended elements are visited, and a loop that always appends never ends *(from memory)*. The tutorial warns: "Code that modifies a collection while iterating over that same collection can be tricky to get right", and offers looping over a copy or building a new collection ([bpo-30826][py-30826]) | the length read from memory each round |
| Julia | allowed, visits appended elements: `iterate` checks the index against the current length each round *(from memory)*; "iterator invalidation" is discussed as a trap ([discourse][jl-inval]) | as Python |
| Nim | allowed by the language *(from memory)*; its `items` for a `seq` checks the length is unchanged and stops with an assertion *(from memory; the message not found)* | one comparison a round |
| C++ | `push_back` inside a range-for over the vector is undefined behaviour when it reallocates: the loop's iterators point at freed memory *(from memory)* | none, unchecked |

## What it means for Caracal

- **Refusing it while compiling** (Rust) is the window rule Caracal already has ("while a window or look is used, nothing on its path is replaced or changes size", [memory](../design/memory.md)): the loop is a look at the whole list for its length. The loop then keeps where the elements are and how many in registers, and LLVM can vectorise it with no check per round ([LISTS.md](LISTS.md), "Iterating needs no checks per element").
- **Looping over the list as it was** (Go, Swift) needs either a copy (Swift) or the old block kept alive after `append` moves the elements (Go, which has a garbage collector to keep it): Caracal has neither, so it would mean a hidden copy.
- **Visiting the new elements** (Python, Julia) reads the length and the block's place from memory each round, which can stop vectorising, and makes "a queue that grows while it is worked through" possible; a `while i < len(xs)` loop by index does that on purpose.
- Changing an element in place (`xs[i] = …`) changes no size: allowed in all but Rust, whose loop borrow refuses that too *(from memory)*. Caracal allows it, as the window rule lets a window's numbers change.

[rs-push]: https://users.rust-lang.org/t/is-there-a-better-way-to-push-to-a-vec-while-iterating-over-it/141157
[rs-e0502]: https://rust.googlesource.com/rust/+/7253b2ba610be3cfdfd391de9af8ec461a2dee27/tests/ui/array-slice-vec/vec-mut-iter-borrow.stderr
[go-spec]: https://go.googlesource.com/go/+/db5f2b415399da9b653e68aa03f23ce661cc5339
[go-calhoun]: https://www.calhoun.io/does-range-copy-the-slice-in-go/
[sw-forum]: https://forums.swift.org/t/inconsistent-behavior-with-mutating-arrays-during-for-in-loops/47436
[py-30826]: https://www.python.org/pipermail/python-checkins/2019-August/162173.html
[jl-inval]: https://discourse.julialang.org/t/iterator-invalidation/22979
