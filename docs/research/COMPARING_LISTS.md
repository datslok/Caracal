# Comparing lists: one answer, or one per element

Research for `xs == ys` and `xs > 0` on lists. The whole list is decided, each element not yet. Checked Dec 24 2026 through a web search's summaries, not by reading the pages themselves, unless marked *(from memory)*.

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
- **Each element gets another notation** (the user, Dec 24 2026); which one is open. Claude leans to `.==` and `.>`: no dot gives one answer, a dot one per element. The other candidate is a word, `each xs > 0`. `xs .> 0` is an error today, "expected a part's name after `.`" (run), so it is free.
- **Left out:** methods, `xs.greater(0)`, harder to read than either with nothing gained.
- **There whichever is chosen:** a function taking one number, `positive(x: i64) := x > 0`, runs per element on a list by the rule in [arrays](../design/arrays.md); not built yet (run).
