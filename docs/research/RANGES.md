# Ranges as values

Research for phase 3's step "ranges as values" (ROADMAP.md): a range kept in a variable, passed to a function, tested with `in`, measured, compared and printed. Earlier findings (steps, open starts, Rust's slow inclusive loop): [NUMBER_RULES.md](NUMBER_RULES.md), section 6; a `for` loop's last round: [LOWERING.md](LOWERING.md). Checked Dec 4 2026 against official docs and source code; anything unchecked is marked *(unconfirmed)*.

## Who has them

- **Values:** Rust, Swift, Kotlin, Julia, Python, Nim, Groovy, Raku, Mojo ("values, not loop constructs", [range](https://mojolang.org/docs/std/builtin/range/)).
- **Only syntax:** Odin's `..=` and `..<` work "only … within certain contexts" (loops, `switch` cases, `bit_set`) ([overview](https://odin-lang.org/docs/overview/)); Zig's `a..b` only in a `for` (always `usize`) and a slice. A proposal to type Zig's counter from its range was refused *(unconfirmed;* [forum](https://ziggit.dev/t/why-are-range-variables-always-usize/3026)*)*.

## What a range holds

| Language | Fields | Last element normalised |
|---|---|---|
| **Rust** (RFC 3550) | `start`, `end`; the `exhausted` flag moved to a separate iterator, so `RangeInclusive` is `Range`'s size and `Copy` | no step in the range |
| **Swift** | `lowerBound`, `upperBound`; a stride `_start`, `_end`, `_stride` | — |
| **Kotlin** | `first`, `last`, `step` | yes: `1..9 step 3` has last 7 |
| **Julia** | `UnitRange` `start, stop`; `StepRange` `start, step, stop` | yes: `range(1, 100, step=5)` is `1:5:96`; an empty one too, `range(5, 1) == 5:4` |
| **Python** | `start, stop, step, length`, all big ints | length kept |
| **Nim** | `HSlice[T, U]`: `a`, `b`, both included; `a ..< b` is `a .. pred(b)` | — |
| **Groovy 4** | `from`, `to`, `reverse`, `inclusiveLeft`, `inclusiveRight` | — |
| **Raku** | `min`, `max`, `excludes-min`, `excludes-max`, `infinite`, `is-int` | `int-bounds` applies the exclusions: `(2..^5)` is `(2 4)` |

Sources: Rust [RFC 3550](https://rust-lang.github.io/rfcs/3550-new-range.html), [RangeInclusive](https://doc.rust-lang.org/std/ops/struct.RangeInclusive.html); Swift [ClosedRange.swift](https://raw.githubusercontent.com/swiftlang/swift/main/stdlib/public/core/ClosedRange.swift), [Stride.swift](https://raw.githubusercontent.com/swiftlang/swift/main/stdlib/public/core/Stride.swift); Kotlin [Progressions.kt](https://raw.githubusercontent.com/JetBrains/kotlin/master/libraries/stdlib/src/kotlin/ranges/Progressions.kt), [PrimitiveRanges.kt](https://raw.githubusercontent.com/JetBrains/kotlin/master/libraries/stdlib/src/kotlin/ranges/PrimitiveRanges.kt), [ranges](https://kotlinlang.org/docs/ranges.html); Julia [range.jl](https://raw.githubusercontent.com/JuliaLang/julia/master/base/range.jl), [range](https://docs.julialang.org/en/v1/base/math/#Base.range); Python [rangeobject.c](https://raw.githubusercontent.com/python/cpython/main/Objects/rangeobject.c), [Ranges](https://docs.python.org/3/library/stdtypes.html); Nim [system](https://nim-lang.org/docs/system.html), [indices.nim](https://sources.debian.org/src/nim/2.2.0-1/lib/system/indices.nim); Groovy [IntRange.java](https://raw.githubusercontent.com/apache/groovy/master/src/main/java/groovy/lang/IntRange.java); Raku [Range](https://docs.raku.org/type/Range).

- **The value apart from its loop:** RFC 3550 took the flag out because "this extra size is useless when the type is not used as an iterator", and an iterator that is `Copy` is "hazardous".
- **Up to the type's largest:** Swift's position is `inRange(x)` or `pastEnd`, so `0...255` on `UInt8` never steps past 255; its `StrideThroughIterator` keeps a `_didReturnEnd` flag. Kotlin's deprecated `endExclusive` throws "Cannot return the exclusive upper bound of a range that includes MAX_VALUE".
- **Size limits:** Groovy's constructor refuses more than `Integer.MAX_VALUE` elements.

## Empty and backwards ranges, a step of 0

| Language | `5 .. 1` | Step 0 |
|---|---|---|
| Swift | **traps**: "Range requires lowerBound <= upperBound"; a `ClosedRange` is never empty | traps: "Stride size must not be zero" |
| Rust | empty | `step_by(0)` panics ([step_by](https://doc.rust-lang.org/std/iter/trait.Iterator.html#method.step_by)) |
| Kotlin | empty (`first > last` for a positive step); counting down is `downTo` | "Step must be non-zero."; `Int.MIN_VALUE` refused, as negating it overflows |
| Julia | empty, stored as `5:4` | `ArgumentError("step cannot be zero")` |
| Python | empty | `ValueError` |
| Raku | empty | — |

**Warning about an empty range while compiling (Clippy's `reversed_empty_ranges`, Dec 4 2026):** in the `correctness` group, for whole-number ranges only, when "both `x` and `y` are constant and `x` is greater [than] `y`". It works the ends out with its constant evaluator, not only literal numbers, so a named const counts *(inferred from the call, unconfirmed by a run)*. `3..3` (empty, as Rust's `..` leaves its end out) is reported only as a `for` loop's range, "this range is empty so it will yield no values"; inside `[ ]` it is never reported, as "`N..N` … has proven to be useful" (Clippy issues #5689, #5628). `5..=5` holds one number, never reported. Its fix for a backwards loop is `(N..5).rev()`, "if you are attempting to iterate over this range in reverse"; a backwards slice gets "will panic at run-time" ([ranges.rs](https://github.com/rust-lang/rust-clippy/blob/master/clippy_lints/src/ranges.rs)).

## Membership, `x in r`

- **Python:** constant time for an exact `int` or `bool`, checking the step, `(x - start) % step == 0`; any other type, `2.0` too, is a linear scan.
- **Julia:** for a whole-number range, `x` must be whole (`isinteger`), then the step is checked by `mod`: `2.0 in 1:3` is true, `2.5 in 1:3` false.
- **Kotlin:** `first <= x && x <= last`, with overloads for other types (`IntRange.contains(Long)`, `ClosedRange<Int>.contains(Double)`); some decimal ones deprecated *(unconfirmed)* ([kotlin.ranges](https://kotlinlang.org/api/core/kotlin-stdlib/kotlin.ranges/)).
- **Rust:** `contains` for any type the ends compare with; `nan` is never in.
- **Swift:** a range compares both ends; a stride rejects values outside its ends, then searches one by one.
- **Nim:** `a <= x and x <= b`, any type that compares.
- **Raku:** **continuous**, an interval: `4.5 ~~ 0..^5` is true. Groovy's `contains` takes only whole numbers; `containsWithinBounds` compares any number against the interval.

So two readings: a range is **its points** (Python, Julia: `2.5` isn't in `1 .. 3`) or **an interval** (Raku, Kotlin's decimal overloads, Groovy's bounds test: it is).

## Length and its overflow

- **Python:** the length is a big int; `len()` raises `OverflowError` past `sys.maxsize`, while looping still works.
- **Rust:** `len()` only where it surely fits `usize`: `Range` over 32-bit types and smaller, `RangeInclusive` over 16-bit and smaller; none over 64-bit types ([ExactSizeIterator](https://doc.rust-lang.org/std/iter/trait.ExactSizeIterator.html)). RFC 3550 removes the wrong ones (`Range` over `u32`/`i32` on 16-bit machines).
- **Julia:** `length` wraps ("overflow in recomputing length from stop is okay"); `checked_length` checks. What `length(typemin(Int):typemax(Int))` gives *(unconfirmed)*.
- **Swift:** `count` through `distance`, an `Int`; whether the full `Int` range traps *(unconfirmed)*.
- **Nim:** `max(0, b - a + 1)`. **Groovy:** `max(to - from + 1, 0)`, clamped, as an open range with ends one apart would be −1.

## Indexing, first and last

- **Python:** `r[i]`, negative from the end; a slice of a range is a range, `range(0, 20, 2)[:5]` is `range(0, 10, 2)`.
- **Julia:** `r[i]` checked (`BoundsError`); a decimal range's `r[i]` worked out fresh from its start and `(i - offset) * step` in twice precision.
- **Swift:** a range's subscript is checked only in debug builds.

## Equality

| Language | `==` | Two empty ranges |
|---|---|---|
| Python | as sequences: length, then start, then step if more than one | equal: `range(0) == range(2, 1, 3)` |
| Julia | `first`, `step`, `last` (the stop normalised), so by elements | equal |
| Kotlin | `first`, `last`, `step` | equal; hash −1 |
| Swift | the two bounds, "even for empty ranges" | `5..<5 != 15..<15` |
| Groovy | `from`, `to` and the flags | by fields |

## Printing

Python `range(0, 20, 2)`; Julia `0:4`, `0:2:10`; Kotlin `1..10 step 3`, `10 downTo 1 step 2`, the normalised last; Swift `0...5`, `0..<5`; Groovy `5<..<20`; Raku `1..2`. Each prints as it is written, except Python's call.

## Element types

- **One per element type:** Kotlin's `IntRange`, `LongRange`, `CharRange`, `UIntRange`, `ULongRange`, each with its progression.
- **Generic:** Rust, Swift, Julia; Julia's `StepRange{T, S}` lets the step's type differ. Nim's `HSlice[T, U]` lets the two ends differ, for `a .. ^1`.

## A step's type over unsigned ends

Counting down needs a negative step, which an unsigned type can't hold. Checked Dec 4 2026.

- **Kotlin:** a signed step of the same width: `infix fun UIntProgression.step(step: Int)`, `ULongProgression.step(step: Long)`; `UIntProgression` has `val step: Int`. Down: `6u downTo 1u step 2` is `[6, 4, 2]` ([step](https://kotlinlang.org/api/core/kotlin-stdlib/kotlin.ranges/step.html), [UIntProgression](https://kotlinlang.org/api/core/kotlin-stdlib/kotlin.ranges/-u-int-progression/)). So a `UInt` step past `Int`'s largest can't be written.
- **Swift:** `stride(from: T, to: T, by: T.Stride)`, and `Strideable` requires `associatedtype Stride: SignedNumeric`, so every step is signed; down: `stride(from: 3, to: 0, by: -1)`; an unsigned step past the stride's largest overflows into a sentinel ([Stride.swift](https://raw.githubusercontent.com/swiftlang/swift/main/stdlib/public/core/Stride.swift)). That `UInt8.Stride` is `Int` *(unconfirmed)*.
- **Julia:** `StepRange{T,S}`, the step keeping its own type `S`; `(:)(start, step, stop)` converts the ends to `typeof(start + zero(step))`, so `0x0a:-1:0x00` likely becomes a range of `Int` *(unconfirmed, not run)*; "step cannot be zero" is thrown when made ([range.jl](https://raw.githubusercontent.com/JuliaLang/julia/master/base/range.jl)).
- **Rust:** `step_by(step: usize)`, never negative, panics on 0; down is `.rev()` ([step_by](https://doc.rust-lang.org/std/iter/trait.Iterator.html#method.step_by)).

## Decimal ranges

- **Julia:** `0:0.1:1` first looks for exact fractions (`rat`) to fix the count, else `round((stop - start) / step) + 1`, less one if it overshoots; a `StepRangeLen` of twice-precision numbers ([twiceprecision.jl](https://raw.githubusercontent.com/JuliaLang/julia/master/base/twiceprecision.jl)). `LinRange` "won't try to correct for floating point errors": `LinRange(-0.1, 0.3, 5)` gives `0.09999999999999999` where `range` gives `0.1` ([collections](https://docs.julialang.org/en/v1/base/collections/)). `StepRange`'s docs: "Neither T nor S should be floating point types".
- **Swift:** a stride of `Double`s works out each point as `start + n * stride` (by FMA) "to avoid accumulating rounding error"; `through:` includes the end only if it lands on it exactly.
- **Kotlin:** `1.0..2.0` is only for `contains`, not a loop. **Rust:** decimals don't implement `Step`, so no loop *(from memory)*.

## Speed

- **Rust [#45222](https://github.com/rust-lang/rust/issues/45222):** `a..=b` loops up to hundreds of times slower, the vectorizer refusing the extra end test ("loop control flow is not understood by vectorizer"), worst nested; closed Jul 2026 by PR #155114, a faster iterator for the new `RangeInclusive`.
- A range passed in registers, as two or three numbers, is the norm in Rust and Swift *(unconfirmed)*; no note found that a range in a variable slows its loop *(unconfirmed)*.

## An excluded start

- **Groovy:** membership and looping start at `from + 1`. [GROOVY-10496](https://issues.apache.org/jira/browse/GROOVY-10496) (4.0.0, fixed in 4.0.1): `(5<..20).by(2)` lost the flag, and under `@CompileStatic` even `5 in (5<..20)` was true. GROOVY-9969, open since 2.5: an exclusive range of `long`s indexing an array comes out reversed.
- **Raku:** a whole range starts at `succ(min)`, `1^..5` is 2, 3, 4, 5; membership compares strictly.

## Ranges as slices

The same type slices arrays in Rust (`&v[1..3]`, *(unconfirmed)*), Swift (any `RangeExpression`; a slice keeps the original positions), Julia (`v[2:end]`, `end` becoming `lastindex(v)`, *(unconfirmed)*) and Nim (`x[a .. ^b]`).

**An empty slice's ends (Dec 17 2026),** on a list of five, `u = [1, 2, 3, 4, 5]`:

| Slice (Python's or Rust's ends) | Python | Rust | Go | Julia |
|---|---|---|---|---|
| empty at the end, `u[5:5]` / `5..5` | `[]` | empty | empty | empty |
| empty past the end, `u[7:6]` / `7..6` | `[]` | stops | stops | empty |
| start past end inside, `3..2` | `[]` | stops | stops | empty |
| end past the list, `u[2:10]` | `[3, 4, 5]`, cut short | stops | stops | stops |

- **Python and Rust were run** (Python 3.14, rustc on this machine): Rust says "range start index 7 out of range for slice of length 5" and "slice index starts at 3 but ends at 2".
- **Go:** "the indices are in range if 0 <= low <= high <= len(a)", else "a run-time panic occurs" ([spec, Slice expressions](https://go.dev/ref/spec#Slice_expressions)).
- **Julia:** `checkindex(::Type{Bool}, inds::AbstractUnitRange, i::AbstractRange) = isempty(i) | (checkindex(Bool, inds, first(i)) & checkindex(Bool, inds, last(i)))`: any empty range passes, its ends unchecked ([abstractarray.jl](https://github.com/JuliaLang/julia/blob/master/base/abstractarray.jl)). Julia's `..` includes its end, as Caracal's does, so its common empty slice is `v[1:0]`.

**Two windows into one list in a call, one changed (Dec 17 2026):**

- **Rust refuses it, even apart** (run here): `add_to(&mut u[0..3], &u[3..6])` is "cannot borrow `u` as immutable because it is also borrowed as mutable", with the help "use `.split_at_mut(position)` to obtain two mutable non-overlapping sub-slices"; `let (left, right) = u.split_at_mut(3); add_to(left, right)` runs, giving `[5, 6, 7, 4, 5, 6]`.
- **Caracal today, for elements** (run here): `addTo(grid[0], grid[i])` runs and `addTo(grid[1], grid[i])` stops while running, "`addTo` changes `a` and looks at `b`, but here both are `grid[1]`"; a named look beside its list, `row := grid[1]` then `addRow(grid, row)`, is refused while compiling, "here `row` is part of `grid`".
- *(from memory)* numpy finds overlapping arrays while running and copies one first; Swift's exclusivity treats any access to an element as an access to the whole array.

**A function giving back a window to change (Dec 17 2026):**

- **Rust allows it** (run here): `fn row(cells: &mut [f64], width: usize, i: usize) -> &mut [f64] { &mut cells[i * width..(i + 1) * width] }`; `row(&mut cells, 3, 1)[0] = 5.0` and `for x in row(&mut cells, 3, 0) { *x += 1.0; }` give `[1.0, 1.0, 1.0, 5.0, 0.0, 0.0]`. While `r := row(...)` is used, reading `cells` is refused: "cannot borrow `cells` as immutable because it is also borrowed as mutable". One borrowed input, so no lifetime is written.
- **Mojo allows it, the origin written:** "you **must** provide an origin specifier for a ref return value", as `-> ref[self] String` or `-> ref[a, b] String`; `ref name = list[2]` then `name += "?"` changes the list ([lifetimes](https://mojolang.org/docs/manual/values/lifetimes)).
- **Hylo** yields `inout` from subscripts instead of returning ([COMPARE_SWIFT_RUST.md](COMPARE_SWIFT_RUST.md)); **Swift** adds `MutableSpan` (SE-0467).

**A window given to a function that grows its input (Dec 17 2026):** what a window is made of, and who may append.

- **Rust:** a slice reference stores its length beside the pointer, "twice the size of pointers to Sized types" ([slice](https://doc.rust-lang.org/std/primitive.slice.html)); a `Vec` adds its capacity. `push` is `Vec`'s, so `&mut [T]` (change elements) and `&mut Vec<T>` (may grow) are two parameter types *(the split inferred from the docs, not run)*.
- **Zig:** a slice is a pointer and a length, `[]T` or `[]const T`, copied without its elements ([zig.guide](https://zig.guide/language-basics/slices)); growing is `std.ArrayList`'s *(from memory)*.
- **Mojo:** `Span` is "a non-owning view of contiguous data", a pointer and a length, with its mutability and origin in its type ([Span](https://docs.modular.com/mojo/std/memory/span/Span)); `List` grows.
- **Go, one type for both:** a slice is pointer, length and capacity; `append` writes into the shared array while there is capacity, so appending to `u[0:2]` overwrites `u[2]`, seen by every other slice; the fix is the full slice expression `u[0:2:2]`, capacity cut so append must copy ([Go blog](https://go.dev/blog/slices-intro), [osinet](https://osinet.fr/go/en/articles/understanding-slices/)).
- **Caracal today:** a list is where, how many and room ([lists.md](../design/lists.md)); a look given back is already the three numbers with room 0, freeing nothing ([returned-lists](../architecture/returned-lists.md)). A window fits the same form: its start, its length, room 0. A call with a `mut` list counts as a change of size whatever the function does ([lists](../architecture/lists.md)), so `addTo(u[0 .. 2], u[3 .. 5])` needs the checker to know which functions only change elements.

**Writing a whole list into a slice, `u[1 .. 3] = [7, 8, 9]` (Dec 17 2026):** on `u = [1, 2, 3, 4, 5, 6]`.

| Language | Same length | Other length | One number |
|---|---|---|---|
| Python (run) | `u[1:4] = [7, 8, 9]` gives `[1, 7, 8, 9, 5, 6]` | `u[1:4] = [7]` shrinks the list, `[1, 7, 5, 6]` | refused |
| numpy (run, 2.5) | copies in | "could not broadcast input array from shape (2,) into shape (3,)" | `v[1:4] = 0` fills |
| Rust (run) | `u[1..4].copy_from_slice(&[7, 8, 9])` | panics, "source slice length (2) does not match destination slice length (3)"; `u.splice(1..4, [7])` resizes, a method of its own | `u[1..3].fill(0)` |
| Julia | "the right hand side `X` must also be an array with the same shape ... or a vector with the same number of elements" | an error | "`.=` may be used to broadcast `X`" ([arrays](https://docs.julialang.org/en/v1/manual/arrays/), "Indexed Assignment") |
| Go | `copy(dst, src)` | "the number of elements copied is the minimum of `len(src)` and `len(dst)`", no error ([spec](https://go.dev/ref/spec#Appending_and_copying_slices)) | none |

- **A name for the slice:** Python's `p = u[1:4]` is a copy, so `p[:] = ...` leaves `u` alone; numpy's `w[:] = [7, 8, 9]` writes into `v`, but `w = np.array(...)` only points `w` elsewhere, `v` unchanged (run).
- **A window of the same list written in, overlapping** (Dec 17 2026): numpy 2.5 (run) gives the result as if the right side were copied first, either way round: `u[0:3] = u[1:4]` gives `[2, 3, 4, 4, 5, 6]`, `u[1:4] = u[0:3]` gives `[1, 1, 2, 3, 5, 6]`. Rust (run) refuses `u[0..3].copy_from_slice(&u[1..4])`, "cannot borrow `u` as immutable because it is also borrowed as mutable", with the help `split_at_mut`; its method for it, `u.copy_within(1..4, 0)`, gives `[2, 3, 4, 4, 5, 6]` as numpy. C's `memmove` is the same copy, safe when the two overlap.
- *(from memory)* Swift's `a[1...3] = [7]` replaces the range and may change the length, as Python's; Fortran's `u(2:4) = [7, 8, 9]` needs conformable shapes.

## What it means for Caracal

- **Normalise when made** (Kotlin, Julia): store `first` and `last` as the elements truly reached, so `0 <..< 10` is 1 to 9 and `0 .. 10 by 3` ends at 9. Then `in`, equality, printing and length need no flags, and Groovy's lost-flag bugs can't happen: the open ends are gone once the range exists.
- **The value apart from its loop** (RFC 3550): two or three numbers, copied freely; the "past the end" test lives only in the loop, as `for` already does it.
- **The open questions:** points or interval for `in`; `5 .. 1` empty or an error; length's type and overflow; equality by elements or by fields; how it prints; ends of two types.
