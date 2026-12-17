# Intervals, ranges and slices

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's; each carries its date.

```
for i in 1 .. n do                  # 1, 2, …, n
for i in 0 ..< n do                 # 0, 1, …, n - 1: n steps from 0
interior := u[1 .. last - 1]
firstColumn := grid[.., 0]
everyOther := x[.. by 2]
```

A slice is a window into the array, not a copy ([ownership](memory.md)).

**Rule (the user's, Dec 1 2026): `..` includes its end; `..<` stops before it.** As in maths, `1 .. n` is 1, 2, …, n (Python's `range(1, n + 1)`); `0 ..< n` is Python's `range(n)`. This replaces the earlier rule that `..` left its end out.

**Rule (the user's, Dec 3 2026): a `<` beside an end leaves that end out, at either end:** all four of maths' intervals.

```
0 .. 1       # [0, 1]
0 ..< 1      # [0, 1)
0 <.. 1      # (0, 1]
0 <..< 1     # (0, 1)
```

Each `<` reads the right way round: `0 <.. 1` is "0 < x, up to 1", as `0 ..< 1` is "x < 1". **Why:** Caracal is meant to be mathematically honest, every interval maths writes written as directly; the user chose this over leaving them out (chained comparisons, `0 < x ≤ 1`, still work for a test). Groovy writes the same (`0<..5`); Raku marks a left-out end with `^`. `>..` was weighed and refused: its `>` beside the start reads "0 > x", the wrong way round. Groovy shipped bugs with the open start (`5 in (5<..20)` true, wrong steps), so every place an interval or range goes is tested with each of the four forms ([research](../research/NUMBER_RULES.md)).

**Rule (the user's, Dec 3 2026): a step is written after `by`:** `0 .. 10 by 2` is 0, 2, …, 10; `10 .. 0 by -1` counts down; `0.0 .. 1.0 by 0.1` is eleven points. A decimal range fixes its number of points when it's made and works out each as `start + i * step`, never adding the step over and over, so it ends exactly on its end, where numpy's `arange` can overshoot or miss it. **Why:** it reads aloud like maths, "from 0 to 10 by 2", and takes no useful name: Kotlin's `step` is one of a simulation's commonest names; a function such as Python's `range` would be a second way to write a range; Julia's step in the middle (`0:2:10`) can't be told from the end and would clash with `a .. b .. c` being an error ([research](../research/NUMBER_RULES.md)).

**Rule (the user's, Dec 4 2026): `a .. b` is an interval, every number between its ends; `a .. b by c` is a range, its points.** The two words are kept apart in messages and lessons.

```
2.5 in 0 .. 10               # true: the interval [0, 10] holds 2.5
x in 0.0 .. width            # 0 ≤ x ≤ width
3 in 0 .. 10 by 2            # false: the range's points are 0, 2, …, 10
for i in 0 .. 10 do            # an interval with whole ends: its whole numbers, 0, 1, …, 10
for t in 0.0 .. 1.0 do         # error: an interval with decimal ends needs `by` to make a range to loop over
```

**Why:** the four forms are maths' intervals, so `0 <.. 1` behaves as (0, 1] and `x ∈ 0 .. 1` reads as maths writes it; it gives a game its commonest bounds test, `x in 0.0 .. width`. Raku tests its ranges this way, Kotlin its decimal ones, which it can't loop over either; Python and Julia test only the points, so `2.5 in range(11)` is false there, a difference for a reader from Python ([research](../research/RANGES.md)). "Range" is Python's word for the stepped kind; "progression", maths' and Kotlin's, was weighed: exact, but longer and little known.

**Rule (the user's, Dec 4 2026): a range is an interval and a step: its points are `start + k·step`, k = 0, 1, 2, …, that lie between its ends;** a `<` leaves its end out, and the step's sign gives the direction, the ends then reading "from" and "to".

```
0 .. 10 by 3       # 0, 3, 6, 9
0 <.. 10 by 2      # 2, 4, 6, 8, 10: 0 left out
5 <.. 20 by 2      # 7, 9, …, 19: counted from 5
10 .. 0 by -1      # 10, 9, …, 0
```

**Why:** one rule for every form and for decimals alike, `0.0 <.. 1.0 by 0.1` being 0.1, …, 1.0. Groovy started an open range at start + 1 and then stepped, `6, 8, …` here, one of its shipped bugs ([research](../research/RANGES.md)).

**Rule (the user's, Dec 4 2026): a range's step may be of any whole type, taken by its true value;** the range keeps its ends' type.

```
n: u8 = 10
for i in n .. 0 by -1 do          # i is u8: 10, 9, …, 0
s: u8 = 2
for i in 0 .. 100 by s do         # an i64 range, a u8 step: nothing to convert
r: Range[u8] = (0 -> u8) .. 255 by 1000    # one point, 0
```

**Why:** counting down on unsigned ends needs a negative step their type can't hold, and Caracal already compares numbers of any two types by true value ([comparisons](comparisons.md)), so a step needs no `->` either. Inside, the range keeps the step's size and direction, so its type stays `Range[u8]`; the work is done once when it's made, none in a loop's rounds. Kotlin gives an unsigned range a signed step of its width, Swift every step its type's signed stride, as neither language mixes number types anywhere; Julia keeps the step's own type but turns the ends into the step's ([research](../research/RANGES.md)). A decimal step waits for decimal ranges.

**Rule (the user's, Dec 4 2026): a range's step is never 0.** A written `by 0` is an error while compiling; a step that is 0 when the range is made stops the program, with its call stack.

```
0 .. 10 by 0                 # error: a range's step can't be 0
0 .. 10 by (b - a) // n      # stops the program if the step works out to 0
```

**Why:** a step of 0 is nearly always a slip, such as a step from `//` rounded down to 0; maths' points `start + k·0` would be the one point `start`, which hides that slip, and a loop over them would never end. Python, Kotlin, Julia, Swift and Rust stop too ([research](../research/RANGES.md)). It costs one comparison when the range is made, none for a written step.

**Rule (the user's, Dec 4 2026): an interval or range whose start is past its end is empty,** with a warning while compiling when both ends are written numbers:

```
for i in 1 .. n do             # n = 0: zero rounds
for i in 10 .. 1 do            # warning: this interval is empty; to count down, write `10 .. 1 by -1`
```

**Why:** maths' [5, 1] is empty, as Python's, Julia's, Kotlin's and Rust's are; stopping, as Swift does, would break every loop over "the first n things" when n is 0. The warning catches the countdown slip Swift's error is for, at no run-time cost ([research](../research/RANGES.md)).

**Rule (the user's, Dec 4 2026): the warning comes whenever written ends give nothing,** not only a start past its end; in a loop, an interval with no whole number inside is empty too:

```
for i in 5 ..< 5 do            # warning: this interval is empty
for i in 0 .. 10 by -1 do      # warning: this range is empty; to count up, write `0 .. 10 by 1`
for i in 5 <..< 6 do           # warning: no whole number lies between its ends
x in 5 <..< 6                # quiet: 5.5 is in it
```

**Why:** a range stepping the wrong way is as much a slip as `10 .. 1`; one plain rule, "you wrote something empty", at no run-time cost. Clippy warns only for a start past its end, and for equal ends in a loop ([research](../research/RANGES.md)). It found `N..N` useful in a slice, so slices may need an exception, decided with them.

**Rule (the user's, Dec 4 2026): only numbers written in place warn; a `const`'s don't,** as with a written zero divisor ([numbers](numbers.md)):

```
const players := 0
for i in 1 .. players do       # quiet: correct for any number of players, 0 today
```

**Why:** a const is often a setting changed on purpose; warning on correct code whenever it is 0 would leave only worse fixes, deleting the loop or an `if players > 0 then` that does nothing. A const used the wrong way round (`const top := 1`, then `10 .. top`) goes unwarned, the rarer slip. Clippy warns for both ([research](../research/RANGES.md)). A slice whose start is past its end is an empty window: `u[1 .. last - 1]` of a one-element `u` is `1 .. -1`, nothing, as Python's `u[1:-1]` is.

**Rule (the user's, Dec 4 2026): an interval's two ends have one type,** as a sum's two sides do; a written number takes the other end's, so `0 ..< n` with `n: u8` is an interval of `u8`. Two ends typed apart are an error offering `->`. A number tested with `in` may be of any type, compared by its true value ([comparisons](comparisons.md)).

```
low: i8 = -5
high: u16 = 300
for i in low .. high do                    # error: the ends are i8 and u16
for i in (low -> i32) .. (high -> i32) do  # i is i32
count in low .. low + 10                 # fine with count: i64
```

**Why:** nothing new to learn, and a loop's variable always has a type written on its line. Quietly taking a type that holds both ends would give `i` a type written nowhere, and still fail for `i64` with `u64`, which no type holds; ends each keeping their own type (Nim's `HSlice[T, U]`) would leave a loop to choose one anyway. Rust, Swift and Kotlin also ask for one type ([research](../research/RANGES.md)).

**Rule (the user's, Dec 4 2026): their types are written `Interval[f64]` and `Range[i64]`,** the element type in the box's label, as `List[Particle]` ([syntax](syntax.md), brackets):

```
inside(x: f64, box: Interval[f64]) -> bool := x in box
```

**Why:** `[ ]` already labels what a box holds, so it is no new idea; capitalised as `List`, as types built from others, where the number types stay `u8` and `f64`.

**Rule (the user's, Dec 1 2026; spelled `end` until Dec 8): no negative indices; `last` is the last position.** It means this only inside `[ ]`; elsewhere it is an error, `last` being a keyword ([names](names.md)). A negative index is out of range and stops the program, like any other.

```
u := [10, 20, 30, 40, 50]     # positions 0 to 4, so last is 4
u[last]                       # 50
u[1 .. last]                  # [20, 30, 40, 50]
u[1 .. last - 1]              # [20, 30, 40]
u[i - 1]                      # i = 0: error, index -1 is out of range
```

The heat equation's inside points, i = 1, …, N − 1, with their neighbours: `u[1 .. last - 1] += k * (u[2 ..] - 2 * u[1 .. last - 1] + u[.. last - 2])`.

**Why:** in Python, `u[i - 1]` with `i = 0` quietly reads the *last* element, so a grid's left edge reads its right edge with no error. `last` can't be misread, and it makes bounds checks cheaper, on the GPU too; Mojo dropped negative indexing for the same reasons ([Mojo](../research/COMPARE_MOJO_CODON.md)). Julia writes `end` for it, C# writes `^1` *(from memory)*. Every range means what it says: "up to `last`" includes `last`, and `..<` shows "stops before" in its shape. Swift and Kotlin have both forms ([research](../research/NUMBER_RULES.md)).

**Why `last`, not `end`** (the user's choice, Dec 8 2026): it says what it is, and `end` becomes free as a name, the word more often wanted as one: by a rough count, the user's own projects have 291 variables called `end` and 160 called `last`. Against it: Julia's and MATLAB's readers know `end` *(from memory)*, and `last := now` is an error (`lastTime` isn't).

**There is no `first`** (the user's choice, Dec 8 2026): counting always starts at 0, so the first position is known, while the last isn't when the length isn't (the user's reason). Weighed: `u[first]`, a pair with `last`, but it would be a second way to write `u[0]` and take the commonest name of the three, 507 variables in the same count.

**Rule (the user's, Dec 17 2026): a slice's ends are checked even when it is empty; it may start at most one past the end.** On five elements, `u[5 .. 4]` is empty and `u[7 .. 6]` stops the program, "position 7 is past the list of 5", as `u[7]` does:

```
u := [10, 20, 30, 40, 50]
u[3 .. 2]                     # []: start past its end, empty
u[5 .. 4]                     # []: one past the end, nothing left
u[0 .. n - 1]                 # n = 0: [], as u[0 .. -1]
u[7 .. 6]                     # error: position 7 is past the list of 5
```

**Why:** a position far outside the list is usually a mistake, and is caught on its line even when its slice is empty, the promise `u[7]` and the ban on negative positions already make. Against it: a slice two or more past the end needs an `if`. Weighed: Julia's and Python's, letting any empty slice through, `u[i + 2 .. last]` then working at the end with no `if`; Rust and Go check as chosen ([research](../research/RANGES.md)).

As built (Dec 17 2026, told to the user, not reviewed): the stop says "slice 7 .. 6 is out of range for a list of length 5", the ends as written; an empty slice's end may be -1 at the earliest, so `u[0 .. -1]` and `u[4 .. 1]` are `[]` and `u[0 .. -2]` stops. An end is left out only beside `..`: `u[..< 2]` and `u[3 <..]` are taken, `u[2 ..<]` and `u[<.. 3]` refused, "an end left out of a window goes with `..`".

**Rule (the user's, Dec 17 2026): a named window changes its list only when named with `mut`,** as an element: `part := u[1 .. 3]` only reads, and `part[0] = 99` is an error with the fix `part := mut u[1 .. 3]`. Unnamed, `u[1 .. 3][0] = 99` changes `u`. **Why:** one rule for every named part, a name only reads and `mut` lets it change; a plain name changing freely would look like a value of its own, a copy, while each change went into `u` (the user's reason). Weighed: no `mut`, as numpy and Go *(from memory)*, three letters shorter. As built (Dec 17 2026, told to the user, not reviewed): `part.append(1)` is `window-cant-resize`, "`part` is a window into `u`, so it can't change size".

**Rule (the user's, Dec 17 2026): writing a list into a window overwrites its elements; the list keeps its size.** Its length must match the window's:

```
u := [1, 2, 3, 4, 5, 6]
u[1 .. 3] = [7, 8, 9]     # u is [1, 7, 8, 9, 5, 6]
u[1 .. 3] = [7, 8]        # error: 3 places, 2 numbers
```

**Why:** a window never changes size, as decided above, so the line means the same named or not. numpy and Rust's `copy_from_slice` do the same, a different length refused (run). Weighed: Python's, the list growing or shrinking, `u[1 .. 3] = [7]` giving `[1, 7, 5, 6]`, a Python habit and a stretch deleted in one line; resizing may be a method of its own later ([research](../research/RANGES.md)). As built (Dec 17 2026, told to the user, not reviewed): "the window holds 3 elements, but the list written in has 2", while compiling where the line writes both lengths, else stopping at the `=`; `u[0 .. 1] = v` moves `v`; a window of rows can't be written from another of the same list, "the elements of `grid[1 .. 2]` belong to `grid`", nor filled with one row, `window-fill-copies`; a window written beside other changes on one line, `u[1 ..], n = [7, 8], 5`, is `not-built-yet`.

**Rule (the user's, Dec 17 2026): a window of the same list written in may overlap; the result is as if it were copied first.** `u[0 .. 2] = u[1 .. 3]` makes `u` `[2, 3, 4, 4, 5, 6]`. Nothing is copied twice: the numbers move once, from whichever end never reads one already overwritten (C's `memmove`). **Why:** shifting part of a list along is one line, and the compiler writes the copy itself, so no overlap can break it. numpy does the same, Rust's `copy_within` too (run). Weighed: Rust's refusal, matching the call rule for two windows, which guards a function's body, not a copy the compiler writes.

**Rule (the user's, Dec 17 2026): `=` on a named `mut` window writes into its list,** as on any `mut` look (`m := mut u[1]` then `m = 50` changes `u`):

```
part := mut u[1 .. 3]
part = [7, 8, 9]          # u is [1, 7, 8, 9, 5, 6]
```

**Why:** `mut` means one thing everywhere: `=` on a `mut` look reaches the list. Weighed: numpy's, `part` becoming a list of its own and `u` unchanged, the name free for a new list; windows would then be the one look whose `=` doesn't reach the list.

**Rule (the user's, Dec 17 2026): `=` on a name an `if` picked, a window on one side and a whole list on the other, is an error:** with `part := if c then mut u[0 .. 1] else mut grid[1]`, `part = [7, 8]` would overwrite one and replace the other; `part[0 ..] = [7, 8]` overwrites either. **Why:** told while compiling, one meaning a line. Weighed: Rust's and numpy's, overwriting both; each side its own way ([research](../research/LOOKS.md)).

**Rule (the user's, Dec 17 2026): one number written into a window fills it,** as numpy's: `u[1 .. 3] = 0` makes `u` `[1, 0, 0, 0, 5, 6]`. **Why:** the shortest, and it fits the numpy-style whole-array maths ([arrays](arrays.md)), where one number already goes with a whole list. Weighed: Rust's `u[1 .. 3].fill(0)`, `=` then always taking a list of the same length, so a number written where a list was meant is caught. Julia's `.=` was left out with its dots. Neither is faster: both are one loop, known while compiling *(reasoned, not measured)*.

**Rule (the user's, Dec 17 2026): two windows into one list may go into a call that changes one, if they share no position,** as two elements may ([parameters](parameters.md), the overlap rule). A window beside its whole list is refused, as `row := grid[1]` beside `grid` is:

```
u := [1, 2, 3, 4, 5, 6]
addTo(u[0 .. 2], u[3 .. 5])   # fine: changes 1, 2, 3, reads 4, 5, 6
addTo(u[0 .. 3], u[2 .. 5])   # error: both hold positions 2 and 3
addTo(u[0 .. k], u[j .. last])  # checked while running: stops only if k >= j
addTo(u, u[3 .. 5])           # error: `u[3 .. 5]` is part of `u`
```

**Why:** splitting a list and working one part from another is common in simulations, and nothing is copied; one rule for elements and windows. Against it: a program may stop while running, at two comparisons a call when the compiler can't tell. Weighed: Rust's, never two windows of one list in such a call, every problem found while compiling but `.copy()` of half a list to get round it; numpy's quiet copy breaks the rule that big values copy only with `.copy()` ([research](../research/RANGES.md)). As built (Dec 17 2026, told to the user, not reviewed): "`u[0 .. 3]` and `u[2 .. 5]` both hold `u[2 .. 3]`"; while running, "`u[0 .. k]` and `u[j .. last]` overlap"; an empty window shares nothing; a window of a window is always compared while running. An element changed beside a window alike, "`u[1]` is part of `u[0 .. 2]`".

**Rule (the user's, Dec 17 2026): a window can't be given to a function that grows its input; the compiler reads the function to tell.** A function that only changes the numbers takes a window as it takes a list:

```
grow(mut xs: List[i64]) := xs.append(0)
double(mut xs: List[i64]) :=
    for x in mut xs do x *= 2

u := [1, 2, 3, 4, 5]
double(u[0 .. 2])             # fine: u is [2, 4, 6, 4, 5]
grow(u[0 .. 2])               # error: `grow` adds to `xs`, but `u[0 .. 2]` is a window, which can't change size
part := u[0 .. 2].copy()
grow(part)                    # fine: part is [1, 2, 3, 0], u unchanged
```

**Why:** nothing new to write, and every function already written keeps working; a function's return is worked out from its body the same way when no type is written. Against it: an `append` added to `grow` later breaks a call elsewhere, the message naming its line. Weighed: a word on the first line, `grow(resize xs: List[i64])`, plain `mut` then only changing numbers, so the first line is the whole promise (Rust's `&mut [T]` against `&mut Vec<T>`, Zig's and Mojo's two types), but a new word in every function that appends. Go lets it through, its `append` overwriting the list's next element ([research](../research/RANGES.md)). A function value or interface has no body to read: decided when built. As built (Dec 17 2026, told to the user, not reviewed): handing the list whole to a function that grows it counts, however deep, "`outer` changes the size of `xs`, but `u[2 .. 3]` is a window, which can't change size", with a note for each call down to the line; a function replacing its list whole, `xs = [1, 2]`, is `not-built-yet`, waiting on `part = [7, 8, 9]`.

**Rule (the user's): `..` and `..<` have a space on each side** wherever something stands there: `1 .. n`, `0 ..< len(t)`, `u[2 ..]`, `u[.. last - 2]`. The formatter writes it that way; a bare `..` stands alone (`grid[.., 0]`).

**Why `..`:** it's how maths fills in numbers (1, 2, …, n), it makes loops and slices the same idea, and it leaves `:` to mean "is of type" (and the end of an `if`/`for`/`while` line).
