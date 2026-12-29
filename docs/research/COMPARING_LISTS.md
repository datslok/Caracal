# Comparing lists: one answer, or one per element

Research for `xs == ys` and `xs > 0` on lists. Both are decided. Checked Dec 24 2026 through a web search's summaries, not by reading the pages themselves, unless marked *(from memory)*.

| Language | The whole list | Each element |
|---|---|---|
| Julia | `xs == ys`, one bool | `xs .== ys`; a list beside a lying one gives a table ([forum, quoting the manual](https://discourse.julialang.org/t/elementwise-comparison-of-arrays-yield-a-x-element-bitarray-1-with-zeros-instead-of-bool/28700)) |
| Swift | `==` on arrays, one bool *(from memory)* | `.==` on its small vectors, a number on one side too ([docs](https://developer.apple.com/documentation/swift/simd4/'.==(_:_:)-6f4lp.md)) |
| numpy | `array_equal(xs, ys)` *(from memory)* | `xs == ys`; an array in an `if` is an error, as one answer isn't clear ([mailing list](https://mail.python.org/pipermail/numpy-discussion/2010-October/053569.html)) |
| Rust's vectors | `==`, one bool *(from memory)* | methods, `xs.simd_eq(ys)` ([docs](https://doc.rust-lang.org/std/simd/cmp/trait.SimdPartialEq.html)) |
| Nim's Arraymancer | `==`, one bool | `==.`, the dot after ([docs](https://mratsim.github.io/Arraymancer/operators_comparison.html)) |
| MATLAB | `isequal(xs, ys)`, false for other sizes | `xs == ys`, an error for other sizes ([answers](https://au.mathworks.com/matlabcentral/answers/480330-what-is-difference-between-isequal-and-in-comparing-two-vectors)) |

## In Caracal today

Run on Dec 24 2026: `[1, 2, 3] == [1, 5, 3]`, two structs holding lists and two tuples holding lists all say "comparing lists isn't built yet"; `xs > 0` says "`>` takes numbers, but this is a List[i64]".

## What earlier decisions say

- **Structs and tuples compare part by part and give one answer** ([structs](../design/structs.md), [tuples](../design/tuples.md)), so a list inside one must give one answer too, or be a special case.
- **Operators work element by element on arrays** ([arrays](../design/arrays.md)): `==` for the whole list would be an exception to it.
- **Julia's dots were turned down for maths,** `sin.(x) .* y` ([arrays](../design/arrays.md)), where the dot adds nothing; in a comparison the two questions differ.

## Where the talk stands

- **Decided Dec 24 2026:** `==` is one answer for the whole list ([comparisons](../design/comparisons.md)).
- **Each element is tested with `each xs > 0`** (the user, Dec 24 2026), over the dot, `xs .> 0`. It covers one test, more needs brackets ([comparisons](../design/comparisons.md)).
- **Left out:** methods, `xs.greater(0)`, harder to read than either with nothing gained.
- **There whichever is chosen:** a function taking one number, `positive(x: i64) := x > 0`, runs per element on a list by the rule in [arrays](../design/arrays.md); not built yet (run).
- **`<` on lists and tuples asks every part,** and different lengths stop the program (the user, Dec 24 2026; [comparisons](../design/comparisons.md)).

## Plan for building `==` and `!=` on lists (Dec 24 2026, the user's go the same day)

**What it gives:** `xs == ys`, `xs != ys`, for lists, slices, lists of lists, and lists inside structs and tuples; one true or false, as decided.

**A bug found while planning, fixed Dec 24 2026 (`written-tuples-meet`):** a written tuple beside an `f32` answered wrong without a word (run Dec 24 2026):

```
x: f32 = 0.1
x == 0.1                # true
t := (x, 1)
t == (0.1, 1)           # false: the 0.1 became an f64
```

A written tuple was given the type it has alone. Now it is never made whole: each written part is compared as alone (`besideParts`), so `(u, 1) == (300, 1)` warns as `u == 300` does. A written list has one element type and is made whole, so `xs == [0.1, 0.2]` with a `List[f32]` still needs its own: the other side's type where that holds all its numbers, as an `if`'s have (`holdsChoice`), else the type it has alone.

**How it is built:**

- **One hidden function per pair of element types compared,** `List[i64]` with `List[f64]` one of them, made by the checker as a default's filler or a struct's checks are (`CopyInfo`). Its body: lengths differ, false; else each pair by `comparison`, stopping at the first that differs. `!=` is its opposite, right for `nan` too.
    - **Why the checker and not lowering,** where printing makes its functions: an element may have an `==` written by hand, which only the checker finds.
    - **Why a function and not a loop in place:** a tree, a `Node` holding a `List[Node]`, is a later step, and needs a function that calls itself. LLVM may still put it in place.
- **`comparesEqual`** (interfaces.cpp) learns lists too, so an interface asking for `==`, and a generic function's `T`, agree with `comparison`.
- **Only looks:** nothing is copied or moved; a list with no name, `xs == [1, 2]`, is freed after.
- **`xs == []`** gives the `[]` the other side's type; two empty lists with no type stay the error they are.
- **Errors:** `xs == 0`, "a list is not a number"; elements that can't compare, `[1] == [true]`; clashing names in tuples inside lists.

**What the cost grows with:** running, the elements up to the first difference, none if the lengths differ; compiling, the pairs of types compared.

**Speed** (the user's go, Dec 24 2026): two lists of one number type, or of bools, are compared a block of 64 bytes at a time: every pair in the block, then one question whether any differed. Everything else goes one element at a time.

Timed on the laptop, ns a comparison of two equal lists, `clang++ -O2` and `std::vector` beside Caracal before and after (Dec 24 2026):

| Elements | `i64` before | after | C++ | `f64` before | after | C++ | `u8` before | after | C++ |
|---|---|---|---|---|---|---|---|---|---|
| 4 | 2.4 | 2.4 | 3.4 | 2.6 | 3.4 | 2.6 | 2.7 | 3.3 | 3.2 |
| 16 | 8.4 | 7.6 | 5.4 | 8.5 | 7.6 | 8.2 | 5.4 | 8.1 | 6.9 |
| 64 | 31 | 12 | 15 | 32 | 12 | 31 | 20 | 11 | 8.4 |
| 1000 | 453 | 138 | 195 | 458 | 134 | 467 | 229 | 24 | 30 |

- **Blocks over bytes, the plan before,** as Rust's slices do (`BytewiseEq`, [bytewise.rs](https://www.kernel.org/doc/rustdoc/next/src/core/cmp/bytewise.rs.html), read through a search's summary): in a C++ trial, 1000 elements took 368 ns one by one, 175 by `memcmp`, 118 in blocks (`i64`); 581 and 124 for `f64`, whose bytes can't be compared, as `0.0 == -0.0` and `nan` isn't itself; `u8` 370, 24 and 32. That `memcmp` is Windows' C library's, which Caracal doesn't use.
- **LLVM didn't do it by itself:** it turns some loops that stop early into vector ones, with conditions ([patch](https://llvm.googlesource.com/llvm-project/+/ede1a9626b898b1fcddb1aa5f82755a50f16841e)); a loop asking once a block it does.
- **In the runtime, not as a loop made by the checker:** the block loop written in Caracal took 294 ns for the `i64`s, and `u8` got slower, 399. Why wasn't found; checked positions alone cost the C++ trial little.
- **The first pair alone:** lists differing at once took 7 ns with a whole block first, 1.7 before; now 1.1 to 1.8, as before.
- **Under 16 elements, one by one:** with blocks there too, 4 `i32`s written just before took 6.5 ns, not 2.2; the likely cause, not checked, is a read of several elements waiting for the write of one. Beside the old loop written in Caracal, 2 to 7 elements now take up to 1.1 ns longer, 12 up to 2.2.
- **From 16 elements,** lists nobody just wrote to are 1.5 to 3.9 times faster than that loop. Written just before, 16 `i32`s or `u8`s lose about 3 ns, 40 are level or faster.

**Substeps, each a stop:**

- The tuple bug, `t == (0.1, 1)`: done.
- Lists and slices of numbers and bools, written ones and `[]` among them, with the errors: done ([how](../architecture/list-equality.md)).
- Lists of lists, tuples and structs, an `==` by hand among them; lists inside structs and tuples; interfaces and `[T]`: done.
- The timing, and lists of one number type compared in blocks: done.
- The random programs given `==` on lists: done.
- Lesson, cheat sheet and README.

**Left out:** `each xs == ys` (phase 10), `<` (its own step), intervals and ranges, whose equality is undecided, trees until they are built.

**Touches:** `src/check/` (expressions, tuples, structs, own_operators, interfaces, context, body), the three message files saying "comparing lists isn't built yet" (`fail_lists`, `fail_lists_in_structs`, `fail_lists_of_lists`), a new `tests/list_equality_test.cpp`, comparisons.md, structs.md, the operators sheet, `docs/architecture/lists.md`.

## Plan for building `<`, `<=`, `>` and `>=` on tuples and lists (Dec 24 2026, the user's go the same day)

**Elsewhere** (numpy run Dec 24 2026):

- **numpy** looks at the shapes before any number: `np.array([9, 9]) < np.array([1, 2, 3])` is an error, though `9 < 1` fails. A list of one is stretched, `[9] < [1, 2, 3]` gives an answer: the quirk Caracal's stop avoids. Rows of different lengths can't be made an array at all.
- **Julia's** broadcasting checks the shapes first too, `DimensionMismatch` ([a thread showing it](https://discourse.julialang.org/t/broadcasting-matrix-vector/16683), read through a search's summary).

**Substeps, each a stop:**

- **Tuples:** done. All four signs and chains, `low < p < high`, by the `==` code going part by part (`partsComparison`): each pair by the same sign, false at the first that fails. Clashing names are the error they are for `==`, with its help, `p < b.values()`. A part `<` can't compare, `true` or a list, is named.
- **Lists and slices of numbers:** done ([how](../architecture/list-equality.md)). Different lengths and two empty lists stop, saying which; told while compiling where it can be seen, `[1, 2] < [3]` and any `xs < []`.
- **A chain of them,** `low < p < high`, looking at every length first: done.
- **Lists of lists, tuples and structs,** and lists inside tuples; every row's length looked at before the answer is given: done.
- **Speed:** long lists of numbers timed, and compared many at a time where it helps, as `==` does: done.
- **The random programs, the lesson and the cheat sheet.**

**Speed** (Dec 27 2026): two lists of one number type are asked a block at a time from 16 elements, the first pair alone, by the code `==` has. Two number types, `List[i64] < List[f64]`, still go one by one.

Timed on the laptop, ns a comparison by `<` where every pair is smaller, `clang++ -O2` and `std::vector` with a plain loop beside Caracal before and after:

| Elements | `i64` before | after | C++ | `f64` before | after | C++ | `u8` before | after | C++ | `i32` before | after | C++ |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 4 | 1.8 | 2.0 | 2.7 | 1.9 | 2.7 | 2.8 | 1.8 | 2.0 | 3.0 | 1.8 | 2.0 | 2.8 |
| 16 | 6.2 | 3.1 | 7.9 | 5.5 | 3.2 | 8.2 | 5.2 | 2.6 | 9.4 | 5.1 | 2.0 | 8.5 |
| 64 | 17 | 9.3 | 27 | 31 | 7.9 | 26 | 17 | 2.7 | 39 | 17 | 4.8 | 29 |
| 1000 | 289 | 134 | 402 | 472 | 139 | 375 | 241 | 8.7 | 482 | 273 | 55 | 377 |

- **The 1000 `f64`s before took 252 ns in a second run,** one element written just before each comparison: the laptop varies up to twofold.
- **What got slower:** lists of 4 and 8, up to 1.3 ns; long lists failing at the second pair, 0.5 to 1.5 ns, as a whole block is asked; 16 elements with one written just before, up to 2.4 ns (`u8`, 5.3 to 7.7; `i64` got faster). From 40 on, those are 1.5 times faster or more.

**What the cost grows with:** the elements up to the first pair that fails, and the rows of a list of lists; compiling, the pairs of types compared.

**Left out:** sorting, `each xs < ys`, lists that may be empty (below), steps of their own; true and false, which have no `<`; `Ordered`, which tuples and lists still aren't.

## Lists that may be empty (Dec 27 2026)

Decided: no function for them, the line says it ([comparisons](../design/comparisons.md)). Two languages have a function taking a test of two elements:

- **F#'s `Array.forall2`** raises an error for different lengths ([docs](https://fsharp.github.io/fsharp-core-docs/reference/fsharp-collections-arraymodule.html), read through a summary).
- **OCaml's `List.for_all2`** does too ([docs](https://ocaml.org/manual/5.2/api/List.html)). Neither page says what two empty lists give; OCaml's `for_all`, on one list, gives true.

Run in Caracal: such a function is 5 lines, `allPairs[T](xs: List[T], ys: List[T], holds: (T, T) -> bool) -> bool`, and gives true for two empty lists. `len(xs) == 0 or xs < ys` gives true for `[]` against `[1]` as well, as `or` skips its right side.
